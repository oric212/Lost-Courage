#ifndef BATTLE_EFFECT_H
#define BATTLE_EFFECT_H

#include "gfx/collision.h"

#define EFFECT_NUM 64

/* What the hit tests know of an effect. */
typedef struct {
    s32 shape; /* 0: a sphere that moves, 1: a beam */
    f32 scale; /* of the radius, against the stage */
    s32 unk8;
    union {
        ColSphere *sphere;
        ColCapsule *beam;
    } cur;
    union {
        ColSphere *sphere;
        ColCapsule *beam;
    } prev;
    VuVec pos; /* where it was when it hit */
    VuVec contact;
    ColTri tri; /* of the stage */
    s32 zone; /* of the stage */
    ColBox box;
    VuVec move;
    VuVec dir;
    f32 dist; /* to what it hit */
    f32 stageDist;
    s32 flags; /* 1: hit the stage, 2: a fighter, 4: another effect */
} EffectHit; /* 0xD0 */

typedef struct {
    s32 unk0;
    s32 unk4;
    s32 kind;
} EffectParam;

typedef struct {
    s32 unk0;
    s32 unk4;
    u8 unk8[0x18];
    EffectParam *param;
} EffectData;

/* A blast, beam or the like of a fighter. */
typedef struct {
    s32 side;
    s32 unk4;
    s32 power; /* guess */
    s32 type;
    u8 unk10[0x10];
    VuVec pos;
    VuVec prevPos;
    u8 unk40[0x10];
    s32 flags;
    s32 unk54;
    u8 unk58[8];
    void *unk60;
    EffectData *data;
    void *unk68;
    s32 unk6C;
    EffectHit hit;
    u8 unk140[0x40];
} Effect; /* 0x180 */

typedef struct {
    Effect effect[EFFECT_NUM];
    s32 num;
} EffectWork;

EffectWork *func_001272E0(void);
void func_00127320(s32 idx, s32 event, f32 *pos);
s32 func_00127480(Effect *effect, s32 what); /* can hit 0: the stage, 1: a fighter, 2: another effect */
s32 func_001275A0(Effect *effect);
s32 func_00127600(Effect *effect);
s32 func_00127828(Effect *a, Effect *b); /* 1: the first loses, 2: the second, 4: they struggle */
s32 func_00127888(Effect *effect);
void func_001278A8(Effect *effect);
s32 func_001278C0(Effect *effect);
s32 func_001278D8(Effect *effect);
s32 func_00127908(Effect *effect);
void func_00127938(Effect *effect);
void func_00127958(Effect *effect, s32 value);
s32 func_00127970(Effect *effect);
s32 func_00127988(Effect *effect);
void func_001279F8(s32 idx, ColTri *tri);

void EffectHit_Update(void);

#endif
