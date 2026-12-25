#include "common.h"
#include "gfx/packet.h"
#include "gfx/poly.h"
#include "gfx/stage.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/*
 * The packets of a picture's triangles, sorted by depth. Each depth has two lists, one for each way of blending; a list
 * starts with the packet that sets the blending. When all is drawn the lists are joined and copied behind the
 * packets that are drawn at once.
 */

#define PACKET_LISTS ((ORDER_NUM + 2) * 2) /* one depth more in front and behind */
#define PACKET_SIZE 0x68FFF
#define PACKET_LISTS_SIZE 0x10020
#define PACKET_HEAD_SIZE ((ORDER_NUM + 2) * (s32)sizeof(PacketReg)) /* 0x30060 */

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
    GS_REG(b);
    GS_REG(c);
    GS_REG(d);
    GS_REG(e);
    GS_REG(f);
} GsPacket6;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
    GS_REG(b);
    GS_REG(c);
    GS_REG(d);
    GS_REG(e);
    GS_REG(f);
    GS_REG(g);
} GsPacket7;

typedef struct {
    PacketList *front[1]; /* the arrays: one for each buffer; there is only one */
    PacketList *order[1];
    PacketList *back[1];
    u64 alpha[2];  /* 0x10: how each layer is blended */
    PacketReg *head[2]; /* 0x20: the first packets of the lists of each layer */
    u8 *packet[1]; /* 0x28 */
    s32 cur;
    s32 size; /* 0x30: of the packets */
} PacketWork; /* 0x38 */

void *func_0032512C(void *dst, const void *src, u32 size); /* memcpy */

PacketWork *gPacketWork = NULL;
PacketLink *gPacketFirst = NULL; /* of the joined lists */
PacketLink *gPacketLast = NULL;
u8 *gPacketCur = NULL;
PacketList *gPacketFront = NULL;
PacketLink (*gPacketOrder)[2] = NULL;
PacketList *gPacketList = NULL;

void Packet_Init(void) {
    u8 *mem;

    gPacketWork = Mem_Alloc(sizeof(PacketWork));
    memset(gPacketWork, 0, sizeof(PacketWork));
    gPacketWork->size = Packet_Align(PACKET_SIZE);
    gPacketWork->size += 0xA000;
    mem = Mem_Alloc(Packet_Align(gPacketWork->size + PACKET_LISTS_SIZE));
    memset(mem, 0, 4);
    Packet_SetMem(mem, gPacketWork->size);
    Packet_InitHeads();
    Packet_ResetCur();
    Packet_ClearLists(gPacketFront, PACKET_LISTS);
}

void Packet_Term(void) {
    Packet_FreeHeads();
    Mem_Free(gPacketWork->packet[0]);
    Mem_Free(gPacketWork);
    gPacketWork = NULL;
}

void Packet_InitAlpha(void) {
    gPacketWork->alpha[0] = 0x44;
    gPacketWork->alpha[1] = 0x48;
}

void Packet_ResetCur(void) {
    gPacketCur = gPacketWork->packet[0];
}

/* Starts the next picture. */
s32 Packet_Restart(void) {
    PacketWork *work;
    s32 cur;

    gPacketWork->cur = 0;
    work = gPacketWork;
    cur = work->cur;
    gPacketFront = work->front[cur];
    gPacketOrder = (PacketLink (*)[2])work->order[cur];
    gPacketList = work->back[cur];
    Packet_ClearLists(gPacketFront, PACKET_LISTS);
    Packet_ResetCur();
    return 1;
}

/* A list without packets ends at its head. */
s32 Packet_ClearLists(PacketList *list, s32 num) {
    PacketLink **first = &list->first;
    PacketLink **last = &list->last;
    s32 i;

    for (i = 0; i < num; i++) {
        *last = *first;
        first += 2;
        last += 2;
    }
    return 1;
}

void Packet_SetAlpha(s32 layer, u64 *value) {
    gPacketWork->alpha[layer] = *value;
    Packet_WriteHeads(layer);
}

void Packet_Append(PacketLink *packet, PacketList *list) {
    list->last->next = packet;
    list->last = packet;
}

void Packet_AppendRow(PacketLink *first, PacketLink *last, PacketList *list) {
    list->last->next = first;
    list->last = last;
}

/* Joins the lists that have packets. */
void Packet_JoinLists(PacketList *list, s32 num) {
    s32 i;

    gPacketFirst = NULL;
    gPacketLast = NULL;
    for (i = 0; i < num && gPacketFirst == NULL; i++, list++) {
        if (list->last != list->first) {
            gPacketLast = list->last;
            gPacketFirst = list->first;
        }
    }
    for (; i < num; i++, list++) {
        if (list->last != list->first) {
            gPacketLast->next = list->first;
            gPacketLast = list->last;
        }
    }
}

