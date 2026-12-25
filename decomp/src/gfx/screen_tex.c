#include "common.h"
#include "battle/battle_work.h"
#include "gfx/poly.h"
#include "gfx/screen_tex.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * A small copy of the picture, 128 x 112 pixels at block 0x158 of the graphics chip's memory (guess: for what glows or
 * blurs), and the way back: it is laid over the whole view as a texture.
 */

#define SMALL_WIDTH 128
#define SMALL_HEIGHT 112
#define STRIP_NUM 16

typedef struct {
    VuMtx mtx;
    u8 unk40[0x1E4];
    f32 dist;    /* 0x224: from the eye to the screen */
    f32 aspectX; /* 0x228 */
    f32 aspectY;
    f32 unk230[2];
    f32 depthNear; /* 0x238 */
    f32 depthFar;
    f32 near; /* 0x240 */
    f32 far;
    f32 zoom; /* 0x248 */
} ScreenTexCamera;

typedef struct {
    u8 unk0[0x250];
    s32 isSecond; /* the view that is drawn now is the one of the second player */
} ScreenTexView;

typedef struct {
    u8 unk0[0x600];
    ScreenTexView *view;
} ScreenTexViewWork;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
} PacketColor;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} PacketPos;

typedef struct {
    s16 u;
    s16 v;
    s32 unused;
} PacketUv;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketColor color;
    PacketUv uv0;
    PacketPos pos0;
    PacketUv uv1;
    PacketPos pos1;
    u64 unused;
} PacketSprite; /* 0x60 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    PacketColor color;
    PacketPos pos0;
    PacketPos pos1;
} PacketRect; /* 0x40 */

#define PACKET_GIF_REGS(num) (0x1000000000008000 | (num))

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);

extern ScreenTexCamera *D_00387A34;
extern ScreenTexViewWork *D_00387A38;
extern PacketLink *gPacketList;

ScreenTexWork *gScreenTex = NULL;

static __inline__ void PacketList_Add(void *packet) {
    PacketLink *list = gPacketList;

    list->next->next = packet;
    list->next = packet;
}

void ScreenTex_Init(void) {
    gScreenTex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ScreenTexWork));
    memset(gScreenTex, 0, sizeof(ScreenTexWork));
    sceVu0UnitMatrix(gScreenTex->mtx);
}

void ScreenTex_Term(void) {
    if (gScreenTex != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gScreenTex);
        gScreenTex = NULL;
    }
}

/* The matrix of the camera again, for a picture of a quarter of the size. */
void ScreenTex_Update(void) {
    VuMtx mtx;
    VuMtx screen;
    ScreenTexCamera *cam = D_00387A34;
    f32 x;
    f32 y;
    f32 scaleZ;
    f32 offsetZ;

    y = 2048.0f;
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        x = 2016.0f;
        if (D_00387A38->view->isSecond) {
            x = 2080.0f;
        }
    } else {
        x = y;
    }
    gScreenTex->scale = cam->dist * 0.25f;
    offsetZ = (-cam->depthFar * cam->near + cam->depthNear * cam->far) / (cam->far - cam->near);
    scaleZ = cam->far * cam->near * (-cam->depthNear + cam->depthFar) / (cam->far - cam->near);
    sceVu0UnitMatrix(mtx);
    mtx[0][0] = cam->dist * cam->zoom;
    mtx[1][1] = cam->dist * cam->zoom;
    mtx[2][2] = 0.0f;
    mtx[3][3] = 0.0f;
    mtx[3][2] = 1.0f;
    mtx[2][3] = 1.0f;
    sceVu0UnitMatrix(screen);
    screen[0][0] = cam->aspectX;
    screen[1][1] = cam->aspectY;
    screen[2][2] = scaleZ;
    screen[3][0] = x;
    screen[3][1] = y;
    screen[3][2] = offsetZ;
    sceVu0MulMatrix(mtx, screen, mtx);
    mtx[0][0] *= 0.25f;
    mtx[1][1] *= 0.25f;
    sceVu0MulMatrix(gScreenTex->mtx, mtx, cam->mtx);
}

ScreenTexWork *ScreenTex_GetWork(void) {
    return gScreenTex;
}

