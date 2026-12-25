#include "common.h"
#include "sys/file.h"

/* The game's memory: every block has a header in front of it, all headers are in a list. */

/* Sony's newlib; the names in the symbol files are still the addresses. */
#define free func_003246D0
#define memalign func_00324448
void free(void *ptr);
void *memalign(u32 align, u32 size);

typedef struct MemBlock {
    s32 size; /* with the header */
    void *data;
    struct MemBlock *prev;
    struct MemBlock *next;
} MemBlock;

#define MEM_ALIGN 0x40

extern u8 gProgramEnd[]; /* the end of the program with its overlay */

u32 gMemHeapSize = 0;
s32 gMemUsed = 0;
MemBlock *gMemFirst = NULL;
MemBlock *gMemLast = NULL;

/* Takes the whole heap once, so that it reaches its full size. */
void Mem_Init(void) {
    gMemHeapSize = 0x1EFE000 - (u32)gProgramEnd;
    free(malloc(gMemHeapSize - MEM_ALIGN));
}

void *Mem_Alloc(s32 size) {
    MemBlock *block;

    if (size & (MEM_ALIGN - 1)) {
        size = size / MEM_ALIGN * MEM_ALIGN + MEM_ALIGN;
    }
    block = memalign(MEM_ALIGN, size + MEM_ALIGN);
    if (block == NULL) {
        return NULL;
    }
    size += 2 * MEM_ALIGN;
    gMemUsed += size;
    if (gMemLast != NULL) {
        gMemLast->next = block;
        block->size = size;
        block->prev = gMemLast;
        block->next = NULL;
        gMemLast = block;
    } else {
        block->size = size;
        block->prev = NULL;
        block->next = NULL;
        gMemLast = block;
        gMemFirst = block;
    }
    gMemLast->data = (u8 *)block + MEM_ALIGN;
    return gMemLast->data;
}

void Mem_Free(void *ptr) {
    MemBlock *block;

    if (gMemLast == NULL || ptr == NULL) {
        return;
    }
    for (block = gMemLast; block != NULL; block = block->prev) {
        if (ptr == block->data) {
            if (block->prev != NULL) {
                block->prev->next = block->next;
            }
            if (block->next != NULL) {
                block->next->prev = block->prev;
            }
            if (gMemLast == block) {
                gMemLast = block->prev;
                if (gMemLast == NULL) {
                    gMemFirst = NULL;
                }
            }
            gMemUsed -= block->size;
            free(block);
            return;
        }
    }
}
