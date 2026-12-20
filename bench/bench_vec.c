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
    const size_t iters = 2000;

    size_t pool_bytes = (n_vecs + 1) * dim * sizeof(float) + 4096;
    uint8_t *pool = NULL;
    if (posix_memalign((void **)&pool, 64, pool_bytes) != 0 || !pool) {
        return 1;
    }

    ib_arena_t arena;
    if (ib_arena_init(&arena, pool, pool_bytes) != 0) {
        fprintf(stderr, "ib_arena_init failed\n");
        free(pool);
        return 1;
    }

    float *query = (float *)ib_arena_alloc(&arena, dim * sizeof(float), 64);
    float *db    = (float *)ib_arena_alloc(&arena, n_vecs * dim * sizeof(float), 64);
    if (!query || !db) {
        fprintf(stderr, "ib_arena_alloc failed (query=%p db=%p)\n", (void *)query, (void *)db);
        free(pool);
        return 1;
    }

    for (size_t i = 0; i < dim; ++i) {
        query[i] = (float)((i % 13) + 1) * 0.05f;
    }
    for (size_t n = 0; n < n_vecs; ++n) {
        float *row = db + n * dim;
        for (size_t i = 0; i < dim; ++i) {
            row[i] = (float)(((n + i) % 17) + 1) * 0.03f;
        }
    }

    volatile float sink = 0.0f;
    double t0 = now_sec();
    for (size_t it = 0; it < iters; ++it) {
        for (size_t n = 0; n < n_vecs; ++n) {
            float score = 0.0f;
            if (ib_vec_cosine(query, db + n * dim, dim, &score) == 0) {
                sink = score;
            }
        }
    }
    double dt = now_sec() - t0;

    double total_ops = (double)iters * (double)n_vecs;
    printf("dim=%zu n_vecs=%zu iters=%zu elapsed=%.4fs ops/sec=%.2f sink=%.6f\n",
           dim, n_vecs, iters, dt, total_ops / dt, (double)sink);

    free(pool);
    return 0;
}
