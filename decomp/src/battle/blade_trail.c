#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The trail that a blade draws through the air: a band between the last places of its two ends, which are kept in a
 * ring. Only for the fighters in gBlade.
 */

#define BLADE_TASK_MAX 2
#define BLADE_NUM 7
#define BLADE_POINT_NUM 128 /* a power of 2 */
#define BLADE_POINT_MASK (BLADE_POINT_NUM - 1)
#define BLADE_LAST_NUM 4
#define BLADE_FADE_STEP 20
#define BLADE_NODE 0x40
#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define SCREEN_MAX 0xFFEF
#define PACKET_GIF_FLAT_TRI 0x8400000000008001
#define PACKET_FLAT_TRI_REGS 0xF4141410 /* PRIM, then RGBAQ, XYZF2 of each corner */

typedef struct {
    VuVec from;
    VuVec to; /* 0x10 */
    VuVec color; /* 0x20 */
    s32 layer; /* 0x30 */
    s32 chara;
} Blade; /* 0x40 */

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    s32 unk4[7];
} BladeColor; /* 0x20 */

typedef struct {
    EftGroup *group;
    TexSet tex; /* 0x8 */
    s32 chara[2]; /* 0x210 */
    BladeColor *color;
    void *texFile; /* nothing sets it */
} BladeMain; /* 0x220 */

typedef struct {
    VuVec from[BLADE_POINT_NUM];
    VuVec to[BLADE_POINT_NUM]; /* 0x800 */
    VuVec lastFrom[BLADE_LAST_NUM]; /* 0x1000 */
    VuVec lastTo[BLADE_LAST_NUM]; /* 0x1040 */
    s32 alpha[BLADE_POINT_NUM]; /* 0x1080 */
    s32 side; /* 0x1280 */
    s32 unk1284;
    s32 unk1288;
    s32 first; /* 0x128C */
    s32 end;
    u8 wasOn; /* 0x1294 */
} BladeRing; /* 0x12A0 */

typedef struct {
    TexSet *tex;
    BladeRing ring; /* 0x10 */
    VuVec unk12B0; /* set, not used */
} BladeWork; /* 0x12C0 */

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} BladeVtx; /* 0x10 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    BladeVtx vtx[3];
    u64 unused;
} BladePacket; /* 0x60 */

s32 Side_IsHidden(s32 side);
s32 Side_IsBladeOn(s32 side); /* the blade is swung (guess) */

void BladeMain_Init(EftTask *task, void *param);
void BladeMain_Term(EftTask *task);
void BladeMain_Update(EftTask *task);
void BladeTrail_Init(EftTask *task, void *param);
void BladeTrail_Term(EftTask *task);
void BladeTrail_Reset(EftTask *task);
void BladeTrail_AddPoint(BladeRing *ring, f32 *from, f32 *to, s32 side);
void BladeTrail_Update(EftTask *task);
void BladeTrail_Draw(EftTask *task);
void Blade_Curve(f32 *out, VuVec *point, f32 t);
f32 Blade_GetLength(f32 *vec);
BladeColor *Blade_GetColor(void);
f32 Blade_CopyColor(s32 *out);
Blade *Blade_Get(s32 side);
void Blade_SetVec(f32 *out, f32 x, f32 y, f32 z, f32 w);
s32 Blade_IsOff(s32 *pos);

extern Blade gBlade[BLADE_NUM];

BladeColor gBladeColor = { 0x35, 0x93, 0xF2, 0xDB, { 1 } };

EftClass gBladeMainClass = { BladeMain_Update, BladeMain_Init, BladeMain_Term };
EftClass gBladeTrailClass = {
    BladeTrail_Update, BladeTrail_Init, BladeTrail_Term, NULL, BladeTrail_Reset, BladeTrail_Draw,
};

BladeMain *gBladeMain = NULL;

__inline__ void Blade_SetVec(f32 *out, f32 x, f32 y, f32 z, f32 w) {
    out[0] = x;
    out[1] = y;
    out[2] = z;
    out[3] = w;
}

EftTask *BladeTrail_Create(s32 side) {
    BladeRing ring;

    memset(&ring, 0, sizeof(BladeRing));
    ring.side = side;
    ring.unk1284 = rand() % 30 + 60;
    return EftTask_Add(gBladeMain->group, &gBladeTrailClass, &ring);
}

