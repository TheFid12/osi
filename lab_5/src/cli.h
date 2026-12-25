#ifndef CLI_H
#define CLI_H

#include "contracts.h"

int run_cli(SinIntegralFunction first_integral,
            SinIntegralFunction second_integral,
            PrimeCountFunction first_prime_count,
            PrimeCountFunction second_prime_count,
            int can_switch);

#endif