void ScreenTex_AddTest(void) {
    u64 *packet = (u64 *)gPacketCur;
    u64 value;

    gPacketCur += 0x40;
    packet[0] = PACKET_TAG(3);
    packet[2] = PACKET_GIF_REGS(2);
    packet[3] = 0xE;
    value = 0x50000;
    packet[4] = value;
    packet[5] = GS_TEST_1;
    value = 0x60;
    packet[6] = value;
    packet[7] = GS_TEX1_1;
    PacketList_Add(packet);
}

void ScreenTex_AddAlpha(u64 alpha) {
    u64 *packet = (u64 *)gPacketCur;

    gPacketCur += 0x30;
    packet[0] = PACKET_TAG(2);
    packet[2] = PACKET_GIF_REGS(1);
    packet[3] = 0xE;
    packet[4] = alpha;
    packet[5] = GS_ALPHA_1;
    PacketList_Add(packet);
}

/* Draws the picture into the small one. */
void ScreenTex_Shrink(void) {
    PacketSprite *cur;
    PacketSprite *packet;

    ScreenTex_AddTarget(0x158, SMALL_WIDTH, SMALL_HEIGHT, 0x31, 0);
    cur = (PacketSprite *)gPacketCur;
    packet = cur++;
    gPacketCur = (u8 *)cur;
    packet->prim = 0x116;
    packet->tag = PACKET_TAG(5);
    packet->gifTag = 0x8400000000008001;
    packet->gifRegs = 0xF4343160;
    packet->tex0 = 0x667121C00;
    packet->color.r = 0x80;
    packet->color.g = 0x80;
    packet->color.b = 0x80;
    packet->color.a = 0x80;
    packet->color.q = 1.0f;
    packet->uv0.u = 0;
    packet->uv0.v = 0;
    packet->pos0.x = 0x7C00;
    packet->pos0.y = 0x7C80;
    packet->pos0.z = 0;
    packet->pos0.f = 0xFF;
    packet->uv1.u = 512 << 4;
    packet->uv1.v = 448 << 4;
    packet->pos1.x = 0x8400;
    packet->pos1.y = 0x8380;
    packet->pos1.z = 0;
    packet->pos1.f = 0xFF;
    PacketList_Add(packet);
    ScreenTex_AddFrame(0x150, SMALL_WIDTH, 0, 0);
    ScreenTex_Clear();
}

/* Lays the small picture over the view, in strips. */
void ScreenTex_DrawBack(void) {
    u64 value;
    u64 *reg;
    PacketSprite *cur;
    PacketSprite *packet;
    s32 num;
    s32 step;
    s32 x;
    s32 width;
    s32 stripWidth;
    s32 u;
    s32 i;
    u64 tex0;

    x = 0;
    width = 512;
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        if (!D_00387A38->view->isSecond) {
            width = 256;
        } else {
            width = 256;
            x = 256;
        }
    }

    num = STRIP_NUM;
    reg = (u64 *)gPacketCur;
    gPacketCur += 0xB0;
    reg[0] = PACKET_TAG(10);
    reg[2] = PACKET_GIF_REGS(9);
    reg[3] = 0xE;
    reg[4] = GS_FRAME_DRAW;
    reg[5] = GS_FRAME_1;
    value = 0x1310000E0;
    reg[6] = value;
    reg[7] = GS_ZBUF_1;
    value = 0x8000008080;
    reg[8] = value;
    reg[9] = 0x3B;
    value = 0x48;
    reg[10] = value;
    reg[11] = GS_ALPHA_1;
    value = 0x5000D;
    reg[12] = value;
    reg[13] = GS_TEST_1;
    value = 0;
    reg[14] = value;
    reg[15] = GS_FBA_1;
    value = (s64)x | ((s64)(x + width - 1) << 16) | 0x1BF000000000000;
    reg[16] = value;
    reg[17] = GS_SCISSOR_1;
    value = 0x720000007000;
    reg[18] = value;
    reg[19] = GS_XYOFFSET_1;
    value = 0;
    reg[20] = value;
    reg[21] = 0x3F;
    PacketList_Add(reg);
    step = SMALL_WIDTH / STRIP_NUM;
    stripWidth = SMALL_WIDTH / num;
    tex0 = 0xE6410AA00;
    for (i = 0; i < STRIP_NUM; i++) {
        u = i * step;
        cur = (PacketSprite *)gPacketCur;
        packet = cur++;
        gPacketCur = (u8 *)cur;
        packet->prim = 0x156;
        packet->tag = PACKET_TAG(5);
        packet->gifTag = 0x8400000000008001;
        packet->gifRegs = 0xF4343160;
        packet->tex0 = tex0;
        packet->color.r = 0x80;
        packet->color.g = 0x80;
        packet->color.b = 0x80;
        packet->color.a = 0x80;
        packet->color.q = 1.0f;
        packet->uv0.u = u << 4;
        packet->uv0.v = 0;
        packet->uv1.u = (u + stripWidth) << 4;
        packet->uv1.v = SMALL_HEIGHT << 4;
        packet->pos0.x = (i * 32 + 0x700) << 4;
        packet->pos0.y = 0x7200;
        packet->pos0.z = 0xFFFFFF;
        packet->pos0.f = 0xFF;
        packet->pos1.x = (i * 32 + 0x720) << 4;
        packet->pos1.y = 0x8E00;
        packet->pos1.z = 0xFFFFFF;
        packet->pos1.f = 0xFF;
        PacketList_Add(packet);
    }
}

