#include "ib_arena.h"
#include "ib_vec.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#ifndef IB_REQUIRE
#define IB_REQUIRE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)
#endif


#include <assert.h>
#include <math.h>
#include <stddef.h>

static void test_vec_edge_cases(void) {
    const size_t dim = 4;
    const size_t n_vecs = 2;

    float zero_q[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float db[8] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f
    };
    float inv[2] = {0.0f, 0.0f};
    float sim = 0.0f;

    /* 1. بردار صفر در cosine و precompute_inv_norms */
    int rc_cos = ib_vec_cosine(zero_q, db, dim, &sim);
    assert(rc_cos != 0);
    assert(isfinite(sim));

    int rc_inv = ib_vec_precompute_inv_norms(db, n_vecs, dim, inv);
    assert(rc_inv == 0);
    assert(isfinite(inv[0]));
    assert(isfinite(inv[1]));

    /* 2. k بزرگ‌تر از n_vecs */
    ib_vec_hit_t hits_raw[6] = {0};
    ib_vec_hit_t hits_pre[6] = {0};
    int rc_k_raw = ib_vec_top_k_cosine(zero_q, db, n_vecs, dim, 6, hits_raw);
    int rc_k_pre = ib_vec_top_k_cosine_prenorm(zero_q, db, inv, n_vecs, dim, 6, hits_pre);
    assert(rc_k_raw == 0);
    assert(rc_k_pre != 0);
    for (size_t i = 0; i < n_vecs; ++i) {
        assert(isfinite(hits_raw[i].score));
        assert(isfinite(hits_pre[i].score));
    }

    /* 3. ورودی‌های NULL و ابعاد صفر */
    assert(ib_vec_cosine(NULL, db, dim, &sim) != 0);
    assert(ib_vec_cosine(zero_q, NULL, dim, &sim) != 0);
    assert(ib_vec_cosine(zero_q, db, dim, NULL) != 0);
    assert(ib_vec_cosine(zero_q, db, 0, &sim) != 0);

    assert(ib_vec_precompute_inv_norms(NULL, n_vecs, dim, inv) != 0);
    assert(ib_vec_precompute_inv_norms(db, n_vecs, dim, NULL) != 0);
    assert(ib_vec_precompute_inv_norms(db, 0, dim, inv) != 0);

    assert(ib_vec_top_k_cosine(NULL, db, n_vecs, dim, 1, hits_raw) != 0);
    assert(ib_vec_top_k_cosine(zero_q, NULL, n_vecs, dim, 1, hits_raw) != 0);
    assert(ib_vec_top_k_cosine(zero_q, db, n_vecs, dim, 1, NULL) != 0);
    assert(ib_vec_top_k_cosine(zero_q, db, 0, dim, 1, hits_raw) != 0);
}

int main(void) {
    _Alignas(max_align_t) static uint8_t pool[8192];
    ib_arena_t arena;
    IB_REQUIRE(ib_arena_init(&arena, pool, sizeof(pool)) == 0);

    const size_t n = 4;
    float *a  = ib_arena_alloc(&arena, sizeof(float) * n, _Alignof(float));
    float *b  = ib_arena_alloc(&arena, sizeof(float) * n, _Alignof(float));
    float *db = ib_arena_alloc(&arena, sizeof(float) * 3 * n, _Alignof(float));
    float *inv = ib_arena_alloc(&arena, sizeof(float) * 3, _Alignof(float));
    ib_vec_hit_t *h1 = ib_arena_alloc(&arena, sizeof(ib_vec_hit_t) * 2, _Alignof(ib_vec_hit_t));
    ib_vec_hit_t *h2 = ib_arena_alloc(&arena, sizeof(ib_vec_hit_t) * 2, _Alignof(ib_vec_hit_t));
    IB_REQUIRE(a && b && db && inv && h1 && h2);

    a[0] = 1; a[1] = 2; a[2] = 3; a[3] = 4;
    b[0] = 2; b[1] = 0; b[2] = -1; b[3] = 1;
    for (size_t i = 0; i < n; ++i) {
        db[i]         = a[i];
        db[n + i]     = b[i];
        db[2 * n + i] = -a[i];
    }

    IB_REQUIRE(fabsf(ib_vec_dot(a, b, n) - 3.0f) < 1e-5f);
    IB_REQUIRE(ib_vec_precompute_inv_norms(db, 3, n, inv) == 0);
    IB_REQUIRE(ib_vec_top_k_cosine(a, db, 3, n, 2, h1) == 0);
    IB_REQUIRE(ib_vec_top_k_cosine_prenorm(a, db, inv, 3, n, 2, h2) == 0);

    IB_REQUIRE(h1[0].index == 0 && fabsf(h1[0].score - 1.0f) < 1e-5f);
    IB_REQUIRE(h2[0].index == h1[0].index && fabsf(h2[0].score - h1[0].score) < 1e-5f);
    IB_REQUIRE(h2[1].index == h1[1].index && fabsf(h2[1].score - h1[1].score) < 1e-5f);

    puts("ib_vec: OK");
    test_vec_edge_cases();
    return 0;
}
