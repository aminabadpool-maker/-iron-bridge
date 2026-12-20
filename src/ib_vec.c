#include "ib_vec.h"
#include <math.h>
float ib_vec_dot(const float *a, const float *b, size_t len) {
    if (!a || !b || len == 0) return 0.0f;
    double acc0 = 0.0, acc1 = 0.0; size_t i = 0;
    for (; i + 1 < len; i += 2) { acc0 += (double)a[i]*b[i]; acc1 += (double)a[i+1]*b[i+1]; }
    if (i < len) acc0 += (double)a[i]*b[i];
    return (float)(acc0 + acc1);
}
float ib_vec_norm2(const float *a, size_t len) { return ib_vec_dot(a, a, len); }
int ib_vec_cosine(const float *a, const float *b, size_t len, float *out) {
    if (!a || !b || !out || len == 0) return -1;
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (size_t i = 0; i < len; ++i) { double av = a[i], bv = b[i]; dot += av*bv; na += av*av; nb += bv*bv; }
    if (na <= 0.0 || nb <= 0.0) return -2;
    double den = sqrt(na) * sqrt(nb);
    if (!(den > 0.0)) return -2;
    *out = (float)(dot / den); return 0;
}
static void insert_hit(ib_vec_hit_t *h, size_t k, size_t idx, float s) {
    size_t p = k;
    for (size_t i = 0; i < k; ++i) if (s > h[i].score) { p = i; break; }
    if (p == k) return;
    for (size_t i = k - 1; i > p; --i) h[i] = h[i - 1];
    h[p].index = idx; h[p].score = s;
}
int ib_vec_top_k_cosine(const float *q, const float *db, size_t n_vecs,
                          size_t dim, size_t k, ib_vec_hit_t *out_hits) {
    if (!q || !db || !out_hits || !n_vecs || !dim || !k) return -1;
    size_t ek = k < n_vecs ? k : n_vecs;
    for (size_t i = 0; i < k; ++i) { out_hits[i].index = 0; out_hits[i].score = -2.0f; }
    for (size_t n = 0; n < n_vecs; ++n) {
        float s = 0.0f;
        if (ib_vec_cosine(q, db + n * dim, dim, &s) == 0) insert_hit(out_hits, ek, n, s);
    }
    return 0;
}
