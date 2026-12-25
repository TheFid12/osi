#include "common.h"
#include <cerrno>
#include <cstdlib>
#include <limits>
#include <zmq.h>

void trim(std::string& text) {
    const std::string whitespace = " \t\r\n";
    const size_t begin = text.find_first_not_of(whitespace);
    if (begin == std::string::npos) {
        text.clear();
        return;
    }
    const size_t end = text.find_last_not_of(whitespace);
    text = text.substr(begin, end - begin + 1);
}

bool parse_int(const std::string& text, int& value) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(text.c_str(), &end, 10);
    if (errno != 0 || end == text.c_str() || *end != '\0' ||
        parsed < std::numeric_limits<int>::min() ||
        parsed > std::numeric_limits<int>::max()) {
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

std::string node_endpoint(int id) {
    return "ipc:///tmp/osi-node-" + std::to_string(id) + ".ipc";
}

std::string node_socket_path(int id) {
    return "/tmp/osi-node-" + std::to_string(id) + ".ipc";
}

bool request_node(void* context, int id, const std::string& request,
                  std::string& reply, int timeout_ms) {
    void* socket = zmq_socket(context, ZMQ_REQ);
    if (socket == nullptr) {
        return false;
    }
    int timeout = timeout_ms;
    zmq_setsockopt(socket, ZMQ_SNDTIMEO, &timeout, sizeof(timeout));
    zmq_setsockopt(socket, ZMQ_RCVTIMEO, &timeout, sizeof(timeout));
    const std::string endpoint = node_endpoint(id);
    if (zmq_connect(socket, endpoint.c_str()) != 0) {
        zmq_close(socket);
        return false;
    }
    if (zmq_send(socket, request.data(), request.size(), 0) < 0) {
        zmq_close(socket);
        return false;
    }
    char buffer[4096];
    const int received = zmq_recv(socket, buffer, sizeof(buffer) - 1, 0);
    zmq_close(socket);
    if (received < 0) {
        return false;
    }
    reply.assign(buffer, static_cast<size_t>(received));
    return true;
}
