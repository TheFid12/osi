#ifndef LAB4_SHARED_RESULTS_H
#define LAB4_SHARED_RESULTS_H

#include <stdint.h>

typedef struct {
    uint64_t count;
    uint64_t capacity;
    int64_t sums[];
} SharedResults;

#endif
