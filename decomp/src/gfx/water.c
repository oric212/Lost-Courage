#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "gfx/water.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * What happens where something meets the water of a stage: splashes, the wake of a fighter who flies low, the trail of
 * a
 * technique. They are made of four kinds of parts: drops (pictures that face the camera), rings that lie on the
 * surface,
 * sheets (upright strips that fly outwards) and spirals (strips that turn around a fighter).
 */

#define PI 3.1415926f
#define GRAVITY 9.80665f
#define FRAME_TIME 0.033333332f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)
#define SCREEN_MAX 0xFFEF
#define FADE_TIME (0.1f * 30.0f) /* pictures */

#define SPLASH_NUM 10
#define TRAIL_NUM 15
#define DROP_NUM 60
#define RING_NUM 30
#define SHEET_NUM 30
#define SPIRAL_NUM 30

#define ALPHA_MAX 128.0f
#define STRIP_ALPHA_MAX 96.0f

/* States of a part. */
#define PART_WAITS 0x1
#define PART_MOVES 0x2
#define PART_FADES_IN 0x4
#define PART_FADES_OUT 0x8
#define PART_IS_ENDING 0x40
#define PART_IS_DONE 0x80
#define PART_GROWS 0x100 /* `alpha` rises; it is what cuts the picture off, not its strength */

typedef struct WaterDrop {
    VuVec pos;
    VuVec start;
    VuVec speed; /* 0x20 */
    f32 size;    /* 0x30 */
    f32 sizeSpeed;
    f32 sizeAccel;
    f32 angle;
    f32 angleSpeed; /* 0x40: not used */
    f32 alpha;
    f32 alphaSpeed;
    f32 gravity;
    f32 time; /* 0x50 */
    f32 timeStep;
    f32 delay;
    u8 color[3]; /* 0x5C */
    u8 tex;
    u8 layer; /* 0x60 */
    s32 flags;
    struct WaterDrop *prev;
    struct WaterDrop *next;
} WaterDrop; /* 0x70 */

typedef struct WaterRing {
    VuVec pos;
    f32 size; /* 0x10 */
    f32 sizeSpeed;
    f32 sizeAccel;
    f32 alpha;
    f32 alphaSpeed; /* 0x20 */
    f32 alphaEnd;
    f32 angle;
    f32 fadeTime;
    f32 delay;   /* 0x30 */
    u8 color[3]; /* 0x34 */
    u8 tex;
    u8 layer;
    s32 flags;
    struct WaterRing *prev; /* 0x40 */
    struct WaterRing *next;
} WaterRing; /* 0x50 */

typedef struct WaterSheet {
    VuVec pos;
    VuVec start;
    VuVec speed; /* 0x20 */
    VuVec dir;
    f32 tilt; /* 0x40: 0.0 upright, 1.0 flat */
    f32 tiltSpeed;
    f32 size;
    f32 sizeSpeed;
    f32 sizeAccel; /* 0x50 */
    f32 alpha;
    f32 alphaSpeed;
    f32 alphaEnd;
    f32 angle; /* 0x60 */
    f32 gravity;
    f32 height;
    f32 width;
    f32 time; /* 0x70 */
    f32 timeStep;
    f32 delay;
    u8 color[3]; /* 0x7C */
    u8 tex;
    u8 layer; /* 0x80 */
    s32 flags;
    struct WaterSheet *prev;
    struct WaterSheet *next;
} WaterSheet; /* 0x90 */

typedef struct WaterSpiral {
    VuVec pos;
    VuVec start;
    VuVec dir; /* 0x20 */
    VuVec speed;
    f32 radius; /* 0x40 */
    f32 tilt;
    f32 tiltSpeed;
    f32 size;
    f32 sizeSpeed; /* 0x50 */
    f32 sizeAccel;
    f32 alpha;
    f32 alphaSpeed;
    f32 alphaEnd; /* 0x60 */
    f32 turn;
    f32 turnSpeed;
    f32 turnAccel;
    f32 angle; /* 0x70 */
    f32 gravity;
    f32 height;
    f32 width;
    f32 time; /* 0x80 */
    f32 timeStep;
    f32 delay;
    u8 color[3]; /* 0x8C */
    u8 state;
    u8 isFading; /* 0x90 */
    u8 tex;
    u8 layer;
    u8 isUsed;
    u8 isVisible;
    struct WaterSpiral *prev; /* 0x98 */
    struct WaterSpiral *next;
} WaterSpiral; /* 0xA0 */

typedef struct WaterSplash {
    VuVec pos;
    s32 flags; /* 0x10 */
    WaterDrop *firstDrop;
    WaterDrop *lastDrop;
    WaterSheet *firstSheet;
    WaterSheet *lastSheet; /* 0x20 */
    WaterRing *firstRing;
    WaterRing *lastRing;
    struct WaterSplash *prev;
    struct WaterSplash *next; /* 0x30 */
} WaterSplash; /* 0x40 */

typedef struct WaterTrail {
    s32 flags;
    WaterDrop *firstDrop;
    WaterDrop *lastDrop;
    WaterSheet *firstSheet;
    WaterSheet *lastSheet; /* 0x10 */
    WaterRing *firstRing;
    WaterRing *lastRing;
    struct WaterTrail *prev;
    struct WaterTrail *next; /* 0x20 */
} WaterTrail; /* 0x24 */

typedef struct {
    s32 side;
    u32 count; /* pictures */
    u8 isOn;
} WaterWake; /* 0xC */

typedef struct {
    WaterWake *wake; /* one for each side */
    WaterSplash *splash;
    WaterTrail *trail;
    WaterDrop *drop;
    WaterRing *ring; /* 0x10 */
    WaterSheet *sheet;
    WaterSpiral *spiral;
    s32 splashNum;
    s32 trailNum; /* 0x20 */
    s32 splashFading;
    s32 trailFading;
    s32 dropNum;
    s32 ringNum; /* 0x30 */
    s32 sheetNum;
    s32 spiralNum;
    WaterSplash *firstSplash;
    WaterSplash *lastSplash; /* 0x40 */
    WaterTrail *firstTrail;
    WaterTrail *lastTrail;
    WaterRing *firstRing;
    WaterRing *lastRing; /* 0x50 */
    WaterDrop *firstDrop;
    WaterDrop *lastDrop;
    WaterSheet *firstSheet;
    WaterSheet *lastSheet; /* 0x60 */
    WaterSpiral *firstSpiral;
    WaterSpiral *lastSpiral;
    u8 beamWait[2]; /* 0x6C: pictures until the next splash of a side's beam */
    VuMtx facing;   /* 0x70 */
    TexSet tex;     /* 0xB0 */
} WaterWork; /* 0x2C0 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        f32 s;
        f32 t;
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } vtx[4]; /* 0x38 */
    u64 unused;
} PacketSprite; /* 0x80 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketStrip; /* 0x90 */

/* A place on the screen. As a structure, not an IVec4: that is what the original code shows. */
typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} IPos;

typedef struct {
    VuMtx mtx;
} WaterCamera;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter */
void Side_GetShakenPos(s32 side, f32 *pos);
void Side_GetMove(s32 side, f32 *move);
void Side_GetMoveDir(s32 side, f32 *dir);
f32 Side_GetGroundY(s32 side); /* guess: height of the fighter's feet */
s32 Side_IsUsingBlast(s32 side);
void Sound_PlayAt(f32 *pos, s32 id); /* a sound */
void Stage_GetWater(f32 *height);
s32 Stage_GetKind(void);
void Mtx24_Get(VuMtx mtx);
void func_00312F80(f32 *out, f32 *a, f32 *b, f32 rate);

extern WaterWork *gWater;
extern WaterCamera *gCamera;
extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void Water_LoadTexture(void);
void Water_Init(EftTask *task, void *param);
void Water_Term(EftTask *task);
void Water_Update(EftTask *task);
void Water_Draw(EftTask *task);
void WaterWake_Update(void);
WaterSplash *WaterSplash_Alloc(void);
s32 WaterSplash_IsEmpty(WaterSplash *splash);
void WaterSplash_Add(WaterSplash **first, WaterSplash **last, f32 *pos, s32 sheetNum, s32 smallSheetNum, s32 dropNum,
                     s32 slowDropNum, f32 scale);
void WaterSplash_UpdateAll(WaterSplash **first, WaterSplash **last);
s32 WaterSplash_Update(WaterSplash *splash);
void WaterSplash_Draw(WaterSplash *splash);
void WaterSplash_Fade(WaterSplash *splash);
WaterTrail *WaterTrail_Alloc(void);
s32 WaterTrail_IsEmpty(WaterTrail *trail);
void WaterTrail_Add(WaterTrail **first, WaterTrail **last, s32 side, Effect *effect);
void WaterTrail_UpdateAll(WaterTrail **first, WaterTrail **last);
s32 WaterTrail_Update(WaterTrail *trail);
void WaterTrail_Draw(WaterTrail *trail);
void WaterTrail_Fade(WaterTrail *trail);
WaterDrop *WaterDrop_Alloc(void);
void WaterDrop_Add(WaterDrop **first, WaterDrop **last, f32 *pos, f32 dirAngle, f32 pitch, f32 speed, f32 angle,
                   f32 angleSpeed, f32 size, f32 sizeSpeed, f32 sizeAccel, u8 r, u8 g, u8 b, u8 tex, u8 layer,
                   f32 gravity,
                   f32 life, f32 delay, s32 flags);
void WaterDrop_UpdateAll(WaterDrop **first, WaterDrop **last);
s32 WaterDrop_Update(WaterDrop *drop);
void WaterDrop_Draw(WaterDrop *first, f32 *offset);
void WaterDrop_Fade(WaterDrop *drop);
WaterRing *WaterRing_Alloc(void);
void WaterRing_Add(WaterRing **first, WaterRing **last, f32 *pos, f32 angle, f32 size, f32 sizeSpeed, f32 sizeAccel,
                   f32 alpha, f32 life, f32 delay, u8 r, u8 g, u8 b, u8 tex, u8 layer, s32 flags);
void WaterRing_UpdateAll(WaterRing **first, WaterRing **last);
s32 WaterRing_Update(WaterRing *ring);
void WaterRing_Draw(WaterRing *first);
void WaterRing_Fade(WaterRing *ring);
WaterSheet *WaterSheet_Alloc(void);
void WaterSheet_Add(WaterSheet **first, WaterSheet **last, f32 *pos, f32 dist, f32 up, f32 dirAngle, f32 pitch,
                    f32 angle,
                    f32 tilt, f32 tiltEnd, f32 speed, u8 r, u8 g, u8 b, u8 tex, u8 layer, f32 size, f32 sizeSpeed,
                    f32 sizeAccel, f32 gravity, f32 height, f32 width, f32 life, f32 delay, s32 flags);
void WaterSheet_UpdateAll(WaterSheet **first, WaterSheet **last);
s32 WaterSheet_Update(WaterSheet *sheet);
void WaterSheet_Draw(WaterSheet *first, f32 *offset);
void WaterSheet_Fade(WaterSheet *sheet);
WaterSpiral *WaterSpiral_Alloc(void);
void WaterSpiral_Add(WaterSpiral **first, WaterSpiral **last, f32 *pos, f32 radius, f32 up, f32 turn, f32 turnSpeed,
                     f32 turnAccel, f32 pitch, f32 angle, f32 tilt, u8 r, u8 g, u8 b, u8 tex, u8 layer, f32 tiltEnd,
                     f32 speed, f32 size, f32 sizeSpeed, f32 sizeAccel, f32 gravity, f32 height, f32 width, f32 life,
                     f32 delay);
