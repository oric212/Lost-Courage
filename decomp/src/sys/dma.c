#include "common.h"
#include "sys/dma.h"
#include "sys/hw.h"
#include "sys/lib.h"

#define GIF_STAT 0x10003020
#define VIF1_STAT 0x10003C00
#define D1_CHCR 0x10009000
#define D1_QWC 0x10009020
#define D1_TADR 0x10009030
#define D2_CHCR 0x1000A000
#define D2_MADR 0x1000A010
#define D2_QWC 0x1000A020
#define D2_TADR 0x1000A030
#define D_CTRL 0x1000E000
#define D_STAT 0x1000E010
#define D_PCR 0x1000E020

#define CHCR_LIST 0x145   /* start, follow the tags and send them too */
#define CHCR_NORMAL 0x101 /* start, one block */
#define CHCR_START 0x100
#define VIF1_BUSY 0x1F000003
#define GIF_BUSY 0xC00
#define ADDRESS(x) ((u32)(x) & 0x0FFFFFFF)
#define SCRATCH(x) ((u32)(x) | 0x80000000)

/* Sony's libkernel; the names in the symbol files are still the addresses. */

typedef struct {
    void *data;
    void *addr;
    s32 size;
    s32 mode;
} sceSifDmaData;

s32 sceSifDmaStat(s32 id);
s32 sceSifSetDma(sceSifDmaData *dma, s32 num);

s32 gDmaIsReady = 0;

/* Turns the DMA controller on; the processor's condition 0 tells about channel 1 (VIF1). */
void Dma_Init(void) {
    HW_WRITE32(D_CTRL, 1);
    HW_WRITE32(D_PCR, 0x83FF0002);
    HW_WRITE32(D_STAT, 0);
}

/* On the PC both units are done as soon as they are started: nothing to wait for, here and below. */
void Dma_WaitVif1(void) {
#ifndef BT2_PC
    __asm__ volatile(".set noreorder\n"
                     "0: nop\n"
                     "nop\n"
                     "nop\n"
                     "nop\n"
                     "nop\n"
                     "bc0f 0b\n"
                     "nop\n"
                     ".set reorder");
#endif
}

/* Waits for the program on the first vector unit. */
void Dma_WaitVu1(void) {
#ifndef BT2_PC
    __asm__ volatile(".set noreorder\n"
                     "0: nop\n"
                     "nop\n"
                     "nop\n"
                     "nop\n"
                     "nop\n"
                     "bc2t 0b\n"
                     "nop\n"
                     ".set reorder");
#endif
}

#define WAIT_VIF1_IDLE() \
    while (HW_READ32(VIF1_STAT) & VIF1_BUSY) { \
    } \
    Dma_WaitVu1(); \
    while (HW_READ32(GIF_STAT) & GIF_BUSY) { \
    }

#define WAIT_GIF_IDLE() \
    while ((HW_READ32(D2_CHCR) & CHCR_START) || (HW_READ32(GIF_STAT) & GIF_BUSY)) { \
    }

/* The flag is never set from outside, so the original does not wait for the channel here. */
void Dma_SendVif1List(void *list) {
    if (gDmaIsReady) {
        Dma_WaitVif1();
        gDmaIsReady = 1;
    }
    WAIT_VIF1_IDLE();
    HW_WRITE32(D1_QWC, 0);
    HW_WRITE32(D1_TADR, ADDRESS(list));
    HW_WRITE32(D_STAT, 2);
    FlushCache(0);
    HW_WRITE32(D1_CHCR, CHCR_LIST);
}

void Dma_SendVif1ListWait(void *list) {
    Dma_WaitVif1();
    WAIT_VIF1_IDLE();
    HW_WRITE32(D1_QWC, 0);
    HW_WRITE32(D1_TADR, ADDRESS(list));
    HW_WRITE32(D_STAT, 2);
    FlushCache(0);
    HW_WRITE32(D1_CHCR, CHCR_LIST);
    Dma_WaitVif1();
    WAIT_VIF1_IDLE();
}

void Dma_SendVif1Scratch(void *list) {
    Dma_WaitVif1();
    WAIT_VIF1_IDLE();
    HW_WRITE32(D1_QWC, 0);
    HW_WRITE32(D1_TADR, SCRATCH(list));
    HW_WRITE32(D_STAT, 2);
    FlushCache(0);
    HW_WRITE32(D1_CHCR, CHCR_LIST);
}

void Dma_SendVif1ScratchWait(void *list) {
    Dma_WaitVif1();
    WAIT_VIF1_IDLE();
    HW_WRITE32(D1_QWC, 0);
    HW_WRITE32(D1_TADR, SCRATCH(list));
    HW_WRITE32(D_STAT, 2);
    FlushCache(0);
    HW_WRITE32(D1_CHCR, CHCR_LIST);
    Dma_WaitVif1();
    WAIT_VIF1_IDLE();
}

void Dma_SendGifList(void *list) {
    WAIT_GIF_IDLE();
    HW_WRITE32(D2_QWC, 0);
    HW_WRITE32(D2_TADR, ADDRESS(list));
    HW_WRITE32(D_STAT, 4);
    FlushCache(0);
    HW_WRITE32(D2_CHCR, CHCR_LIST);
}

void Dma_SendGifListWait(void *list) {
    WAIT_GIF_IDLE();
    HW_WRITE32(D2_QWC, 0);
    HW_WRITE32(D2_TADR, ADDRESS(list));
    HW_WRITE32(D_STAT, 4);
    FlushCache(0);
    HW_WRITE32(D2_CHCR, CHCR_LIST);
    WAIT_GIF_IDLE();
}

void Dma_SendGif(void *data, s32 num) {
    WAIT_GIF_IDLE();
    HW_WRITE32(D2_QWC, num);
    HW_WRITE32(D2_MADR, ADDRESS(data));
    FlushCache(0);
    HW_WRITE32(D2_CHCR, CHCR_NORMAL);
}

void Dma_SendGifWait(void *data, s32 num) {
    WAIT_GIF_IDLE();
    HW_WRITE32(D2_QWC, num);
    HW_WRITE32(D2_MADR, ADDRESS(data));
    FlushCache(0);
    HW_WRITE32(D2_CHCR, CHCR_NORMAL);
    WAIT_GIF_IDLE();
}

void Dma_WaitGif(void) {
    WAIT_GIF_IDLE();
}

/* Copies to the memory of the second processor. */
void Dma_SendIopWait(void *dst, void *src, s32 size) {
    sceSifDmaData dma;
    s32 id;

    dma.data = src;
    dma.addr = dst;
    dma.size = size;
    dma.mode = 0;
    FlushCache(0);
    id = sceSifSetDma(&dma, 1);
    while (sceSifDmaStat(id) >= 0) {
    }
}
