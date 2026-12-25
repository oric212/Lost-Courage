#include "common.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The pictures of the effects. During a frame they are put into a list, each with its place in the graphics chip's
 * memory; at the end func_001F3D10 sends them all.
 */

#define TEX_LIST_MAX 0x80
#define TEX_BLOCK_START 0x2B00
#define TEX_CLUT_START 0x2A00
#define TEX_BLOCK_MAX 0x3FFF
#define TEX_SEND_IMAGE 0x1
#define TEX_SEND_CLUT 0x2
#define GS_BITBLTBUF 0x50
#define TEX0_KEEP 0xFFF80003FFFFC000 /* without the two places, TCC and TFX */

typedef struct {
    TexEntry *entry[TEX_LIST_MAX];
    u32 block[TEX_LIST_MAX]; /* 0x200 */
    u32 clut[TEX_LIST_MAX]; /* 0x400 */
    s32 parts[TEX_LIST_MAX]; /* 0x600 */
    u32 num; /* 0x800 */
    u32 nextBlock;
    u32 nextClut;
} EftTexList; /* 0x80C */

/* TexImage with all fields. */
typedef struct {
    u8 unk0[8];
    s32 size; /* 0x8: 0: has only a palette */
    s32 clutSize;
    s32 blocks; /* 0x10 */
    s32 clutBlocks;
    u32 format; /* 0x18: width and format for BITBLTBUF */
    u32 clutFormat;
    u8 unk20[0x10];
    u64 tex0; /* 0x30 */
    void *data;
    void *clut;
} EftTexImage; /* 0x40 */

typedef struct {
    s32 num;
    u8 unk4[0xC];
    EftTexImage *image; /* 0x10 */
} EftTexFile;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void func_00286568(void *out, void *file, void *base); /* turns a file's offsets into addresses (guess) */
void func_0028B010(void *packet, s32 size);
void func_0028B058(void *data, s32 size);
void EftTex_Send(TexEntry *entry, s32 block, s32 clut);

EftTexList *gEftTexList = NULL;

void func_001F3768(void) {
    gEftTexList = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftTexList));
    memset(gEftTexList, 0, sizeof(EftTexList));
    gEftTexList->nextBlock = TEX_BLOCK_START;
    gEftTexList->nextClut = TEX_CLUT_START;
}

void func_001F37C0(void) {
    if (gEftTexList != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gEftTexList);
        gEftTexList = NULL;
    }
}

void EftTex_SetNext(s32 block, s32 clut) {
    gEftTexList->nextBlock = block;
    gEftTexList->nextClut = clut;
}

void EftTex_GetNext(s32 *block, s32 *clut) {
    *block = gEftTexList->nextBlock;
    *clut = gEftTexList->nextClut;
}

/* Puts a picture and its palette into the list; returns its TEX0. */
u64 func_001F3830(TexEntry *entry, s32 tcc, s32 tfx) {
    u64 tex0;

    gEftTexList->entry[gEftTexList->num] = entry;
    gEftTexList->block[gEftTexList->num] = gEftTexList->nextBlock;
    gEftTexList->clut[gEftTexList->num] = gEftTexList->nextClut;
    gEftTexList->parts[gEftTexList->num] = TEX_SEND_IMAGE | TEX_SEND_CLUT;
    entry->tex0 &= TEX0_KEEP;
    tex0 = entry->tex0;
    tex0 |= (u64)gEftTexList->nextClut << 37;
    tex0 |= ((u64)tcc << 34) | gEftTexList->nextBlock;
    tex0 |= (u64)tfx << 35;
    gEftTexList->nextBlock += entry->image->blocks;
    gEftTexList->nextClut += entry->image->clutBlocks;
    gEftTexList->num++;
    return tex0;
}

/* Only the picture. */
u64 func_001F3918(TexEntry *entry, s32 tcc, s32 tfx) {
    u64 tex0;

    gEftTexList->entry[gEftTexList->num] = entry;
    gEftTexList->block[gEftTexList->num] = gEftTexList->nextBlock;
    gEftTexList->clut[gEftTexList->num] = 0;
    gEftTexList->parts[gEftTexList->num] = TEX_SEND_IMAGE;
    gEftTexList->num++;
    entry->tex0 &= TEX0_KEEP;
    tex0 = entry->tex0;
    tex0 |= (u64)tfx << 35;
    tex0 |= ((u64)tcc << 34) | gEftTexList->nextBlock;
    gEftTexList->nextBlock += entry->image->blocks;
    return tex0;
}

/* Only the palette; returns its place. */
u64 func_001F39D8(TexEntry *entry) {
    u64 clut;

    gEftTexList->entry[gEftTexList->num] = entry;
    gEftTexList->block[gEftTexList->num] = 0;
    gEftTexList->clut[gEftTexList->num] = gEftTexList->nextClut;
    gEftTexList->parts[gEftTexList->num] = TEX_SEND_CLUT;
    clut = gEftTexList->nextClut;
    gEftTexList->nextClut += entry->image->clutBlocks;
    gEftTexList->num++;
    return clut;
}

/* To places that the caller chooses. */
u64 EftTex_AddAt(TexEntry *entry, u32 block, u32 clut, s32 tcc, s32 tfx) {
    u64 tex0;

    gEftTexList->entry[gEftTexList->num] = entry;
    gEftTexList->block[gEftTexList->num] = block;
    gEftTexList->clut[gEftTexList->num] = clut;
    gEftTexList->parts[gEftTexList->num] = TEX_SEND_IMAGE | TEX_SEND_CLUT;
    entry->tex0 &= TEX0_KEEP;
    tex0 = entry->tex0;
    tex0 |= (u64)clut << 37;
    tex0 |= ((u64)tcc << 34) | block;
    tex0 |= (u64)tfx << 35;
    gEftTexList->num++;
    return tex0;
}

