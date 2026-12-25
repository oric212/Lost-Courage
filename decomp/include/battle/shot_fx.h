#ifndef BATTLE_SHOT_FX_H
#define BATTLE_SHOT_FX_H

#include "battle/shot.h"
#include "battle/eft_task.h"
#include "gfx/tex_set.h"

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

/* What a part does in a picture. */
#define FX_BEGIN 0x1
#define FX_END 0x2
#define FX_FREE 0x4 /* at once */
#define FX_MOVE 0x8
#define FX_JUMP 0x10 /* without drawing the way there (guess) */
#define FX_SIZE 0x20
#define FX_TURN 0x40

typedef struct {
    u8 kind; /* where it is: 2: with the shot, else at a point of the fighter */
    u8 start;
    u8 end;
    u8 texIdx;
    u8 fadeOut;
    u8 type;
    u8 dirMode;
    u8 flags;
    f32 rate; /* 0x8 */
    f32 scale;
    f32 grow; /* 0x10: in each picture */
    u8 unk14;
    u8 fadeIn;
    s16 scatter; /* in percent */
    s16 ofs; /* 0x18: along the way, in percent */
    s16 ofsB;
    u8 unk1C[4];
} ShotFxPart; /* 0x20 */

typedef struct {
    u8 num;
    u8 texNum;
    u8 texSkip; /* a bit for each texture */
    u8 unk3;
    u16 hitScale; /* in percent */
    s16 hitGrow;
    u8 unk8[7];
    u8 spread;
    ShotFxPart part[SHOT_FX_PART_NUM];
} ShotFxSort; /* 0x110 */

/* Like TexSet, with 4 to 32 pictures. */
typedef struct {
    TexEntry entry[4];
    s32 num;
    s32 isSent;
    u64 unk48;
} FxTexA; /* 0x50 */

typedef struct {
    TexEntry entry[8];
    s32 num;
    s32 isSent;
    u64 unk88;
} FxTexB; /* 0x90 */

typedef struct {
    TexEntry entry[32];
    s32 num;
    s32 isSent;
    u64 unk208;
} FxTexC; /* 0x210 */

typedef struct {
    TexEntry entry[16];
    s32 num;
    s32 isSent;
    u64 unk108;
} FxTexD; /* 0x110 */

/* The textures of a sort, with their file. */
typedef struct {
    void *texFile;
    FxTexA tex;
} ShotFxTexA; /* 0x58 */

typedef struct {
    void *texFile;
    FxTexB tex;
} ShotFxTexB; /* 0x98 */

typedef struct {
    void *texFile;
    FxTexC tex;
} ShotFxTexC; /* 0x218 */

typedef struct {
    void *texFile;
    FxTexD tex;
} ShotFxTexD; /* 0x118 */

typedef struct {
    void *file[8];
    struct {
        void *file;
        FxTexC tex;
    } tex[7]; /* 0x20 */
    u8 unkEC8[0x20];
} ShotFxModels; /* 0xEE8 */

/* What all shots of a slot share: the files of each sort. */
typedef struct {
    ShotFxSort *sort; /* 16 of them, in the file */
    ShotFxTexA fx0; /* 0x8 */
    void *fx0File; /* 0x60 */
    ShotFxTexD fx1; /* 0x68 */
    void *fx1A[8]; /* 0x180 */
    void *fx1B[8]; /* 0x1A0 */
    ShotFxTexD fx2; /* 0x1C0 */
    void *fx2A; /* 0x2D8 */
    void *fx2B; /* 0x2DC */
    ShotFxTexD fx3; /* 0x2E0 */
    void *fx3A; /* 0x3F8 */
    void *fx3B; /* 0x3FC */
    ShotFxTexC fx4; /* 0x400 */
    void *fx4A[8]; /* 0x618 */
    void *fx4B[8]; /* 0x638 */
    ShotFxModels fx5; /* 0x658 */
    ShotFxTexB fx6; /* 0x1540 */
    void *fx6A[5]; /* 0x15D8 */
    void *fx6B[5]; /* 0x15EC */
    ShotFxTexD fx7; /* 0x1600 */
    void *fx7A[5]; /* 0x1718 */
    void *fx7B[5]; /* 0x172C */
    ShotFxTexB fx9; /* 0x1740 */
    void *fx9A[5]; /* 0x17D8 */
    void *fx9B[5]; /* 0x17EC */
    ShotFxTexD fx10; /* 0x1800 */
    void *fx10A[8]; /* 0x1918 */
    void *fx10B[8]; /* 0x1938 */
    ShotFxTexD fx11; /* 0x1958 */
    void *fx11A[8]; /* 0x1A70 */
    void *fx11B[8]; /* 0x1A90 */
    ShotFxTexD fx12; /* 0x1AB0 */
    void *fx12A[4]; /* 0x1BC8 */
    void *fx12B[4]; /* 0x1BD8 */
    ShotFxTexD fx13; /* 0x1BE8 */
    void *fx13A[8]; /* 0x1D00 */
    void *fx13B[8]; /* 0x1D20 */
    ShotFxTexD fx14; /* 0x1D40 */
    void *fx14A[4]; /* 0x1E58 */
    void *fx14B[4]; /* 0x1E68 */
    ShotSlot *slot; /* 0x1E78 */
    s32 unk1E7C;
} ShotFxGroup; /* 0x1E80 */

