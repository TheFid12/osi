#include "cli.h"

#include <stdio.h>
#include <stdlib.h>

int run_cli(DerivativeFunction first, DerivativeFunction second,
            int can_switch)
{
    char line[256];
    DerivativeFunction active = first;
    int implementation = 1;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        int command;
        float A, deltaX;

        if (sscanf(line, "%d", &command) != 1) {
            continue;
        }
        if (command == 0 && can_switch) {
            implementation = 3 - implementation;
            active = implementation == 1 ? first : second;
            printf("Активна реализация %d\n", implementation);
        } else if (command == 67 &&
                   sscanf(line, "%*d %f %f", &A, &deltaX) == 2) {
            printf("%.9g\n", (double)active(A, deltaX));
        } else {
            puts(can_switch ? "Команды: 0 или 67 A deltaX"
                            : "Команда: 67 A deltaX");
        }
    }

    return ferror(stdin) ? EXIT_FAILURE : EXIT_SUCCESS;
}
