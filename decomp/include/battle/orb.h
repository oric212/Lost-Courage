#ifndef BATTLE_ORB_H
#define BATTLE_ORB_H

#include "battle/shot_fx.h"

/* The orbs that rise behind a fighter and then fly at the opponent, one after another. */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    ParamVec pos;
    ParamVec dir;
    f32 speed; /* 0x20 */
    f32 turn;
    f32 size;
    f32 radius;
    s32 side; /* 0x30 */
    s32 unk34;
    s32 time;
    s32 idx;
    ShotFxGroup *group; /* 0x40 */
    ShotSlot *slot;
    void *file;
    u8 isLast;
} OrbParam; /* 0x50 */

EftTask *Orb_Create(OrbParam *param);
void Orb_Launch(EftTask *task, s32 delay);
void Orb_End(EftTask *task);
s32 Orb_IsLeft(EftTask *task);

#endif
