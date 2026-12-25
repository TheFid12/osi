#include "controller.h"

#include "common.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <zmq.h>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>

namespace {
const int no_node = std::numeric_limits<int>::min();

std::string routed_request(const std::vector<int>& route,
                           const std::string& request, int timeout_ms) {
    std::string result = request;
    for (size_t i = route.size(); i > 1; --i) {
        result = "FORWARD " + std::to_string(route[i - 1]) + " " +
                 std::to_string(timeout_ms) + " " + result;
    }
    return result;
}
}

Controller::Controller(const char* executable)
    : executable_(executable),
      context_(zmq_ctx_new()) {}

Controller::~Controller() {
    for (std::thread& request : requests_) {
        if (request.joinable()) {
            request.join();
        }
    }
    for (auto& entry : nodes_) {
        if (entry.second.pid > 0) {
            kill(entry.second.pid, SIGTERM);
            waitpid(entry.second.pid, nullptr, 0);
        }
        std::remove(node_socket_path(entry.first).c_str());
    }
    if (context_) {
        zmq_ctx_destroy(context_);
    }
}

void Controller::run() {
    std::string line;
    while (std::cout << "> " && std::getline(std::cin, line)) {
        trim(line);
        if (line.empty()) {
            continue;
        }
        std::istringstream input(line);
        std::string command;
        input >> command;

        if (command == "create") {
            handle_create(input);
        } else if (command == "remove") {
            handle_remove(input);
        } else if (command == "exec") {
            handle_exec(input);
        } else if (command == "ping") {
            handle_ping(input);
        } else if (command == "exit" || command == "quit") {
            break;
        } else {
            std::cout << "Error: Unknown command\n";
        }
    }
}

void Controller::print(const std::string& text) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::cout << text << std::endl;
}

bool Controller::process_running(Node& node) {
    if (node.pid <= 0) {
        return false;
    }
    int status = 0;
    pid_t result;
    do {
        result = waitpid(node.pid, &status, WNOHANG);
    } while (result < 0 && errno == EINTR);
    if (result == node.pid || (result < 0 && errno == ECHILD)) {
        node.pid = -1;
        return false;
    }
    if (result < 0) {
        return false;
    }
    if (kill(node.pid, 0) == 0) {
        return true;
    }
    if (errno == ESRCH) {
        do {
            result = waitpid(node.pid, &status, 0);
        } while (result < 0 && errno == EINTR);
        node.pid = -1;
    }
    return false;
}

int Controller::first_free_slot() const {
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i] == no_node) {
            return static_cast<int>(i);
        }
    }
    return static_cast<int>(slots_.size());
}

void Controller::release_slot(int id) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i] == id) {
            slots_[i] = no_node;
            while (!slots_.empty() && slots_.back() == no_node) {
                slots_.pop_back();
            }
            return;
        }
    }
}

bool Controller::build_route(int id, std::vector<int>& route) const {
    route.clear();
    int current = id;
    while (current >= 0) {
        const auto found = nodes_.find(current);
        if (found == nodes_.end()) {
            route.clear();
            return false;
        }
        route.push_back(current);
        current = found->second.parent_id;
    }
    std::reverse(route.begin(), route.end());
    return !route.empty();
}

