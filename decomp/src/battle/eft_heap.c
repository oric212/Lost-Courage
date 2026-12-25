#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The memory of the effects: blocks of a fixed size that are only given back as a whole, or for the blocks that are not
 * in use the game's own allocator.
 */

#define HEAP_NUM 6
#define HEAP_BIT(heap) (1 << ((heap) + 1))
#define HEAP_USUAL 0xE /* the first three */
#define HEAP_SIZE_0 0xA000
#define HEAP_SIZE_1 0x1F4000
#define HEAP_SIZE_2 0x19000
#define HEAP_SIZE_SMALL 0x400
#define HEAP_ALIGN 64

typedef struct {
    u8 *start;
    u8 *cur;
    s32 size;
    s32 used; /* counted also for the allocator */
} EftBlock; /* 0x10 */

typedef struct {
    EftBlock block[HEAP_NUM];
    u8 *buf; /* 0x60 */
    s32 cur;
    s32 flags;
} EftHeap; /* 0x6C */

s32 EftHeap_GetTotal(void);
void EftHeap_Divide(void);
u8 *EftHeap_SetBlock(EftBlock *block, s32 size, u8 *buf);
s32 EftHeap_Align(s32 size);

EftHeap *gEftHeap = NULL;
s32 gEftHeapUnused = 0; /* nothing reads it */

static __inline__ s32 EftHeap_HasFlag(s32 bit) {
    return gEftHeap->flags & (1 << bit);
}

void EftHeap_Init(s32 arg0) {
    s32 size;

    gEftHeapUnused = arg0;
    gEftHeap = Mem_Alloc(sizeof(EftHeap));
    memset(gEftHeap, 0, sizeof(EftHeap));
    if (!BtlScene_IsWholeScreen()) {
        gEftHeap->flags = HEAP_USUAL;
    }
    size = EftHeap_GetTotal();
    if (size != 0) {
        gEftHeap->buf = Mem_Alloc(size);
        memset(gEftHeap->buf, 0, size);
        EftHeap_Divide();
    }
}

void EftHeap_Term(void) {
    if (gEftHeap->buf != NULL) {
        Mem_Free(gEftHeap->buf);
        gEftHeap->buf = NULL;
    }
    if (gEftHeap != NULL) {
        Mem_Free(gEftHeap);
        gEftHeap = NULL;
    }
}

void *EftHeap_Alloc(s32 heap, s32 size) {
    s32 whole = EftHeap_Align(size);
    EftBlock *block = &gEftHeap->block[heap];
    void *ptr;

    if (EftHeap_HasFlag(heap + 1)) {
        ptr = block->cur;
        block->cur += whole;
        block->used += whole;
    } else {
        block->used += whole;
        ptr = Mem_Alloc(size);
    }
    return ptr;
}

void EftHeap_Free(s32 heap, void *ptr) {
    if (!EftHeap_HasFlag(heap + 1)) {
        if (ptr != NULL) {
            Mem_Free(ptr);
        }
    }
}

void EftHeap_Reset(s32 heap) {
    EftBlock *block = &gEftHeap->block[heap];

    if (EftHeap_HasFlag(heap + 1)) {
        block->cur = block->start;
        block->used = 0;
    }
}

void EftHeap_SetCur(s32 heap) {
    gEftHeap->cur = heap;
}

s32 EftHeap_GetCur(void) {
    return gEftHeap->cur;
}

void func_001EBFE8(s32 arg0) {
    gEftHeapUnused = arg0;
}

s32 EftHeap_GetTotal(void) {
    s32 total = 0;

    if (gEftHeap->flags & HEAP_BIT(0)) {
        total = EftHeap_Align(HEAP_SIZE_0);
    }
    if (gEftHeap->flags & HEAP_BIT(1)) {
        total += EftHeap_Align(HEAP_SIZE_1);
    }
    if (gEftHeap->flags & HEAP_BIT(2)) {
        total += EftHeap_Align(HEAP_SIZE_2);
    }
    if (gEftHeap->flags & HEAP_BIT(3)) {
        total += EftHeap_Align(HEAP_SIZE_SMALL);
    }
    if (gEftHeap->flags & HEAP_BIT(4)) {
        total += EftHeap_Align(HEAP_SIZE_SMALL);
    }
    if (gEftHeap->flags & HEAP_BIT(5)) {
        total += EftHeap_Align(HEAP_SIZE_SMALL);
    }
    return total;
}

/* The last test looks at the bit of the block before it. */
void EftHeap_Divide(void) {
    u8 *buf = gEftHeap->buf;

    if (gEftHeap->flags & HEAP_BIT(0)) {
        buf = EftHeap_SetBlock(&gEftHeap->block[0], EftHeap_Align(HEAP_SIZE_0), buf);
    }
    if (gEftHeap->flags & HEAP_BIT(1)) {
        buf = EftHeap_SetBlock(&gEftHeap->block[1], EftHeap_Align(HEAP_SIZE_1), buf);
    }
    if (gEftHeap->flags & HEAP_BIT(2)) {
        buf = EftHeap_SetBlock(&gEftHeap->block[2], EftHeap_Align(HEAP_SIZE_2), buf);
    }
    if (gEftHeap->flags & HEAP_BIT(3)) {
        buf = EftHeap_SetBlock(&gEftHeap->block[3], EftHeap_Align(HEAP_SIZE_SMALL), buf);
    }
    if (gEftHeap->flags & HEAP_BIT(4)) {
        buf = EftHeap_SetBlock(&gEftHeap->block[4], EftHeap_Align(HEAP_SIZE_SMALL), buf);
    }
    if (gEftHeap->flags & HEAP_BIT(4)) {
        EftHeap_SetBlock(&gEftHeap->block[5], EftHeap_Align(HEAP_SIZE_SMALL), buf);
    }
}

/* Gives the end of the block. */
u8 *EftHeap_SetBlock(EftBlock *block, s32 size, u8 *buf) {
    block->size = size;
    block->cur = block->start = buf;
    return buf + size;
}

s32 EftHeap_Align(s32 size) {
    if (size % HEAP_ALIGN != 0) {
        size = size / HEAP_ALIGN * HEAP_ALIGN + HEAP_ALIGN;
    }
    return size;
}
