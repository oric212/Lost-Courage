#include "common.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Shows a piece of the picture again, pulled out of shape: the piece is copied into a buffer of 64 x 64 points, a mask
 * goes into the buffer's alpha, and the buffer is drawn over the picture. Nothing seems to call it.
 */

#define SCREEN_WIDTH 512
#define SCREEN_HEIGHT 448

/* Addresses of the graphics chip's registers in a packet. */
#define REG_TEX1 0x14
#define REG_TEXFLUSH 0x3F
#define REG_SCISSOR 0x40
#define REG_ALPHA 0x42
#define REG_TEST 0x47
#define REG_FRAME 0x4C
#define REG_ZBUF 0x4E

#define FRAME_BUFFER 0x10150
#define FRAME_BUFFER_ALPHA 0xFFFFFF00010150 /* only the alpha is written */
#define ZBUF_OFF 0x1310000E0
#define TEX0_BUFFER 0x5DC006A00

typedef struct {
    s32 unk0;
    s32 unk4;
    TexSet *mask; /* 0x8 */
} ScreenPatch; /* 0xC */

typedef struct {
    u8 unk0[0x234];
    s32 frame;
} GsDisplay;

typedef struct {
    u16 u;
    u16 v;
    u32 unused;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} TexVtx; /* 0x10 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    TexVtx vtx[4]; /* 0x38 */
    u64 pad;
} PacketPatch; /* 0x80 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    TexVtx vtx[2]; /* 0x38 */
    u64 pad;
} PacketRect; /* 0x60 */

#define PACKET_GIF_REGS(num) (0x1000000000008000 | (num))

extern PacketLink *gPacketList;
extern GsDisplay D_003B0850;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);

void ScreenPatch_Update(EftTask *task);
void ScreenPatch_Init(EftTask *task, void *param);
void ScreenPatch_Term(EftTask *task);
void ScreenPatch_Reset(EftTask *task);

EftClass gScreenPatchClass = {
    ScreenPatch_Update, ScreenPatch_Init, ScreenPatch_Term, NULL, ScreenPatch_Reset,
};

ScreenPatch *gScreenPatch = NULL;

static __inline__ void PacketList_Add(void *packet) {
    PacketLink *list = gPacketList;

    list->next->next = packet;
    list->next = packet;
}

void ScreenPatch_Set(s32 arg0, s32 arg1, TexSet *mask) {
    if (gScreenPatch != NULL) {
        gScreenPatch->unk4 = arg0;
        gScreenPatch->unk0 = arg1;
        gScreenPatch->mask = mask;
    }
}

#define CLAMP_TO(value, max) \
    { \
        if ((value) < 0) { \
            (value) = 0; \
        } \
        if ((value) > (max)) { \
            (value) = (max); \
        } \
    }

