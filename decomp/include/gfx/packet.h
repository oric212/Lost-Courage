#ifndef GFX_PACKET_H
#define GFX_PACKET_H

#include "gfx/poly.h"

/* The packets of one depth and layer; `first` sets how they are blended. */
typedef struct {
    PacketLink *first;
    PacketLink *last;
} PacketList;

void Packet_Init(void);
void Packet_Term(void);
void Packet_InitAlpha(void);
void Packet_ResetCur(void);
s32 Packet_Restart(void);
s32 Packet_ClearLists(PacketList *list, s32 num);
void Packet_SetAlpha(s32 layer, u64 *value);
void Packet_Append(PacketLink *packet, PacketList *list);
void Packet_AppendRow(PacketLink *first, PacketLink *last, PacketList *list);
void Packet_JoinLists(PacketList *list, s32 num);
void Packet_Send(void);
s32 Packet_CopyLists(void);
void Packet_Begin(void);
void Packet_End(void);
s32 Packet_GetSize(void);
void Packet_SetMem(u8 *mem, s32 size);
void Packet_InitHeads(void);
void Packet_FreeHeads(void);
PacketLink *Packet_AddAlpha(s32 layer);
void Packet_WriteHeads(s32 layer);
s32 Packet_Align(s32 size);

#endif