void Packet_Send(void) {
    Packet_JoinLists(gPacketFront, PACKET_LISTS);
    if (Stage_IsUsed()) {
        Packet_CopyLists();
    }
    Packet_Restart();
}

/* Copies the joined lists behind the packets that are drawn at once. */
s32 Packet_CopyLists(void) {
    PacketLink *packet;
    u8 *out;

    if (gPacketLast == NULL) {
        return 0;
    }
    Packet_Begin();
    out = VifList_Begin();
    for (packet = gPacketFirst; packet != NULL; packet = packet->next) {
        func_0032512C(out, (u8 *)packet + 0x10, *(u16 *)packet * 16);
        out += *(u16 *)packet * 16;
    }
    VifList_End(out);
    Packet_End();
    return 1;
}

void Packet_Begin(void) {
    GsPacket7 packet = { GS_HEAD(8), GS_SET(GS_ALPHA_1, 0x44, 0), GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 1),
                         GS_SET(GS_TEST_1, 0x5000C, 0), GS_SET(GS_TEX1_1, 0x60, 0), GS_SET(GS_COLCLAMP, 1, 0),
                         GS_SET(GS_CLAMP_1, 0, 0), GS_SET(GS_CLAMP_2, 0, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void Packet_End(void) {
    GsPacket6 packet = { GS_HEAD(7), GS_SET(GS_ALPHA_1, 0x44, 0), GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 0),
                         GS_SET(GS_TEST_1, 0x70000, 0), GS_SET(GS_TEX1_1, 0, 0), GS_SET(GS_COLCLAMP, 1, 0),
                         GS_SET(GS_CLAMP_1, 5, 0) };

    VifList_Add(&packet, sizeof(packet));
}

s32 func_00279180(void) {
    return 0;
}

s32 func_00279188(void) {
    return 0;
}

/* The space for packets, or 0 if there is none. */
s32 Packet_GetSize(void) {
    if (gPacketCur == NULL) {
        return 0;
    }
    if (gPacketWork == NULL) {
        return 0;
    }
    if (gPacketWork->packet[0] == NULL) {
        return 0;
    }
    return gPacketWork->size - 0x10;
}

/* Divides the memory: first the packets, then the lists. */
void Packet_SetMem(u8 *mem, s32 size) {
    gPacketWork->packet[0] = mem;
    gPacketWork->front[0] = (PacketList *)(mem + size);
    gPacketWork->order[0] = gPacketWork->front[0] + 2;
    gPacketWork->back[0] = gPacketWork->order[0] + ORDER_NUM * 2;
    gPacketFront = gPacketWork->front[0];
    gPacketOrder = (PacketLink (*)[2])gPacketWork->order[0];
    gPacketList = gPacketWork->back[0];
}

void Packet_InitHeads(void) {
    s32 i;

    Packet_InitAlpha();
    for (i = 0; i < 2; i++) {
        gPacketWork->head[i] = Mem_Alloc(PACKET_HEAD_SIZE);
        Packet_WriteHeads(i);
    }
}

void Packet_FreeHeads(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        if (gPacketWork->head[i] != NULL) {
            Mem_Free(gPacketWork->head[i]);
            gPacketWork->head[i] = NULL;
        }
    }
}

/* A packet that sets how a layer is blended. */
PacketLink *Packet_AddAlpha(s32 layer) {
    PacketReg *packet = (PacketReg *)gPacketCur;

    gPacketCur += sizeof(PacketReg);
    packet->tag = PACKET_TAG(2);
    packet->gifTag = PACKET_GIF_REG;
    packet->gifRegs = 0xE;
    packet->reg = GS_ALPHA_1;
    packet->value = gPacketWork->alpha[layer];
    return (PacketLink *)packet;
}

/* Makes the first packets of all lists of a layer. */
void Packet_WriteHeads(s32 layer) {
    u8 *cur = gPacketCur;
    PacketList *list;
    s32 i;

    gPacketCur = (u8 *)gPacketWork->head[layer];
    list = gPacketWork->front[0];
    for (i = 0; i < ORDER_NUM + 2; i++, list += 2) {
        PacketLink *packet = Packet_AddAlpha(layer);
        PacketList *head = &list[layer];

        head->first = packet;
    }
    gPacketCur = cur;
}

/* The next multiple of 64. */
s32 Packet_Align(s32 size) {
    if (size & 0x3F) {
        size = (size / 64) * 64 + 64;
    }
    return size;
}
