#define _POSIX_C_SOURCE 200809L
#include "ib_arena.h"
#include "ib_vec.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(void) {
    const size_t dim = 768;
    const size_t n_vecs = 256;
    const size_t k = 5;
    const size_t iters = 2000;

    size_t pool_bytes = (n_vecs + 2) * dim * sizeof(float) + n_vecs * sizeof(float) + 8192;
    uint8_t *pool = NULL;
    if (posix_memalign((void **)&pool, 64, pool_bytes) != 0 || !pool) return 1;

    ib_arena_t arena;
    assert(ib_arena_init(&arena, pool, pool_bytes) == 0);

    float *q   = ib_arena_alloc(&arena, dim * sizeof(float), 64);
    float *db  = ib_arena_alloc(&arena, n_vecs * dim * sizeof(float), 64);
    float *inv = ib_arena_alloc(&arena, n_vecs * sizeof(float), 64);
    ib_vec_hit_t *h1 = ib_arena_alloc(&arena, k * sizeof(ib_vec_hit_t), 64);
    ib_vec_hit_t *h2 = ib_arena_alloc(&arena, k * sizeof(ib_vec_hit_t), 64);
    assert(q && db && inv && h1 && h2);

    for (size_t i = 0; i < dim; ++i) q[i] = (float)((i % 13) + 1) * 0.05f;
    for (size_t n = 0; n < n_vecs; ++n) {
        float *row = db + n * dim;
        for (size_t i = 0; i < dim; ++i) row[i] = (float)(((n + i) % 17) + 1) * 0.03f;
    }

    assert(ib_vec_precompute_inv_norms(db, n_vecs, dim, inv) == 0);

    double t0 = now_sec();
    for (size_t it = 0; it < iters; ++it) {
        assert(ib_vec_top_k_cosine(q, db, n_vecs, dim, k, h1) == 0);
    }
    double dt_raw = now_sec() - t0;

    double t1 = now_sec();
    for (size_t it = 0; it < iters; ++it) {
        assert(ib_vec_top_k_cosine_prenorm(q, db, inv, n_vecs, dim, k, h2) == 0);
    }
    double dt_pre = now_sec() - t1;

    double total_ops = (double)iters * (double)n_vecs;
    printf("raw     ops/sec=%.2f top0=%zu (%.6f)\n", total_ops / dt_raw, h1[0].index, (double)h1[0].score);
    printf("prenorm ops/sec=%.2f top0=%zu (%.6f)\n", total_ops / dt_pre, h2[0].index, (double)h2[0].score);
    printf("speedup=%.2fx\n", dt_raw / dt_pre);

    free(pool);
     (void)inv; return 0;
}
