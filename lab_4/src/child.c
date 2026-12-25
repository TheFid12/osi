#include "shared_results.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int parse_fd(const char *text, int *fd)
{
    char *end = NULL;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < 0 ||
        value > INT_MAX) {
        return 0;
    }
    *fd = (int)value;
    return 1;
}

static int sum_line(const char *current, const char *end, int64_t *sum)
{
    int64_t result = 0;
    int numbers = 0;

    while (current < end) {
        while (current < end && isspace((unsigned char)*current)) {
            ++current;
        }
        if (current == end) {
            break;
        }

        int negative = 0;
        if (*current == '+' || *current == '-') {
            negative = *current == '-';
            ++current;
        }
        if (current == end || *current < '0' || *current > '9') {
            return 0;
        }

        uint64_t magnitude = 0;
        uint64_t limit = negative ? (uint64_t)INT_MAX + 1U : INT_MAX;
        while (current < end && *current >= '0' && *current <= '9') {
            unsigned digit = (unsigned)(*current++ - '0');
            if (magnitude > (limit - digit) / 10U) {
                return 0;
            }
            magnitude = magnitude * 10U + digit;
        }
        if (current < end && !isspace((unsigned char)*current)) {
            return 0;
        }

        int64_t value = negative ? -(int64_t)magnitude : (int64_t)magnitude;
        if ((value > 0 && result > INT64_MAX - value) ||
            (value < 0 && result < INT64_MIN - value)) {
            return 0;
        }
        result += value;
        ++numbers;
    }

    if (numbers == 0) {
        return 0;
    }
    *sum = result;
    return 1;
}

int main(int argc, char **argv)
{
    struct stat input_info;
    struct stat results_info;
    const char *input_map = NULL;
    SharedResults *results_map = MAP_FAILED;
    size_t input_size = 0;
    size_t results_size = 0;
    size_t offset = 0;
    uint64_t result_count = 0;
    int results_fd = -1;
    int result = EXIT_SUCCESS;

    if (argc != 2 || !parse_fd(argv[1], &results_fd)) {
        fprintf(stderr, "Дочерняя программа: неверный дескриптор результатов\n");
        return EXIT_FAILURE;
    }
    if (fstat(STDIN_FILENO, &input_info) < 0) {
        perror("дочерний: fstat input");
        return EXIT_FAILURE;
    }
    if (input_info.st_size < 0 || (uintmax_t)input_info.st_size > SIZE_MAX) {
        fprintf(stderr, "Дочерняя программа: размер входного файла не поддерживается\n");
        return EXIT_FAILURE;
    }
    input_size = (size_t)input_info.st_size;
    if (input_size > 0) {
        input_map = mmap(NULL, input_size, PROT_READ, MAP_SHARED,
                         STDIN_FILENO, 0);
        if (input_map == MAP_FAILED) {
            perror("дочерний: mmap input");
            input_map = NULL;
            return EXIT_FAILURE;
        }
    }

    if (fstat(results_fd, &results_info) < 0) {
        perror("дочерний: fstat results");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    if (results_info.st_size < (off_t)sizeof(SharedResults) ||
        (uintmax_t)results_info.st_size > SIZE_MAX) {
        fprintf(stderr, "Дочерняя программа: некорректный размер области результатов\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    results_size = (size_t)results_info.st_size;
    results_map = mmap(NULL, results_size, PROT_READ | PROT_WRITE,
                       MAP_SHARED, results_fd, 0);
    if (results_map == MAP_FAILED) {
        perror("дочерний: mmap results");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    if (results_map->capacity >
        (results_size - sizeof(SharedResults)) / sizeof(int64_t)) {
        fprintf(stderr, "Дочерняя программа: область результатов слишком мала\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }

    while (offset < input_size) {
        const char *line = input_map + offset;
        const char *end = memchr(line, '\n', input_size - offset);
        if (end == NULL) {
            end = input_map + input_size;
        }
        int64_t sum;
        if (!sum_line(line, end, &sum)) {
            fprintf(stderr, "[дочерний pid=%ld] некорректная строка\n",
                    (long)getpid());
            result = EXIT_FAILURE;
            break;
        }
        if (result_count >= results_map->capacity) {
            fprintf(stderr, "Дочерняя программа: переполнение результатов\n");
            result = EXIT_FAILURE;
            break;
        }
        results_map->sums[result_count++] = sum;
        offset = (size_t)(end - input_map);
        if (offset < input_size) {
            ++offset;
        }
    }
    if (result == EXIT_SUCCESS) {
        results_map->count = result_count;
    }

cleanup:
    if (input_map != NULL && munmap((void *)input_map, input_size) < 0) {
        perror("дочерний: munmap input");
        result = EXIT_FAILURE;
    }
    if (results_map != MAP_FAILED && munmap(results_map, results_size) < 0) {
        perror("дочерний: munmap results");
        result = EXIT_FAILURE;
    }
    if (close(results_fd) < 0) {
        perror("дочерний: close results");
        result = EXIT_FAILURE;
    }
    return result;
}
