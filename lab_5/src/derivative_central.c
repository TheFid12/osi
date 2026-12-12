#include "contracts.h"

#include <float.h>
#include <math.h>

float Derivative(float A, float deltaX)
{
    if (!isfinite(A) || !isfinite(deltaX) || deltaX <= 0.0f) {
        return NAN;
    }

    double derivative =
        (cos((double)A + deltaX) - cos((double)A - deltaX)) /
        (2.0 * (double)deltaX);
    if (!isfinite(derivative) || fabs(derivative) > FLT_MAX) {
        return NAN;
    }
    return (float)derivative;
}
