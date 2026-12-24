#ifndef BATTLE_CHARA_H
#define BATTLE_CHARA_H

#include "gfx/collision.h"

/* A part of a fighter's body. */
typedef struct {
    s32 flags; /* 1: the last one */
    u8 unk4[0x1C];
    ColSphere sphere;
    ColObb obb;
} CharaPart; /* 0x1D0 */

typedef struct {
    CharaPart *part;
    u8 unk4[0x4C];
    ColSphere *sphere;    /* against the stage */
    ColSphere *oldSphere; /* one frame ago */
    u8 unk58[8];
    VuVec push; /* how far the stage pushed the fighter back */
    ColBox box;
    ColBox moveBox; /* with the way since the last frame */
    u8 unkA0[0x28];
    f32 radius;
    f32 stageRadius; /* grows by 1 a frame up to that of the sphere */
} CharaBody; /* 0xD0 */

/* What is below a fighter. */
typedef struct {
    f32 x;
    f32 y; /* the ground's height */
    f32 z;
    s32 unkC;
    VuVec normal;
    u32 flags;
    s32 unk24[3];
} StgGround; /* 0x30 */

/* The attack of the current motion. */
typedef struct {
    f32 offset[3];
    u32 nodes; /* one bit for each part of the body that hits */
    f32 size[3];
    u8 unk1C;
    s8 unk1D; /* negative: none */
    u8 unk1E;
    u8 isSphere;
} CharaAttack;

typedef struct {
    u32 flags; /* 0x1000000 << n: hits fighter n; 0x10000000 << n: is hit by fighter n;
                  0x20: touches the stage; 0x40: broke an object, 0x80, 0x100, 0x200: of which kind */
    s32 unk4[3];
    StgGround ground;
    u8 unk40[0x40];
    ColPoly poly; /* of the stage that is touched */
} CharaContact; /* 0xA0 */

typedef struct {
    VuVec pos;
    u8 unk10[0x10];
    VuVec unk20;
    u8 unk30[0x20];
    s32 zone; /* of the stage */
    u8 unk54[0x36C];
} CharaCoord; /* 0x3C0 */

typedef struct {
    u8 unk0[0x44];
    f32 radius; /* negative: twice that of the body */
} CharaStageSize;

/* The parts of a fighter that the hit tests use; other views of it: BattleChar, MenuChar, PhaseChar. */
typedef struct {
    s32 idx;
    u8 unk4[0x954];
    CharaStageSize *stageSize;
    u8 unk95C[0x44];
    CharaCoord coord;
    CharaAttack attack;
    u8 unkD80[0xD0];
    CharaContact contact;
    CharaBody body;
    u8 unkFC0[0x560];
    ColBox attackBox;
    u8 unk1538[8];
    ColSphere attackSphere[19];
    ColObb attackObb[19];
    s32 attackSphereNum;
    s32 attackObbNum;
    u8 unk3558[0x15028];
} Chara; /* 0x18580 */

typedef struct {
    Chara *chara;
    s32 num;
} CharaWork;

#endif