/* The sets of a file's pictures differ only in how many they can hold. */
typedef struct {
    TexEntry entry[4];
    s32 num;
    s32 isSent;
} EftTexSet4; /* 0x48 */

typedef struct {
    TexEntry entry[8];
    s32 num;
    s32 isSent;
} EftTexSet8; /* 0x88 */

typedef struct {
    TexEntry entry[16];
    s32 num;
    s32 isSent;
} EftTexSet16; /* 0x108 */

typedef struct {
    TexEntry entry[34];
    s32 num;
    s32 isSent;
} EftTexSet34; /* 0x228 */

#define TEX_SET_SEND(set, tcc, tfx) \
    { \
        s32 i; \
\
        for (i = 0; i < (set)->num; i++) { \
            (set)->entry[i].tex0 = func_001F3830(&(set)->entry[i], tcc, tfx); \
        } \
    }

void func_001F3B10(TexSet *set, s32 tcc, s32 tfx) {
    TEX_SET_SEND(set, tcc, tfx);
}

void func_001F3B90(EftTexSet4 *set, s32 tcc, s32 tfx) {
    TEX_SET_SEND(set, tcc, tfx);
}

void EftTexSet8_Send(EftTexSet8 *set, s32 tcc, s32 tfx) {
    TEX_SET_SEND(set, tcc, tfx);
}

void EftTexSet16_Send(EftTexSet16 *set, s32 tcc, s32 tfx) {
    TEX_SET_SEND(set, tcc, tfx);
}

/* Sends the pictures of the list to the graphics chip. */
void func_001F3D10(void) {
    u32 i;

    for (i = 0; i < gEftTexList->num; i++) {
        s32 parts = gEftTexList->parts[i];
        s32 clut = -1;
        s32 block = -1;

        if (parts & TEX_SEND_IMAGE) {
            block = gEftTexList->block[i];
        }
        if (parts & TEX_SEND_CLUT) {
            clut = gEftTexList->clut[i];
        }
        EftTex_Send(gEftTexList->entry[i], block, clut);
    }
}

void func_001F3D98(void) {
    gEftTexList->nextBlock = TEX_BLOCK_START;
    gEftTexList->nextClut = TEX_CLUT_START;
    gEftTexList->num = 0;
}

/* A check of the number that was taken out of the game (guess). The callers know that it changes nothing. */
void EftTex_CheckNum(s32 num, s32 max) __attribute__((const));

void EftTex_CheckNum(s32 num, s32 max) {
}

#define TEX_SET_READ(set, max, file) \
    { \
        EftTexFile *data; \
        s32 i; \
\
        memset(set, 0, sizeof(*(set))); \
        func_00286568(&data, file, file); \
        (set)->num = data->num; \
        EftTex_CheckNum((set)->num, max); \
        for (i = 0; i < (set)->num; i++) { \
            (set)->entry[i].image = (TexImage *)&data->image[i]; \
            (set)->entry[i].tex0 = data->image[i].tex0; \
        } \
    }

/* These read a file into a set. */
void func_001F3DC8(TexSet *set, void *file) {
    TEX_SET_READ(set, 32, file);
}

void func_001F3E78(EftTexSet4 *set, void *file) {
    TEX_SET_READ(set, 4, file);
}

void func_001F3F28(EftTexSet8 *set, void *file) {
    TEX_SET_READ(set, 8, file);
}

void func_001F3FD8(EftTexSet16 *set, void *file) {
    TEX_SET_READ(set, 16, file);
}

void func_001F4088(EftTexSet34 *set, void *file) {
    TEX_SET_READ(set, 34, file);
}

/* How much of the memory for pictures is used, in blocks. */
s32 EftTex_GetUsed(void) {
    if (gEftTexList == NULL) {
        return 0;
    }
    return gEftTexList->nextBlock - TEX_BLOCK_START;
}

/* How much there is. */
s32 EftTex_GetTotal(void) {
    return TEX_BLOCK_MAX - TEX_BLOCK_START;
}

/* Sends one picture and its palette; a negative place: not. */
void EftTex_Send(TexEntry *entry, s32 block, s32 clut) {
    EftTexImage *image;
    struct {
        GS_PACKET_HEAD;
        GS_REG(bitbltbuf);
    } packet = {
        GS_HEAD_VIF0(2, 0),
        GS_SET(GS_BITBLTBUF, 0, 0),
    };

    image = (EftTexImage *)entry->image;
    if (block >= 0 && image->size != 0) {
        u64 bitbltbuf = (u64)block << 32;

        packet.bitbltbufLo = bitbltbuf;
        bitbltbuf |= (u64)image->format << 48;
        packet.bitbltbufHi = bitbltbuf >> 32;
        func_0028B010(&packet, sizeof(packet));
        func_0028B058(image->data, image->size);
    }
    if (clut >= 0 && image->clutSize != 0) {
        u64 bitbltbuf = (u64)clut << 32;

        packet.bitbltbufLo = bitbltbuf;
        bitbltbuf |= (u64)image->clutFormat << 48;
        packet.bitbltbufHi = bitbltbuf >> 32;
        func_0028B010(&packet, sizeof(packet));
        func_0028B058(image->clut, image->clutSize);
    }
}
