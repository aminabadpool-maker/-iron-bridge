#include "ib_arena.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#ifndef IB_REQUIRE
#define IB_REQUIRE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)
#endif

int main(void) {
    _Alignas(max_align_t) static uint8_t pool[4096];
    ib_arena_t a;

    IB_REQUIRE(ib_arena_init(&a, pool, sizeof(pool)) == 0);

    /* Slice starting at unaligned offset +1 to prove real alignment works */
    ib_arena_t sub;
    IB_REQUIRE(ib_arena_init(&sub, pool + 1, sizeof(pool) - 1) == 0);
    double *v = (double *)ib_arena_alloc(&sub, sizeof(double) * 16, _Alignof(double));
    IB_REQUIRE(v && ((uintptr_t)v % _Alignof(double)) == 0);

    /* Exact capacity fits at offset 0; +1 must overflow */
    IB_REQUIRE(ib_arena_alloc(&a, sizeof(pool), 16) != NULL);
    IB_REQUIRE(ib_arena_alloc(&a, 1, 1) == NULL);

    ib_arena_reset(&a);
    IB_REQUIRE(ib_arena_used(&a) == 0);

    puts("ib_arena: OK");
    return 0;
}
