#ifndef IB_VEC_H
#define IB_VEC_H
#include <stddef.h>
typedef struct { size_t index; float score; } ib_vec_hit_t;
float ib_vec_dot(const float *a, const float *b, size_t len);
float ib_vec_norm2(const float *a, size_t len);
int   ib_vec_cosine(const float *a, const float *b, size_t len, float *out);
int   ib_vec_top_k_cosine(const float *q, const float *db, size_t n_vecs,
                          size_t dim, size_t k, ib_vec_hit_t *out_hits);
#endif