void ScreenTex_Clear(void) {
    PacketRect *cur = (PacketRect *)gPacketCur;
    PacketRect *packet;

    packet = cur++;
    gPacketCur = (u8 *)cur;
    packet->prim = 6;
    packet->tag = PACKET_TAG(3);
    packet->gifTag = 0x4400000000008001;
    packet->gifRegs = 0x4410;
    packet->color.q = 1.0f;
    packet->color.r = 0;
    packet->color.g = 0;
    packet->color.b = 0;
    packet->color.a = 0;
    packet->pos0.x = 0x7C00;
    packet->pos0.y = 0x7C80;
    packet->pos0.z = 0;
    packet->pos0.f = 0xFF;
    packet->pos1.x = 0x8400;
    packet->pos1.y = 0x8380;
    packet->pos1.z = 0;
    packet->pos1.f = 0xFF;
    PacketList_Add(packet);
}

/* From now on the chip draws into another picture. `addr`: in units of 2048 words. */
void ScreenTex_AddTarget(u32 addr, u32 width, u32 height, u32 format, u32 mask) {
    u64 *packet = (u64 *)gPacketCur;
    u64 value;

    gPacketCur += 0xC0;
    packet[0] = PACKET_TAG(11);
    packet[2] = PACKET_GIF_REGS(10);
    packet[3] = 0xE;
    value = (u64)addr | ((u64)(width >> 6) << 16) | ((u64)format << 24) | ((u64)mask << 32);
    packet[4] = value;
    packet[5] = GS_FRAME_1;
    value = 0x131000158;
    packet[6] = value;
    packet[7] = GS_ZBUF_1;
    value = 0;
    packet[8] = value;
    packet[9] = GS_FBA_1;
    value = 0x30003;
    packet[10] = value;
    packet[11] = GS_TEST_1;
    value = 0x7C8000007C00;
    packet[12] = value;
    packet[13] = GS_XYOFFSET_1;
    value = ((u64)(width - 1) << 16) | ((u64)(height - 1) << 48);
    packet[14] = value;
    packet[15] = GS_SCISSOR_1;
    value = 1;
    packet[16] = value;
    packet[17] = GS_COLCLAMP;
    value = 0x44;
    packet[18] = value;
    packet[19] = GS_ALPHA_1;
    value = 0;
    packet[20] = value;
    packet[21] = GS_TEX1_1;
    value = 0;
    packet[22] = value;
    packet[23] = 0x3F;
    PacketList_Add(packet);
}

void ScreenTex_AddFrame(u32 addr, u32 width, u32 format, u32 mask) {
    u64 *packet = (u64 *)gPacketCur;
    u64 value;

    gPacketCur += 0x40;
    packet[0] = PACKET_TAG(3);
    packet[2] = PACKET_GIF_REGS(2);
    packet[3] = 0xE;
    value = (u64)addr | ((u64)(width >> 6) << 16) | ((u64)format << 24) | ((u64)mask << 32);
    packet[4] = value;
    packet[5] = GS_FRAME_1;
    value = 0;
    packet[6] = value;
    packet[7] = 0x3F;
    PacketList_Add(packet);
}