bool Controller::update_child_link(int parent_id, int child_id, bool add) {
    const std::string request =
        std::string(add ? "LINK " : "UNLINK ") + std::to_string(child_id);
    for (int attempt = 0; attempt < 30; ++attempt) {
        std::string reply;
        if (request_node(context_, parent_id, request, reply, 100) &&
            reply == "OK") {
            return true;
        }
        if (attempt + 1 < 30) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    return false;
}

void Controller::handle_create(std::istringstream& input) {
    int id = 0;
    if (!(input >> id) || id < 0) {
        std::cout << "Error: Custom error\n";
        return;
    }
    std::string requested_parent_text;
    const bool has_requested_parent =
        static_cast<bool>(input >> requested_parent_text);
    std::string extra;
    if (input >> extra) {
        std::cout << "Error: Custom error\n";
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (nodes_.find(id) != nodes_.end()) {
        std::cout << "Error: Already exists\n";
        return;
    }
    if (context_ == nullptr) {
        std::cout << "Error: Custom error\n";
        return;
    }

    const int slot = first_free_slot();
    int parent_id = -1;
    if (slot > 0) {
        const size_t parent_slot = static_cast<size_t>((slot - 1) / 2);
        if (parent_slot >= slots_.size() || slots_[parent_slot] == no_node) {
            std::cout << "Error: Custom error\n";
            return;
        }
        parent_id = slots_[parent_slot];
    }
    if (has_requested_parent) {
        int requested_parent = -1;
        if (!parse_int(requested_parent_text, requested_parent) ||
            requested_parent != parent_id) {
            std::cout << "Error: Custom error\n";
            return;
        }
    }
    if (parent_id >= 0) {
        auto parent = nodes_.find(parent_id);
        if (parent == nodes_.end() || !process_running(parent->second)) {
            std::cout << "Error: Node is unavailable\n";
            return;
        }
    }

    const bool appended = slot == static_cast<int>(slots_.size());
    if (appended) {
        slots_.push_back(id);
    } else {
        slots_[slot] = id;
    }

    const std::string node_id = std::to_string(id);
    const pid_t pid = fork();
    if (pid < 0) {
        release_slot(id);
        std::cout << "Error: Custom error\n";
        return;
    }
    if (pid == 0) {
        execl(executable_, executable_, "--node", node_id.c_str(), static_cast<char*>(nullptr));
        _exit(EXIT_FAILURE);
    }
    nodes_[id] = Node{pid, parent_id, -1, -1};
    if (parent_id >= 0) {
        if (!update_child_link(parent_id, id, true)) {
            kill(pid, SIGTERM);
            waitpid(pid, nullptr, 0);
            nodes_.erase(id);
            release_slot(id);
            std::remove(node_socket_path(id).c_str());
            std::cout << "Error: Node is unavailable\n";
            return;
        }
        Node& parent = nodes_.at(parent_id);
        if (slot % 2 == 1) {
            parent.left_child = id;
        } else {
            parent.right_child = id;
        }
    }
    std::cout << "Ok: " << pid << '\n';
}

void Controller::handle_remove(std::istringstream& input) {
    int id = 0;
    if (!(input >> id)) {
        std::cout << "Error: Custom error\n";
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    auto found = nodes_.find(id);
    if (found == nodes_.end()) {
        std::cout << "Error: Not found\n";
        return;
    }
    if (found->second.left_child >= 0 || found->second.right_child >= 0) {
        std::cout << "Error: Node has children\n";
        return;
    }
    const auto slot =
        std::find(slots_.begin(), slots_.end(), id);
    if (slot == slots_.end() ||
        std::any_of(slot + 1, slots_.end(),
                    [](int value) { return value != no_node; })) {
        std::cout << "Error: Remove last node first\n";
        return;
    }
    const int parent_id = found->second.parent_id;
    if (parent_id >= 0) {
        auto parent = nodes_.find(parent_id);
        if (parent != nodes_.end() && process_running(parent->second) &&
            !update_child_link(parent_id, id, false)) {
            std::cout << "Error: Node is unavailable\n";
            return;
        }
    }
    if (process_running(found->second)) {
        if (kill(found->second.pid, SIGTERM) != 0) {
            std::cout << "Error: Node is unavailable\n";
            return;
        }
        waitpid(found->second.pid, nullptr, 0);
    }
    if (parent_id >= 0) {
        Node& parent = nodes_.at(parent_id);
        if (parent.left_child == id) {
            parent.left_child = -1;
        } else if (parent.right_child == id) {
            parent.right_child = -1;
        }
    }
    nodes_.erase(found);
    release_slot(id);
    std::remove(node_socket_path(id).c_str());
    std::cout << "Ok\n";
}

void Controller::handle_exec(std::istringstream& input) {
    int id = 0;
    if (!(input >> id)) {
        std::cout << "Error: Custom error\n";
        return;
    }
    std::string command_tail;
    std::getline(input, command_tail);
    trim(command_tail);

    std::vector<int> route;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!build_route(id, route)) {
            std::cout << "Error:" << id << ": Not found\n";
            return;
        }
    }

    requests_.emplace_back([this, id, route, command_tail]() {
        std::istringstream args(command_tail);
        std::uint64_t count = 0;
        if (!(args >> count) || count < 1 || count > 100000000ULL) {
            print("Error:" + std::to_string(id) + ": Custom error");
            return;
        }
        std::ostringstream request;
        request << "SUM " << count;
        for (std::uint64_t i = 0; i < count; ++i) {
            std::string value;
            if (!(args >> value)) {
                print("Error:" + std::to_string(id) + ": Custom error");
                return;
            }
            request << ' ' << value;
        }
        std::string extra;
        if (args >> extra) {
            print("Error:" + std::to_string(id) + ": Custom error");
            return;
        }

        std::string reply;
        const std::string routed =
            routed_request(route, request.str(), 10000);
        if (!request_node(context_, route.front(), routed, reply, 10000)) {
            print("Error:" + std::to_string(id) + ": Node is unavailable");
            return;
        }
        if (reply == "Custom error") {
            print("Error:" + std::to_string(id) + ": Custom error");
            return;
        }
        if (reply == "Node is unavailable") {
            print("Error:" + std::to_string(id) + ": Node is unavailable");
            return;
        }
        print("Ok:" + std::to_string(id) + ": " + reply);
    });
}

void Controller::handle_ping(std::istringstream& input) {
    int id = 0;
    if (!(input >> id)) {
        std::cout << "Error: Custom error\n";
        return;
    }
    std::vector<int> route;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!build_route(id, route)) {
            std::cout << "Error: Not found\n";
            return;
        }
    }
    std::string reply;
    const std::string routed = routed_request(route, "PING", 500);
    if (request_node(context_, route.front(), routed, reply, 500) &&
        reply == "PONG") {
        std::cout << "Ok: 1\n";
    } else {
        std::cout << "Ok: 0\n";
    }
}
