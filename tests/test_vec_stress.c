#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ib_vec.h"

typedef struct {
    const float *db;
    const float *inv;
    const float *query;
    size_t n_vecs;
    size_t dim;
    size_t k;
    int iters;
    int tid;
} stress_args_t;

static unsigned env_uint(const char *name, unsigned fallback) {
    const char *v = getenv(name);
    if (!v || !*v) return fallback;
    char *end = NULL;
    unsigned long parsed = strtoul(v, &end, 10);
    if (end == v || *end != '\0' || parsed == 0) return fallback;
    return (unsigned)parsed;
}

static void *worker_fn(void *arg) {
    const stress_args_t *a = (const stress_args_t *)arg;
    ib_vec_hit_t *hits = calloc(a->k ? a->k : 1, sizeof(*hits));
    assert(hits != NULL);

    for (int it = 0; it < a->iters; ++it) {
        int rc = ib_vec_top_k_cosine_prenorm(
            a->query, a->db, a->inv, a->n_vecs, a->dim, a->k, hits);
        assert(rc == 0);
        for (size_t i = 0; i < a->k; ++i) {
            assert(isfinite(hits[i].score));
        }
    }

    free(hits);
    return NULL;
}

int main(void) {
    const char *stress = getenv("IB_STRESS");
    if (!stress || strcmp(stress, "0") == 0) {
        printf("ib_vec_stress: SKIP (set IB_STRESS=1 to run)\n");
        return 0;
    }

    const size_t n_threads = env_uint("IB_STRESS_THREADS", 4);
    const size_t n_vecs    = env_uint("IB_STRESS_N", 4096);
    const size_t dim       = env_uint("IB_STRESS_DIM", 128);
    const size_t k         = n_vecs < 8 ? n_vecs : 8;
    const int iters        = (int)env_uint("IB_STRESS_ITERS", 16);

    float *db    = calloc(n_vecs * dim, sizeof(float));
    float *inv   = calloc(n_vecs, sizeof(float));
    float *query = calloc(dim, sizeof(float));
    assert(db && inv && query);

    for (size_t i = 0; i < n_vecs * dim; ++i) {
        db[i] = (float)(((i * 1315423911u) % 997u) + 1u) * 0.001f;
    }
    for (size_t d = 0; d < dim; ++d) {
        query[d] = (float)(((d * 2654435761u) % 509u) + 1u) * 0.002f;
    }
    /* یک ردیف صفر برای تست پایداری نرم */
    memset(db, 0, dim * sizeof(float));

    int rc_inv = ib_vec_precompute_inv_norms(db, n_vecs, dim, inv);
    assert(rc_inv == 0);
    for (size_t i = 0; i < n_vecs; ++i) {
        assert(isfinite(inv[i]));
    }

    pthread_t *threads = calloc(n_threads, sizeof(pthread_t));
    stress_args_t *args = calloc(n_threads, sizeof(stress_args_t));
    assert(threads && args);

    for (size_t t = 0; t < n_threads; ++t) {
        args[t] = (stress_args_t){
            .db = db, .inv = inv, .query = query,
            .n_vecs = n_vecs, .dim = dim, .k = k,
            .iters = iters, .tid = (int)t
        };
        assert(pthread_create(&threads[t], NULL, worker_fn, &args[t]) == 0);
    }
    for (size_t t = 0; t < n_threads; ++t) {
        assert(pthread_join(threads[t], NULL) == 0);
    }

    free(threads);
    free(args);
    free(query);
    free(inv);
    free(db);

    printf("ib_vec_stress: OK (threads=%zu n=%zu dim=%zu iters=%d)\n",
           n_threads, n_vecs, dim, iters);
    return 0;
}
