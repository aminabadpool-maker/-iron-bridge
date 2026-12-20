#include "ib_arena.h"
#include "ib_vec.h"
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
int main(void) {
    _Alignas(max_align_t) static uint8_t pool[8192];
    ib_arena_t arena;
    assert(ib_arena_init(&arena, pool, sizeof(pool)) == 0);
    const size_t n = 4;
    float *a = ib_arena_alloc(&arena, sizeof(float) * n, _Alignof(float));
    float *b = ib_arena_alloc(&arena, sizeof(float) * n, _Alignof(float));
    float *db = ib_arena_alloc(&arena, sizeof(float) * 3 * n, _Alignof(float));
    ib_vec_hit_t *hits = ib_arena_alloc(&arena, sizeof(ib_vec_hit_t) * 2, _Alignof(ib_vec_hit_t));
    assert(a && b && db && hits);
    a[0]=1; a[1]=2; a[2]=3; a[3]=4;
    b[0]=2; b[1]=0; b[2]=-1; b[3]=1;
    for (size_t i = 0; i < n; ++i) { db[i] = a[i]; db[n+i] = b[i]; db[2*n+i] = -a[i]; }
    assert(fabsf(ib_vec_dot(a, b, n) - 3.0f) < 1e-5f);
    assert(ib_vec_top_k_cosine(a, db, 3, n, 2, hits) == 0);
    assert(hits[0].index == 0 && fabsf(hits[0].score - 1.0f) < 1e-5f);
    assert(hits[1].index == 1);
    puts("ib_vec: OK");
    return 0;
}
