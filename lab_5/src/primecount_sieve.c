#include "contracts.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

int PrimeCount(int A, int B)
{
    if (A < 1 || B < A || B > 100000000) {
        return -1;
    }

    size_t size = (size_t)B + 1U;
    unsigned char *is_prime = malloc(size);
    if (is_prime == NULL) {
        return -1;
    }
    for (size_t i = 0; i < size; ++i) {
        is_prime[i] = 1U;
    }
    is_prime[0] = 0U;
    if (B >= 1) {
        is_prime[1] = 0U;
    }

    for (int p = 2; (int64_t)p * p <= B; ++p) {
        if (is_prime[p] != 0U) {
            for (int multiple = p * p; multiple <= B; multiple += p) {
                is_prime[multiple] = 0U;
            }
        }
    }

    int count = 0;
    for (int value = A; value <= B; ++value) {
        count += is_prime[value] != 0U;
    }
    free(is_prime);
    return count;
}
