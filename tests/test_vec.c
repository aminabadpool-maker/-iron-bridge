#include "ib_arena.h"
#include "ib_vec.h"
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>

static int approx_eq(float x, float y, float eps) {
    return fabsf(x - y) <= eps;
}

int main(void) {
    _Alignas(max_align_t) static uint8_t pool[4096];
    ib_arena_t arena;
    assert(ib_arena_init(&arena, pool, sizeof(pool)) == 0);

    const size_t n = 4;
    float *a = (float *)ib_arena_alloc(&arena, sizeof(float) * n, _Alignof(float));
    float *b = (float *)ib_arena_alloc(&arena, sizeof(float) * n, _Alignof(float));
    assert(a && b);

    a[0] = 1.0f; a[1] = 2.0f; a[2] = 3.0f; a[3] = 4.0f;
    b[0] = 2.0f; b[1] = 0.0f; b[2] = -1.0f; b[3] = 1.0f;

    assert(approx_eq(ib_vec_dot(a, b, n), 3.0f, 1e-5f));

    float cos_sim = 0.0f;
    assert(ib_vec_cosine(a, b, n, &cos_sim) == 0);

    float expected_dot = 3.0f;
    float expected_norm = sqrtf(30.0f) * sqrtf(6.0f);
    assert(approx_eq(cos_sim, expected_dot / expected_norm, 1e-5f));

    /* Zero vector guard */
    float z[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    assert(ib_vec_cosine(a, z, n, &cos_sim) == -2);

    puts("ib_vec: OK");
    return 0;
}
