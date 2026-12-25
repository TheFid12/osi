#include "worker.h"
#include "common.h"
#include <chrono>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>
#include <zmq.h>

int run_node(int id) {
    void* context = zmq_ctx_new();
    if (context == nullptr) {
        return EXIT_FAILURE;
    }
    void* socket = zmq_socket(context, ZMQ_REP);
    if (socket == nullptr) {
        zmq_ctx_destroy(context);
        return EXIT_FAILURE;
    }

    const std::string socket_path = node_socket_path(id);
    std::remove(socket_path.c_str());
    const std::string endpoint = node_endpoint(id);
    if (zmq_bind(socket, endpoint.c_str()) != 0) {
        zmq_close(socket);
        zmq_ctx_destroy(context);
        return EXIT_FAILURE;
    }

    while (true) {
        char buffer[65536];
        const int received = zmq_recv(socket, buffer, sizeof(buffer) - 1, 0);
        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        buffer[received < static_cast<int>(sizeof(buffer) - 1)
                   ? received
                   : static_cast<int>(sizeof(buffer) - 1)] = '\0';

        std::string response;
        if (std::strcmp(buffer, "PING") == 0) {
            response = "PONG";
        } else {
            std::istringstream input(buffer);
            std::string command;
            input >> command;
            if (command != "SUM") {
                response = "Custom error";
            } else {
                std::uint64_t count = 0;
                if (!(input >> count) || count < 1 || count > 100000000ULL) {
                    response = "Custom error";
                } else {
                    std::this_thread::sleep_for(std::chrono::seconds(5));
                    long long sum = 0;
                    bool valid = true;
                    for (std::uint64_t i = 0; i < count; ++i) {
                        long long value = 0;
                        if (!(input >> value)) {
                            valid = false;
                            break;
                        }
                        sum += value;
                    }
                    std::string extra;
                    if (!valid || (input >> extra)) {
                        response = "Custom error";
                    } else {
                        response = std::to_string(sum);
                    }
                }
            }
        }

        zmq_send(socket, response.data(), response.size(), 0);
    }

    zmq_close(socket);
    zmq_ctx_destroy(context);
    std::remove(socket_path.c_str());
    return EXIT_SUCCESS;
}