void BladeMain_Init(EftTask *task, void *param) {
    Blade_SetVec(gBlade[0].from, 0.0f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[0].to, 0.0f, 0.0f, -10.5f, 1.0f);
    Blade_SetVec(gBlade[0].color, 53.0f, 147.0f, 242.0f, 219.0f);
    gBlade[0].layer = 1;
    gBlade[0].chara = 0x7D;
    Blade_SetVec(gBlade[1].from, -1.5f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[1].to, -1.5f, 0.0f, -14.5f, 1.0f);
    Blade_SetVec(gBlade[1].color, 220.0f, 0.0f, 150.0f, 215.0f);
    gBlade[1].layer = 0;
    gBlade[1].chara = 0x4A;
    Blade_SetVec(gBlade[2].from, 0.0f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[2].to, 0.0f, 0.0f, -8.1f, 1.0f);
    Blade_SetVec(gBlade[2].color, 53.0f, 147.0f, 242.0f, 219.0f);
    gBlade[2].layer = 1;
    gBlade[2].chara = 0x21;
    Blade_SetVec(gBlade[3].from, 0.0f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[3].to, 0.0f, 0.0f, -8.1f, 1.0f);
    Blade_SetVec(gBlade[3].color, 53.0f, 147.0f, 242.0f, 219.0f);
    gBlade[3].layer = 1;
    gBlade[3].chara = 0x22;
    Blade_SetVec(gBlade[4].from, 0.0f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[4].to, 0.0f, 0.0f, -8.5f, 1.0f);
    Blade_SetVec(gBlade[4].color, 220.0f, 220.0f, 240.0f, 255.0f);
    gBlade[4].layer = 0;
    gBlade[4].chara = 0x71;
    Blade_SetVec(gBlade[5].from, 0.0f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[5].to, 0.0f, 0.0f, -10.5f, 1.0f);
    Blade_SetVec(gBlade[5].color, 220.0f, 220.0f, 240.0f, 255.0f);
    gBlade[5].layer = 0;
    gBlade[5].chara = 0x59;
    Blade_SetVec(gBlade[6].from, 0.0f, 0.0f, -1.5f, 1.0f);
    Blade_SetVec(gBlade[6].to, 0.0f, 0.0f, -16.0f, 1.0f);
    Blade_SetVec(gBlade[6].color, 0.0f, 0.0f, 0.0f, 230.0f);
    gBlade[6].layer = 0;
    gBlade[6].chara = 0x3C;
    gBladeMain = EftHeap_Alloc(EftHeap_GetCur(), sizeof(BladeMain));
    memset(gBladeMain, 0, sizeof(BladeMain));
    gBladeMain->color = &gBladeColor;
    if (gBladeMain->texFile != NULL) {
        TexSet_Read(&gBladeMain->tex, gBladeMain->texFile);
    }
    gBladeMain->group = EftTask_MakeGroup(task, BLADE_TASK_MAX, sizeof(BladeWork));
    gBladeMain->chara[0] = Side_GetCharaId(0);
    gBladeMain->chara[1] = Side_GetCharaId(1);
    BladeTrail_Create(0);
    BladeTrail_Create(1);
}

void BladeMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gBladeMain);
    gBladeMain = NULL;
}

void BladeMain_Update(EftTask *task) {
    if (task->group->first != NULL && gBladeMain->texFile != NULL) {
        TexSet_Send(&gBladeMain->tex, 1, 0);
    }
}

void BladeTrail_Init(EftTask *task, void *param) {
    BladeWork *work = task->work;

    memset(work, 0, sizeof(BladeWork));
    work->ring = *(BladeRing *)param;
    work->tex = &gBladeMain->tex;
    work->unk12B0[0] = RAND() * 20.0f;
    work->unk12B0[1] = -10.0f;
    work->unk12B0[2] = RAND() * 20.0f;
    work->unk12B0[3] = 1.0f;
}

void BladeTrail_Term(EftTask *task) {
}

void BladeTrail_Reset(EftTask *task) {
}

#define ADD_END(strength) \
    { \
        ring->alpha[end] = strength; \
        end = (end + 1) & BLADE_POINT_MASK; \
        if (end == first) { \
            first = (first + 1) & BLADE_POINT_MASK; \
        } \
    }

#define ADD_BETWEEN(t, strength) \
    { \
        Blade_Curve(ring->from[end], ring->lastFrom, t); \
        Blade_Curve(ring->to[end], ring->lastTo, t); \
        ADD_END(strength) \
    }