void WaterSpiral_UpdateAll(WaterSpiral **first, WaterSpiral **last);
s32 WaterSpiral_Update(WaterSpiral *spiral);
void WaterSpiral_Draw(WaterSpiral *first);
void Water_Project(s32 *out, VuMtx mtx, f32 *in);
s32 Water_IsOnScreen(s32 *pos, s32 margin);
f32 Water_GetLength(f32 *vec);
void Water_DrawSprite(f32 *pos, VuMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, u8 alphaRef, TexEntry *tex,
                      u8 layer);
void Water_DrawRing(f32 *pos, VuMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, TexEntry *tex, u8 layer);
void Water_DrawStrip(f32 *pos, VuMtx mtx, VuMtx view, f32 angle, f32 size, f32 top, f32 bottom, f32 width, u8 r, u8 g,
                     u8 b, u8 a, u8 alphaRef, TexEntry *tex, u8 layer);
void Water_BindTexture(s32 arg0, s32 arg1);
void Water_DrawClipped(ClipVtx *poly, s32 layer, u64 tex0);
u8 Water_GetBeamWait(s32 id);
void Water_MakeFacing(VuMtx out, f32 *dir, f32 *pos);
void Water_GetCrossing(f32 *out, f32 *a, f32 *b);
s32 Water_IsCameraBelow(void);
s32 Water_IsOffScreen(s32 *pos);
void Water_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                   s32 layer, s32 z, u64 tex0);

EftClass gWaterClass = { Water_Update, Water_Init, Water_Term, Water_LoadTexture, NULL, Water_Draw };

s32 Water_GetHeight(f32 *height) {
    Stage_GetWater(height);
    return 1;
}

s32 Water_SetWake(s32 side, u8 isOn) {
    WaterWake *wake;

    if (gWater == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 0;
    }
    wake = &gWater->wake[side];
    switch (isOn) {
        case 0:
            if (!wake->isOn) {
                wake->side = side;
                wake->isOn = 1;
                wake->count = 0;
            }
            break;
        case 1:
            if (wake->isOn) {
                wake->count = 0;
                wake->isOn = 0;
            }
            break;
    }
    return 1;
}

s32 Water_AddTrail(s32 side, Effect *effect) {
    if (gWater == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 0;
    }
    WaterTrail_Add(&gWater->firstTrail, &gWater->lastTrail, side, effect);
    return 1;
}

s32 Water_AddSplash(s32 side, f32 *pos, f32 speed, u8 kind) {
    VuVec place;
    f32 height;
    f32 power;

    if (gWater == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 0;
    }
    sceVu0CopyVector(place, pos);
    if (Water_GetHeight(&height)) {
        place[1] = height + -1.0f;
    }
    power = sqrtf(speed) * 0.33f;
    switch (kind) {
        case 0:
            WaterSplash_Add(&gWater->firstSplash, &gWater->lastSplash, place, 7, 4, 3, 2,
                            Side_GetHeight(side) * 0.05f * power);
            break;
        case 1:
            WaterSplash_Add(&gWater->firstSplash, &gWater->lastSplash, place, 4, 3, 2, 2,
                            Side_GetHeight(side) * 0.05f * power * 0.8f);
            break;
        case 2:
            WaterSplash_Add(&gWater->firstSplash, &gWater->lastSplash, place, 7, 4, 3, 2,
                            Side_GetHeight(side) * 0.05f * power * 1.2f);
            break;
    }
    return 1;
}

s32 Water_AddPlainSplash(f32 *pos, f32 scale) {
    VuVec place;
    f32 height;

    if (gWater == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 0;
    }
    sceVu0CopyVector(place, pos);
    if (Water_GetHeight(&height)) {
        place[1] = height + -1.0f;
    }
    WaterSplash_Add(&gWater->firstSplash, &gWater->lastSplash, place, 7, 4, 3, 2, scale);
    return 1;
}

/* A fighter under water sends water up all around. */
s32 Water_AddBurst(s32 side, s32 num, f32 delay) {
    f32 size;
    f32 radius;
    f32 speed;
    f32 gravity;
    f32 sizeSpeed;
    f32 life;
    f32 pitch;
    f32 turnSpeed;
    VuVec pos;
    f32 height = 0.0f;
    f32 surface;
    f32 up;
    f32 step;
    f32 base;
    s32 i;

    if (gWater == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 0;
    }
    Water_GetHeight(&height);
    if (Side_GetGroundY(side) < height) {
        return 0;
    }
    Side_GetShakenPos(side, pos);
    if (Water_GetHeight(&surface)) {
        pos[1] = surface + -1.0f;
    }
    up = Side_GetHeight(side) * 0.05f * 7.0f;
    step = 360.0f / num;
    base = RAND_FLOAT() * 360.0f;
    for (i = 0; i < num; i++) {
        size = RAND_FLOAT() * 1.5f + 1.0f;
        radius = 10.0f;
        speed = 25.0f;
        gravity = 2.4f;
        sizeSpeed = RAND_FLOAT() * 1.2f + 2.8f;
        life = RAND_FLOAT() * 0.25f + 0.4f;
        pitch = RAND_FLOAT() * 10.0f + 50.0f;
        turnSpeed = RAND_FLOAT() * 5.0f + 14.0f;

        radius = Side_GetHeight(side) * 0.05f * radius;
        speed = Side_GetHeight(side) * 0.05f * speed;
        sizeSpeed *= Side_GetHeight(side) * 0.05f;
        gravity = Side_GetHeight(side) * 0.05f * gravity;
        WaterSpiral_Add(&gWater->firstSpiral, &gWater->lastSpiral, pos, radius, up, base + step * i, turnSpeed, -7.0f,
                        pitch, RAND_FLOAT() * 360.0f, 0.9f, 0x8C, 0x8C, 0x8C, 3, 0, 0.75f, speed, size, sizeSpeed,
                        -5.0f,
                        gravity, 1.0f, 1.5f, life, delay);
    }
    size = Side_GetHeight(side) * 0.05f * 0.0f;
    WaterRing_Add(&gWater->firstRing, &gWater->lastRing, pos, 0.0f, size, Side_GetHeight(side) * 0.05f * 8.0f, -24.0f,
                  112.0f, 1.2f, delay, 0xFF, 0xFF, 0xFF, 2, 0, 0xD);
    step = 180.0f;
    base = RAND_FLOAT() * 360.0f;
    for (i = 0; i < 2; i++) {
        speed = RAND_FLOAT() * 10.0f + 35.0f;
        gravity = 4.8f;
        size = RAND_FLOAT() * 2.0f + 1.0f;
        sizeSpeed = RAND_FLOAT() * 2.5f + 4.5f;
        life = RAND_FLOAT() * 0.3f + 0.6f;
        pitch = RAND_FLOAT() * 10.0f + 30.0f;

        Side_GetHeight(side);
        speed *= Side_GetHeight(side) * 0.05f;
        sizeSpeed *= Side_GetHeight(side) * 0.05f;
        gravity = Side_GetHeight(side) * 0.05f * gravity;
        WaterDrop_Add(&gWater->firstDrop, &gWater->lastDrop, pos, base + step * i, pitch, speed, RAND_FLOAT() * 360.0f,
                      0.0f, size, sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 1, 0, gravity, life, delay, 9);
    }
    step = 180.0f;
    base = RAND_FLOAT() * 360.0f;
    for (i = 0; i < 2; i++) {
        speed = RAND_FLOAT() * 10.0f + 30.0f;
        gravity = 4.8f;
        size = RAND_FLOAT() * 2.0f + 2.0f;
        sizeSpeed = RAND_FLOAT() * 3.0f + 5.0f;
        life = RAND_FLOAT() * 0.3f + 0.7f;
        pitch = RAND_FLOAT() * 10.0f + 40.0f;

        Side_GetHeight(side);
        speed *= Side_GetHeight(side) * 0.05f;
        sizeSpeed *= Side_GetHeight(side) * 0.05f;
        gravity = Side_GetHeight(side) * 0.05f * gravity;
        WaterDrop_Add(&gWater->firstDrop, &gWater->lastDrop, pos, base + step * i, pitch, speed, RAND_FLOAT() * 360.0f,
                      0.0f, size, sizeSpeed, -5.0f, 0x8C, 0x8C, 0x8C, 4, 0, gravity, life, delay, 0x105);
    }
    return 1;
}

#define PARAM_IS_BEAM(param) \
    ((param)->kind == 3 || (param)->id == 0x10E || (param)->id == 0x10F || (param)->id == 0x110 || (param)->id == \
    0x111 || \
     (param)->id == 0x154 || (param)->id == 0x155)

/* A blast or technique goes into the water, comes out of it, or flies just above. */
void Water_CheckEffect(Effect *effect) {
    VuVec pos;
    VuVec prev;
    VuVec dir;
    VuVec cross;
    f32 height = 0.0f;
    f32 dist;
    f32 speed;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gWater == NULL) {
        return;
    }
    if (effect->flags & 8) {
        return;
    }
    if (effect->task->hit & 4) {
        return;
    }
    if (effect->task->hit & 0x400) {
        return;
    }
    Water_GetHeight(&height);
    if (!BtlScene_IsWholeScreen() && Stage_GetKind() == 12) {
        height += 5.0f;
    }
    sceVu0CopyVector(pos, effect->pos);
    sceVu0CopyVector(prev, effect->prevPos);
    if (effect->task->hit & 1) {
        sceVu0SubVector(dir, prev, pos);
        sceVu0Normalize(dir, dir);
        dir[0] *= effect->hit.unk8;
        dir[1] *= effect->hit.unk8;
        dir[2] *= effect->hit.unk8;
        dir[3] = 1.0f;
        sceVu0AddVector(prev, effect->task->pos, dir);
        sceVu0CopyVector(pos, effect->task->pos);
        effect->task->hit |= 0x400;
    }
    dist = pos[1] - prev[1];
    if (dist > 20.0f) {
        dist = 20.0f;
    }
    speed = dist * 0.8f + (RAND_FLOAT() * 3.0f - 1.5f);
    if (pos[1] >= height && prev[1] <= height) {
        Water_GetCrossing(cross, pos, prev);
        if (effect->type == 0) {
            Water_AddSplash(effect->side, cross, speed, 1);
            Sound_PlayAt(cross, 0x3C);
        } else if (effect->data != NULL) {
            if (!PARAM_IS_BEAM(effect->data->param)) {
                Water_AddSplash(effect->side, cross, dist, 2);
            } else {
                u8 *wait = (effect->side == 0) ? &gWater->beamWait[0] : &gWater->beamWait[1];

                if (*wait != 0) {
                    (*wait)--;
                } else {
                    Water_AddSplash(effect->side, cross, dist, 2);
                    *wait = Water_GetBeamWait(effect->data->param->id);
                }
            }
        }
    } else if (pos[1] <= height && prev[1] >= height) {
        Water_GetCrossing(cross, pos, prev);
        if (effect->type == 0) {
            Water_AddSplash(effect->side, cross, speed, 1);
            Sound_PlayAt(cross, 0x3D);
        } else if (effect->data != NULL) {
            if (!PARAM_IS_BEAM(effect->data->param)) {
                Water_AddSplash(effect->side, cross, dist, 2);
            } else {
                u8 *wait = (effect->side == 0) ? &gWater->beamWait[0] : &gWater->beamWait[1];

                if (*wait != 0) {
                    (*wait)--;
                } else {
                    Water_AddSplash(effect->side, cross, dist, 2);
                    *wait = Water_GetBeamWait(effect->data->param->id);
                }
            }
        }
    } else if (effect->type != 0) {
        if (Stage_GetKind() == 10) {
            if (pos[1] > height && pos[1] < height + 12.0f) {
                Water_AddTrail(effect->side, effect);
            }
        } else {
            if (pos[1] > height - 6.0f && pos[1] < height + 12.0f) {
                Water_AddTrail(effect->side, effect);
            }
        }
    }
}

