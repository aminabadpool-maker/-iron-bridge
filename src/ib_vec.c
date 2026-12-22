#include "ib_vec.h"
#include <stdint.h>
#include <math.h>

float ib_vec_dot(const float *a, const float *b, size_t len) {
    if (!a || !b || len == 0) return 0.0f;
    double acc0 = 0.0, acc1 = 0.0;
    size_t i = 0;
    for (; i + 1 < len; i += 2) {
        acc0 += (double)a[i] * (double)b[i];
        acc1 += (double)a[i + 1] * (double)b[i + 1];
    }
    if (i < len) acc0 += (double)a[i] * (double)b[i];
    return (float)(acc0 + acc1);
}

float ib_vec_norm2(const float *a, size_t len) {
    return ib_vec_dot(a, a, len);
}

int ib_vec_cosine(const float *a, const float *b, size_t len, float *out) {
    if (!a || !b || !out || len == 0) return -1;
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (size_t i = 0; i < len; ++i) {
        double av = (double)a[i];
        double bv = (double)b[i];
        dot += av * bv;
        na  += av * av;
        nb  += bv * bv;
    }
    if (na <= 0.0 || nb <= 0.0) return -2;
    double den = sqrt(na) * sqrt(nb);
    if (!(den > 0.0)) return -2;
    *out = (float)(dot / den);
    return 0;
}

#if defined(__ARM_NEON) || defined(__aarch64__)
#include <arm_neon.h>

static double ib_dot_f32_neon(const float * restrict a,
                              const float * restrict b,
                              size_t dim) {
    size_t i = 0;
    float32x4_t acc0 = vdupq_n_f32(0.0f);
    float32x4_t acc1 = vdupq_n_f32(0.0f);
    float32x4_t acc2 = vdupq_n_f32(0.0f);
    float32x4_t acc3 = vdupq_n_f32(0.0f);

    for (; i + 16 <= dim; i += 16) {
        float32x4_t a0 = vld1q_f32(a + i);
        float32x4_t b0 = vld1q_f32(b + i);
        float32x4_t a1 = vld1q_f32(a + i + 4);
        float32x4_t b1 = vld1q_f32(b + i + 4);
        float32x4_t a2 = vld1q_f32(a + i + 8);
        float32x4_t b2 = vld1q_f32(b + i + 8);
        float32x4_t a3 = vld1q_f32(a + i + 12);
        float32x4_t b3 = vld1q_f32(b + i + 12);

        acc0 = vfmaq_f32(acc0, a0, b0);
        acc1 = vfmaq_f32(acc1, a1, b1);
        acc2 = vfmaq_f32(acc2, a2, b2);
        acc3 = vfmaq_f32(acc3, a3, b3);
    }

    for (; i + 4 <= dim; i += 4) {
        acc0 = vfmaq_f32(acc0, vld1q_f32(a + i), vld1q_f32(b + i));
    }

    acc0 = vaddq_f32(acc0, acc1);
    acc2 = vaddq_f32(acc2, acc3);
    acc0 = vaddq_f32(acc0, acc2);

    double sum = (double)vaddvq_f32(acc0);
    for (; i < dim; ++i) {
        sum += (double)a[i] * (double)b[i];
    }
    return sum;
}
#endif

int ib_vec_precompute_inv_norms(const float *db, size_t n_vecs, size_t dim, float *out_inv_norms) {
    if (!db || !out_inv_norms || !n_vecs || !dim) return -1;
    for (size_t n = 0; n < n_vecs; ++n) {
        const float *row = db + n * dim;
        double n2 = 0.0;
        for (size_t i = 0; i < dim; ++i) {
            double v = (double)row[i];
            n2 += v * v;
        }
        out_inv_norms[n] = (isfinite(n2) && n2 > 0.0) ? (float)(1.0 / sqrt(n2)) : 0.0f;
    }
    return 0;
}

int ib_vec_cosine_prenorm(const float *q, const float *row, size_t dim, float inv_norm_row, float *out) {
    if (!q || !row || !out || !dim) return -1;
    if (!(inv_norm_row > 0.0f)) return -2;
    double dot = 0.0, nq = 0.0;
    for (size_t i = 0; i < dim; ++i) {
        double qv = (double)q[i];
        double rv = (double)row[i];
        dot += qv * rv;
        nq  += qv * qv;
    }
    if (!(nq > 0.0)) return -2;
    *out = (float)((dot / sqrt(nq)) * (double)inv_norm_row);
    return 0;
}

static void insert_hit(ib_vec_hit_t *h, size_t k, size_t idx, float s) {
    size_t p = k;
    for (size_t i = 0; i < k; ++i) {
        if (s > h[i].score) {
            p = i;
            break;
        }
    }
    if (p == k) return;
    for (size_t i = k - 1; i > p; --i) h[i] = h[i - 1];
    h[p].index = idx;
    h[p].score = s;
}

int ib_vec_top_k_cosine(const float *q, const float *db, size_t n_vecs,
                          size_t dim, size_t k, ib_vec_hit_t *out_hits) {
    if (!q || !db || !out_hits || !n_vecs || !dim || !k) return -1;
    size_t ek = k < n_vecs ? k : n_vecs;
    for (size_t i = 0; i < ek; ++i) {
        out_hits[i].index = 0;
        out_hits[i].score = -2.0f;
    }
    for (size_t i = ek; i < k; ++i) {
        out_hits[i].index = SIZE_MAX;
        out_hits[i].score = -2.0f;
    }
    for (size_t n = 0; n < n_vecs; ++n) {
        float s = 0.0f;
        if (ib_vec_cosine(q, db + n * dim, dim, &s) == 0 && isfinite(s)) {
            insert_hit(out_hits, ek, n, s);
        }
    }
    return 0;
}

int ib_vec_top_k_cosine_prenorm(const float *q, const float *db, const float *inv_norms,
                                  size_t n_vecs, size_t dim, size_t k, ib_vec_hit_t *out_hits) {
    if (!q || !db || !inv_norms || !out_hits || !n_vecs || !dim || !k) return -1;

    double nq = 0.0;
    for (size_t i = 0; i < dim; ++i) {
        double qv = (double)q[i];
        nq += qv * qv;
    }
    if (!(nq > 0.0)) return -2;
    double inv_nq = 1.0 / sqrt(nq);

    size_t ek = k < n_vecs ? k : n_vecs;
    for (size_t i = 0; i < ek; ++i) {
        out_hits[i].index = 0;
        out_hits[i].score = -2.0f;
    }
    for (size_t i = ek; i < k; ++i) {
        out_hits[i].index = SIZE_MAX;
        out_hits[i].score = -2.0f;
    }

    for (size_t n = 0; n < n_vecs; ++n) {
        float inv_nr = inv_norms[n];
        if (!(inv_nr > 0.0f)) continue;

        const float *row = db + n * dim;
        double dot = 0.0;
#if defined(__ARM_NEON) || defined(__aarch64__)
        dot = ib_dot_f32_neon(q, row, dim);
        if (!isfinite(dot)) {
            dot = 0.0;
            for (size_t i = 0; i < dim; ++i) {
                dot += (double)q[i] * (double)row[i];
            }
        }
#else
        for (size_t i = 0; i < dim; ++i) {
            dot += (double)q[i] * (double)row[i];
        }
#endif
        float s = (float)(dot * inv_nq * (double)inv_nr);
        if (!isfinite(s)) continue;
        insert_hit(out_hits, ek, n, s);
    }
    return 0;
}
