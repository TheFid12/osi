#include "cli.h"
#include "contracts.h"

#include <stdlib.h>

int main(void)
{
    return run_cli(Derivative, NULL, 0);
}