#define ALLOC(field, size) \
    if (gWater->field == NULL) { \
        gWater->field = EftHeap_Alloc(EftHeap_GetCur(), size); \
        memset(gWater->field, 0, size); \
    }

void Water_Init(EftTask *task, void *param) {
    u32 *file;

    if (gWater == NULL) {
        gWater = EftHeap_Alloc(EftHeap_GetCur(), sizeof(WaterWork));
        memset(gWater, 0, sizeof(WaterWork));
    }
    ALLOC(wake, 2 * sizeof(WaterWake))
    ALLOC(splash, SPLASH_NUM * sizeof(WaterSplash))
    ALLOC(trail, TRAIL_NUM * sizeof(WaterTrail))
    ALLOC(drop, DROP_NUM * sizeof(WaterDrop))
    ALLOC(ring, RING_NUM * sizeof(WaterRing))
    ALLOC(sheet, SHEET_NUM * sizeof(WaterSheet))
    ALLOC(spiral, SPIRAL_NUM * sizeof(WaterSpiral))
    file = gBattle->unk4;
    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    }
    if (file[0x13] != file[0x12]) {
        TexSet_Read(&gWater->tex, file + (file[0x12] >> 2));
    } else {
        EftTask_End(task);
    }
}

#define FREE(field) \
    if (gWater->field != NULL) { \
        EftHeap_Free(EftHeap_GetCur(), gWater->field); \
        gWater->field = NULL; \
    }

void Water_Term(EftTask *task) {
    FREE(spiral)
    FREE(sheet)
    FREE(ring)
    FREE(drop)
    FREE(splash)
    FREE(trail)
    FREE(wake)
    if (gWater != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gWater);
        gWater = NULL;
    }
}

void Water_Update(EftTask *task) {
    if (Side_IsUsingBlast(0) == 0) {
        gWater->beamWait[0] = 0;
    }
    if (Side_IsUsingBlast(1) == 0) {
        gWater->beamWait[1] = 0;
    }
    WaterWake_Update();
    WaterSplash_UpdateAll(&gWater->firstSplash, &gWater->lastSplash);
    WaterTrail_UpdateAll(&gWater->firstTrail, &gWater->lastTrail);
    WaterDrop_UpdateAll(&gWater->firstDrop, &gWater->lastDrop);
    WaterRing_UpdateAll(&gWater->firstRing, &gWater->lastRing);
    WaterSheet_UpdateAll(&gWater->firstSheet, &gWater->lastSheet);
    WaterSpiral_UpdateAll(&gWater->firstSpiral, &gWater->lastSpiral);
}

void Water_LoadTexture(void) {
    Water_BindTexture(1, 0);
}

void Water_Draw(EftTask *task) {
    VuMtx mtx;

    if (!StageEft_IsVisible()) {
        return;
    }
    Mtx24_Get(mtx);
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(mtx);
    Mtx_InverseRT(gWater->facing, gCamera->mtx);
    gWater->facing[3][0] = gWater->facing[3][1] = gWater->facing[3][2] = 0.0f;
    WaterSplash_Draw(gWater->firstSplash);
    WaterTrail_Draw(gWater->firstTrail);
    WaterRing_Draw(gWater->firstRing);
    WaterSheet_Draw(gWater->firstSheet, gVecZeroPoint);
    WaterDrop_Draw(gWater->firstDrop, gVecZeroPoint);
    WaterSpiral_Draw(gWater->firstSpiral);
    Vu0Cur_Pop();
}

#define WAKE_SCALE() (Side_GetHeight(wake->side) * 0.05f * power)

void WaterWake_Update(void) {
    f32 size;
    f32 speed;
    f32 gravity;
    f32 sizeSpeed;
    f32 life;
    f32 pitch;
    VuVec pos;
    VuVec dir;
    VuVec move;
    f32 height;
    f32 angle;
    f32 up;
    f32 power;
    WaterWake *wake;
    f32 dist;
    f32 spread;
    s32 i;
    s32 j;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    wake = gWater->wake;
    for (i = 0; i < 2; i++, wake++) {
        if (!wake->isOn) {
            continue;
        }
        Side_GetShakenPos(wake->side, pos);
        if (Water_GetHeight(&height)) {
            pos[1] = height + -1.0f;
        }
        Side_GetMoveDir(wake->side, dir);
        Side_GetMove(wake->side, move);
        move[1] = 0.0f;
        power = sqrtf(Water_GetLength(move)) * 0.26f;
        if (power < 0.9f) {
            power *= 0.65f;
        }
        angle = atan2f(dir[0], dir[2]) * 180.0f / PI;
        up = WAKE_SCALE() * 7.0f;
        if (!(wake->count & 1)) {
            for (j = 0; j < 2; j++) {
                dist = 0.0f;
                size = RAND_FLOAT() * 3.0f + 1.0f;
                speed = 40.0f;
                gravity = 6.4f;
                sizeSpeed = RAND_FLOAT() * 3.0f + 5.0f;
                life = RAND_FLOAT() * 0.2f + 0.3f;
                pitch = RAND_FLOAT() * 10.0f + 50.0f;

                speed = WAKE_SCALE() * speed;
                sizeSpeed *= WAKE_SCALE();
                gravity = WAKE_SCALE() * gravity;
                WaterSheet_Add(&gWater->firstSheet, &gWater->lastSheet, pos, dist, up, angle - 60.0f + j * 120.0f,
                               pitch,
                               RAND_FLOAT() * 360.0f, 0.8f, 0.6f, speed, 0x8C, 0x8C, 0x8C, 3, 0, size, sizeSpeed, -5.0f,
                               gravity, 1.0f, 1.5f, life, 0.0f, 0x102);
            }
        } else {
            f32 dirAngle;

            spread = 3.0f;
            dist = 0.0f;
            size = RAND_FLOAT() * spread + 1.0f;
            speed = 40.0f;
            gravity = 6.4f;
            sizeSpeed = RAND_FLOAT() * spread + 5.0f;
            life = RAND_FLOAT() * 0.2f + 0.3f;
            pitch = RAND_FLOAT() * 10.0f + 50.0f;

            speed = WAKE_SCALE() * speed;
            sizeSpeed *= WAKE_SCALE();
            gravity = WAKE_SCALE() * gravity;
            dirAngle = angle - 60.0f + rand() % 2 * 120.0f;
            WaterSheet_Add(&gWater->firstSheet, &gWater->lastSheet, pos, dist, up, dirAngle, pitch,
                           RAND_FLOAT() * 360.0f,
                           0.8f, 0.5f, speed, 0x8C, 0x8C, 0x8C, 3, 0, size, sizeSpeed, -5.0f, gravity, 1.0f, 1.5f, life,
                           0.0f, 0x102);
        }
        if (!(wake->count & 1)) {
            f32 dirAngle;

            speed = 90.0f;
            spread = 30.0f;
            gravity = 9.0f;
            sizeSpeed = RAND_FLOAT() * 3.5f + 6.5f;
            life = RAND_FLOAT() * 0.2f + 0.4f;
            pitch = RAND_FLOAT() * 10.0f + 60.0f;

            speed = WAKE_SCALE() * speed;
            size = WAKE_SCALE() * 2.0f;
            sizeSpeed *= WAKE_SCALE();
            gravity = WAKE_SCALE() * gravity;
            dirAngle = angle - spread + rand() % 2 * 60.0f;
            WaterDrop_Add(&gWater->firstDrop, &gWater->lastDrop, pos, dirAngle, pitch, speed, RAND_FLOAT() * 360.0f,
                          0.0f, size, sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 4, 0, gravity, life, 0.0f, 0x106);
            speed = 55.0f;
            gravity = 3.5f;
            sizeSpeed = RAND_FLOAT() * 3.5f + 6.5f;
            life = RAND_FLOAT() * 0.3f + 0.6f;
            pitch = RAND_FLOAT() * 10.0f + 70.0f;

            speed = WAKE_SCALE() * speed;
            size = WAKE_SCALE() * 2.0f;
            sizeSpeed *= WAKE_SCALE();
            gravity = WAKE_SCALE() * gravity;
            WaterDrop_Add(&gWater->firstDrop, &gWater->lastDrop, pos, angle, pitch, speed, RAND_FLOAT() * 360.0f, 0.0f,
                          size, sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 1, 0, gravity, life, 0.0f, 0xA);
        }
        if (wake->count % 3 == 0) {
            size = WAKE_SCALE() * 0.0f;

            WaterRing_Add(&gWater->firstRing, &gWater->lastRing, pos, 0.0f, size, WAKE_SCALE() * 10.0f, -24.0f, 112.0f,
                          0.6f, 0.1f, 0xFF, 0xFF, 0xFF, 2, 0, 0xD);
        }
        wake->count++;
    }
}

WaterSplash *WaterSplash_Alloc(void) {
    WaterSplash *splash = gWater->splash;
    s32 i;

    for (i = 0; i < SPLASH_NUM; i++, splash++) {
        if (splash->flags == 0) {
            memset(splash, 0, sizeof(WaterSplash));
            return splash;
        }
    }
    return NULL;
}

s32 WaterSplash_IsEmpty(WaterSplash *splash) {
    if (splash->firstDrop != NULL) {
        return 0;
    }
    if (splash->firstSheet != NULL) {
        return 0;
    }
    return splash->firstRing == NULL;
}

/* Puts a new part at the end of a list. */
#define LIST_ADD(node) \
    if (*first == NULL) { \
        *first = node; \
        node->prev = NULL; \
        node->next = NULL; \
    } else { \
        node->prev = *last; \
        node->next = NULL; \
    } \
    if (*last != NULL) { \
        (*last)->next = node; \
    } \
    *last = node;

#define LIST_REMOVE(node) \
    if (node->prev == NULL) { \
        *first = node->next; \
    } else { \
        node->prev->next = node->next; \
    } \
    if (node->next == NULL) { \
        *last = node->prev; \
    } else { \
        node->next->prev = node->prev; \
    }