/* A fast blade gets points on a curve between its last two places. */
void BladeTrail_AddPoint(BladeRing *ring, f32 *from, f32 *to, s32 side) {
    s32 first = ring->first;
    s32 end = ring->end;
    s32 prev4 = (end + BLADE_POINT_NUM - 4) & BLADE_POINT_MASK;
    s32 prev3 = (end + BLADE_POINT_NUM - 3) & BLADE_POINT_MASK;
    s32 prev2 = (end + BLADE_POINT_NUM - 2) & BLADE_POINT_MASK;
    s32 prev = (end + BLADE_POINT_NUM - 1) & BLADE_POINT_MASK;
    s32 isOn;
    s32 i;

    isOn = Side_IsBladeOn(side);
    if (ring->wasOn != isOn && !ring->wasOn) {
        for (i = 0; i < BLADE_LAST_NUM; i++) {
            sceVu0CopyVector(ring->lastFrom[i], from);
            sceVu0CopyVector(ring->lastTo[i], to);
        }
    }
    ring->wasOn = Side_IsBladeOn(side);
    if (Side_IsBladeOn(side)) {
        for (i = 0; i < BLADE_LAST_NUM - 1; i++) {
            sceVu0CopyVector(ring->lastFrom[i], ring->lastFrom[i + 1]);
            sceVu0CopyVector(ring->lastTo[i], ring->lastTo[i + 1]);
        }
        sceVu0CopyVector(ring->lastFrom[3], from);
        sceVu0CopyVector(ring->lastTo[3], to);
    }
    if (end == first || prev == first || prev2 == first || prev3 == first || prev4 == first) {
        if (Side_IsBladeOn(side)) {
            sceVu0CopyVector(ring->from[end], from);
            sceVu0CopyVector(ring->to[end], to);
            ADD_END(0x51)
        }
    } else if (Side_IsBladeOn(side)) {
        VuVec oldFrom;
        VuVec oldTo;
        VuVec move;

        sceVu0SubVector(move, ring->lastFrom[3], ring->lastFrom[2]);
        if (Blade_GetLength(move) <= 1.0f) {
            sceVu0CopyVector(ring->from[end], from);
            sceVu0CopyVector(ring->to[end], to);
            ADD_END(0x60)
        } else {
            sceVu0CopyVector(oldFrom, ring->from[prev]);
            sceVu0CopyVector(oldTo, ring->to[prev]);
            Blade_Curve(ring->from[prev], ring->lastFrom, 0.1f);
            Blade_Curve(ring->to[prev], ring->lastTo, 0.1f);
            ring->alpha[prev] = 0x4C;
            ADD_BETWEEN(0.2f, 0x4E)
            ADD_BETWEEN(0.3f, 0x50)
            ADD_BETWEEN(0.4f, 0x52)
            ADD_BETWEEN(0.5f, 0x54)
            ADD_BETWEEN(0.6f, 0x56)
            ADD_BETWEEN(0.7f, 0x58)
            ADD_BETWEEN(0.8f, 0x5A)
            ADD_BETWEEN(0.9f, 0x5C)
            sceVu0CopyVector(ring->from[end], oldFrom);
            sceVu0CopyVector(ring->to[end], oldTo);
            ADD_END(0x5E)
            sceVu0CopyVector(ring->from[end], from);
            sceVu0CopyVector(ring->to[end], to);
            ADD_END(0x60)
        }
    }
    ring->end = end;
    ring->first = first;
}

void BladeTrail_Update(EftTask *task) {
    VuMtx mtx;
    VuVec from;
    VuVec to;
    BladeWork *work = task->work;
    BladeRing *ring = &work->ring;
    VuVec blade[2] = {
        { 0.0f, 0.0f, -1.5f, 1.0f },
        { 0.0f, 0.0f, -10.5f, 1.0f },
    };
    s32 end = ring->end;
    s32 first = ring->first;
    s32 cur;
    s32 i;

    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        for (cur = first; cur != end; cur = (cur + 1) & BLADE_POINT_MASK) {
            if (ring->alpha[cur] > 0) {
                ring->alpha[cur] -= BLADE_FADE_STEP;
                if (ring->alpha[cur] <= 0) {
                    ring->alpha[cur] = 0;
                    ring->first = cur;
                }
            }
        }
        if (Side_IsBladeOn(ring->side)) {
            for (i = 0; i < BLADE_NUM; i++) {
                if (gBlade[i].chara == Side_GetCharaId(ring->side)) {
                    sceVu0CopyVector(blade[0], gBlade[i].from);
                    sceVu0CopyVector(blade[1], gBlade[i].to);
                }
            }
            Side_GetNodeMtx(ring->side, mtx, BLADE_NODE);
            sceVu0ApplyMatrix(from, mtx, blade[0]);
            sceVu0ApplyMatrix(to, mtx, blade[1]);
            BladeTrail_AddPoint(ring, from, to, ring->side);
        } else {
            ring->wasOn = 0;
        }
    }
}

