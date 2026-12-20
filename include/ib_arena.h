#ifndef IB_ARENA_H
#define IB_ARENA_H
#include <stddef.h>
#include <stdint.h>
typedef struct { uint8_t *base; size_t cap; size_t offset; } ib_arena_t;
int    ib_arena_init(ib_arena_t *a, void *buf, size_t cap);
void  *ib_arena_alloc(ib_arena_t *a, size_t size, size_t align);
void   ib_arena_reset(ib_arena_t *a);
size_t ib_arena_used(const ib_arena_t *a);
#endif
