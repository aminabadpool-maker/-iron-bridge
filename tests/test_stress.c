#define _POSIX_C_SOURCE 200809L
#include "ib_arena.h"
#include "ib_vec.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

#define REQUIRE(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
        return 1; \
    } \
} while (0)

int main(void) {
    uint32_t rng = 0xC0FFEE11u;

    /* 1. Arena alignment & reset stress */
    const size_t cap = 1u << 20;
    uint8_t *pool = NULL;
    REQUIRE(posix_memalign((void **)&pool, 4096, cap) == 0 && pool != NULL, "posix_memalign");

    ib_arena_t arena;
    for (int round = 0; round < 64; ++round) {
        REQUIRE(ib_arena_init(&arena, pool, cap) == 0, "ib_arena_init");
        for (int i = 0; i < 512; ++i) {
            size_t align = (size_t)1u << (xorshift32(&rng) % 7u); /* 1..64 */
            size_t sz = (xorshift32(&rng) % 513u);
            void *p = ib_arena_alloc(&arena, sz, align);
            if (!p) break;
            REQUIRE(((uintptr_t)p % align) == 0, "arena alignment");
            REQUIRE((uintptr_t)p >= (uintptr_t)pool &&
                    (uintptr_t)p + sz <= (uintptr_t)pool + cap, "arena bounds");
            if (sz > 0) ((uint8_t *)p)[0] = (uint8_t)i;
        }
    }

    /* 2. Differential raw vs prenorm + zero/edge vectors */
    const size_t dims[] = {1, 3, 7, 16, 17, 64, 129, 768};
    for (size_t di = 0; di < sizeof(dims) / sizeof(dims[0]); ++di) {
        size_t dim = dims[di];
        size_t n_vecs = 64;
        size_t k = 5;

        float *q = calloc(dim, sizeof(float));
        float *db = calloc(n_vecs * dim, sizeof(float));
        float *inv = calloc(n_vecs, sizeof(float));
        ib_vec_hit_t *h_raw = calloc(k, sizeof(ib_vec_hit_t));
        ib_vec_hit_t *h_pre = calloc(k, sizeof(ib_vec_hit_t));
        if (!q || !db || !inv || !h_raw || !h_pre) {
            free(q); free(db); free(inv); free(h_raw); free(h_pre);
            free(pool);
            return 1;
        }

        for (size_t i = 0; i < dim; ++i) {
            q[i] = ((float)(xorshift32(&rng) % 1000u) - 500.0f) * 0.01f;
        }
        for (size_t n = 0; n < n_vecs; ++n) {
            if (n == 0) continue; /* keep row 0 as zero vector */
            for (size_t i = 0; i < dim; ++i) {
                db[n * dim + i] = ((float)(xorshift32(&rng) % 1000u) - 500.0f) * 0.01f;
            }
        }

        if (ib_vec_precompute_inv_norms(db, n_vecs, dim, inv) != 0 ||
            ib_vec_top_k_cosine(q, db, n_vecs, dim, k, h_raw) != 0 ||
            ib_vec_top_k_cosine_prenorm(q, db, inv, n_vecs, dim, k, h_pre) != 0) {
            free(q); free(db); free(inv); free(h_raw); free(h_pre);
            free(pool);
            return 1;
        }

        for (size_t i = 0; i < k; ++i) {
            if (!isfinite(h_raw[i].score) || !isfinite(h_pre[i].score) ||
                fabsf(h_raw[i].score - h_pre[i].score) >= 1e-4f) {
                free(q); free(db); free(inv); free(h_raw); free(h_pre);
                free(pool);
                return 1;
            }
        }

        free(q); free(db); free(inv); free(h_raw); free(h_pre);
    }

    free(pool);
    printf("ib_stress: OK\n");
    return 0;
}
