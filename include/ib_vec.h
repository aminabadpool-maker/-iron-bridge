#ifndef IB_VEC_H
#define IB_VEC_H

#include <stddef.h>

float ib_vec_dot(const float *a, const float *b, size_t len);
float ib_vec_norm2(const float *a, size_t len);
int   ib_vec_cosine(const float *a, const float *b, size_t len, float *out);

#endif
