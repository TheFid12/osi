#include "controller.h"

#include "common.h"
#include <cerrno>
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
        if (slots_[i] == std::numeric_limits<int>::min()) {
            return static_cast<int>(i);
        }
    }
    return static_cast<int>(slots_.size());
}

void Controller::release_slot(int id) {
    for (int& slot : slots_) {
        if (slot == id) {
            slot = std::numeric_limits<int>::min();
            return;
        }
    }
}

void Controller::handle_create(std::istringstream& input) {
    int id = 0;
    if (!(input >> id) || id < 0) {
        std::cout << "Error: Custom error\n";
        return;
    }
    std::string ignored_parent;
    input >> ignored_parent;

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
    const bool appended = slot == static_cast<int>(slots_.size());
    if (appended) {
        slots_.push_back(id);
    } else {
        slots_[slot] = id;
    }

    const std::string node_id = std::to_string(id);
    const pid_t pid = fork();
    if (pid < 0) {
        if (appended) {
            slots_.pop_back();
        } else {
            slots_[slot] = std::numeric_limits<int>::min();
        }
        std::cout << "Error: Custom error\n";
        return;
    }
    if (pid == 0) {
        execl(executable_, executable_, "--node", node_id.c_str(), static_cast<char*>(nullptr));
        _exit(EXIT_FAILURE);
    }
    nodes_[id] = Node{pid};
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
    if (process_running(found->second)) {
        if (kill(found->second.pid, SIGTERM) != 0) {
            std::cout << "Error: Node is unavailable\n";
            return;
        }
        waitpid(found->second.pid, nullptr, 0);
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

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (nodes_.find(id) == nodes_.end()) {
            std::cout << "Error:" << id << ": Not found\n";
            return;
        }
    }

    requests_.emplace_back([this, id, command_tail]() {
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
        if (!request_node(context_, id, request.str(), reply, 10000)) {
            print("Error:" + std::to_string(id) + ": Node is unavailable");
            return;
        }
        if (reply == "Custom error") {
            print("Error:" + std::to_string(id) + ": Custom error");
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
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (nodes_.find(id) == nodes_.end()) {
            std::cout << "Error: Not found\n";
            return;
        }
    }
    std::string reply;
    if (request_node(context_, id, "PING", reply, 500) && reply == "PONG") {
        std::cout << "Ok: 1\n";
    } else {
        std::cout << "Ok: 0\n";
    }
}
