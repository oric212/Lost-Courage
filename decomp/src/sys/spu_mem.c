#include "common.h"
#include "sys/lib.h"
#include "sys/spu_mem.h"

typedef struct {
    u32 next;
    s32 rest;
} SpuMemMark;

extern SpuMemMark gSpuMemMark[12];
extern s32 gSpuMemDepth;

void SpuMem_Init(void) {
    gSpuMemDepth = 0;
    memset(gSpuMemMark, 0, sizeof(gSpuMemMark));
    gSpuMemMark[gSpuMemDepth].next = 0x5010;
    gSpuMemMark[gSpuMemDepth].rest = 0x1BAFEF;
}

u32 SpuMem_Alloc(s32 size) {
    u32 at = gSpuMemMark[gSpuMemDepth].next;

    size = (size + 15) & ~15;
    gSpuMemMark[gSpuMemDepth].next = at + size;
    gSpuMemMark[gSpuMemDepth].rest -= size;
    return at;
}

/* Remembers what is taken; SpuMem_Pop goes back to it. */
void SpuMem_Push(void) {
    gSpuMemMark[gSpuMemDepth + 1] = gSpuMemMark[gSpuMemDepth];
    gSpuMemDepth++;
}

void SpuMem_Pop(void) {
    gSpuMemDepth--;
}