void WaterSplash_Add(WaterSplash **first, WaterSplash **last, f32 *pos, s32 sheetNum, s32 smallSheetNum, s32 dropNum,
                     s32 slowDropNum, f32 scale) {
    f32 speed;
    f32 gravity;
    f32 sizeSpeed;
    f32 life;
    f32 size;
    f32 pitch;
    WaterSplash *splash = WaterSplash_Alloc();
    f32 up;
    f32 dist;
    f32 base;
    f32 step;
    f32 high;
    s32 i;

    if (splash == NULL) {
        return;
    }
    LIST_ADD(splash)
    sceVu0CopyVector(splash->pos, pos);
    splash->flags = PART_MOVES;
    gWater->splashNum++;
    up = scale * 7.0f;
    base = RAND_FLOAT() * 360.0f;
    step = 360.0f / sheetNum;
    high = RAND_FLOAT() * 0.2f;
    for (i = 0; i < sheetNum; i++) {
        dist = 0.0f;
        speed = 40.0f;
        gravity = 6.4f;
        sizeSpeed = RAND_FLOAT() * 2.4f + 5.6f;
        life = RAND_FLOAT() * 0.4f + 0.5f;
        pitch = RAND_FLOAT() * 12.5f + 62.5f;
        speed = scale * speed;
        sizeSpeed *= scale;
        gravity = scale * gravity;

        WaterSheet_Add(&splash->firstSheet, &splash->lastSheet, gVecZeroPoint, dist, up, base + step * i, pitch,
                       0.0f, 0.8f, 0.65f, speed, 0x8C, 0x8C, 0x8C, 3, 0, 0.0f,
                       sizeSpeed, -5.0f, gravity, high + 1.0f, 1.2f, life, 0.0f, 0x102);
    }
    base = RAND_FLOAT() * 360.0f;
    step = 360.0f / smallSheetNum;
    for (i = 0; i < smallSheetNum; i++) {
        dist = 2.0f;
        speed = 40.0f;
        gravity = 6.4f;
        sizeSpeed = RAND_FLOAT() * 4.0f + 6.0f;
        life = RAND_FLOAT() * 0.4f + 0.8f;
        pitch = RAND_FLOAT() * 12.5f + 72.5f;
        speed = scale * speed;
        sizeSpeed *= scale;
        gravity = scale * gravity;

        WaterSheet_Add(&splash->firstSheet, &splash->lastSheet, gVecZeroPoint, dist, up, base + step * i, pitch,
                       0.0f, 0.9f, 0.75f, speed, 0x8C, 0x8C, 0x8C, 3, 0, 0.0f,
                       sizeSpeed, -5.0f, gravity, high + 1.2f, 0.7f, life, 0.1f, 0x101);
    }
    base = RAND_FLOAT() * 360.0f;
    step = 360.0f / dropNum;
    for (i = 0; i < dropNum; i++) {
        size = 2.0f;
        gravity = 11.0f;
        speed = RAND_FLOAT() * 40.0f + 110.0f;
        sizeSpeed = RAND_FLOAT() * 4.0f + 8.0f;
        life = RAND_FLOAT() * 0.5f + 0.9f;
        pitch = RAND_FLOAT() * 10.0f + 72.0f;
        speed *= scale;
        size = scale * size;
        sizeSpeed *= scale;
        gravity = scale * gravity;

        WaterDrop_Add(&splash->firstDrop, &splash->lastDrop, gVecZeroPoint, base + step * i, pitch, speed,
                      RAND_FLOAT() * 360.0f, 0.0f, size, sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 4, 0, gravity, life, 0.0f,
                      0x106);
    }
    base = RAND_FLOAT() * 360.0f;
    step = 360.0f / slowDropNum;
    for (i = 0; i < slowDropNum; i++) {
        size = 2.0f;
        speed = 55.0f;
        gravity = 3.5f;
        sizeSpeed = RAND_FLOAT() * 4.0f + 8.0f;
        life = RAND_FLOAT() * 0.6f + 1.4f;
        pitch = RAND_FLOAT() * 10.0f + 75.0f;
        speed = scale * speed;
        size = scale * size;
        sizeSpeed *= scale;
        gravity = scale * gravity;

        WaterDrop_Add(&splash->firstDrop, &splash->lastDrop, gVecZeroPoint, base + step * i, pitch, speed,
                      RAND_FLOAT() * 360.0f, 0.0f, size, sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 1, 0, gravity, life, 0.0f,
                      0xA);
    }
    size = scale * 5.0f;
    sizeSpeed = scale * 12.0f;
    WaterRing_Add(&splash->firstRing, &splash->lastRing, pos, 0.0f, size, sizeSpeed, -4.0f, 96.0f, 1.4f, 0.0f,
                  0x80, 0x80, 0x80, 0, 0, 0xE);
    size = scale * 8.0f;
    sizeSpeed = scale * 6.0f;
    WaterRing_Add(&splash->firstRing, &splash->lastRing, pos, 0.0f, size, sizeSpeed, -24.0f, 112.0f, 1.5f, 0.0f,
                  0xFF, 0xFF, 0xFF, 2, 0, 0xE);
    size = scale * 10.0f;
    sizeSpeed = scale * 4.0f;
    WaterRing_Add(&splash->firstRing, &splash->lastRing, pos, 0.0f, size, sizeSpeed, -24.0f, 96.0f, 1.2f, 0.9f,
                  0xFF, 0xFF, 0xFF, 2, 0, 0xD);
    size = scale * 10.0f;
    sizeSpeed = scale * 4.0f;
    WaterRing_Add(&splash->firstRing, &splash->lastRing, pos, 0.0f, size, sizeSpeed, -24.0f, 88.0f, 1.2f, 0.5f,
                  0xFF, 0xFF, 0xFF, 2, 0, 0xD);
}

void WaterSplash_UpdateAll(WaterSplash **first, WaterSplash **last) {
    WaterSplash *splash;
    WaterSplash *cur;

    if (gWater->splashNum == 0) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    splash = *first;
    gWater->splashFading = 0;
    while (splash != NULL) {
        s32 isDone;

        cur = splash;
        isDone = WaterSplash_Update(splash);
        splash = splash->next;
        if (isDone) {
            cur->flags = 0;
            LIST_REMOVE(cur)
            cur->prev = NULL;
            cur->next = NULL;
            gWater->splashNum--;
        }
    }
}

s32 WaterSplash_Update(WaterSplash *splash) {
    WaterDrop_UpdateAll(&splash->firstDrop, &splash->lastDrop);
    WaterSheet_UpdateAll(&splash->firstSheet, &splash->lastSheet);
    WaterRing_UpdateAll(&splash->firstRing, &splash->lastRing);
    return WaterSplash_IsEmpty(splash) != 0;
}

void WaterSplash_Draw(WaterSplash *splash) {
    VuVec pos;
    f32 height;

    for (; splash != NULL; splash = splash->next) {
        sceVu0CopyVector(pos, splash->pos);
        if (Water_GetHeight(&height)) {
            pos[1] = height + -1.0f;
        }
        WaterDrop_Draw(splash->firstDrop, splash->pos);
        WaterSheet_Draw(splash->firstSheet, splash->pos);
        WaterRing_Draw(splash->firstRing);
    }
}

void WaterSplash_Fade(WaterSplash *splash) {
    if (!(splash->flags & PART_IS_ENDING)) {
        WaterDrop_Fade(splash->firstDrop);
        WaterRing_Fade(splash->firstRing);
        WaterSheet_Fade(splash->firstSheet);
        splash->flags |= PART_IS_ENDING;
    }
}

WaterTrail *WaterTrail_Alloc(void) {
    WaterTrail *trail = gWater->trail;
    s32 i;

    for (i = 0; i < TRAIL_NUM; i++, trail++) {
        if (trail->flags == 0) {
            memset(trail, 0, sizeof(WaterTrail));
            return trail;
        }
    }
    return NULL;
}

s32 WaterTrail_IsEmpty(WaterTrail *trail) {
    if (trail->firstDrop != NULL) {
        return 0;
    }
    if (trail->firstSheet != NULL) {
        return 0;
    }
    return trail->firstRing == NULL;
}

#define TRAIL_SCALE() (Side_GetHeight(side) * 0.05f * power)

void WaterTrail_Add(WaterTrail **first, WaterTrail **last, s32 side, Effect *effect) {
    f32 size;
    f32 speed;
    f32 gravity;
    f32 sizeSpeed;
    f32 life;
    f32 pitch;
    f32 dirAngle;
    VuVec pos;
    VuVec dir;
    VuVec move;
    f32 height;
    f32 angle;
    f32 up;
    f32 power;
    WaterTrail *trail = WaterTrail_Alloc();
    f32 dist;
    s32 i;

    if (trail == NULL) {
        return;
    }
    LIST_ADD(trail)
    trail->flags = PART_MOVES;
    gWater->trailNum++;
    sceVu0CopyVector(pos, effect->pos);
    if (Water_GetHeight(&height)) {
        pos[1] = height + -1.0f;
    }
    sceVu0SubVector(move, effect->pos, effect->prevPos);
    sceVu0Normalize(dir, move);
    move[1] = 0.0f;
    power = sqrtf(Water_GetLength(move)) * 0.26f;
    if (power < 0.9f) {
        power *= 0.65f;
    }
    angle = atan2f(dir[0], dir[2]) * 180.0f / PI;
    up = TRAIL_SCALE() * 7.0f;
    for (i = 0; i < 2; i++) {
        dist = 0.0f;
        size = RAND_FLOAT() * 3.0f + 1.0f;
        speed = 40.0f;
        gravity = 6.4f;
        sizeSpeed = RAND_FLOAT() * 3.0f + 5.0f;
        life = RAND_FLOAT() * 0.2f + 0.3f;
        pitch = RAND_FLOAT() * 10.0f + 50.0f;

        speed = TRAIL_SCALE() * speed;
        sizeSpeed *= TRAIL_SCALE();
        gravity = TRAIL_SCALE() * gravity;
        WaterSheet_Add(&trail->firstSheet, &trail->lastSheet, pos, dist, up, angle - 60.0f + i * 120.0f, pitch,
                       RAND_FLOAT() * 360.0f, 0.8f, 0.6f, speed, 0x8C, 0x8C, 0x8C, 3, 0, size, sizeSpeed, -5.0f,
                       gravity,
                       1.0f, 1.5f, life, 0.0f, 0x102);
    }
    speed = 90.0f;
    gravity = 9.0f;
    sizeSpeed = RAND_FLOAT() * 3.5f + 6.5f;
    life = RAND_FLOAT() * 0.2f + 0.4f;
    pitch = RAND_FLOAT() * 10.0f + 60.0f;

    speed = TRAIL_SCALE() * speed;
    size = TRAIL_SCALE() * 2.0f;
    sizeSpeed *= TRAIL_SCALE();
    gravity = TRAIL_SCALE() * gravity;
    dirAngle = angle - 30.0f + rand() % 2 * 60.0f;
    WaterDrop_Add(&trail->firstDrop, &trail->lastDrop, pos, dirAngle, pitch, speed, RAND_FLOAT() * 360.0f, 0.0f, size,
                  sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 4, 0, gravity, life, 0.0f, 0x106);
    speed = 55.0f;
    gravity = 3.5f;
    sizeSpeed = RAND_FLOAT() * 3.5f + 6.5f;
    life = RAND_FLOAT() * 0.3f + 0.6f;
    pitch = RAND_FLOAT() * 10.0f + 70.0f;

    speed = TRAIL_SCALE() * speed;
    size = TRAIL_SCALE() * 2.0f;
    sizeSpeed *= TRAIL_SCALE();
    gravity = TRAIL_SCALE() * gravity;
    WaterDrop_Add(&trail->firstDrop, &trail->lastDrop, pos, angle, pitch, speed, RAND_FLOAT() * 360.0f, 0.0f, size,
                  sizeSpeed, -5.0f, 0x80, 0x80, 0x80, 1, 0, gravity, life, 0.0f, 0xA);
    size = TRAIL_SCALE() * 0.0f;

    WaterRing_Add(&trail->firstRing, &trail->lastRing, pos, 0.0f, size, TRAIL_SCALE() * 10.0f, -24.0f, 112.0f, 0.6f,
                  0.1f, 0xFF, 0xFF, 0xFF, 2, 0, 0xD);
}

void WaterTrail_UpdateAll(WaterTrail **first, WaterTrail **last) {
    WaterTrail *trail;
    WaterTrail *cur;

    if (gWater->trailNum == 0) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    trail = *first;
    gWater->trailFading = 0;
    while (trail != NULL) {
        s32 isDone;

        cur = trail;
        isDone = WaterTrail_Update(trail);
        trail = trail->next;
        if (isDone) {
            cur->flags = 0;
            LIST_REMOVE(cur)
            cur->prev = NULL;
            cur->next = NULL;
            gWater->trailNum--;
        }
        if ((u32)(gWater->trailNum - gWater->trailFading) > 5) {
            WaterTrail_Fade(cur);
            gWater->trailFading++;
        }
    }
}

s32 WaterTrail_Update(WaterTrail *trail) {
    WaterDrop_UpdateAll(&trail->firstDrop, &trail->lastDrop);
    WaterSheet_UpdateAll(&trail->firstSheet, &trail->lastSheet);
    WaterRing_UpdateAll(&trail->firstRing, &trail->lastRing);
    return WaterTrail_IsEmpty(trail) != 0;
}

