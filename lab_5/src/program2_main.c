#include "cli.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(void *) == sizeof(SinIntegralFunction),
               "POSIX function and object pointers must have equal size");
_Static_assert(sizeof(void *) == sizeof(PrimeCountFunction),
               "POSIX function and object pointers must have equal size");

static int load_symbol(void *library, const char *name, void *target,
                       size_t target_size)
{
    void *symbol;

    dlerror();
    symbol = dlsym(library, name);
    const char *error = dlerror();
    if (error != NULL) {
        fprintf(stderr, "dlsym %s: %s\n", name, error);
        return 0;
    }
    if (target_size != sizeof(symbol)) {
        fprintf(stderr, "Несовпадение размера указателя для %s\n", name);
        return 0;
    }
    memcpy(target, &symbol, target_size);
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

    SinIntegralFunction first_integral, second_integral;
    PrimeCountFunction first_prime_count, second_prime_count;
    if (!load_symbol(first_library, "SinIntegral", &first_integral,
                     sizeof(first_integral)) ||
        !load_symbol(first_library, "PrimeCount", &first_prime_count,
                     sizeof(first_prime_count)) ||
        !load_symbol(second_library, "SinIntegral", &second_integral,
                     sizeof(second_integral)) ||
        !load_symbol(second_library, "PrimeCount", &second_prime_count,
                     sizeof(second_prime_count))) {
        close_library(second_library);
        close_library(first_library);
        return EXIT_FAILURE;
    }

    int result = run_cli(first_integral, second_integral,
                         first_prime_count, second_prime_count, 1);
    if (!close_library(second_library)) {
        result = EXIT_FAILURE;
    }
    if (!close_library(first_library)) {
        result = EXIT_FAILURE;
    }
    return result;
}
