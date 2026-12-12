#include "cli.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(void *) == sizeof(DerivativeFunction),
               "POSIX function and object pointers must have equal size");

static int load_derivative(void *library, DerivativeFunction *derivative)
{
    void *symbol;

    dlerror();
    symbol = dlsym(library, "Derivative");
    const char *error = dlerror();
    if (error != NULL) {
        fprintf(stderr, "dlsym Derivative: %s\n", error);
        return 0;
    }
    memcpy(derivative, &symbol, sizeof(*derivative));
    return 1;
}

static int close_library(void *library)
{
    if (library != NULL && dlclose(library) != 0) {
        fprintf(stderr, "dlclose: %s\n", dlerror());
        return 0;
    }
    return 1;
}

int main(void)
{
    void *first_library = dlopen("./libimplementation1.so",
                                 RTLD_NOW | RTLD_LOCAL);
    if (first_library == NULL) {
        fprintf(stderr, "dlopen libimplementation1.so: %s\n", dlerror());
        return EXIT_FAILURE;
    }

    void *second_library = dlopen("./libimplementation2.so",
                                  RTLD_NOW | RTLD_LOCAL);
    if (second_library == NULL) {
        fprintf(stderr, "dlopen libimplementation2.so: %s\n", dlerror());
        close_library(first_library);
        return EXIT_FAILURE;
    }

    DerivativeFunction first, second;
    if (!load_derivative(first_library, &first) ||
        !load_derivative(second_library, &second)) {
        close_library(second_library);
        close_library(first_library);
        return EXIT_FAILURE;
    }

    int result = run_cli(first, second, 1);
    if (!close_library(second_library)) {
        result = EXIT_FAILURE;
    }
    if (!close_library(first_library)) {
        result = EXIT_FAILURE;
    }
    return result;
}
