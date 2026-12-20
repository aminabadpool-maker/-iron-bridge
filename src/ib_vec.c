#include "ib_vec.h"
#include <math.h>

float ib_vec_dot(const float *a, const float *b, size_t len) {
    if (!a || !b || len == 0) return 0.0f;

    double acc0 = 0.0;
    double acc1 = 0.0;
    size_t i = 0;

    for (; i + 1 < len; i += 2) {
        acc0 += (double)a[i] * (double)b[i];
        acc1 += (double)a[i + 1] * (double)b[i + 1];
    }
    if (i < len) {
        acc0 += (double)a[i] * (double)b[i];
    }
    return (float)(acc0 + acc1);
}

float ib_vec_norm2(const float *a, size_t len) {
    return ib_vec_dot(a, a, len);
}

int ib_vec_cosine(const float *a, const float *b, size_t len, float *out) {
    if (!a || !b || !out || len == 0) return -1;

    double dot = 0.0;
    double na = 0.0;
    double nb = 0.0;

    for (size_t i = 0; i < len; ++i) {
        double av = (double)a[i];
        double bv = (double)b[i];
        dot += av * bv;
        na  += av * av;
        nb  += bv * bv;
    }

    if (na <= 0.0 || nb <= 0.0) return -2;

    double denom = sqrt(na) * sqrt(nb);
    if (!(denom > 0.0)) return -2;

    *out = (float)(dot / denom);
    return 0;
}