void WaterTrail_Draw(WaterTrail *trail) {
    for (; trail != NULL; trail = trail->next) {
        WaterDrop_Draw(trail->firstDrop, gVecZeroPoint);
        WaterSheet_Draw(trail->firstSheet, gVecZeroPoint);
        WaterRing_Draw(trail->firstRing);
    }
}

void WaterTrail_Fade(WaterTrail *trail) {
    if (!(trail->flags & PART_IS_ENDING)) {
        WaterDrop_Fade(trail->firstDrop);
        WaterRing_Fade(trail->firstRing);
        WaterSheet_Fade(trail->firstSheet);
        trail->flags |= PART_IS_ENDING;
    }
}

WaterDrop *WaterDrop_Alloc(void) {
    WaterDrop *drop = gWater->drop;
    s32 i;

    for (i = 0; i < DROP_NUM; i++, drop++) {
        if (drop->flags == 0) {
            memset(drop, 0, sizeof(WaterDrop));
            return drop;
        }
    }
    return NULL;
}

void WaterDrop_Add(WaterDrop **first, WaterDrop **last, f32 *pos, f32 dirAngle, f32 pitch, f32 speed, f32 angle,
                   f32 angleSpeed, f32 size, f32 sizeSpeed, f32 sizeAccel, u8 r, u8 g, u8 b, u8 tex, u8 layer,
                   f32 gravity,
                   f32 life, f32 delay, s32 flags) {
    WaterDrop *drop = WaterDrop_Alloc();
    f32 rad;

    if (drop == NULL) {
        return;
    }
    LIST_ADD(drop)
    sceVu0CopyVector(drop->pos, gVecZeroPoint);
    sceVu0CopyVector(drop->start, pos);
    drop->angle = angle;
    drop->angleSpeed = angleSpeed;
    drop->size = size;
    drop->sizeSpeed = sizeSpeed;
    drop->sizeAccel = (sizeAccel != 0.0f) ? 1.0f / sizeAccel : 0.0f;
    drop->gravity = gravity * GRAVITY;
    drop->time = 0.0f;
    drop->timeStep = FRAME_TIME;
    drop->delay = delay * 30.0f;
    drop->color[0] = r;
    drop->color[1] = g;
    drop->color[2] = b;
    drop->tex = tex;
    drop->layer = layer;
    drop->flags = flags;
    rad = Mathf_WrapAngle(dirAngle / 180.0f * PI);
    drop->speed[0] = Mathf_SinFast(rad);
    drop->speed[1] = 0.0f;
    drop->speed[2] = Mathf_CosFast(rad);
    drop->speed[3] = 1.0f;
    sceVu0Normalize(drop->speed, drop->speed);
    rad = pitch / 180.0f * PI;
    drop->speed[0] = drop->speed[0] * speed * Mathf_CosFast(rad);
    drop->speed[1] = -speed * Mathf_SinFast(rad);
    drop->speed[2] = drop->speed[2] * speed * Mathf_CosFast(rad);
    if (flags & PART_GROWS) {
        drop->alpha = 0.0f;
        drop->alphaSpeed = ALPHA_MAX / (life * 30.0f);
    } else {
        drop->alpha = ALPHA_MAX;
        drop->alphaSpeed = ALPHA_MAX / (life * 30.0f);
    }
    gWater->dropNum++;
}

void WaterDrop_UpdateAll(WaterDrop **first, WaterDrop **last) {
    WaterDrop *drop;
    WaterDrop *cur;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    drop = *first;
    while (drop != NULL) {
        s32 isDone;

        cur = drop;
        isDone = WaterDrop_Update(drop);
        drop = drop->next;
        if (isDone) {
            cur->flags = 0;
            LIST_REMOVE(cur)
            cur->prev = NULL;
            cur->next = NULL;
            gWater->dropNum--;
        }
    }
}

static __inline__ s32 Part_IsDone(s32 flags) {
    return flags & PART_IS_DONE;
}

s32 WaterDrop_Update(WaterDrop *drop) {
    if (drop->flags & PART_WAITS) {
        drop->delay -= 1.0f;
        if (drop->delay <= 0.0f) {
            drop->delay = 0.0f;
            drop->flags &= ~PART_WAITS;
            drop->flags |= PART_MOVES;
        }
    }
    if (drop->flags & PART_MOVES) {
        drop->pos[0] = drop->start[0] + drop->speed[0] * drop->time;
        drop->pos[1] = drop->start[1] + drop->speed[1] * drop->time + drop->gravity * drop->time * drop->time;
        drop->pos[2] = drop->start[2] + drop->speed[2] * drop->time;
        drop->size += drop->sizeSpeed;
        drop->sizeSpeed += drop->sizeSpeed * drop->sizeAccel;
        drop->time += drop->timeStep;
        if (!(drop->flags & PART_IS_ENDING)) {
            if (drop->flags & PART_FADES_IN) {
                drop->alpha += drop->alphaSpeed;
                if (drop->alpha >= ALPHA_MAX) {
                    drop->alpha = ALPHA_MAX;
                    if (drop->flags & PART_GROWS) {
                        drop->flags |= PART_IS_ENDING;
                    }
                }
            } else if (drop->flags & PART_FADES_OUT) {
                drop->alpha -= drop->alphaSpeed;
                if (drop->alpha <= 0.0f) {
                    drop->alpha = 0.0f;
                    drop->flags |= PART_IS_ENDING;
                }
            }
        }
    }
    if (drop->flags & PART_IS_ENDING) {
        if (drop->flags & PART_GROWS) {
            drop->alpha += drop->alphaSpeed;
            if (drop->alpha >= ALPHA_MAX) {
                drop->alpha = ALPHA_MAX;
                drop->flags |= PART_IS_DONE;
            }
        } else if (drop->flags & PART_FADES_OUT) {
            drop->alpha -= drop->alphaSpeed;
            if (drop->alpha <= 0.0f) {
                drop->alpha = 0.0f;
                drop->flags |= PART_IS_DONE;
            }
        }
    }
    return Part_IsDone(drop->flags) != 0;
}

void WaterDrop_Draw(WaterDrop *first, f32 *offset) {
    VuMtx mtx;
    VuVec pos;
    WaterDrop *drop;

    Mtx24_Get(mtx);
    for (drop = first; drop != NULL; drop = drop->next) {
        if (drop->flags & PART_MOVES) {
            sceVu0AddVector(pos, drop->pos, offset);
            pos[3] = 1.0f;
            if (drop->flags & PART_GROWS) {
                Water_DrawSprite(pos, mtx, drop->size, drop->angle, drop->color[0], drop->color[1], drop->color[2],
                                 0x60,
                                 drop->alpha, &gWater->tex.entry[drop->tex], drop->layer);
            } else {
                Water_DrawSprite(pos, mtx, drop->size, drop->angle, drop->color[0], drop->color[1], drop->color[2],
                                 drop->alpha, 0, &gWater->tex.entry[drop->tex], drop->layer);
            }
        }
    }
}

void WaterDrop_Fade(WaterDrop *drop) {
    for (; drop != NULL; drop = drop->next) {
        if (!(drop->flags & PART_IS_ENDING)) {
            if (drop->flags & PART_GROWS) {
                drop->alphaSpeed = (ALPHA_MAX - drop->alpha) / FADE_TIME;
            } else {
                drop->alphaSpeed = drop->alpha / FADE_TIME;
            }
            drop->flags |= PART_IS_ENDING;
        }
    }
}

WaterRing *WaterRing_Alloc(void) {
    WaterRing *ring = gWater->ring;
    s32 i;

    for (i = 0; i < RING_NUM; i++, ring++) {
        if (ring->flags == 0) {
            memset(ring, 0, sizeof(WaterRing));
            return ring;
        }
    }
    return NULL;
}

void WaterRing_Add(WaterRing **first, WaterRing **last, f32 *pos, f32 angle, f32 size, f32 sizeSpeed, f32 sizeAccel,
                   f32 alpha, f32 life, f32 delay, u8 r, u8 g, u8 b, u8 tex, u8 layer, s32 flags) {
    WaterRing *ring = WaterRing_Alloc();

    if (ring == NULL) {
        return;
    }
    LIST_ADD(ring)
    sceVu0CopyVector(ring->pos, pos);
    ring->size = size;
    ring->sizeSpeed = sizeSpeed;
    ring->sizeAccel = (sizeAccel != 0.0f) ? 1.0f / sizeAccel : 0.0f;
    ring->angle = angle;
    ring->delay = delay * 30.0f;
    ring->color[0] = r;
    ring->color[1] = g;
    ring->color[2] = b;
    ring->tex = tex;
    ring->layer = layer;
    ring->flags = flags;
    if (flags & PART_FADES_IN) {
        ring->alphaEnd = alpha;
        ring->alphaSpeed = alpha / (life * 0.3f * 30.0f);
        ring->alpha = 0.0f;
        ring->fadeTime = life * 0.7f;
    } else if (flags & PART_FADES_OUT) {
        ring->alphaEnd = 0.0f;
        ring->alphaSpeed = alpha / (life * 30.0f);
        ring->alpha = alpha;
        ring->fadeTime = life;
    }
    gWater->ringNum++;
}

void WaterRing_UpdateAll(WaterRing **first, WaterRing **last) {
    WaterRing *ring;
    WaterRing *cur;

    if (gWater->ringNum == 0) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    ring = *first;
    while (ring != NULL) {
        s32 isDone;

        cur = ring;
        isDone = WaterRing_Update(ring);
        ring = ring->next;
        if (isDone) {
            cur->flags = 0;
            LIST_REMOVE(cur)
            cur->prev = NULL;
            cur->next = NULL;
            gWater->ringNum--;
        }
    }
}

s32 WaterRing_Update(WaterRing *ring) {
    f32 height;

    if (ring->flags & PART_WAITS) {
        ring->delay -= 1.0f;
        if (ring->delay <= 0.0f) {
            ring->delay = 0.0f;
            ring->flags |= PART_MOVES;
            ring->flags &= ~PART_WAITS;
        }
    }
    if (ring->flags & PART_MOVES) {
        if (Water_GetHeight(&height)) {
            ring->pos[1] = height - 4.0f;
        }
        ring->size += ring->sizeSpeed;
        ring->sizeSpeed += ring->sizeSpeed * ring->sizeAccel;
        if (!(ring->flags & PART_IS_ENDING)) {
            if (ring->flags & PART_FADES_IN) {
                ring->alpha += ring->alphaSpeed;
                if (ring->alpha >= ring->alphaEnd) {
                    ring->alpha = ring->alphaEnd;
                    ring->flags &= ~PART_FADES_IN;
                    if (ring->flags & PART_FADES_OUT) {
                        ring->alphaEnd = 0.0f;
                        ring->alphaSpeed = ring->alpha / (ring->fadeTime * 30.0f);
                    }
                }
            } else if (ring->flags & PART_FADES_OUT) {
                ring->alpha -= ring->alphaSpeed;
                if (ring->alpha <= ring->alphaEnd) {
                    ring->alpha = ring->alphaEnd;
                    ring->flags &= ~PART_FADES_OUT;
                    ring->flags |= PART_IS_ENDING;
                }
            }
        }
    }
    if (ring->flags & PART_IS_ENDING) {
        ring->alpha -= ring->alphaSpeed;
        if (ring->alpha <= 0.0f) {
            ring->alpha = 0.0f;
            ring->flags |= PART_IS_DONE;
        }
    }
    return Part_IsDone(ring->flags) != 0;
}

void WaterRing_Draw(WaterRing *first) {
    VuMtx mtx;
    WaterRing *ring;

    Mtx24_Get(mtx);
    for (ring = first; ring != NULL; ring = ring->next) {
        if (ring->flags & PART_MOVES) {
            Water_DrawRing(ring->pos, mtx, ring->size, ring->angle, ring->color[0], ring->color[1], ring->color[2],
                           ring->alpha, &gWater->tex.entry[ring->tex], ring->layer);
        }
    }
}

