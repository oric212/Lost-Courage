#ifndef SYS_DMA_H
#define SYS_DMA_H

#include "types.h"

/*
 * Transfers to the vector unit (VIF1), the graphics chip (GIF) and the sound memory of the second processor (IOP).
 * The functions wait for the transfer before; those with Wait in their name also for their own.
 */
void Dma_Init(void);
void Dma_WaitVif1(void);
void Dma_WaitVu1(void);
void Dma_SendVif1List(void *list);
void Dma_SendVif1ListWait(void *list);
void Dma_SendVif1Scratch(void *list); /* the list is in the scratchpad */
void Dma_SendVif1ScratchWait(void *list);
void Dma_SendGifList(void *list);
void Dma_SendGifListWait(void *list);
void Dma_SendGif(void *data, s32 num); /* `num`: quadwords */
void Dma_SendGifWait(void *data, s32 num);
void Dma_WaitGif(void);
void Dma_SendIopWait(void *dst, void *src, s32 size);

#endif
