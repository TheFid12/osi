#include "controller.h"
#include "worker.h"
#include "common.h"
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <unistd.h>


int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--node") == 0) {
        int id = 0;
        if (!parse_int(argv[2], id)) {
            return EXIT_FAILURE;
        }
        return run_node(id);
    }

    char executable[4096];
    const ssize_t length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
    if (length <= 0) {
        std::cerr << "Unable to locate executable\n";
        return EXIT_FAILURE;
    }
    executable[length] = '\0';

    Controller controller(executable);
    controller.run();
    return EXIT_SUCCESS;
}