void WaterRing_Fade(WaterRing *ring) {
    for (; ring != NULL; ring = ring->next) {
        if (!(ring->flags & PART_IS_ENDING)) {
            ring->alphaSpeed = ring->alpha / FADE_TIME;
            ring->flags |= PART_IS_ENDING;
        }
    }
}

WaterSheet *WaterSheet_Alloc(void) {
    WaterSheet *sheet = gWater->sheet;
    s32 i;

    for (i = 0; i < SHEET_NUM; i++, sheet++) {
        if (sheet->flags == 0) {
            memset(sheet, 0, sizeof(WaterSheet));
            return sheet;
        }
    }
    return NULL;
}

void WaterSheet_Add(WaterSheet **first, WaterSheet **last, f32 *pos, f32 dist, f32 up, f32 dirAngle, f32 pitch,
                    f32 angle,
                    f32 tilt, f32 tiltEnd, f32 speed, u8 r, u8 g, u8 b, u8 tex, u8 layer, f32 size, f32 sizeSpeed,
                    f32 sizeAccel, f32 gravity, f32 height, f32 width, f32 life, f32 delay, s32 flags) {
    VuVec move;
    WaterSheet *sheet = WaterSheet_Alloc();
    f32 rad;

    if (sheet == NULL) {
        return;
    }
    LIST_ADD(sheet)
    sheet->pos[0] = 0.0f;
    sheet->pos[1] = 0.0f;
    sheet->pos[2] = 0.0f;
    sheet->pos[3] = 1.0f;
    sceVu0CopyVector(sheet->start, pos);
    sheet->start[1] += up;
    sheet->tilt = tilt;
    sheet->tiltSpeed = (tiltEnd - tilt) / (life * 30.0f);
    sheet->size = size;
    sheet->sizeSpeed = sizeSpeed;
    if (sizeAccel != 0.0f) {
        sheet->sizeAccel = 1.0f / sizeAccel;
    } else {
        sheet->sizeAccel = 0.0f;
    }
    sheet->angle = angle;
    sheet->height = height;
    sheet->width = width;
    sheet->time = 0.0f;
    sheet->timeStep = FRAME_TIME;
    sheet->gravity = gravity * GRAVITY;
    sheet->delay = delay * 30.0f;
    sheet->color[0] = r;
    sheet->color[1] = g;
    sheet->color[2] = b;
    sheet->tex = tex;
    sheet->layer = layer;
    sheet->flags = flags;
    rad = Mathf_WrapAngle(dirAngle / 180.0f * PI);
    sheet->dir[0] = Mathf_SinFast(rad);
    sheet->dir[1] = 0.0f;
    sheet->dir[2] = Mathf_CosFast(rad);
    sheet->dir[3] = 1.0f;
    sceVu0Normalize(sheet->dir, sheet->dir);
    rad = pitch / 180.0f * PI;
    sheet->speed[0] = sheet->dir[0] * speed * Mathf_CosFast(rad);
    sheet->speed[1] = -speed * Mathf_SinFast(rad);
    sheet->speed[2] = sheet->dir[2] * speed * Mathf_CosFast(rad);
    sceVu0ScaleVector(move, sheet->dir, dist);
    sceVu0AddVector(sheet->start, sheet->start, move);
    sheet->start[3] = 1.0f;
    if (flags & PART_GROWS) {
        sheet->alpha = 0.0f;
        sheet->alphaEnd = STRIP_ALPHA_MAX;
        sheet->alphaSpeed = STRIP_ALPHA_MAX / (life * 1.6f * 30.0f);
    }
    gWater->sheetNum++;
}

void WaterSheet_UpdateAll(WaterSheet **first, WaterSheet **last) {
    WaterSheet *sheet;
    WaterSheet *cur;

    if (gWater->sheetNum == 0) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    sheet = *first;
    while (sheet != NULL) {
        s32 isDone;

        cur = sheet;
        isDone = WaterSheet_Update(sheet);
        sheet = sheet->next;
        if (isDone) {
            cur->flags = 0;
            LIST_REMOVE(cur)
            cur->prev = NULL;
            cur->next = NULL;
            gWater->sheetNum--;
        }
    }
}

s32 WaterSheet_Update(WaterSheet *sheet) {
    if (sheet->flags & PART_WAITS) {
        sheet->delay -= 1.0f;
        if (sheet->delay <= 0.0f) {
            sheet->delay = 0.0f;
            sheet->flags |= PART_MOVES;
            sheet->flags &= ~PART_WAITS;
        }
    }
    if (sheet->flags & PART_MOVES) {
        sheet->pos[0] = sheet->start[0] + sheet->speed[0] * sheet->time;
        sheet->pos[1] = sheet->start[1] + sheet->speed[1] * sheet->time + sheet->gravity * sheet->time * sheet->time;
        sheet->pos[2] = sheet->start[2] + sheet->speed[2] * sheet->time;
        sheet->size += sheet->sizeSpeed;
        sheet->sizeSpeed += sheet->sizeSpeed * sheet->sizeAccel;
        sheet->tilt += sheet->tiltSpeed;
        sheet->time += sheet->timeStep;
        if (!(sheet->flags & PART_IS_ENDING)) {
            if (sheet->flags & PART_GROWS) {
                sheet->alpha += sheet->alphaSpeed;
                if (sheet->alpha >= sheet->alphaEnd) {
                    sheet->alpha = sheet->alphaEnd;
                    sheet->flags |= PART_IS_ENDING;
                }
            }
        }
    }
    if (sheet->flags & PART_IS_ENDING) {
        if (sheet->flags & PART_GROWS) {
            sheet->alpha += sheet->alphaSpeed;
            if (sheet->alpha >= sheet->alphaEnd) {
                sheet->alpha = sheet->alphaEnd;
                sheet->flags |= PART_IS_DONE;
            }
        }
    }
    return Part_IsDone(sheet->flags) != 0;
}

void WaterSheet_Draw(WaterSheet *first, f32 *offset) {
    VuMtx mtx;
    VuMtx view;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec pos;
    VuVec dir;
    WaterSheet *sheet;

    Mtx24_Get(view);
    for (sheet = first; sheet != NULL; sheet = sheet->next) {
        if (sheet->flags & PART_MOVES) {
            func_00312F80(dir, up, sheet->dir, sheet->tilt);
            Water_MakeFacing(mtx, dir, gVecZeroPoint);
            sceVu0AddVector(pos, sheet->pos, offset);
            pos[3] = 1.0f;
            Water_DrawStrip(pos, mtx, view, sheet->angle, sheet->size, sheet->height, 0.0f, sheet->width,
                            sheet->color[0],
                            sheet->color[1], sheet->color[2], 0x40, sheet->alpha, &gWater->tex.entry[sheet->tex],
                            sheet->layer);
        }
    }
}

void WaterSheet_Fade(WaterSheet *sheet) {
    for (; sheet != NULL; sheet = sheet->next) {
        if (!(sheet->flags & PART_IS_ENDING)) {
            sheet->alphaSpeed = (sheet->alphaEnd - sheet->alpha) / FADE_TIME;
            sheet->flags |= PART_IS_ENDING;
        }
    }
}

WaterSpiral *WaterSpiral_Alloc(void) {
    WaterSpiral *spiral = gWater->spiral;
    s32 i;

    for (i = 0; i < SPIRAL_NUM; i++, spiral++) {
        if (!spiral->isUsed) {
            memset(spiral, 0, sizeof(WaterSpiral));
            return spiral;
        }
    }
    return NULL;
}

void WaterSpiral_Add(WaterSpiral **first, WaterSpiral **last, f32 *pos, f32 radius, f32 up, f32 turn, f32 turnSpeed,
                     f32 turnAccel, f32 pitch, f32 angle, f32 tilt, u8 r, u8 g, u8 b, u8 tex, u8 layer, f32 tiltEnd,
                     f32 speed, f32 size, f32 sizeSpeed, f32 sizeAccel, f32 gravity, f32 height, f32 width, f32 life,
                     f32 delay) {
    WaterSpiral *spiral = WaterSpiral_Alloc();
    f32 rad;
    f32 time;

    if (spiral == NULL) {
        return;
    }
    LIST_ADD(spiral)
    spiral->pos[0] = 0.0f;
    spiral->pos[1] = 0.0f;
    spiral->pos[2] = 0.0f;
    spiral->pos[3] = 1.0f;
    sceVu0CopyVector(spiral->start, pos);
    spiral->start[1] += up;
    spiral->radius = radius;
    spiral->turn = turn;
    spiral->turnSpeed = turnSpeed;
    if (turnAccel != 0.0f) {
        spiral->turnAccel = 1.0f / turnAccel;
    } else {
        spiral->turnAccel = 0.0f;
    }
    spiral->tilt = tilt;
    spiral->tiltSpeed = (tiltEnd - tilt) / (life * 30.0f);
    spiral->size = size;
    spiral->sizeSpeed = sizeSpeed;
    if (sizeAccel != 0.0f) {
        spiral->sizeAccel = 1.0f / sizeAccel;
    } else {
        spiral->sizeAccel = 0.0f;
    }
    spiral->angle = angle;
    spiral->height = height;
    spiral->width = width;
    spiral->time = 0.0f;
    spiral->timeStep = FRAME_TIME;
    spiral->gravity = gravity * GRAVITY;
    spiral->delay = delay * 30.0f;
    spiral->color[0] = r;
    spiral->color[1] = g;
    spiral->color[2] = b;
    spiral->state = 0;
    spiral->isFading = 0;
    spiral->tex = tex;
    spiral->layer = layer;
    spiral->isUsed = 1;
    spiral->isVisible = 0;
    rad = Mathf_WrapAngle(turn / 180.0f * PI);
    spiral->dir[0] = Mathf_SinFast(rad);
    spiral->dir[1] = 0.0f;
    spiral->dir[2] = Mathf_CosFast(rad);
    spiral->dir[3] = 1.0f;
    sceVu0Normalize(spiral->dir, spiral->dir);
    rad = pitch / 180.0f * PI;
    spiral->speed[0] = speed * Mathf_CosFast(rad);
    spiral->speed[1] = -speed * Mathf_SinFast(rad);
    spiral->speed[2] = speed * Mathf_CosFast(rad);
    spiral->alpha = 0.0f;
    time = life * 1.6f;
    spiral->alphaSpeed = STRIP_ALPHA_MAX;
    if (time != spiral->alpha) {
        spiral->alphaSpeed = STRIP_ALPHA_MAX / (time * 30.0f);
    }
    spiral->alphaEnd = STRIP_ALPHA_MAX;
    spiral->isFading |= 1;
    gWater->spiralNum++;
}

void WaterSpiral_UpdateAll(WaterSpiral **first, WaterSpiral **last) {
    WaterSpiral *spiral;
    WaterSpiral *cur;

    if (gWater->spiralNum == 0) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    spiral = *first;
    while (spiral != NULL) {
        s32 isDone;

        cur = spiral;
        isDone = WaterSpiral_Update(spiral);
        spiral = spiral->next;
        if (isDone) {
            cur->isUsed = 0;
            cur->isVisible = 0;
            LIST_REMOVE(cur)
            cur->prev = NULL;
            cur->next = NULL;
            gWater->spiralNum--;
        }
    }
}

