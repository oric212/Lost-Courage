#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* A grey veil over the whole view of each side. */

/* ViewVeil.flags */
#define VEIL_READY 0x1
#define VEIL_HIDDEN 0x8 /* two halves, but one view is shown over both */

#define VEIL_LEFT 0x7000
#define VEIL_MIDDLE 0x8000
#define VEIL_RIGHT 0x9000
#define VEIL_TOP 0x7200
#define VEIL_BOTTOM 0x8E00

typedef struct {
    f32 alpha[2]; /* 0 to 255 */
    s32 flags; /* 0x8 */
    s32 unkC;
} ViewVeil; /* 0x10 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } pos[2]; /* 0x30 */
} PacketRect; /* 0x40 */

extern PacketLink *gPacketList;

f32 Side_GetBlindRate(s32 side); /* how strong the veil is, 0 to 1 */

void ViewVeil_Init(EftTask *task, void *param);
void ViewVeil_Term(EftTask *task);
void ViewVeil_Update(EftTask *task);
void ViewVeil_Draw(EftTask *task);
void ViewVeil_DrawSide(s32 side, f32 alpha);

EftClass gViewVeilClass = { ViewVeil_Update, ViewVeil_Init, ViewVeil_Term, NULL, NULL, ViewVeil_Draw };

ViewVeil *gViewVeil = NULL;

void ViewVeil_Init(EftTask *task, void *param) {
    gViewVeil = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ViewVeil));
    memset(gViewVeil, 0, sizeof(ViewVeil));
    gViewVeil->flags |= VEIL_READY;
}

void ViewVeil_Update(EftTask *task) {
    if (BtlScene_IsTimeStopped()) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        if (BtlScene_IsSingleView()) {
            gViewVeil->flags |= VEIL_HIDDEN;
        } else {
            gViewVeil->flags &= ~VEIL_HIDDEN;
        }
    }
    gViewVeil->alpha[0] = Side_GetBlindRate(0) * 255.0f;
    gViewVeil->alpha[1] = Side_GetBlindRate(1) * 255.0f;
}

void ViewVeil_Draw(EftTask *task) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        for (i = 0; i < 2; i++) {
            ViewVeil_DrawSide(i, gViewVeil->alpha[i]);
        }
    } else {
        ViewVeil_DrawSide(0, gViewVeil->alpha[0]);
    }
}

void ViewVeil_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gViewVeil);
    gViewVeil = NULL;
}

#define SET_RECT(packet, left, top, right, bottom) \
    { \
        (packet)->pos[0].x = left; \
        (packet)->pos[0].y = top; \
        (packet)->pos[1].x = right; \
        (packet)->pos[1].y = bottom; \
        (packet)->pos[0].z = 0xFFFFFF; \
        (packet)->pos[1].z = 0xFFFFFF; \
        (packet)->pos[0].f = 0xFF; \
        (packet)->pos[1].f = 0xFF; \
    }

void ViewVeil_DrawSide(s32 side, f32 alpha) {
    VuVec color;
    PacketLink *list;
    PacketRect *packet;
    u8 *cur;

    if (alpha <= 0.0f) {
        return;
    }
    if (gViewVeil->flags & VEIL_HIDDEN) {
        return;
    }
    Vec4_Set(color, 128.0f, 128.0f, 128.0f, alpha);
    cur = gPacketCur;
    packet = (PacketRect *)cur;
    cur += sizeof(PacketRect);
    gPacketCur = cur;
    packet->prim = 0x46;
    packet->tag = PACKET_TAG(3);
    packet->gifTag = 0x4400000000008001;
    packet->gifRegs = 0x4410;
    packet->r = (u32)color[0];
    packet->g = (u32)color[1];
    packet->b = (u32)color[2];
    packet->a = (u32)color[3];
    packet->q = 1.0f;
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        if (side == 0) {
            SET_RECT(packet, VEIL_LEFT, VEIL_TOP, VEIL_MIDDLE, VEIL_BOTTOM)
        } else {
            SET_RECT(packet, VEIL_MIDDLE, VEIL_TOP, VEIL_RIGHT, VEIL_BOTTOM)
        }
    } else {
        SET_RECT(packet, VEIL_LEFT, VEIL_TOP, VEIL_RIGHT, VEIL_BOTTOM)
    }
    list = &gPacketList[1];
    list->next->next = (PacketLink *)packet;
    list->next = (PacketLink *)packet;
}
