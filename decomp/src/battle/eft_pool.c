#include "common.h"

/* A list of the items of an array: the first `num` are in use, the free ones follow. */
typedef struct {
    void **slot;
    s16 max;
    s16 num;
} EftPool; /* 0x8 */

void EftPool_Init(EftPool *pool, void *item, void **slot, s16 max) {
    pool->slot = slot;
    pool->max = max;
    pool->num = 0;
}

void *EftPool_Take(EftPool *pool) {
    void *item;

    if (pool->num >= pool->max) {
        return NULL;
    }
    item = pool->slot[pool->num];
    pool->num++;
    return item;
}

s32 EftPool_Find(EftPool *pool, void *item) {
    s32 i;

    for (i = 0; i < pool->max; i++) {
        if (pool->slot[i] == item) {
            return i;
        }
    }
    return i;
}

/* Keeps the order of the others. */
void EftPool_Free(EftPool *pool, void *item) {
    s32 i;

    for (i = EftPool_Find(pool, item); i < pool->num - 1; i++) {
        pool->slot[i] = pool->slot[i + 1];
    }
    pool->slot[i] = item;
    pool->num--;
}

void EftPool_Clear(EftPool *pool) {
    pool->num = 0;
}

void *EftPool_Get(EftPool *pool, s16 idx) {
    if (idx < 0 || idx >= pool->num) {
        return NULL;
    }
    return pool->slot[idx];
}