s32 WaterSpiral_Update(WaterSpiral *spiral) {
    VuVec out;
    VuVec pos;
    f32 angle;

    switch (spiral->state) {
        case 0:
            spiral->delay -= 1.0f;
            if (!(spiral->delay <= 0.0f)) {
                break;
            }
            spiral->delay = 0.0f;
            spiral->isVisible = 1;
            spiral->state++;
            /* fallthrough */
        case 1:
            spiral->state++;
            break;
    }
    if (spiral->isVisible) {
        angle = Mathf_WrapAngle(spiral->turn / 180.0f * PI);
        spiral->dir[0] = Mathf_SinFast(angle);
        spiral->dir[1] = 0.0f;
        spiral->dir[2] = Mathf_CosFast(angle);
        spiral->dir[3] = 1.0f;
        spiral->turn += spiral->turnSpeed;
        spiral->turnSpeed += spiral->turnSpeed * spiral->turnAccel;
        sceVu0ScaleVector(out, spiral->dir, spiral->radius);
        sceVu0AddVector(pos, spiral->start, out);
        pos[3] = 1.0f;
        spiral->pos[0] = pos[0] + spiral->dir[0] * spiral->speed[0] * spiral->time;
        spiral->pos[1] = pos[1] + spiral->speed[1] * spiral->time + spiral->gravity * spiral->time * spiral->time;
        spiral->pos[2] = pos[2] + spiral->dir[2] * spiral->speed[2] * spiral->time;
        spiral->size += spiral->sizeSpeed;
        spiral->sizeSpeed += spiral->sizeSpeed * spiral->sizeAccel;
        spiral->tilt += spiral->tiltSpeed;
        spiral->time += spiral->timeStep;
        if ((u8)(spiral->isFading & 1)) {
            spiral->alpha += spiral->alphaSpeed;
            if (spiral->alphaSpeed > 0.0f) {
                if (spiral->alpha > spiral->alphaEnd) {
                    spiral->alpha = spiral->alphaEnd;
                    spiral->isFading &= ~1;
                }
            } else {
                if (spiral->alpha < spiral->alphaEnd) {
                    spiral->alpha = spiral->alphaEnd;
                    spiral->isFading &= ~1;
                }
            }
        }
        if (!(u8)(spiral->isFading & 1)) {
            return 1;
        }
    }
    return 0;
}

void WaterSpiral_Draw(WaterSpiral *first) {
    VuMtx mtx;
    VuMtx view;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec dir;
    WaterSpiral *spiral;

    Mtx24_Get(view);
    for (spiral = first; spiral != NULL; spiral = spiral->next) {
        if (spiral->isVisible) {
            func_00312F80(dir, up, spiral->dir, spiral->tilt);
            Water_MakeFacing(mtx, dir, gVecZeroPoint);
            Water_DrawStrip(spiral->pos, mtx, view, spiral->angle, spiral->size, spiral->height, 0.0f, spiral->width,
                            spiral->color[0], spiral->color[1], spiral->color[2], 0x40, spiral->alpha,
                            &gWater->tex.entry[spiral->tex], spiral->layer);
        }
    }
}

void Water_Project(s32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,16(%1)\n"
        "lqc2 $vf3,32(%1)\n"
        "lqc2 $vf4,48(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmulax.xyzw $ACC,$vf1,$vf5x\n"
        "vmadday.xyzw $ACC,$vf2,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n"
        "vmaddw.xyzw $vf6,$vf4,$vf0w\n"
        "vdiv $Q,$vf0w,$vf6w\n"
        "vwaitq\n"
        "vmulq.xyz $vf6,$vf6,$Q\n"
        "vftoi4.xy $vf7,$vf6\n"
        "vftoi0.zw $vf7,$vf6\n"
        ".align 2\n"
        ".set reorder\n"
        "sqc2 $vf7,0(%0)\n"
        :
        : "r"(out), "r"(mtx), "r"(in)
        : "memory");
}

s32 Water_IsOnScreen(s32 *pos, s32 margin) {
    switch (margin) {
        case 0:
            if (pos[2] <= 0) {
                return 0;
            }
            if (pos[0] >= 0x9000) {
                return 0;
            }
            if (pos[0] <= 0x7000) {
                return 0;
            }
            if (pos[1] >= 0x8E00) {
                return 0;
            }
            if (pos[1] <= 0x7200) {
                return 0;
            }
            break;
        case 1:
            if (pos[2] <= 0) {
                return 0;
            }
            if (pos[0] >= 0x9400) {
                return 0;
            }
            if (pos[0] <= 0x6C00) {
                return 0;
            }
            if (pos[1] >= 0x9180) {
                return 0;
            }
            if (pos[1] <= 0x6E80) {
                return 0;
            }
            break;
        case 2:
            if (pos[2] <= 0) {
                return 0;
            }
            if (pos[0] >= 0x9800) {
                return 0;
            }
            if (pos[0] <= 0x6800) {
                return 0;
            }
            if (pos[1] >= 0x9500) {
                return 0;
            }
            if (pos[1] <= 0x6B00) {
                return 0;
            }
            break;
        case 3:
            if (pos[2] <= 0) {
                return 0;
            }
            if (pos[0] >= 0xA000) {
                return 0;
            }
            if (pos[0] <= 0x6000) {
                return 0;
            }
            if (pos[1] >= 0x9C00) {
                return 0;
            }
            if (pos[1] <= 0x6400) {
                return 0;
            }
            break;
        default:
            if (pos[2] <= 0) {
                return 0;
            }
            if (pos[0] > SCREEN_MAX) {
                return 0;
            }
            if (pos[0] <= 0) {
                return 0;
            }
            if (pos[1] > SCREEN_MAX) {
                return 0;
            }
            if (pos[1] <= 0) {
                return 0;
            }
            break;
    }
    return 1;
}