/* `offset`: how far each corner of the piece is from the corner of the rectangle. */
void ScreenPatch_Draw(s32 x, s32 y, s32 width, s32 height, IVec4 *offset) {
    u64 value;
    s32 right;
    s32 bottom;
    s32 x0;
    s32 x1;
    s32 x2;
    s32 x3;
    s32 y0;
    s32 y1;
    s32 y2;
    s32 y3;
    s32 i;

    if (gScreenPatch == NULL || gScreenPatch->mask == NULL) {
        return;
    }
    right = x + width;
    bottom = y + height;
    x0 = x + offset[0][0];
    x1 = right + offset[1][0];
    x2 = x + offset[2][0];
    x3 = right + offset[3][0];
    y0 = y + offset[0][1];
    y1 = y + offset[1][1];
    y2 = bottom + offset[2][1];
    y3 = bottom + offset[3][1];
    CLAMP_TO(x0, SCREEN_WIDTH);
    CLAMP_TO(x1, SCREEN_WIDTH);
    CLAMP_TO(x2, SCREEN_WIDTH);
    CLAMP_TO(x3, SCREEN_WIDTH);
    CLAMP_TO(y0, SCREEN_HEIGHT);
    CLAMP_TO(y1, SCREEN_HEIGHT);
    CLAMP_TO(y2, SCREEN_HEIGHT);
    CLAMP_TO(y3, SCREEN_HEIGHT);
    {
        u64 value;
        u64 *reg = (u64 *)gPacketCur;

        gPacketCur += 0x80;
        reg[0] = PACKET_TAG(7);
        reg[2] = PACKET_GIF_REGS(6);
        reg[3] = 0xE;
        value = FRAME_BUFFER;
        reg[4] = value;
        reg[5] = REG_FRAME;
        value = ZBUF_OFF;
        reg[6] = value;
        reg[7] = REG_ZBUF;
        value = 0x30000;
        reg[8] = value;
        reg[9] = REG_TEST;
        value = 0x3F0000003F0000;
        reg[10] = value;
        reg[11] = REG_SCISSOR;
        value = 0;
        reg[12] = value;
        reg[13] = REG_TEX1;
        value = 0;
        reg[14] = value;
        reg[15] = REG_TEXFLUSH;
        PacketList_Add(reg);
    }
    {
        PacketPatch *patchCur;
        PacketPatch *patch;

        patchCur = (PacketPatch *)gPacketCur;
        patch = patchCur++;
        gPacketCur = (u8 *)patchCur;
        patch->prim = 0x114;
        patch->tag = PACKET_TAG(7);
        patch->gifTag = 0xC400000000008001;
        patch->gifRegs = 0xF43434343160;
        patch->tex0 = !(D_003B0850.frame & 1) ? 0xE64020E00 : 0xE64020000;
        patch->r = 0x80;
        patch->g = 0x80;
        patch->b = 0x80;
        patch->a = 0x80;
        patch->q = 1.0f;
        patch->vtx[0].u = x0 << 4;
        patch->vtx[0].v = y0 << 4;
        patch->vtx[1].u = x1 << 4;
        patch->vtx[1].v = y1 << 4;
        patch->vtx[2].u = x2 << 4;
        patch->vtx[2].v = y2 << 4;
        patch->vtx[3].u = x3 << 4;
        patch->vtx[3].v = y3 << 4;
        patch->vtx[0].x = 0x7000;
        patch->vtx[0].y = 0x7200;
        patch->vtx[0].z = 0xFFFFFF;
        patch->vtx[0].f = 0xFF;
        patch->vtx[1].x = 0x7400;
        patch->vtx[1].y = 0x7200;
        patch->vtx[1].z = 0xFFFFFF;
        patch->vtx[1].f = 0xFF;
        patch->vtx[2].x = 0x7000;
        patch->vtx[2].y = 0x7600;
        patch->vtx[2].z = 0xFFFFFF;
        patch->vtx[2].f = 0xFF;
        patch->vtx[3].x = 0x7400;
        patch->vtx[3].y = 0x7600;
        patch->vtx[3].z = 0xFFFFFF;
        patch->vtx[3].f = 0xFF;
        PacketList_Add(patch);
    }
    {
        u64 value;
        u64 *reg = (u64 *)gPacketCur;

        gPacketCur += 0x40;
        reg[0] = PACKET_TAG(3);
        reg[2] = PACKET_GIF_REGS(2);
        reg[3] = 0xE;
        value = FRAME_BUFFER_ALPHA;
        reg[4] = value;
        reg[5] = REG_FRAME;
        value = 0;
        reg[6] = value;
        reg[7] = REG_TEXFLUSH;
        PacketList_Add(reg);
    }
    for (i = 0; i < 2; i++) {
        s32 u = i * 0x80;

        {
            PacketRect *cur;
            PacketRect *packet;

            cur = (PacketRect *)gPacketCur;
            packet = cur++;
            gPacketCur = (u8 *)cur;
            packet->prim = 0x116;
            packet->tag = PACKET_TAG(5);
            packet->gifTag = 0x8400000000008001;
            packet->gifRegs = 0xF4343160;
            packet->tex0 = gScreenPatch->mask->entry[0].tex0;
            packet->r = 0x80;
            packet->g = 0x80;
            packet->b = 0x80;
            packet->a = 0x80;
            packet->q = 1.0f;
            packet->vtx[0].u = u << 4;
            packet->vtx[0].v = 0;
            packet->vtx[1].u = (u + 0x80) << 4;
            packet->vtx[1].v = 0x1000;
            packet->vtx[0].x = (i * 32 + 0x700) << 4;
            packet->vtx[0].y = 0x7200;
            packet->vtx[0].z = 0xFFFFFF;
            packet->vtx[0].f = 0xFF;
            packet->vtx[1].x = (i * 32 + 0x720) << 4;
            packet->vtx[1].y = 0x7600;
            packet->vtx[1].z = 0xFFFFFF;
            packet->vtx[1].f = 0xFF;
            PacketList_Add(packet);
        }
    }
    {
        u64 value;
        u64 *reg = (u64 *)gPacketCur;

        gPacketCur += 0x90;
        reg[0] = PACKET_TAG(8);
        reg[2] = PACKET_GIF_REGS(7);
        reg[3] = 0xE;
        value = !(D_003B0850.frame & 1) ? 0x80070 : 0x80000;
        reg[4] = value;
        reg[5] = REG_FRAME;
        value = ZBUF_OFF;
        reg[6] = value;
        reg[7] = REG_ZBUF;
        value = 0x50000;
        reg[8] = value;
        reg[9] = REG_TEST;
        value = 0x44;
        reg[10] = value;
        reg[11] = REG_ALPHA;
        value = 0x1BF000001FF0000;
        reg[12] = value;
        reg[13] = REG_SCISSOR;
        value = 0x60;
        reg[14] = value;
        reg[15] = REG_TEX1;
        value = 1;
        reg[16] = value;
        reg[17] = REG_TEXFLUSH;
        PacketList_Add(reg);
    }
    {
        PacketRect *cur;
        PacketRect *packet;

        cur = (PacketRect *)gPacketCur;
        packet = cur++;
        gPacketCur = (u8 *)cur;
        packet->prim = 0x156;
        packet->tag = PACKET_TAG(5);
        packet->gifTag = 0x8400000000008001;
        packet->gifRegs = 0xF4343160;
        packet->tex0 = TEX0_BUFFER;
        packet->r = 0x80;
        packet->g = 0x80;
        packet->b = 0x80;
        packet->a = 0x80;
        packet->q = 1.0f;
        packet->vtx[0].u = 0;
        packet->vtx[0].v = 0;
        packet->vtx[1].u = 0x400;
        packet->vtx[1].v = 0x400;
        packet->vtx[0].x = 0x7000 + (x << 4);
        packet->vtx[0].y = 0x7200 + (y << 4);
        packet->vtx[0].z = 0xFFFFFF;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = 0x7000 + (right << 4);
        packet->vtx[1].y = 0x7200 + (bottom << 4);
        packet->vtx[1].z = 0xFFFFFF;
        packet->vtx[1].f = 0xFF;
        PacketList_Add(packet);
    }
}

void ScreenPatch_Init(EftTask *task, void *param) {
    gScreenPatch = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ScreenPatch));
    memset(gScreenPatch, 0, sizeof(ScreenPatch));
}

void ScreenPatch_Term(EftTask *task) {
    if (gScreenPatch != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gScreenPatch);
        gScreenPatch = NULL;
    }
}

void ScreenPatch_Update(EftTask *task) {
    if (gScreenPatch->mask != NULL) {
        func_001F3B10(gScreenPatch->mask, 1, 0);
    }
}

void ScreenPatch_Reset(EftTask *task) {
    memset(gScreenPatch, 0, sizeof(ScreenPatch));
}
