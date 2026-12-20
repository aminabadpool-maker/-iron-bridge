#define _POSIX_C_SOURCE 200809L
#include "ib_arena.h"
#include "ib_vec.h"
#include <float.h>
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef IB_REQUIRE
#define IB_REQUIRE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fflush(stderr); \
        abort(); \
    } \
} while (0)
#endif

typedef struct {
    const float *q;
    const float *db;
    const float *inv;
    size_t n_vecs;
    size_t dim;
    size_t k;
    int tid;
    int failures;
} thread_ctx_t;

static void *worker_read_only(void *arg) {
    thread_ctx_t *ctx = (thread_ctx_t *)arg;
    ib_vec_hit_t *hits = calloc(ctx->k ? ctx->k : 1, sizeof(ib_vec_hit_t));
    if (!hits) {
        ctx->failures++;
        return NULL;
    }

    for (int iter = 0; iter < 500; ++iter) {
        int rc = ib_vec_top_k_cosine_prenorm(
            ctx->q, ctx->db, ctx->inv, ctx->n_vecs, ctx->dim, ctx->k, hits);
        if (rc != 0) {
            ctx->failures++;
            break;
        }
        for (size_t i = 0; i < ctx->k; ++i) {
            if (!isfinite(hits[i].score) || hits[i].index >= ctx->n_vecs) {
                ctx->failures++;
                break;
            }
        }
    }

    free(hits);
    return NULL;
}

static void test_arena_exact_and_bad_args(void) {
    const size_t cap = 4096;
    uint8_t *pool = NULL;
    IB_REQUIRE(posix_memalign((void **)&pool, 4096, cap) == 0 && pool);

    ib_arena_t arena;
    IB_REQUIRE(ib_arena_init(&arena, NULL, cap) != 0);
    IB_REQUIRE(ib_arena_init(&arena, pool, 0) != 0);
    IB_REQUIRE(ib_arena_init(&arena, pool, cap) == 0);

    /* Non-power-of-two alignments should be rejected or safely handled */
    if (ib_arena_alloc(&arena, 16, 3) != NULL) abort();

    /* Exact exhaustion without exceeding cap */
    size_t total = 0;
    while (1) {
        void *p = ib_arena_alloc(&arena, 64, 64);
        if (!p) break;
        IB_REQUIRE(((uintptr_t)p % 64u) == 0);
        memset(p, 0x5A, 64);
        total += 64;
        IB_REQUIRE(ib_arena_used(&arena) <= arena.cap);
    }
    (void)total; (void)cap;

    /* Reset and verify zero-size allocation behavior */
    ib_arena_reset(&arena);
    IB_REQUIRE(ib_arena_used(&arena) == 0);
    (void)ib_arena_alloc(&arena, 0, 16);
    IB_REQUIRE(ib_arena_used(&arena) <= arena.cap);

    free(pool);
}

static void test_vec_extreme_scales_and_k_bounds(void) {
    const size_t dim = 17, n_vecs = 8;
    float *q = calloc(dim, sizeof(float));
    float *db = calloc(n_vecs * dim, sizeof(float));
    float *inv = calloc(n_vecs, sizeof(float));
    IB_REQUIRE(q && db && inv);

    for (size_t i = 0; i < dim; ++i) q[i] = 1e20f * (float)((i % 3) + 1);

    /* Row 0: zero, Row 1: huge, Row 2: tiny, Row 3: all negative */
    for (size_t i = 0; i < dim; ++i) {
        db[0 * dim + i] = 0.0f;
        db[1 * dim + i] = 1e20f * (float)((i % 3) + 1);
        db[2 * dim + i] = 1e-20f * (float)((i % 5) + 1);
        db[3 * dim + i] = -1.0f * (float)((i % 7) + 1);
    }
    for (size_t n = 4; n < n_vecs; ++n) {
        for (size_t i = 0; i < dim; ++i) {
            db[n * dim + i] = (float)(n + 1) * 0.1f;
        }
    }

    IB_REQUIRE(ib_vec_precompute_inv_norms(db, n_vecs, dim, inv) == 0);
    for (size_t n = 0; n < n_vecs; ++n) {
        IB_REQUIRE(isfinite(inv[n]));
    }

    /* k larger than n_vecs must not read out-of-bounds */
    size_t k_big = n_vecs + 16;
    ib_vec_hit_t *h_raw = calloc(k_big, sizeof(ib_vec_hit_t));
    ib_vec_hit_t *h_pre = calloc(k_big, sizeof(ib_vec_hit_t));
    IB_REQUIRE(h_raw && h_pre);

    if (ib_vec_top_k_cosine(q, db, n_vecs, dim, k_big, h_raw) != 0 ||
        ib_vec_top_k_cosine_prenorm(q, db, inv, n_vecs, dim, k_big, h_pre) != 0) abort();

    for (size_t i = 0; i < n_vecs; ++i) {
        IB_REQUIRE(isfinite(h_raw[i].score) && isfinite(h_pre[i].score));
        IB_REQUIRE(fabsf(h_raw[i].score - h_pre[i].score) < 1e-3f);
    }

    free(q); free(db); free(inv); free(h_raw); free(h_pre);
}

static void test_vec_pthread_readonly(void) {
    const size_t dim = 256, n_vecs = 128, k = 5;
    float *q = calloc(dim, sizeof(float));
    float *db = calloc(n_vecs * dim, sizeof(float));
    float *inv = calloc(n_vecs, sizeof(float));
    IB_REQUIRE(q && db && inv);

    for (size_t i = 0; i < dim; ++i) q[i] = (float)((i % 19) + 1) * 0.02f;
    for (size_t n = 0; n < n_vecs; ++n) {
        for (size_t i = 0; i < dim; ++i) {
            db[n * dim + i] = (float)(((n * 7 + i) % 23) + 1) * 0.01f;
        }
    }
    IB_REQUIRE(ib_vec_precompute_inv_norms(db, n_vecs, dim, inv) == 0);

    const int n_threads = 4;
    pthread_t th[4];
    thread_ctx_t ctx[4];
    for (int t = 0; t < n_threads; ++t) {
        ctx[t] = (thread_ctx_t){
            .q = q, .db = db, .inv = inv,
            .n_vecs = n_vecs, .dim = dim, .k = k,
            .tid = t, .failures = 0
        };
        if (pthread_create(&th[t], NULL, worker_read_only, &ctx[t]) != 0) abort();
    }
    for (int t = 0; t < n_threads; ++t) {
        if (pthread_join(th[t], NULL) != 0) abort();
        IB_REQUIRE(ctx[t].failures == 0);
    }

    free(q); free(db); free(inv);
}

int main(void) {
    printf("stage1 arena\n"); fflush(stdout);
    test_arena_exact_and_bad_args();
    printf("stage2 scales\n"); fflush(stdout);
    test_vec_extreme_scales_and_k_bounds();
    printf("stage3 pthread\n"); fflush(stdout);
    test_vec_pthread_readonly();
    printf("ib_hunt: OK\n");
    return 0;
}
