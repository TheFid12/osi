#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define PI 3.14159265358979323846
#define RANDOM_MULTIPLIER UINT64_C(6364136223846793005)
#define RANDOM_INCREMENT UINT64_C(1442695040888963407)

typedef struct {
    size_t start;
    size_t count;
    double radius;
    uint64_t seed;
    size_t hits;
} worker_args_t;

static uint64_t next_random(uint64_t *state) {
    *state = *state * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    return *state;
}

static double unit_random(uint64_t *state) {
    return (double)(next_random(state) % UINT64_C(1000000)) / 1000000.0;
}

static void *estimate_area(void *raw_args) {
    worker_args_t *args = raw_args;
    size_t hits = 0;
    double radius_squared = args->radius * args->radius;

    for (size_t offset = 0; offset < args->count; ++offset) {
        uint64_t trial = (uint64_t)(args->start + offset);
        uint64_t state = args->seed + trial;
        double x = (2.0 * unit_random(&state) - 1.0) * args->radius;
        double y = (2.0 * unit_random(&state) - 1.0) * args->radius;
        if (x * x + y * y <= radius_squared) {
            ++hits;
        }
    }

    args->hits = hits;
    return NULL;
}

static int parse_count(const char *text, size_t *value) {
    char *end = NULL;
    unsigned long long parsed;

    if (text[0] == '-') {
        return 0;
    }
    errno = 0;
    parsed = strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || parsed == 0 || parsed > SIZE_MAX) {
        return 0;
    }
    *value = (size_t)parsed;
    return 1;
}

static int parse_radius(const char *text, double *value) {
    char *end = NULL;
    double parsed;

    if (text[0] == '-') {
        return 0;
    }
    errno = 0;
    parsed = strtod(text, &end);
    if (errno != 0 || end == text || *end != '\0' || parsed != parsed || parsed <= 0.0 ||
        parsed > 1.0e154) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int parse_seed(const char *text, uint64_t *value) {
    char *end = NULL;
    unsigned long long parsed;

    if (text[0] == '-') {
        return 0;
    }
    errno = 0;
    parsed = strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') {
        return 0;
    }
    *value = (uint64_t)parsed;
    return 1;
}

static double elapsed_seconds(const struct timespec *start, const struct timespec *finish) {
    return (double)(finish->tv_sec - start->tv_sec) +
           (double)(finish->tv_nsec - start->tv_nsec) / 1000000000.0;
}

static void print_usage(const char *program_name) {
    fprintf(stderr,
            "Использование: %s R E P [SEED]\n"
            "  R    - радиус окружности\n"
            "  E    - количество случайных точек\n"
            "  P    - максимальное количество одновременно работающих потоков\n"
            "  SEED - необязательное зерно генератора (по умолчанию 1)\n",
            program_name);
}

int main(int argc, char **argv) {
    double radius;
    size_t experiments;
    size_t max_threads;
    uint64_t seed = 1;

    if ((argc != 4 && argc != 5) || !parse_radius(argv[1], &radius) ||
        !parse_count(argv[2], &experiments) || !parse_count(argv[3], &max_threads) ||
        (argc == 5 && !parse_seed(argv[4], &seed))) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    size_t thread_count = experiments < max_threads ? experiments : max_threads;
    pthread_t *threads = calloc(thread_count, sizeof(*threads));
    worker_args_t *workers = calloc(thread_count, sizeof(*workers));
    if (threads == NULL || workers == NULL) {
        fprintf(stderr, "Ошибка: недостаточно памяти для потоков.\n");
        free(threads);
        free(workers);
        return EXIT_FAILURE;
    }

    size_t base_count = experiments / thread_count;
    size_t remainder = experiments % thread_count;
    size_t start_index = 0;
    size_t created_threads = 0;
    struct timespec start;
    struct timespec finish;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (size_t index = 0; index < thread_count; ++index) {
        size_t part_count = base_count + (index < remainder ? 1 : 0);
        workers[index].start = start_index;
        workers[index].count = part_count;
        workers[index].radius = radius;
        workers[index].seed = seed;
        start_index += part_count;

        if (pthread_create(&threads[index], NULL, estimate_area, &workers[index]) != 0) {
            fprintf(stderr, "Ошибка создания потока.\n");
            break;
        }
        ++created_threads;
    }

    for (size_t index = 0; index < created_threads; ++index) {
        pthread_join(threads[index], NULL);
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);

    if (created_threads != thread_count) {
        free(threads);
        free(workers);
        return EXIT_FAILURE;
    }

    size_t hits = 0;
    for (size_t index = 0; index < thread_count; ++index) {
        hits += workers[index].hits;
    }

    double estimated_area = 4.0 * radius * radius * (double)hits / (double)experiments;
    double exact_area = PI * radius * radius;
    double relative_error = 100.0 * (estimated_area - exact_area) / exact_area;

    printf("Радиус: %.6f\n", radius);
    printf("Точек: %zu\n", experiments);
    printf("Потоков запущено: %zu\n", thread_count);
    printf("Попаданий в окружность: %zu\n", hits);
    printf("Оценка площади: %.9f\n", estimated_area);
    printf("Точная площадь: %.9f\n", exact_area);
    printf("Относительная ошибка: %.6f%%\n", relative_error);
    printf("Время расчета: %.9f с\n", elapsed_seconds(&start, &finish));

    free(threads);
    free(workers);
    return EXIT_SUCCESS;
}
