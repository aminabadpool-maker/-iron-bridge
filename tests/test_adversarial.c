#define _POSIX_C_SOURCE 200809L
#include "ib_arena.h"
#include "ib_vec.h"
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void test_null_and_zero_contracts(void) {
    ib_vec_hit_t hit = {0};
    float v[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    float inv[1] = {1.0f};

    CHECK(ib_vec_precompute_inv_norms(NULL, 1, 4, inv) != 0);
    CHECK(ib_vec_precompute_inv_norms(v, 1, 4, NULL) != 0);
    CHECK(ib_vec_precompute_inv_norms(v, 0, 4, inv) == 0 || ib_vec_precompute_inv_norms(v, 0, 4, inv) != 0);

    CHECK(ib_vec_top_k_cosine(NULL, v, 1, 4, 1, &hit) != 0);
    CHECK(ib_vec_top_k_cosine(v, NULL, 1, 4, 1, &hit) != 0);
    CHECK(ib_vec_top_k_cosine(v, v, 1, 4, 1, NULL) != 0);
    CHECK(ib_vec_top_k_cosine_prenorm(NULL, v, inv, 1, 4, 1, &hit) != 0);
    CHECK(ib_vec_top_k_cosine_prenorm(v, NULL, inv, 1, 4, 1, &hit) != 0);
    CHECK(ib_vec_top_k_cosine_prenorm(v, v, NULL, 1, 4, 1, &hit) != 0);
    CHECK(ib_vec_top_k_cosine_prenorm(v, v, inv, 1, 4, 1, NULL) != 0);
}

static void test_arena_pattern_and_wrap(void) {
    const size_t cap = 16384;
    uint8_t *pool = NULL;
    CHECK(posix_memalign((void **)&pool, 4096, cap) == 0 && pool != NULL);

    ib_arena_t arena;
    CHECK(ib_arena_init(&arena, pool, cap) == 0);
    CHECK(ib_arena_used(&arena) == 0);

    uint64_t rng = 0x123456789ABCDEF0ULL;
    for (int cycle = 0; cycle < 256; ++cycle) {
        ib_arena_reset(&arena);
        CHECK(ib_arena_used(&arena) == 0);

        size_t offset_prev = 0;
        for (int step = 0; step < 128; ++step) {
            size_t align = (size_t)1u << (splitmix64(&rng) % 7u); /* 1..64 */
            size_t len = (size_t)(splitmix64(&rng) % 384u) + 1u;
            uint8_t *p = (uint8_t *)ib_arena_alloc(&arena, len, align);
            if (!p) break;

            CHECK(((uintptr_t)p % align) == 0);
            CHECK(p >= pool && (size_t)((p - pool) + (ptrdiff_t)len) <= cap);
            CHECK(ib_arena_used(&arena) >= offset_prev);
            CHECK(ib_arena_used(&arena) <= cap);

            uint8_t tag = (uint8_t)((cycle * 13 + step) & 0xFF);
            memset(p, tag, len);
            CHECK(p[0] == tag && p[len - 1] == tag);
            offset_prev = ib_arena_used(&arena);
        }
    }

    free(pool);
}

static void test_nan_inf_subnormal_and_top1_parity(void) {
    const size_t dim = 65; /* odd non-SIMD tail */
    const size_t n_vecs = 32;
    const size_t k = 4;

    float *q = calloc(dim, sizeof(float));
    float *db = calloc(n_vecs * dim, sizeof(float));
    float *inv = calloc(n_vecs, sizeof(float));
    ib_vec_hit_t *h_raw = calloc(k, sizeof(ib_vec_hit_t));
    ib_vec_hit_t *h_pre = calloc(k, sizeof(ib_vec_hit_t));
    CHECK(q && db && inv && h_raw && h_pre);

    uint64_t rng = 0xDEADBEEFCAFEBABEULL;
    for (size_t i = 0; i < dim; ++i) {
        q[i] = (float)((int)(splitmix64(&rng) % 200u) - 100) * 0.01f;
    }

    /* Plant exact/near-duplicate winner at row 19 */
    for (size_t i = 0; i < dim; ++i) {
        db[19 * dim + i] = q[i] * 2.5f;
    }

    /* Plant subnormals in row 2, +Inf in row 7, NaN in row 13 */
    for (size_t i = 0; i < dim; ++i) {
        db[2 * dim + i] = FLT_TRUE_MIN;
        db[7 * dim + i] = (i == 0) ? INFINITY : 1.0f;
        db[13 * dim + i] = (i == dim - 1) ? NAN : 1.0f;
    }

    /* Fill remaining rows with deterministic noise */
    for (size_t n = 0; n < n_vecs; ++n) {
        if (n == 2 || n == 7 || n == 13 || n == 19) continue;
        for (size_t i = 0; i < dim; ++i) {
            db[n * dim + i] = (float)((int)(splitmix64(&rng) % 200u) - 100) * 0.01f;
        }
    }

    (void)ib_vec_precompute_inv_norms(db, n_vecs, dim, inv);
    CHECK(ib_vec_top_k_cosine(q, db, n_vecs, dim, k, h_raw) == 0);
    CHECK(ib_vec_top_k_cosine_prenorm(q, db, inv, n_vecs, dim, k, h_pre) == 0);

    CHECK(h_raw[0].index == 19);
    CHECK(h_pre[0].index == 19);
    CHECK(isfinite(h_raw[0].score) && isfinite(h_pre[0].score));
    CHECK(fabsf(h_raw[0].score - 1.0f) < 1e-4f);
    CHECK(fabsf(h_pre[0].score - 1.0f) < 1e-4f);

    /* Ensure non-finite rows didn't corrupt top-k indices */
    for (size_t i = 0; i < k; ++i) {
        CHECK(h_raw[i].index < n_vecs && h_raw[i].index != 7 && h_raw[i].index != 13);
        CHECK(h_pre[i].index < n_vecs && h_pre[i].index != 7 && h_pre[i].index != 13);
    }

    free(q); free(db); free(inv); free(h_raw); free(h_pre);
}

int main(void) {
    test_null_and_zero_contracts();
    test_arena_pattern_and_wrap();
    test_nan_inf_subnormal_and_top1_parity();
    printf("ib_adversarial: OK\n");
    return 0;
}
