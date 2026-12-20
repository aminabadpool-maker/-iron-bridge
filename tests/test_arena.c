#include "ib_arena.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
    _Alignas(max_align_t) static uint8_t pool[4096];
    ib_arena_t a;

    assert(ib_arena_init(&a, pool, sizeof(pool)) == 0);

    /* Slice starting at unaligned offset +1 to prove real alignment works */
    ib_arena_t sub;
    assert(ib_arena_init(&sub, pool + 1, sizeof(pool) - 1) == 0);
    double *v = (double *)ib_arena_alloc(&sub, sizeof(double) * 16, _Alignof(double));
    assert(v && ((uintptr_t)v % _Alignof(double)) == 0);

    /* Exact capacity fits at offset 0; +1 must overflow */
    assert(ib_arena_alloc(&a, sizeof(pool), 16) != NULL);
    assert(ib_arena_alloc(&a, 1, 1) == NULL);

    ib_arena_reset(&a);
    assert(ib_arena_used(&a) == 0);

    puts("ib_arena: OK");
    return 0;
}
