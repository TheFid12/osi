#include "contracts.h"

#include <float.h>
#include <math.h>

float SinIntegral(float A, float B, float e)
{
    if (!isfinite(A) || !isfinite(B) || !isfinite(e) || e <= 0.0f || B < A) {
        return NAN;
    }
    if (A == B) {
        return 0.0f;
    }

    double span = (double)B - (double)A;
    double intervals = ceil(span / (double)e);
    if (!isfinite(intervals) || intervals < 1.0 || intervals > 10000000.0) {
        return NAN;
    }
    double h = span / intervals;
    double sum = 0.5 * (sin((double)A) + sin((double)B));
    for (unsigned long long i = 1; i < (unsigned long long)intervals; ++i) {
        sum += sin((double)A + (double)i * h);
    }
    double result = sum * h;
    if (!isfinite(result) || fabs(result) > FLT_MAX) {
        return NAN;
    }
    return (float)result;
}
