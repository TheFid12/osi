#include <errno.h>
#include <fcntl.h>
#include <limits.h>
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
    int pipe_fds[2];
    int input_fd, status;
    int result = EXIT_SUCCESS;
    pid_t child;
    struct stat input_info;
    const char *mapped = NULL;
    size_t input_size;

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
        perror("open");
        return EXIT_FAILURE;
    }
    if (fstat(input_fd, &input_info) < 0) {
        perror("fstat");
        if (close(input_fd) < 0) {
            perror("close input");
        }
        return EXIT_FAILURE;
    }
    if (input_info.st_size < 0 || (uintmax_t)input_info.st_size > SIZE_MAX) {
        fprintf(stderr, "Размер файла не поддерживается\n");
        if (close(input_fd) < 0) {
            perror("close input");
        }
        return EXIT_FAILURE;
    }
    input_size = (size_t)input_info.st_size;
    if (input_size > 0) {
        mapped = mmap(NULL, input_size, PROT_READ, MAP_SHARED, input_fd, 0);
        if (mapped == MAP_FAILED) {
            perror("mmap");
            if (close(input_fd) < 0) {
                perror("close input");
            }
            return EXIT_FAILURE;
        }
    }

    char *slash = strrchr(argv[0], '/');
    int path_length = slash ? (int)(slash - argv[0]) : 0;
    int path_size = snprintf(child_path, sizeof(child_path),
                             "%.*s%s/lab4_child", path_length, argv[0],
                             slash ? "" : ".");
    if (path_size < 0 || (size_t)path_size >= sizeof(child_path)) {
        fprintf(stderr, "Слишком длинный путь к дочерней программе\n");
        if (close(input_fd) < 0) {
            perror("close input");
        }
        return EXIT_FAILURE;
    }

    if (pipe(pipe_fds) < 0) {
        perror("pipe");
        if (close(input_fd) < 0) {
            perror("close input");
        }
        return EXIT_FAILURE;
    }

    child = fork();
    if (child < 0) {
        perror("fork");
        if (close(input_fd) < 0) {
            perror("close input");
        }
        if (close(pipe_fds[0]) < 0) {
            perror("close pipe read");
        }
        if (close(pipe_fds[1]) < 0) {
            perror("close pipe write");
        }
        return EXIT_FAILURE;
    }

    if (child == 0) {
        if (close(pipe_fds[0]) < 0) {
            perror("дочерний: close pipe read");
            _exit(EXIT_FAILURE);
        }
        if (dup2(input_fd, STDIN_FILENO) < 0 ||
            dup2(pipe_fds[1], STDOUT_FILENO) < 0) {
            perror("дочерний: dup2");
            _exit(EXIT_FAILURE);
        }
        if (close(input_fd) < 0) {
            perror("дочерний: close input");
            _exit(EXIT_FAILURE);
        }
        if (close(pipe_fds[1]) < 0) {
            perror("дочерний: close pipe write");
            _exit(EXIT_FAILURE);
        }
        execl(child_path, "lab4_child", (char *)NULL);
        perror("дочерний: execl");
        _exit(127);
    }

    if (printf("[родитель pid=%ld] дочерний процесс pid=%ld\n",
               (long)getpid(), (long)child) < 0) {
        perror("родитель: вывод pid");
        result = EXIT_FAILURE;
    }
    if (mapped != NULL) {
        if (printf("[родитель] файл отображен в память: %zu байт\n",
                   input_size) < 0) {
            perror("родитель: вывод mmap");
            result = EXIT_FAILURE;
        }
    }
    if (fflush(stdout) == EOF) {
        perror("родитель: fflush");
        result = EXIT_FAILURE;
    }
    if (close(input_fd) < 0) {
        perror("close input");
        result = EXIT_FAILURE;
    }
    if (close(pipe_fds[1]) < 0) {
        perror("close pipe write");
        result = EXIT_FAILURE;
    }

    char buffer[4096];
    ssize_t count;
    for (;;) {
        count = read(pipe_fds[0], buffer, sizeof(buffer));
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("родитель: чтение pipe");
            result = EXIT_FAILURE;
            break;
        }
        if (count == 0) {
            break;
        }

        if (fwrite(buffer, 1, (size_t)count, stdout) != (size_t)count) {
            perror("родитель: запись в stdout");
            result = EXIT_FAILURE;
            break;
        }
    }
    if (fflush(stdout) == EOF) {
        perror("родитель: fflush");
        result = EXIT_FAILURE;
    }

    if (close(pipe_fds[0]) < 0) {
        perror("close pipe read");
        result = EXIT_FAILURE;
    }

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
    }
    if (mapped != NULL && munmap((void *)mapped, input_size) < 0) {
        perror("munmap");
        result = EXIT_FAILURE;
    }
    return result;
}
