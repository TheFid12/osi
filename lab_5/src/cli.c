#include "cli.h"

#include <stdio.h>
#include <stdlib.h>

int run_cli(SinIntegralFunction first_integral,
            SinIntegralFunction second_integral,
            PrimeCountFunction first_prime_count,
            PrimeCountFunction second_prime_count,
            int can_switch)
{
    char line[256];
    int implementation = 1;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        int command;
        float A, B, step;
        int int_a, int_b;

        if (sscanf(line, "%d", &command) != 1) {
            continue;
        }
        if (command == 0 && can_switch) {
            implementation = 3 - implementation;
            printf("Активна реализация %d\n", implementation);
        } else if (command == 1 &&
                   sscanf(line, "%*d %f %f %f", &A, &B, &step) == 3) {
            SinIntegralFunction selected = implementation == 1
                ? first_integral : second_integral;
            if (selected == NULL) {
                puts("Реализация 2 недоступна");
                continue;
            }
            printf("%.9g\n", (double)selected(A, B, step));
        } else if (command == 2 &&
                   sscanf(line, "%*d %d %d", &int_a, &int_b) == 2) {
            PrimeCountFunction selected = implementation == 1
                ? first_prime_count : second_prime_count;
            if (selected == NULL) {
                puts("Реализация 2 недоступна");
                continue;
            }
            printf("%d\n", selected(int_a, int_b));
        } else {
            puts(can_switch
                ? "Команды: 0, 1 A B e (SinIntegral), 2 A B (PrimeCount)"
                : "Команды: 1 A B e (SinIntegral), 2 A B (PrimeCount)");
        }
    }

    return ferror(stdin) ? EXIT_FAILURE : EXIT_SUCCESS;
}
