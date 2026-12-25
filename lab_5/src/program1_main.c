#include "cli.h"
#include "contracts.h"

#include <stdlib.h>

int main(void)
{
    return run_cli(SinIntegral, NULL, PrimeCount, NULL, 0);
}
