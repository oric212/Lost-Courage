#ifndef BATTLE_SHOT_H
#define BATTLE_SHOT_H

#include "battle/eft_task.h"

#define SHOT_SLOT_NUM 6

/* How an attack is to be fired. */
typedef struct {
    s32 side;
    s32 slot;
    s32 unk8;
    f32 size;
    f32 time; /* 0x10: in seconds */
    f32 speed;
    f32 unk18;
} ShotRequest; /* 0x1C */

/* The settings of an attack, in its file. */
typedef struct {
    s32 kind; /* index into gShotKind */
    s32 unk4;
    s32 unk8;
    s32 unkC;
    u8 unk10[8];
    f32 unk18;
    s32 shape; /* 0: a sphere, else a beam */
    s32 unk20; /* 5 to 7: shown as a scene (guess) */
    u8 unk24[0xC];
    s32 flags; /* 0x30 */
    s16 num; /* of balls, where there are several */
    u8 unk36[2];
    u8 node[6]; /* 0x38: points of the fighter, for each event */
    s16 frame[6]; /* 0x3E: when the events come without the fighter's motion; -1: none */
} ShotDef;

typedef struct {
    s32 time; /* in pictures */
    f32 size;
    f32 speed;
    s32 unkC;
    f32 unk10;
} ShotState; /* 0x14 */

typedef struct {
    ShotRequest req;
    u32 *file; /* 0x1C */
    ShotDef *def;
    ShotState *state;
    EftTask *task; /* the parent of what is fired */
    u8 unk2C[0x14];
    s32 unk40;
    u8 unk44[0xC];
} ShotSlot; /* 0x50 */

u64 Shot_GetAttrMask(s32 bits);
s32 Shot_TestBits(s32 id, s32 bits);
s32 Shot_GetAttrValue(s32 side, s32 bits);
s32 Shot_GetAttrKind(s32 side, s32 bits);
s32 Shot_IsSlotFlag2000(s32 side, s32 idx);
s32 Shot_HasTwoAttrs(s32 side, s32 bits);
s32 Shot_GetAttrPair(s32 side, s32 bits, s32 *kindA, s32 *kindB);
void Shot_SetHeldFlagA(s32 side);
void Shot_SetHeldFlagB(s32 side);
void Shot_Request(ShotRequest *req);
void Shot_Stub(s32 size);
void Shot_SetCurSlot(s32 side, s32 idx);
s32 Shot_GetCurSlot(s32 side);
void ShotChar_SetHeap(s32 side);
void ShotChar_ResetHeap(s32 side);
s32 ShotSlot_Init(s32 side, s32 idx, u32 *file);
ShotSlot *ShotSlot_Get(s32 side, s32 idx);
void ShotSlot_Start(s32 side, s32 idx);
void ShotChar_StopSlots(s32 side);
void ShotSlot_Fire(ShotRequest *req);
void ShotChar_Stop(s32 side);
void ShotChar_Start(s32 side);
f32 ShotSlot_GetFrame(ShotSlot *slot);
void ShotFile_Clear(void);
u32 *ShotFile_Get(s32 side, s32 idx);
void ShotFile_Set(s32 side, s32 idx, u32 *file);

extern EftClass gShotClass;

#endif
