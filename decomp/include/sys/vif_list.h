#ifndef SYS_VIF_LIST_H
#define SYS_VIF_LIST_H

#include "types.h"

/*
 * The DMA lists for the first vector unit's interface (VIF1). There are two, one being sent while the other is built,
 * and two short ones beside them.
 */
void VifList_Init(void);
void VifList_Add(void *packet, u32 size);
void VifList_AddRef(void *data, u32 size); /* the data stays where it is until the list is sent */
void VifList_Send(void);
void VifList_SendShort(void);
void *VifList_Alloc(u32 size);
void *VifList_Begin(void); /* the place behind the tag of a new packet */
void VifList_End(void *end);
void VifList_Reset(void);
void *VifList_GetCur(void);
void VifList_SetCur(void *cur);

#endif
