#include "common.h"
#include "sys/dma.h"
#include "sys/file.h"
#include "sys/vif_list.h"

/* The two lists, then the two short ones. */
extern u64 *gVifList[4];

#define SHORT 2
extern u64 *gVifListCur;
extern u8 gVifListSide;
extern u8 gVifListShortSide;

#define memcpy func_0032512C
void *memcpy(void *dst, const void *src, u32 size);

/* DMA tags: the last one of a list (it refers to no data), one with its data behind it, one with its data elsewhere. */
#define TAG_LAST 0x7000000000000000
#define TAG_CNT 0x10000000
#define TAG_REF 0x30000000
#define VIF_DIRECT 0x50000000

void VifList_Init(void) {
    gVifListSide = 0;
    gVifListShortSide = 0;
    gVifList[0] = Mem_Alloc(0x100000);
    gVifList[1] = Mem_Alloc(0x100000);
    gVifList[2] = Mem_Alloc(0x400);
    gVifList[3] = Mem_Alloc(0x400);
    gVifListCur = gVifList[gVifListSide];
}

/* Copies a finished packet into the list. */
void VifList_Add(void *packet, u32 size) {
    memcpy(gVifListCur, packet, size);
    gVifListCur += size / 8;
}

void VifList_AddRef(void *data, u32 size) {
    u32 *tag = (u32 *)gVifListCur;

    *tag++ = TAG_REF + size / 16;
    *tag++ = (u32)data;
    tag[0] = 0;
    tag[1] = 0;
    gVifListCur += 2;
}

/* Ends the list, sends it and goes on with the other one. */
void VifList_Send(void) {
    *gVifListCur++ = TAG_LAST;
    *gVifListCur++ = 0;
    Dma_SendVif1List(gVifList[gVifListSide]);
    gVifListSide ^= 1;
    gVifListCur = gVifList[gVifListSide];
}

void VifList_SendShort(void) {
    *gVifListCur++ = TAG_LAST;
    *gVifListCur++ = 0;
    Dma_SendVif1List(gVifList[SHORT + gVifListShortSide]);
    gVifListShortSide ^= 1;
    gVifListCur = gVifList[SHORT + gVifListShortSide];
}

/* Leaves room for a packet that the caller fills in. */
void *VifList_Alloc(u32 size) {
    u64 *packet = gVifListCur;

    gVifListCur += size / 8;
    return packet;
}

void *VifList_Begin(void) {
    u128 *tag = (u128 *)gVifListCur;

    *tag++ = 0;
    return tag;
}

/* Writes the tag for a packet of register values that ends at `end`. */
void VifList_End(void *end) {
    u32 *tag = (u32 *)gVifListCur;
    s32 num = (((s32)end - (s32)tag) >> 4) - 1;

    tag[0] = num | TAG_CNT;
    tag[2] = TAG_CNT;
    tag[3] = num | VIF_DIRECT;
    FlushCache(0);
    gVifListCur = end;
}

/* Empties all four lists. */
void VifList_Reset(void) {
    gVifList[0][0] = TAG_LAST;
    gVifList[0][1] = 0;
    gVifList[1][0] = TAG_LAST;
    gVifList[1][1] = 0;
    gVifList[2][0] = TAG_LAST;
    gVifList[2][1] = 0;
    gVifList[3][0] = TAG_LAST;
    gVifList[3][1] = 0;
    gVifListCur = gVifList[gVifListSide];
}

void *VifList_GetCur(void) {
    return gVifListCur;
}

void VifList_SetCur(void *cur) {
    gVifListCur = cur;
}
