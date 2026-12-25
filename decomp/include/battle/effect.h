#ifndef BATTLE_EFFECT_H
#define BATTLE_EFFECT_H

#include "battle/eft_task.h"
#include "gfx/collision.h"

#define EFFECT_NUM 64

/* What the hit tests know of an effect. */
typedef struct {
    s32 shape; /* 0: a sphere that moves, 1: a beam */
    f32 scale; /* of the radius, against the stage */
    f32 unk8;
    union {
        ColSphere *sphere;
        ColCapsule *beam;
        void *any;
    } cur;
    union {
        ColSphere *sphere;
        ColCapsule *beam;
        void *any;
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

/* The definition of a technique. */
typedef struct {
    s32 id;
    s32 class;
    s32 kind;
    s32 unkC;
    s32 power;
    u8 unk14[0x18];
    s32 flags2;
    s32 flags;
    s16 unk34;
    s8 maxHits;
    s8 unk37;
} EffectParam;

typedef struct {
    u8 unk0[8];
    f32 unk8;
} EffectModel;

/* A technique in use. */
typedef struct {
    s32 side;
    s32 kind;
    s32 unk8;
    u8 unkC[0x14];
    EffectParam *param;
    EffectModel *unk24;
} EffectData;

/* A small blast. */
typedef struct {
    s64 unk0[2];
    s16 from; /* the side it comes from (guess) */
    s16 side;
    s16 node; /* where it begins (guess) */
    s16 unk16;
    s16 kind;
    u8 look; /* which pictures it is made of */
    u8 color;
    s16 time; /* in pictures */
    f32 speed;
    f32 turn; /* how much it turns after the opponent */
    f32 size;
    f32 trailTime; /* 0: leaves no trail */
    s32 power;
    u8 unk34;
    u8 hits;
    u8 isTied; /* the trail goes on from the fighter (guess) */
    u8 unk37[9];
} EffectBlast; /* 0x40 */

/* A blast, beam or the like of a fighter. */
typedef struct {
    s32 side;
    s32 unk4;
    s32 power;
    s32 type; /* 0: a blast, 1: a technique */
    VuVec from; /* where it comes from (guess) */
    VuVec pos;
    VuVec prevPos;
    u8 unk40[0x10];
    s32 flags;
    s32 unk54;
    u8 unk58[4];
    u8 isTurnedBack;
    u8 unk5D[3];
    EftTask *task;
    EffectData *data;
    EffectBlast *blast;
    s32 unk6C;
    EffectHit hit;
    u8 unk140[0x40];
} Effect; /* 0x180 */

typedef struct {
    Effect effect[EFFECT_NUM];
    s32 num;
} EffectWork; /* 0x6010 */

void EftHit_Init(void);
void EftHit_Term(void);
Effect *EftHit_GetNew(void);
void EftHit_Add(Effect *effect);
void EftHit_BeginFrame(void);
EffectWork *EftHit_GetList(void);
s32 EftHit_GetTaskFlags(u32 idx);
void EftHit_SetTaskFlag(u32 idx, s32 flag, f32 *pos);
void EftHit_SpawnImpacts(void);
s32 EftHit_CanHit(Effect *effect, s32 what); /* 0: the stage, 1: a fighter, 2: another effect */
s32 EftHit_IsStoppedByHit(Effect *effect);
s32 EftHit_RearmImpact(Effect *effect);
s32 EftHit_ClashTech(Effect *a, Effect *b);
s32 EftHit_Clash(Effect *a, Effect *b); /* 1: the first loses, 2: the second, 3: both, 4: they struggle */
s32 EftHit_IsMultiHit(Effect *effect);
void EftHit_IncHitCount(Effect *effect);
s32 EftHit_GetHitCount(Effect *effect);
s32 EftHit_GetMaxHits(Effect *effect);
s32 EftHit_GetDefUnk37(Effect *effect);
void EftHit_IncCountA(Effect *effect);
void EftHit_SetCountA(Effect *effect, s32 count);
s32 EftHit_GetCountA(Effect *effect);
s32 EftHit_HasDefFlag20(Effect *effect);
s32 EftHit_HasDefFlag8(Effect *effect);
void EftHit_NotifyBlastTask(u32 idx, ColTri *tri);
s32 EftHit_IsRushHit(Effect *effect);
f32 EftHit_GetRadiusA(Effect *effect);
f32 EftHit_GetRadiusB(Effect *effect);
void EftHit_SetRadiusA(Effect *effect, f32 radius);
void EftHit_SetRadiusB(Effect *effect, f32 radius);
void EftHit_UpdateResults(void);
s32 EftHit_CalcResult(Effect *effect);
void EftHitArena_Init(void);
void EftHitArena_Term(void);
void EftHitArena_Reset(void);
ColSphere *EftHitArena_AllocSphere(void);
ColCapsule *EftHitArena_AllocBeam(void);
void EftHit_SetShape3(Effect *effect, void *cur, void *prev);
void EftHit_SetShape4(Effect *effect, void *cur, void *prev);
void EftHit_SetShape5(Effect *effect, void *cur, void *prev);
void EftHit_SetShapeSpheres(Effect *effect, ColSphere *cur, ColSphere *prev);
void EftHit_SetShape6(Effect *effect, void *cur, void *prev);
void EftHit_SetShape2(Effect *effect, void *cur, void *prev);
void EftHit_SetShapeBeams(Effect *effect, ColCapsule *cur, ColCapsule *prev);
f32 EftHit_GetScale(Effect *effect);
f32 EftHit_InitRadius(Effect *effect);
void EftHit_InitMultiHit(Effect *effect);
void EftHit_SpawnBlastImpact(Effect *effect);
void EftHit_SpawnTechImpact(Effect *effect);

void EffectHit_Update(void);

#endif
