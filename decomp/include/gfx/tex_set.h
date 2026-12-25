#ifndef GFX_TEX_SET_H
#define GFX_TEX_SET_H

#include "types.h"

#define TEX_SET_MAX 32

typedef struct {
    u8 unk0[0x10];
    s32 blocks; /* that the picture takes in the graphics chip's memory */
    s32 clutBlocks;
} TexImage;

typedef struct {
    u64 tex0;
    TexImage *image;
} TexEntry; /* 0x10 */

/* The pictures of one file. */
typedef struct {
    TexEntry entry[TEX_SET_MAX];
    s32 num;
    s32 isSent; /* to the graphics chip in this picture (guess) */
} TexSet; /* 0x208 */

void TexSet_Read(TexSet *set, void *file); /* fills the set */
void func_001F3B10(TexSet *set, s32 arg1, s32 arg2);
u64 EftTex_Add(TexEntry *entry, s32 arg1, s32 arg2);
void TexEntry_Send(TexImage *image, s32 block, s32 clutBlock); /* sends it to the graphics chip */

#endif