/* What is to be seen of the parts, of each sort. */
typedef struct {
    f32 scale[SHOT_FX_SORT_NUM][SHOT_FX_PART_NUM];
    struct {
        s32 kind;
        void *task;
    } fx8[8]; /* 0x200 */
    EftTask *fx0; /* 0x240 */
    void *fx1[8];
    void *fx2; /* 0x264 */
    void *fx3;
    void *fx4[8]; /* 0x26C */
    s32 fx5[7]; /* 0x28C */
    void *fx6[5]; /* 0x2A8 */
    void *fx7[5]; /* 0x2BC */
    void *fx9[5]; /* 0x2D0 */
    void *fx10[8]; /* 0x2E4 */
    void *fx11[8]; /* 0x304 */
    void *fx12[4]; /* 0x324 */
    void *fx13[8]; /* 0x334 */
    void *fx14[4]; /* 0x354 */
} ShotFxSet; /* 0x364 */

/* The pictures of one shot. */
typedef struct {
    u8 shown[SHOT_FX_SORT_NUM][SHOT_FX_PART_NUM];
    f32 unk80[8];
    f32 unkA0[8];
    f32 startSize[8]; /* 0xC0 */
    f32 scale; /* 0xE0: of the radius that hits */
    ShotFxSet set[2]; /* one for each end of a line */
} ShotFx; /* 0x7AC */

typedef union {
    f32 f[4];
    struct {
        f32 x;
        f32 y;
        f32 z;
        f32 w;
    } v;
} __attribute__((aligned(16))) ShotPoint;

/* Where on the fighter a shot begins and ends: one entry for each event of the motion. */
typedef struct {
    s32 flags;
    s32 pointFlags;
    s32 unk8[2];
    struct {
        struct {
            s32 node;
            ShotPoint pos;
        } at[2]; /* begin and end */
    } line[6];
    struct {
        s32 node;
        ShotPoint pos;
    } point[6]; /* 0x190 */
} ShotNodes; /* 0x250 */

/* One of several shots that an attack fires at once. */
typedef struct {
    ShotSlot *slot;
    ShotFxGroup *group;
    ShotNodes *nodes;
    f32 *pos;
    f32 *dir; /* 0x10 */
    s32 idx;
    s32 num;
    s32 start; /* which parts of the picture it has: those that start then */
    s32 mode; /* 0x20 */
    f32 time; /* until it ends, in seconds; 0: until it hits */
    f32 size;
    f32 speed;
} ShotRayParam; /* 0x30 */

void ShotFx_GetFiles(ShotSlot *slot, void **out, s32 num, s32 first);
void ShotFx_FreeFiles(void **file, s32 num);
s32 ShotFx_Load(ShotSlot *slot, ShotFxGroup *group);
void ShotFx_Unload(ShotFxGroup *group);
void ShotFx_ResetTex(ShotFxGroup *group);
u8 ShotFx_GetSpread(ShotFxGroup *group);
void ShotFx_Init(ShotFxGroup *group, ShotFx *fx);
void ShotFx_Term(ShotFxGroup *group, ShotFx *fx);
s32 ShotFx_GetAction(s32 side, ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part, s32 isHit, s32 isOver);
s32 ShotFx_FindAction(s32 side, ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part, s32 isHit, s32 isOver, s32 events);
s32 ShotFx_GetHitAction(ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part);
void ShotFx_Update5(ShotFxGroup *group, ShotFxPart *part, void *file, s32 *model, s32 what, s32 side,
                    f32 rate, f32 startSize, f32 *pos, f32 size, f32 scale, f32 *dir, f32 *curScale);
void ShotFx_UpdatePart(ShotSlot *slot, ShotFxGroup *group, ShotFx *fx, ShotNodes *nodes, f32 *pos, f32 *dir, s32 sort,
                       s32 idx, f32 size, s32 idxB, s32 what);
void ShotFx_CheckEnd(ShotFx *fx);
s32 ShotFx_IsShown(ShotFxGroup *group, ShotFx *fx);
void ShotNodes_UpdateSide(s32 side, ShotNodes *nodes);
void ShotNodes_Follow(s32 side, ShotNodes *nodes, s32 events);
void ShotNodes_Update(ShotSlot *slot, ShotNodes *nodes);
void ShotNodes_FollowSlot(ShotSlot *slot, ShotNodes *nodes, s32 events);
void ShotFx_GrowHit(ShotFxGroup *group, ShotFx *fx);
f32 ShotFx_GetHitScale(ShotFx *fx);
void ShotFx_TellFighter(s32 side, ShotSlot *slot);

/* The single shots of an attack that fires several, in shot_ray.c. */
EftTask *ShotRay_Create(ShotRayParam *param);
s32 ShotRay_Finish(EftTask *task);
s32 ShotRay_Free(EftTask *task);
s32 ShotRay_IsReady(EftTask *task); /* 0: it has ended */
s32 ShotRay_IsFree(EftTask *task);
s32 ShotRay_Hold(EftTask *task, u8 isHeld, f32 *pos);
s32 ShotRay_SetDir(EftTask *task, f32 *dir);
s32 ShotRay_SetStill(EftTask *task, u8 isOn);
s32 ShotRay_SetNoHit(EftTask *task, u8 isOn);
s32 ShotRay_SetHitFlag80(EftTask *task, u8 isOn);
s32 ShotRay_SetHitFlag10(EftTask *task);
s32 ShotRay_SetDelay(EftTask *task, f32 delay);

s32 EftAim_GetDir(f32 *dir, f32 *pos, s32 side);
EftTask *func_001F3758(EftTask *task); /* the task that owns the group (guess) */
s32 func_001264F0(s32 side);
void func_00208DE8(s32 side, f32 *pos, s32 node);
void func_00283770(s32 a, f32 *dir, s32 b);
void func_002837C0(s32 a, s32 r, s32 g, s32 b, s32 alpha);
void func_00283800(s32 a, s32 r, s32 g, s32 b, s32 alpha);
void func_00283840(s32 a, s32 r, s32 g, s32 b, s32 alpha);

#endif
