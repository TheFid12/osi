#include <ctype.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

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
        uint64_t limit = negative ? (uint64_t)INT_MAX + 1 : INT_MAX;
        while (current < end && *current >= '0' && *current <= '9') {
            unsigned digit = (unsigned)(*current++ - '0');
            if (magnitude > (limit - digit) / 10) {
                return 0;
            }
            magnitude = magnitude * 10 + digit;
        }
        if (current < end && !isspace((unsigned char)*current)) {
            return 0;
        }

        int64_t value = negative
                            ? -(int64_t)magnitude
                            : (int64_t)magnitude;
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

int main(void)
{
    struct stat input_info;
    const char *mapped = NULL;
    size_t length;
    size_t offset = 0;
    int result = EXIT_SUCCESS;

    if (fstat(STDIN_FILENO, &input_info) < 0) {
        perror("дочерний: fstat stdin");
        return EXIT_FAILURE;
    }
    if (input_info.st_size < 0 || (uintmax_t)input_info.st_size > SIZE_MAX) {
        fprintf(stderr, "Дочерний процесс: размер файла не поддерживается\n");
        return EXIT_FAILURE;
    }
    length = (size_t)input_info.st_size;
    if (length > 0) {
        mapped = mmap(NULL, length, PROT_READ, MAP_SHARED, STDIN_FILENO, 0);
        if (mapped == MAP_FAILED) {
            perror("дочерний: mmap stdin");
            return EXIT_FAILURE;
        }
    }
    if (printf("[дочерний pid=%ld] started, mmap=%zu bytes\n",
               (long)getpid(), length) < 0 ||
        fflush(stdout) == EOF) {
        perror("дочерний: запись started");
        result = EXIT_FAILURE;
    }

    while (offset < length && result == EXIT_SUCCESS) {
        const char *line = mapped + offset;
        const char *end = memchr(line, '\n', length - offset);
        if (end == NULL) {
            end = mapped + length;
        }
        int64_t sum;
        if (!sum_line(line, end, &sum)) {
            fprintf(stderr, "[дочерний pid=%ld] некорректная строка\n",
                    (long)getpid());
            result = EXIT_FAILURE;
        } else if (printf("[дочерний pid=%ld] sum = %" PRId64 "\n",
                          (long)getpid(), sum) < 0 ||
                   fflush(stdout) == EOF) {
            perror("дочерний: запись результата");
            result = EXIT_FAILURE;
        }
        offset = (size_t)(end - mapped);
        if (offset < length) {
            ++offset;
        }
    }

    if (mapped != NULL && munmap((void *)mapped, length) < 0) {
        perror("дочерний: munmap stdin");
        result = EXIT_FAILURE;
    }
    if (printf("[дочерний pid=%ld] finished\n", (long)getpid()) < 0 ||
        fflush(stdout) == EOF) {
        perror("дочерний: запись finished");
        result = EXIT_FAILURE;
    }

    return result;
}