#define SET_VTX(i) \
    packet->vtx[i].r = color[0]; \
    packet->vtx[i].g = color[1]; \
    packet->vtx[i].b = color[2]; \
    packet->vtx[i].a = (u32)(alpha[i] * rate); \
    packet->vtx[i].q = 1.0f;

#define SET_POS(i) \
    packet->vtx[i].x = screen[i][0]; \
    packet->vtx[i].y = screen[i][1]; \
    packet->vtx[i].z = screen[i][2]; \
    packet->vtx[i].f = 0xFF;

static __inline__ void Blade_SetAlpha(s32 *out, s32 a, s32 b, s32 c) {
    out[0] = a;
    out[1] = b;
    out[2] = c;
}

void BladeTrail_Draw(EftTask *task) {
    BladeWork *work = task->work;
    BladeRing *ring = &work->ring;
    VuVec st[3] = {
        { 0.0f, 0.0f, 0.0f, 1.0f },
        { 1.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f, 1.0f },
    };
    VuVec pos[3];
    IVec4 screen[3];
    VuVec stq[3];
    VuMtx mtx;
    s32 color[4];
    s32 alpha[3];
    s32 end = ring->end;
    s32 first = ring->first;
    s32 prev3 = (end + BLADE_POINT_NUM - 3) & BLADE_POINT_MASK;
    s32 prev2 = (end + BLADE_POINT_NUM - 2) & BLADE_POINT_MASK;
    s32 prev = (end + BLADE_POINT_NUM - 1) & BLADE_POINT_MASK;
    s32 prev4 = (end + BLADE_POINT_NUM - 4) & BLADE_POINT_MASK;
    Blade *blade;
    f32 rate;
    s32 cur;
    s32 next;
    s32 i;

    if (Side_IsHidden(ring->side)) {
        return;
    }
    if (end == first || prev == first || prev2 == first || prev3 == first || prev4 == first) {
        return;
    }
    Blade_CopyColor(color);
    blade = Blade_Get(ring->side);
    if (blade == NULL) {
        return;
    }
    color[0] = blade->color[0];
    color[1] = blade->color[1];
    color[2] = blade->color[2];
    color[3] = blade->color[3];
    rate = color[3] / 255.0f;
    cur = first;
    while (cur != end) {
        cur = (cur + 1) & BLADE_POINT_MASK;
        if (cur == prev) {
            break;
        }
        if (ring->alpha[cur] == 0) {
            continue;
        }
        for (i = 0; i < 2; i++) {
            BladePacket *packet;
            s32 layer;

            next = (cur + 1) & BLADE_POINT_MASK;
            if (i & 1) {
                sceVu0CopyVector(pos[0], ring->from[cur]);
                sceVu0CopyVector(pos[1], ring->to[cur]);
                sceVu0CopyVector(pos[2], ring->from[next]);
                st[0][0] = 1.0f;
                st[0][1] = 0.0f;
                st[1][0] = 0.0f;
                st[1][1] = 0.0f;
                st[2][0] = 1.0f;
                st[2][1] = 0.0f;
                Blade_SetAlpha(alpha, 0, ring->alpha[cur], 0);
            } else {
                sceVu0CopyVector(pos[0], ring->to[cur]);
                sceVu0CopyVector(pos[1], ring->from[next]);
                sceVu0CopyVector(pos[2], ring->to[next]);
                st[0][0] = 0.0f;
                st[0][1] = 0.0f;
                st[1][0] = 1.0f;
                st[1][1] = 0.0f;
                st[2][0] = 0.0f;
                st[2][1] = 0.0f;
                alpha[0] = ring->alpha[cur];
                alpha[2] = ring->alpha[next];
                alpha[1] = 0;
            }
            Mtx24_Get(mtx);
            Mtx_ProjectPointsStq(screen[0], stq, mtx, pos, st, 3);
            if (Blade_IsOff(screen[0])) {
                continue;
            }
            if (Blade_IsOff(screen[1])) {
                continue;
            }
            if (Blade_IsOff(screen[2])) {
                continue;
            }
            packet = (BladePacket *)gPacketCur;
            gPacketCur += sizeof(BladePacket);
            layer = blade->layer;
            packet->prim = 0x4B;
            packet->tag = PACKET_TAG(5);
            packet->gifTag = PACKET_GIF_FLAT_TRI;
            packet->gifRegs = PACKET_FLAT_TRI_REGS;
            SET_VTX(0)
            SET_VTX(1)
            SET_VTX(2)
            SET_POS(0)
            SET_POS(1)
            SET_POS(2)
            Packet_Add(packet, screen[0][2] >> 8, layer);
        }
    }
}

