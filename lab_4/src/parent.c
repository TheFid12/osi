#include "shared_results.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char file_name[PATH_MAX];
    char child_path[PATH_MAX];
    char results_name[] = "/tmp/lab4-results-XXXXXX";
    char results_fd_text[32];
    int input_fd = -1;
    int results_fd = -1;
    int status = 0;
    int result = EXIT_SUCCESS;
    pid_t child = -1;
    struct stat input_info;
    const char *input_map = NULL;
    SharedResults *results_map = MAP_FAILED;
    size_t input_size = 0;
    size_t results_size = 0;
    size_t capacity = 0;

    if (argc != 1) {
        fprintf(stderr, "Использование: %s\n", argv[0]);
        return EXIT_FAILURE;
    }

    printf("Введите имя файла: ");
    if (fflush(stdout) == EOF) {
        perror("fflush");
        return EXIT_FAILURE;
    }
    if (fgets(file_name, sizeof(file_name), stdin) == NULL) {
        fprintf(stderr, "Не удалось прочитать имя файла\n");
        return EXIT_FAILURE;
    }
    file_name[strcspn(file_name, "\r\n")] = '\0';
    if (file_name[0] == '\0') {
        fprintf(stderr, "Имя файла не задано\n");
        return EXIT_FAILURE;
    }

    input_fd = open(file_name, O_RDONLY);
    if (input_fd < 0) {
        perror("open input");
        return EXIT_FAILURE;
    }
    if (fstat(input_fd, &input_info) < 0) {
        perror("fstat input");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    if (input_info.st_size < 0 || (uintmax_t)input_info.st_size > SIZE_MAX) {
        fprintf(stderr, "Размер входного файла не поддерживается\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    input_size = (size_t)input_info.st_size;
    if (input_size > 0) {
        input_map = mmap(NULL, input_size, PROT_READ, MAP_SHARED, input_fd, 0);
        if (input_map == MAP_FAILED) {
            perror("mmap input");
            input_map = NULL;
            result = EXIT_FAILURE;
            goto cleanup;
        }
    }

    if (input_size == SIZE_MAX ||
        input_size + 1 > (SIZE_MAX - sizeof(SharedResults)) /
                             sizeof(int64_t)) {
        fprintf(stderr, "Слишком большой входной файл\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    capacity = input_size + 1;
    results_size = sizeof(SharedResults) + capacity * sizeof(int64_t);
    if ((uintmax_t)results_size > (uintmax_t)INT64_MAX) {
        fprintf(stderr, "Размер области результатов не поддерживается\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }

    results_fd = mkstemp(results_name);
    if (results_fd < 0) {
        perror("mkstemp results");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    if (unlink(results_name) < 0) {
        perror("unlink results file");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    if (ftruncate(results_fd, (off_t)results_size) < 0) {
        perror("ftruncate results");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    results_map = mmap(NULL, results_size, PROT_READ | PROT_WRITE,
                       MAP_SHARED, results_fd, 0);
    if (results_map == MAP_FAILED) {
        perror("mmap results");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    results_map->count = 0;
    results_map->capacity = capacity;

    const char *slash = strrchr(argv[0], '/');
    const int path_length = slash ? (int)(slash - argv[0]) : 0;
    const int path_size = snprintf(child_path, sizeof(child_path),
                                   "%.*s%slab4_child", path_length, argv[0],
                                   slash ? "/" : "./");
    if (path_size < 0 || (size_t)path_size >= sizeof(child_path)) {
        fprintf(stderr, "Слишком длинный путь к дочерней программе\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    const int fd_size = snprintf(results_fd_text, sizeof(results_fd_text),
                                 "%d", results_fd);
    if (fd_size < 0 || (size_t)fd_size >= sizeof(results_fd_text)) {
        fprintf(stderr, "Не удалось подготовить дескриптор результатов\n");
        result = EXIT_FAILURE;
        goto cleanup;
    }

    child = fork();
    if (child < 0) {
        perror("fork");
        result = EXIT_FAILURE;
        goto cleanup;
    }
    if (child == 0) {
        if (dup2(input_fd, STDIN_FILENO) < 0) {
            perror("дочерний: dup2 input");
            _exit(EXIT_FAILURE);
        }
        if (input_fd != STDIN_FILENO && close(input_fd) < 0) {
            perror("дочерний: close input");
            _exit(EXIT_FAILURE);
        }
        execl(child_path, "lab4_child", results_fd_text,
              (char *)NULL);
        perror("дочерний: execl");
        _exit(127);
    }

    if (printf("[родитель pid=%ld] дочерний процесс pid=%ld\n",
               (long)getpid(), (long)child) < 0 ||
        printf("[родитель] входной файл отображён: %zu байт\n",
               input_size) < 0 ||
        fflush(stdout) == EOF) {
        perror("родитель: вывод информации о процессах");
        result = EXIT_FAILURE;
    }
    if (close(input_fd) < 0) {
        perror("close input");
        result = EXIT_FAILURE;
    }
    input_fd = -1;
    if (close(results_fd) < 0) {
        perror("close results fd");
        result = EXIT_FAILURE;
    }
    results_fd = -1;

    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) {
        perror("waitpid");
        result = EXIT_FAILURE;
    } else if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "Дочерний процесс завершился с ошибкой\n");
        result = EXIT_FAILURE;
    } else if (results_map->count > results_map->capacity) {
        fprintf(stderr, "Дочерний процесс вернул некорректный размер данных\n");
        result = EXIT_FAILURE;
    } else {
        if (printf("[дочерний pid=%ld] результаты из общего отображения:\n",
                   (long)child) < 0) {
            result = EXIT_FAILURE;
        }
        for (uint64_t i = 0; i < results_map->count; ++i) {
            if (printf("[дочерний pid=%ld] sum = %" PRId64 "\n",
                       (long)child, results_map->sums[i]) < 0) {
                result = EXIT_FAILURE;
                break;
            }
        }
        if (result == EXIT_SUCCESS &&
            printf("[дочерний pid=%ld] finished\n", (long)child) < 0) {
            result = EXIT_FAILURE;
        }
    }

cleanup:
    if (child > 0 && result != EXIT_SUCCESS) {
        pid_t waited;
        do {
            waited = waitpid(child, &status, WNOHANG);
        } while (waited < 0 && errno == EINTR);
        if (waited == 0) {
            if (kill(child, SIGTERM) < 0 && errno != ESRCH) {
                perror("kill child");
            }
            do {
                waited = waitpid(child, &status, 0);
            } while (waited < 0 && errno == EINTR);
        }
    }
    if (input_map != NULL && munmap((void *)input_map, input_size) < 0) {
        perror("munmap input");
        result = EXIT_FAILURE;
    }
    if (results_map != MAP_FAILED &&
        munmap(results_map, results_size) < 0) {
        perror("munmap results");
        result = EXIT_FAILURE;
    }
    if (input_fd >= 0 && close(input_fd) < 0) {
        perror("close input");
        result = EXIT_FAILURE;
    }
    if (results_fd >= 0 && close(results_fd) < 0) {
        perror("close results fd");
        result = EXIT_FAILURE;
    }
    return result;
}
