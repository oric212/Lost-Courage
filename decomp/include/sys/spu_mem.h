#ifndef SYS_SPU_MEM_H
#define SYS_SPU_MEM_H

#include "types.h"

/* The sound chip's memory (guess): handed out from below, given back all at once down to the last mark. */
void SpuMem_Init(void);
u32 SpuMem_Alloc(s32 size);
void SpuMem_Push(void);
void SpuMem_Pop(void);

#endif
