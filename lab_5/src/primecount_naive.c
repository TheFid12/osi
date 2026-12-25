#include "contracts.h"

int PrimeCount(int A, int B)
{
    if (A < 1 || B < A || B > 100000000) {
        return -1;
    }

    int count = 0;
    for (int value = A; ; ++value) {
        int prime = value >= 2;
        for (int divisor = 2; prime && divisor < value; ++divisor) {
            if (value % divisor == 0) {
                prime = 0;
            }
        }
        count += prime;
        if (value == B) {
            break;
        }
    }
    return count;
}
