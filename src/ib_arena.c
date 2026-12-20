#include "ib_arena.h"

static int is_pow2(size_t x) {
    return x != 0 && (x & (x - 1)) == 0;
}

int ib_arena_init(ib_arena_t *a, void *buf, size_t cap) {
    if (!a || !buf || cap == 0) return -1;
    a->base = (uint8_t *)buf;
    a->cap = cap;
    a->offset = 0;
    return 0;
}

void *ib_arena_alloc(ib_arena_t *a, size_t size, size_t align) {
    if (!a || !a->base || size == 0 || !is_pow2(align)) return NULL;

    uintptr_t addr = (uintptr_t)a->base + a->offset;
    uintptr_t mask = (uintptr_t)(align - 1);
    uintptr_t aligned_addr = (addr + mask) & ~mask;
    if (aligned_addr < addr) return NULL;

    size_t pad = (size_t)(aligned_addr - addr);
    if (pad > a->cap - a->offset) return NULL;

    size_t start = a->offset + pad;
    if (size > a->cap - start) return NULL;

    a->offset = start + size;
    return a->base + start;
}

void ib_arena_reset(ib_arena_t *a) {
    if (a) a->offset = 0;
}

size_t ib_arena_used(const ib_arena_t *a) {
    return a ? a->offset : 0;
}