/* A curve through four points, `t` from 0 to 1 between the two in the middle. */
void Blade_Curve(f32 *out, VuVec *point, f32 t) {
    VuVec fromTurn;
    VuVec toTurn;
    VuVec a;
    VuVec b;
    f32 t2 = t * t;
    f32 t3 = t2 * t;

    sceVu0SubVector(a, point[1], point[0]);
    sceVu0SubVector(b, point[2], point[1]);
    sceVu0AddVector(fromTurn, a, b);
    sceVu0SubVector(toTurn, point[3], point[2]);
    sceVu0AddVector(toTurn, b, toTurn);
    sceVu0ScaleVector(fromTurn, fromTurn, 0.5f);
    sceVu0ScaleVector(toTurn, toTurn, 0.5f);
    sceVu0ScaleVector(a, point[1], 2.0f * t3 - 3.0f * t2 + 1.0f);
    sceVu0ScaleVector(fromTurn, fromTurn, t3 - 2.0f * t2 + t);
    sceVu0ScaleVector(toTurn, toTurn, t3 - t2);
    sceVu0AddVector(fromTurn, a, fromTurn);
    sceVu0AddVector(fromTurn, fromTurn, toTurn);
    sceVu0ScaleVector(a, point[2], -2.0f * t3 + 3.0f * t2);
    sceVu0AddVector(out, a, fromTurn);
}

f32 Blade_GetLength(f32 *vec) {
    register f32 length;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "vmul.xyz $vf1,$vf1,$vf1\n"
        "vaddy.x $vf1,$vf1,$vf1y\n"
        "vaddz.x $vf1,$vf1,$vf1z\n"
        ".word 0x4A2103BD\n" /* vsqrt $Q,$vf1x, with a bit set that the assembler leaves out */
        "vwaitq\n"
        "vaddq.x $vf1,$vf0,$Q\n"
        "qmfc2 $2,$vf1\n"
        "mtc1 $2,%0\n"
        ".set reorder\n"
        : "=f"(length)
        : "r"(vec)
        : "$2");
    return length;
}

BladeColor *Blade_GetColor(void) {
    if (gBladeMain == NULL) {
        return NULL;
    }
    return gBladeMain->color;
}

/* Returns the strength, 0 to 1. */
#ifdef NON_MATCHING
/* The original tests the pointer in $v0 and copies it to $a1 for the reads; here it is loaded into $a1. */
f32 Blade_CopyColor(s32 *out) {
    BladeColor *color;

    if (gBladeMain == NULL || (color = gBladeMain->color) == NULL) {
        out[0] = 240;
        out[1] = 240;
        out[2] = 240;
        out[3] = 128;
        return 1.0f;
    }
    out[0] = color->r;
    out[1] = color->g;
    out[2] = color->b;
    out[3] = color->a;
    return out[3] / 255.0f;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/blade_trail", Blade_CopyColor);
#endif

/* NULL: this fighter has none. */
Blade *Blade_Get(s32 side) {
    s32 i;

    for (i = 0; i < BLADE_NUM; i++) {
        if (gBlade[i].chara == Side_GetCharaId(side)) {
            return &gBlade[i];
        }
    }
    return NULL;
}

__inline__ s32 Blade_IsOff(s32 *pos) {
    if (pos[2] <= 0) {
        return 1;
    }
    if (pos[0] > SCREEN_MAX) {
        return 1;
    }
    if (pos[0] <= 0) {
        return 1;
    }
    if (pos[1] > SCREEN_MAX) {
        return 1;
    }
    if (pos[1] <= 0) {
        return 1;
    }
    return 0;
}
