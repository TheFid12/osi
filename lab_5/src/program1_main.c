#include "cli.h"
#include "integral_rectangles.c"
#include "primecount_naive.c"

#include <stdlib.h>

int main(void)
{
    return run_cli(SinIntegral, NULL, PrimeCount, NULL, 0);
}
