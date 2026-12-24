#ifndef BATTLE_SHOT_FX_H
#define BATTLE_SHOT_FX_H

#include "battle/shot.h"

/*
 * What the attacks look like: a table in the attack's file says for each of 16 sorts of picture how many of it there
 * are, when each appears and where. The functions are in the module at 0x14E258.
 */

#define SHOT_FX_SORT_NUM 16
#define SHOT_FX_PART_NUM 8

/* The state of a shot's task, the same in all kinds. */
#define SHOT_FLAG_OVER 0x1
#define SHOT_FLAG_FREE 0x2
#define SHOT_FLAG_ENDED 0x4 /* from outside */
#define SHOT_FLAG_HIT 0x8

/* Points of a fighter. */
#define NODE_CENTER 3
#define NODE_FRONT 0x11 /* guess */
#define NODE_HAND 0x15 /* guess */
#define NODE_AIM 0x1F /* guess */

/* When a part appears or ends. */
#define SHOT_FX_ON_HIT 3 /* guess */
#define SHOT_FX_ON_FLAG_20 5

typedef struct {
    u8 unk0;
    u8 start;
    u8 end;
    u8 unk3[0x1D];
} ShotFxPart; /* 0x20 */

typedef struct {
    u8 num;
    u8 unk1[3];
    u16 unk4;
    s16 unk6;
    u8 unk8[8];
    ShotFxPart part[SHOT_FX_PART_NUM];
} ShotFxSort; /* 0x110 */

/* What all shots of a slot share. */
typedef struct {
    ShotFxSort *sort; /* 16 of them, in the file */
    u8 unk4[0x654];
    s32 echoFile[8]; /* 0x658: one for each part of sort 5 */
    u8 unk678[0x1800];
    ShotSlot *slot; /* 0x1E78 */
    s32 unk1E7C;
} ShotFxGroup; /* 0x1E80 */

/* The pictures of one shot. */
typedef struct {
    u8 shown[SHOT_FX_SORT_NUM][SHOT_FX_PART_NUM];
    f32 unk80[8];
    f32 unkA0[8];
    f32 unkC0[8];
    f32 scale; /* 0xE0: of the radius that hits */
    u8 unkE4[2][0x364];
} ShotFx; /* 0x7AC */

/* Where on the fighter a shot begins and ends: one entry for each event of the motion. */
typedef struct {
    s32 flags;
    s32 pointFlags;
    s32 unk8[2];
    struct {
        s32 node;
        VuVec pos;
        s32 endNode;
        VuVec end;
    } line[6];
    struct {
        s32 node;
        VuVec pos;
    } point[6]; /* 0x190 */
} ShotNodes; /* 0x250 */

void func_0014E258(ShotSlot *slot, ShotFxGroup *group);
void func_0014E968(ShotFxGroup *group);
void func_0014E970(ShotFxGroup *group);
void func_0014EAE8(ShotFxGroup *group, ShotFx *fx);
void func_0014EEF8(ShotFxGroup *group, ShotFx *fx);
s32 func_0014EFA8(s32 side, ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part, s32 isHit, s32 isOver);
s32 func_0014F2B8(ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part);
void func_001513D0(ShotSlot *slot, ShotFxGroup *group, ShotFx *fx, ShotNodes *nodes, f32 *pos, f32 *dir, s32 sort,
                   s32 part, f32 size, s32 idx, s32 what);
void func_00151FB0(ShotFx *fx);
s32 func_00152200(ShotFxGroup *group, ShotFx *fx); /* is any part still there? */
void func_00152530(ShotSlot *slot, ShotNodes *nodes);
void func_00152930(ShotFxGroup *group, ShotFx *fx);
f32 func_00152958(ShotFx *fx);

s32 EftAim_GetDir(f32 *dir, f32 *pos, s32 side);
EftTask *func_001F3758(EftTask *task); /* the task that owns the group (guess) */
s32 func_001264F0(s32 side);
void func_00208DE8(s32 side, f32 *pos, s32 node);
void func_00283770(s32 a, f32 *dir, s32 b);
void func_002837C0(s32 a, s32 r, s32 g, s32 b, s32 alpha);
void func_00283800(s32 a, s32 r, s32 g, s32 b, s32 alpha);
void func_00283840(s32 a, s32 r, s32 g, s32 b, s32 alpha);

#endif
