#ifndef GFX_TEX_FILE_H
#define GFX_TEX_FILE_H

#include "gfx/screen_fx.h"

/* A picture and its palette in a file. */
typedef struct {
    s32 imageOffset; /* in words from the start of the file */
    s32 clutOffset;
    s32 imageSize; /* in bytes; 0: none */
    s32 clutSize;
    s32 blocks; /* 0x10: that they take in the graphics chip's memory */
    s32 clutBlocks;
    u32 format; /* 0x18: width and kind, the upper bits of the register that starts the transfer */
    u32 clutFormat;
    s32 block; /* 0x20: their places, counted from the first picture of the file */
    s32 clutBlock;
    s32 unk28;
    s32 unk2C;
    u64 tex0; /* 0x30: the register that chooses the texture, without its places */
    u32 *image; /* 0x38: set by TexFile_Fix */
    u32 *clut;
} TexFileEntry; /* 0x40 */

typedef struct {
    u32 num;
    s32 entryOffset; /* in words */
    s32 unk8[2];
    TexFileEntry *entry; /* 0x10 */
} TexFile;

/* Packets with pictures, cut into parts that the vector interface takes one after the other (guess). */
typedef struct {
    s32 size;
    u8 *data;
    u64 vif; /* two commands in front of the data */
} TexPart; /* 0x10 */

typedef struct {
    TexPart *part;
    u32 *tag; /* the list for the DMA controller */
    u32 num;
    u8 *file;
} TexParts; /* 0x10 */

u64 TexSize_GetLog2(s32 size); /* the exponent of a power of two; 112, 224, 448 and 640 are rounded up */
void TexFile_Fix(TexFile **out, u32 *file, u32 *base); /* turns the file's offsets into addresses */

/* Pictures are sent to `block`, palettes to `clutBlock`; below 0: not sent. */
void TexFile_SendAll(TexFile *file, s32 block, s32 clutBlock); /* one behind the other */
void TexFile_SendOne(TexFile *file, s32 idx, s32 block, s32 clutBlock);
void TexEntry_Send(TexFileEntry *entry, s32 block, s32 clutBlock);
void TexFile_SendSome(TexFile *file, s32 first, s32 num, s32 block, s32 clutBlock);
/* To the places that the file names, counted from `block` and `clutBlock`. */
void TexFile_PlaceSome(TexFile *file, s32 first, s32 num, s32 block, s32 clutBlock);
void TexFile_PlaceAll(TexFile *file, s32 block, s32 clutBlock);
void TexFile_PlaceOne(TexFile *file, s32 idx, s32 block, s32 clutBlock);

void DepthPalette_Init(DepthPalette *palette, u16 block); /* the packet that sends 16 by 16 colours to `block` */

#endif
