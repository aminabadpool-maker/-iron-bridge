#include "ib_arena.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond, msg)                                                   \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, msg); \
            return 1;                                                      \
        }                                                                  \
    } while (0)

int main(void) {
    uint8_t buf[256];
    ib_arena_t arena;

    /* ib_arena_init error paths */
    CHECK(ib_arena_init(NULL, buf, sizeof(buf)) == -1, "init NULL arena");
    CHECK(ib_arena_init(&arena, NULL, sizeof(buf)) == -1, "init NULL buf");
    CHECK(ib_arena_init(&arena, buf, 0) == -1, "init zero cap");
    CHECK(ib_arena_init(&arena, buf, sizeof(buf)) == 0, "init valid");

    /* ib_arena_alloc error paths */
    CHECK(ib_arena_alloc(NULL, 16, 8) == NULL, "alloc NULL arena");
    CHECK(ib_arena_alloc(&arena, 0, 8) == NULL, "alloc zero size");
    CHECK(ib_arena_alloc(&arena, 16, 0) == NULL, "alloc zero align");
    CHECK(ib_arena_alloc(&arena, 16, 3) == NULL, "alloc non-pow2 align");
    CHECK(ib_arena_alloc(&arena, 16, 6) == NULL, "alloc non-pow2 align 6");
    CHECK(ib_arena_alloc(&arena, sizeof(buf) + 1, 8) == NULL, "alloc exceeds cap");
    CHECK(ib_arena_alloc(&arena, SIZE_MAX, 64) == NULL, "alloc SIZE_MAX overflow");

    /* Uninitialized arena base guard */
    ib_arena_t uninit = {0};
    CHECK(ib_arena_alloc(&uninit, 16, 8) == NULL, "alloc uninitialized base");

    /* Valid allocation + exhaustion + reset */
    void *p1 = ib_arena_alloc(&arena, 200, 64);
    CHECK(p1 != NULL, "alloc valid p1");
    CHECK(((uintptr_t)p1 % 64U) == 0U, "p1 64-byte aligned");
    CHECK(ib_arena_alloc(&arena, 128, 64) == NULL, "alloc exceeds remaining");

    ib_arena_reset(&arena);
    CHECK(ib_arena_used(&arena) == 0U, "reset clears offset");
    void *p2 = ib_arena_alloc(&arena, 128, 64);
    CHECK(p2 != NULL && ((uintptr_t)p2 % 64U) == 0U, "alloc after reset");

    printf("ib_arena_errors: OK\n");
    return 0;
}