f32 Water_GetLength(f32 *vec) {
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

#define GS_TEST 0x47
#define GS_TEST_CUT(ref) (((u64)(ref) << 4) | 0x5000D) /* leaves out what has less alpha than `ref` */

#define ADD_TEST(reg_value) \
    { \
        PacketReg *reg_ = (PacketReg *)gPacketCur; \
        u64 *gif_ = &reg_->gifTag; \
        gPacketCur += sizeof(PacketReg); \
        if (reg_ == NULL) { \
            return; \
        } \
        reg_->tag = PACKET_TAG(2); \
        *gif_ = PACKET_GIF_REG; \
        reg_->gifRegs = 0xE; \
        reg_->value = reg_value; \
        reg_->reg = GS_TEST; \
        Packet_Add(reg_, z, layer); \
    }

#define SET_POS(i) \
    packet->vtx[i].x = out[i][0]; \
    packet->vtx[i].y = out[i][1]; \
    packet->vtx[i].z = out[i][2]; \
    packet->vtx[i].f = 0xFF;

void Water_DrawSprite(f32 *pos, VuMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, u8 alphaRef, TexEntry *tex,
                      u8 layer) {
    VuMtx facing;
    VuVec corner[4];
    IVec4 out[4];
    VuMtx rot;
    PacketSprite *packet;
    f32 half;
    s32 z;
    s32 i;

    sceVu0CopyMatrix(facing, gWater->facing);
    if (angle != 0.0f) {
        sceVu0UnitMatrix(rot);
        sceVu0RotMatrixZ(rot, rot, Mathf_WrapAngle(angle / 180.0f * PI));
        sceVu0MulMatrix(facing, facing, rot);
    }
    sceVu0CopyVector(facing[3], pos);
    half = size * 0.5f;
    corner[0][0] = -half;
    corner[0][1] = -half;
    corner[0][2] = 0.0f;
    corner[0][3] = 1.0f;
    corner[1][0] = half;
    corner[1][1] = -half;
    corner[1][2] = 0.0f;
    corner[1][3] = 1.0f;
    corner[2][0] = -half;
    corner[2][1] = half;
    corner[2][2] = 0.0f;
    corner[2][3] = 1.0f;
    corner[3][0] = half;
    corner[3][1] = half;
    corner[3][2] = 0.0f;
    corner[3][3] = 1.0f;
    for (i = 0; i < 4; i++) {
        sceVu0ApplyMatrix(corner[i], facing, corner[i]);
        Water_Project(out[i], mtx, corner[i]);
        if (!Water_IsOnScreen(out[i], 2)) {
            return;
        }
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    if (packet == NULL) {
        return;
    }
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = 0xF42424242160;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->vtx[0].s = 0.0f;
    packet->vtx[0].t = 0.0f;
    packet->vtx[1].s = 1.0f;
    packet->vtx[1].t = 0.0f;
    packet->vtx[2].s = 0.0f;
    packet->vtx[2].t = 1.0f;
    packet->vtx[3].s = 1.0f;
    packet->vtx[3].t = 1.0f;
    SET_POS(0)
    SET_POS(1)
    SET_POS(2)
    SET_POS(3)
    z = (out[0][2] + out[1][2] + out[2][2] + out[3][2]) >> 10;
    z = Water_IsCameraBelow() ? z - 500 : z + 500;
    packet->tex0 = tex->tex0;
    if (alphaRef) {
        ADD_TEST(GS_TEST_CUT(alphaRef))
    }
    Packet_Add(packet, z, layer);
    if (alphaRef) {
        ADD_TEST(0x50000)
    }
}

void Water_DrawRing(f32 *pos, VuMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, TexEntry *tex, u8 layer) {
    ClipVtx poly[POLY_MAX];
    VuVec corner[4];
    VuVec st[4];
    VuVec color[4];
    VuMtx rot;
    f32 half;
    s32 i;

    sceVu0UnitMatrix(rot);
    if (angle != 0.0f) {
        sceVu0RotMatrixY(rot, rot, Mathf_WrapAngle(angle / 180.0f * PI));
    }
    half = size * 0.5f;
    corner[0][0] = -half;
    corner[0][1] = 0.0f;
    corner[0][2] = -half;
    corner[0][3] = 1.0f;
    corner[1][0] = half;
    corner[1][1] = 0.0f;
    corner[1][2] = -half;
    corner[1][3] = 1.0f;
    corner[2][0] = -half;
    corner[2][1] = 0.0f;
    corner[2][2] = half;
    corner[2][3] = 1.0f;
    corner[3][0] = half;
    corner[3][1] = 0.0f;
    corner[3][2] = half;
    corner[3][3] = 1.0f;
    for (i = 0; i < 4; i++) {
        sceVu0ApplyMatrix(corner[i], rot, corner[i]);
        sceVu0AddVector(corner[i], corner[i], pos);
        corner[i][3] = 1.0f;
    }
    st[0][0] = 0.0f;
    st[0][1] = 0.0f;
    st[0][2] = 1.0f;
    st[0][3] = 0.0f;
    st[1][0] = 1.0f;
    st[1][1] = 0.0f;
    st[1][2] = 1.0f;
    st[1][3] = 0.0f;
    st[2][0] = 0.0f;
    st[2][1] = 1.0f;
    st[2][2] = 1.0f;
    st[2][3] = 0.0f;
    st[3][0] = 1.0f;
    st[3][1] = 1.0f;
    st[3][2] = 1.0f;
    st[3][3] = 0.0f;
    color[0][0] = r;
    color[0][1] = g;
    color[0][2] = b;
    color[0][3] = a;
    color[1][0] = r;
    color[1][1] = g;
    color[1][2] = b;
    color[1][3] = a;
    color[2][0] = r;
    color[2][1] = g;
    color[2][2] = b;
    color[2][3] = a;
    color[3][0] = r;
    color[3][1] = g;
    color[3][2] = b;
    color[3][3] = a;
    ClipVtx_SetArray(poly, corner, st, color, 3);
    Water_DrawClipped(poly, layer, tex->tex0);
    ClipVtx_SetArray(poly, &corner[1], &st[1], &color[1], 3);
    Water_DrawClipped(poly, layer, tex->tex0);
}

void Water_DrawStrip(f32 *pos, VuMtx mtx, VuMtx view, f32 angle, f32 size, f32 top, f32 bottom, f32 width, u8 r, u8 g,
                     u8 b, u8 a, u8 alphaRef, TexEntry *tex, u8 layer) {
    VuVec corner[4];
    VuVec outSt[4];
    VuVec st[4];
    IVec4 out[4];
    VuMtx rot;
    PacketStrip *packet;
    f32 topZ = size * top;
    f32 bottomZ = size * bottom;
    f32 half = size * 0.5f * width;
    f32 center;
    s32 z;
    s32 i;

    corner[0][0] = -half;
    corner[0][1] = 0.0f;
    corner[0][2] = topZ;
    corner[0][3] = 1.0f;
    corner[1][0] = half;
    corner[1][1] = 0.0f;
    corner[1][2] = topZ;
    corner[1][3] = 1.0f;
    corner[2][0] = -half;
    corner[2][1] = 0.0f;
    corner[2][2] = bottomZ;
    corner[2][3] = 1.0f;
    corner[3][0] = half;
    corner[3][1] = 0.0f;
    corner[3][2] = bottomZ;
    corner[3][3] = 1.0f;
    if (angle != 0.0f) {
        center = (topZ - bottomZ) * 0.5f;
        sceVu0UnitMatrix(rot);
        sceVu0RotMatrixY(rot, rot, Mathf_WrapAngle(angle / 180.0f * PI));
        for (i = 0; i < 4; i++) {
            corner[i][2] -= center;
            sceVu0ApplyMatrix(corner[i], rot, corner[i]);
            corner[i][2] += center;
        }
    }
    st[0][0] = 0.0f;
    st[0][1] = 0.0f;
    st[0][2] = 1.0f;
    st[0][3] = 0.0f;
    st[1][0] = 1.0f;
    st[1][1] = 0.0f;
    st[1][2] = 1.0f;
    st[1][3] = 0.0f;
    st[2][0] = 0.0f;
    st[2][1] = 1.0f;
    st[2][2] = 1.0f;
    st[2][3] = 0.0f;
    st[3][0] = 1.0f;
    st[3][1] = 1.0f;
    st[3][2] = 1.0f;
    st[3][3] = 0.0f;
    for (i = 0; i < 4; i++) {
        sceVu0ApplyMatrix(corner[i], mtx, corner[i]);
        sceVu0AddVector(corner[i], corner[i], pos);
        corner[i][3] = 1.0f;
    }
    PolyVtx_Project(out, view, corner, 4, outSt, st);
    for (i = 0; i < 4; i++) {
        if (!Water_IsOnScreen(out[i], 4)) {
            return;
        }
    }
    packet = (PacketStrip *)gPacketCur;
    gPacketCur += sizeof(PacketStrip);
    if (packet == NULL) {
        return;
    }
    packet->prim = 0x5C;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = 0xE400000000008001;
    packet->gifRegs = 0x42142142142160;
    packet->vtx[0].r = r;
    packet->vtx[0].g = g;
    packet->vtx[0].b = b;
    packet->vtx[0].a = a;
    packet->vtx[0].q = outSt[0][2];
    packet->vtx[1].r = r;
    packet->vtx[1].g = g;
    packet->vtx[1].b = b;
    packet->vtx[1].a = a;
    packet->vtx[1].q = outSt[1][2];
    packet->vtx[2].r = r;
    packet->vtx[2].g = g;
    packet->vtx[2].b = b;
    packet->vtx[2].a = a;
    packet->vtx[2].q = outSt[2][2];
    packet->vtx[3].r = r;
    packet->vtx[3].g = g;
    packet->vtx[3].b = b;
    packet->vtx[3].a = a;
    packet->vtx[3].q = outSt[3][2];
    packet->vtx[0].s = outSt[0][0];
    packet->vtx[0].t = outSt[0][1];
    packet->vtx[1].s = outSt[1][0];
    packet->vtx[1].t = outSt[1][1];
    packet->vtx[2].s = outSt[2][0];
    packet->vtx[2].t = outSt[2][1];
    packet->vtx[3].s = outSt[3][0];
    packet->vtx[3].t = outSt[3][1];
    SET_POS(0)
    SET_POS(1)
    SET_POS(2)
    SET_POS(3)
    z = (out[0][2] + out[1][2] + out[2][2] + out[3][2]) >> 10;
    z = Water_IsCameraBelow() ? z - 500 : z + 500;
    packet->tex0 = tex->tex0;
    ADD_TEST(GS_TEST_CUT(alphaRef))
    Packet_Add(packet, z, layer);
    ADD_TEST(0x50000)
}

void Water_BindTexture(s32 arg0, s32 arg1) {
    if (gWater->dropNum + gWater->ringNum + gWater->sheetNum != 0) {
        TexSet_Send(&gWater->tex, arg0, arg1);
    }
}

__inline__ s32 Water_IsOffScreen(s32 *pos) {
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

__inline__ void Water_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA,
                              f32 *stB,
                              f32 *stC, s32 layer, s32 z, u64 tex0) {
    PacketTri *tri = (PacketTri *)gPacketCur;

    gPacketCur += sizeof(PacketTri);
    tri->prim = 0x5B;
    tri->tag = PACKET_TAG(7);
    tri->gifTag = PACKET_GIF_TRI;
    tri->gifRegs = PACKET_TRI_REGS;
    tri->vtx[0].r = colorA[0];
    tri->vtx[0].g = colorA[1];
    tri->vtx[0].b = colorA[2];
    tri->vtx[0].a = colorA[3];
    tri->vtx[0].q = stA[2];
    tri->vtx[1].r = colorB[0];
    tri->vtx[1].g = colorB[1];
    tri->vtx[1].b = colorB[2];
    tri->vtx[1].a = colorB[3];
    tri->vtx[1].q = stB[2];
    tri->vtx[2].r = colorC[0];
    tri->vtx[2].g = colorC[1];
    tri->vtx[2].b = colorC[2];
    tri->vtx[2].a = colorC[3];
    tri->vtx[2].q = stC[2];
    tri->tex0 = tex0;
    tri->vtx[0].s = stA[0];
    tri->vtx[0].t = stA[1];
    tri->vtx[1].s = stB[0];
    tri->vtx[1].t = stB[1];
    tri->vtx[2].s = stC[0];
    tri->vtx[2].t = stC[1];
    tri->vtx[0].x = posA[0];
    tri->vtx[0].y = posA[1];
    tri->vtx[0].z = posA[2];
    tri->vtx[0].f = 0xFF;
    tri->vtx[1].x = posB[0];
    tri->vtx[1].y = posB[1];
    tri->vtx[1].z = posB[2];
    tri->vtx[1].f = 0xFF;
    tri->vtx[2].x = posC[0];
    tri->vtx[2].y = posC[1];
    tri->vtx[2].z = posC[2];
    tri->vtx[2].f = 0xFF;
    Packet_Add(tri, z, layer);
}

void Water_DrawClipped(ClipVtx *poly, s32 layer, u64 tex0) {
    IPos pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane;
    s32 num;
    s32 z;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur((IVec4 *)pos, st, poly, num);
    for (i = 2; i < num; i++) {
        z = (pos[0].z + pos[i - 1].z + pos[i].z) / 3 >> 8;
        z = Water_IsCameraBelow() ? z - 500 : z + 500;
        if (pos[0].z > ORDER_Z_MAX) {
            pos[0].z = ORDER_Z_MAX;
        }
        if (pos[i - 1].z > ORDER_Z_MAX) {
            pos[i - 1].z = ORDER_Z_MAX;
        }
        if (pos[i].z > ORDER_Z_MAX) {
            pos[i].z = ORDER_Z_MAX;
        }
        if (!Water_IsOffScreen(&pos[0].x) || !Water_IsOffScreen(&pos[i - 1].x) || !Water_IsOffScreen(&pos[i].x)) {
            Water_DrawTri(&pos[0].x, &pos[i - 1].x, &pos[i].x, poly[0].color, poly[i - 1].color, poly[i].color, st[0],
                          st[i - 1],
                          st[i], layer, z, tex0);
        }
    }
}

/* Pictures between two splashes of a beam. */
u8 Water_GetBeamWait(s32 id) {
    switch (id) {
        case 0x53:
        case 0x54:
        case 0x59:
        case 0x5A:
        case 0x5B:
        case 0x5C:
        case 0x5D:
        case 0x5E:
        case 0x5F:
        case 0x60:
        case 0x71:
        case 0x90:
            return 2;
        case 0x55:
        case 0x56:
        case 0x57:
        case 0x91:
        case 0x92:
        case 0x93:
            return 0;
        case 0x58:
        case 0x75:
        case 0x94:
        case 0x10E:
        case 0x10F:
        case 0x110:
        case 0x111:
        case 0x154:
        case 0x155:
            return 3;
    }
    return 0;
}

/* A matrix whose z axis is `dir` and whose x axis lies across the view. */
void Water_MakeFacing(VuMtx out, f32 *dir, f32 *pos) {
    VuVec diff;
    VuVec axisX;
    VuVec axisY;
    VuVec axisZ;
    VuVec view;
    f32 dot;
    f32 half = 0.0f;

    view[0] = gCamera->mtx[0][2];
    view[1] = gCamera->mtx[1][2];
    view[2] = gCamera->mtx[2][2];
    view[3] = 1.0f;
    dot = sceVu0InnerProduct(view, dir);
    if (dot < 0.0f) {
        dot = -dot;
        diff[0] = -view[0];
        diff[1] = -view[1];
        diff[2] = -view[2];
        diff[3] = 1.0f;
        half = dot * 0.5f;
    } else {
        diff[0] = view[0];
        diff[1] = view[1];
        diff[2] = view[2];
        diff[3] = 1.0f;
        half = dot * 0.5f;
    }
    sceVu0SubVector(diff, dir, diff);
    sceVu0Normalize(diff, diff);
    sceVu0ScaleVector(diff, diff, half);
    axisZ[0] = dir[0] + diff[0];
    axisZ[1] = dir[1] + diff[1];
    axisZ[2] = dir[2] + diff[2];
    axisZ[3] = 1.0f;
    sceVu0Normalize(axisZ, axisZ);
    sceVu0OuterProduct(axisX, view, axisZ);
    sceVu0Normalize(axisX, axisX);
    sceVu0OuterProduct(axisY, axisX, axisZ);
    sceVu0Normalize(axisY, axisY);
    sceVu0UnitMatrix(out);
    out[0][0] = axisX[0];
    out[1][0] = axisY[0];
    out[2][0] = axisZ[0];
    out[0][1] = axisX[1];
    out[1][1] = axisY[1];
    out[2][1] = axisZ[1];
    out[0][2] = axisX[2];
    out[1][2] = axisY[2];
    out[2][2] = axisZ[2];
    out[3][0] = pos[0];
    out[3][1] = pos[1];
    out[3][2] = pos[2];
}

/* Where the way from `b` to `a` goes through the surface. */
void Water_GetCrossing(f32 *out, f32 *a, f32 *b) {
    VuVec plane;
    VuVec diff;
    VuVec point;
    f32 rate;

    memset(point, 0, sizeof(point));
    point[3] = 1.0f;
    Stage_GetWater(&point[1]);
    plane[0] = 0.0f;
    plane[1] = -1.0f;
    plane[2] = 0.0f;
    plane[3] = -sceVu0InnerProduct(plane, point);
    sceVu0SubVector(diff, a, b);
    rate = (sceVu0InnerProduct(plane, a) + plane[3]) / sceVu0InnerProduct(plane, diff);
    sceVu0InterVector(out, a, b, 1.0f - rate);
    out[3] = 1.0f;
}

s32 Water_IsCameraBelow(void) {
    VuMtx mtx;
    f32 height = 0.0f;

    Mtx_InverseRT(mtx, gCamera->mtx);
    Stage_GetWater(&height);
    if (mtx[3][1] >= height) {
        return 1;
    }
    return 0;
}
