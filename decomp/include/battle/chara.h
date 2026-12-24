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
    u8 unk4[0x6C];
    ColBox box;
    ColBox moveBox; /* with the way since the last frame */
} CharaBody; /* 0xA0 */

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
    u32 flags; /* 0x1000000 << n: hits fighter n; 0x10000000 << n: is hit by fighter n */
    u8 unk4[0x9C];
} CharaContact; /* 0xA0 */

/* The parts of a fighter that the hit tests use; other views of it: BattleChar, MenuChar, PhaseChar. */
typedef struct {
    u8 unk0[0xD60];
    CharaAttack attack;
    u8 unkD80[0xD0];
    CharaContact contact;
    CharaBody body;
    u8 unkF90[0x590];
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
