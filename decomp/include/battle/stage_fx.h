#ifndef BATTLE_STAGE_FX_H
#define BATTLE_STAGE_FX_H

#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/tex_set.h"
#include "sys/vu0.h"

/* The dust, stones and rings of the ground: one object with nine lists of parts and a count of the used ones of each. */

#define STAGE_FX_A_NUM 32
#define STAGE_FX_C_NUM 25
#define STAGE_FX_D_NUM 18
#define STAGE_FX_I_NUM 30

#define STAGE_FX_E_NUM 30
#define STAGE_FX_F_NUM 30
#define STAGE_FX_G_NUM 25

/* StageFxA.kind */
#define STAGE_FX_A_PLAIN 0
#define STAGE_FX_A_THROWN 1 /* leaves others on its way */
#define STAGE_FX_A_TRAIL 2  /* what it leaves */
#define STAGE_FX_A_FLASH 3

/* A picture that faces the camera, flies and changes its colour. */
typedef struct {
    u8 unk0[0x10];
    VuVec move;
    VuPoint pos; /* 0x20 */
    VuVec colorFrom;
    VuVec color; /* 0x40 */
    VuVec colorTo;
    f32 accel; /* 0x60: up */
    f32 drag;  /* the divisor of what the movement loses, 0: nothing */
    f32 speed; /* 0x68 */
    f32 size;
    f32 sizeStep; /* 0x70 */
    f32 sizeMax;
    f32 angle; /* 0x78: in degrees */
    f32 turn;
    f32 rate; /* 0x80: from 1 to 0 */
    f32 rateStep;
    f32 age;   /* 0x88 */
    f32 light; /* times the stage's colour */
    u8 tex;    /* 0x90 */
    u8 layer;
    u8 kind;
    s8 delay;
    s32 colorIdx; /* 0x94: -1: none */
    u8 leavesTrail;
    u8 isUsed; /* 0x99 */
    u8 unk9A[6];
} StageFxA; /* 0xA0 */

typedef struct {
    s32 idx;
    u32 frame;
    u8 state; /* 0x8: 2 and 3 set by StageFx_SetKind */
    u8 unk9[3];
    u32 mask;     /* 0xC: of the running times */
    f32 timer[1]; /* 0x10 */
} StageFxSide; /* 0x14 */

/* The parts of the other lists wait, then fly and fade. */
#define STAGE_FX_WAITS 0
#define STAGE_FX_RUNS 1

/* A cloud of dust that faces the camera. */
typedef struct {
    s32 side; /* the fighter it stays with, see `follows` */
    VuVec pos;   /* 0x10 */
    VuVec dir;   /* 0x20 */
    VuVec color; /* 0x30: only the alpha is drawn */
    VuVec colorTo;
    VuVec colorStep; /* 0x50 */
    f32 speed;       /* 0x60 */
    f32 speedRate;
    f32 size; /* 0x68 */
    f32 sizeStep;
    f32 sizeMax; /* 0x70: grows slower from here */
    f32 angle;
    f32 turn; /* 0x78 */
    f32 rise;
    f32 fadeTime; /* 0x80: how many pictures it takes to vanish */
    f32 delay;
    f32 light; /* 0x88 */
    u8 state;
    u8 follows;
    u8 tex;
    u8 layer;
    u8 isUsed; /* 0x90 */
    u8 isShown;
    u8 unk92[0xE];
} StageFxB; /* 0xA0 */

/* A ring that lies on the ground. */
typedef struct {
    s32 side;
    VuVec pos; /* 0x10 */
    VuVec dir;
    VuPoint up; /* 0x30 */
    f32 speed;  /* 0x40 */
    f32 speedRate;
    f32 size; /* 0x48 */
    f32 sizeStep;
    f32 sizeMax; /* 0x50 */
    f32 unk54;
    f32 alphaMax; /* 0x58 */
    f32 alpha;
    f32 alphaStep; /* 0x60 */
    f32 rise;
    f32 fadeTime; /* 0x68 */
    f32 delay;
    f32 light; /* 0x70 */
    u8 unk74;
    u8 unk75;
    u8 unk76;
    u8 state;
    u8 follows; /* 0x78 */
    u8 tex;
    u8 layer;
    u8 isUsed; /* 0x7B */
    u8 isShown;
    u8 unk7D[3];
} StageFxC; /* 0x80 */

/* A stone that leaves dust on its way. */
typedef struct {
    VuPoint pos;
    VuPoint move; /* 0x10 */
    f32 speed;    /* 0x20 */
    f32 speedRate;
    f32 size; /* 0x28 */
    f32 sizeStep;
    f32 angle; /* 0x30 */
    f32 turn;
    f32 alpha; /* 0x38 */
    f32 alphaStep;
    f32 accel; /* 0x40: up */
    f32 life;
    f32 delay; /* 0x48 */
    f32 light;
    s32 frame; /* 0x50 */
    u8 r;      /* 0x54: of the dust */
    u8 g;
    u8 b;
    u8 state;
    u8 tex; /* 0x58 */
    u8 layer;
    u8 leavesDust;
    u8 isUsed; /* 0x5B */
    u8 isShown;
    u8 unk5D[3];
} StageFxD; /* 0x60 */

/* Like StageFxB, but it stands in the scene. */
typedef struct {
    VuVec pos;
    VuVec dir; /* 0x10: in the camera's directions, added to `pos`; this one moves */
    VuVec up;  /* 0x20: the way it moves */
    VuVec color;
    VuVec colorTo; /* 0x40 */
    VuVec colorStep;
    f32 speed; /* 0x60 */
    f32 speedRate;
    f32 size; /* 0x68 */
    f32 sizeStep;
    f32 sizeMax; /* 0x70 */
    f32 angle;
    f32 turn; /* 0x78 */
    f32 rise;
    f32 fadeTime; /* 0x80 */
    f32 delay;
    f32 depth;
    u8 state; /* 0x8C */
    u8 unk8D; /* picture */
    s8 unk8E; /* added to it, -1: nothing */
    u8 unk8F; /* layer */
    u8 isUsed; /* 0x90 */
    u8 isShown;
    u8 unk92[0xE];
} StageFxE; /* 0xA0 */

/* StageFxF.flags and those of the lists behind it: what still changes */
#define STAGE_FX_FADES 0x2
#define STAGE_FX_GROWS 0x4

/* A picture that shoots up in front of the camera, stays and fades. */
typedef struct {
    VuVec pos;
    VuVec offset; /* 0x10: in the camera's directions, this one moves */
    VuVec dir;    /* 0x20 */
    u8 unk30[4];
    f32 speed;
    f32 speedRate; /* 0x38 */
    f32 angle;
    f32 turn; /* 0x40 */
    f32 size;
    f32 sizeStep; /* 0x48 */
    f32 sizeTo;
    f32 alpha; /* 0x50 */
    f32 alphaStep;
    f32 alphaTo; /* 0x58 */
    f32 rise;
    f32 delay; /* 0x60 */
    f32 light;
    u8 r; /* 0x68: not used */
    u8 g;
    u8 b;
    u8 state;
    u8 flags; /* 0x6C */
    u8 tex;
    u8 layer;
    u8 isUsed;
    u8 isShown; /* 0x70 */
    u8 unk71[0xF];
} StageFxF; /* 0x80 */

/* The same without a movement. */
typedef struct {
    VuVec pos;
    VuVec offset; /* 0x10 */
    f32 size;     /* 0x20 */
    f32 sizeStep;
    f32 sizeTo; /* 0x28 */
    f32 alpha;
    f32 alphaStep; /* 0x30 */
    f32 alphaTo;
    f32 angle; /* 0x38 */
    f32 delay;
    f32 light; /* 0x40 */
    u8 r;      /* not used */
    u8 g;
    u8 b;
    u8 state;
    u8 flags; /* 0x48 */
    u8 tex;
    u8 layer;
    u8 isUsed;
    u8 isShown; /* 0x4C */
    u8 unk4D[3];
} StageFxG; /* 0x50 */

/* Dust that flies along the ground in a bend. */
typedef struct {
    VuPoint pos;
    VuPoint uv; /* 0x10: the part of the picture, two corners */
    f32 speed;  /* 0x20 */
    f32 speedRate;
    f32 size; /* 0x28 */
    f32 sizeStep;
    f32 sizeTo; /* 0x30 */
    f32 alpha;
    f32 alphaStep; /* 0x38 */
    f32 alphaTo;
    f32 course; /* 0x40: the direction in degrees */
    f32 courseStep;
    f32 courseRate; /* 0x48 */
    f32 angle;
    f32 turn; /* 0x50 */
    f32 rise;
    f32 delay; /* 0x58 */
    f32 light;
    u8 r; /* 0x60: not used */
    u8 g;
    u8 b;
    u8 state;
    u8 flags; /* 0x64 */
    u8 tex;
    u8 layer;
    u8 isUsed;
    u8 isShown; /* 0x68 */
    u8 unk69[7];
} StageFxH; /* 0x70 */

/* A ring that spreads out, tilted between the ground and a direction. */
typedef struct {
    VuPoint pos;
    VuVec unk10;
    VuVec up;    /* 0x20 */
    f32 tilt;    /* 0x30: 0: lies on the ground, 1: looks along `up` */
    f32 size;    /* 0x34 */
    f32 sizeStep;
    f32 sizeStepRate;
    f32 alpha; /* 0x40 */
    f32 alphaStep;
    f32 alphaTo; /* 0x48 */
    f32 unk4C;
    f32 unk50; /* rises by 0.005 in each picture */
    f32 delay;
    f32 light; /* 0x58 */
    u8 r;      /* 0x5C: not used */
    u8 g;
    u8 b;
    u8 state;
    u8 flags; /* 0x60 */
    u8 tex;
    u8 layer;
    u8 isUsed;
    u8 isShown; /* 0x64 */
    u8 unk65[0xB];
} StageFxI; /* 0x70 */

typedef struct {
    StageFxA listA[STAGE_FX_A_NUM];
    StageFxSide *side; /* 0x1400: two */
    StageFxB *listB;
    StageFxC *listC; /* 0x1408 */
    StageFxD *listD;
    StageFxE *listE; /* 0x1410 */
    StageFxF *listF;
    StageFxG *listG; /* 0x1418 */
    StageFxH *listH;
    StageFxI *listI; /* 0x1420 */
    s32 numA;        /* 0x1424: how many are used */
    s32 numB;
    s32 numC;
    s32 numD; /* 0x1430 */
    s32 numE;
    s32 numF;
    s32 numG;
    s32 numH;     /* 0x1440 */
    s32 numI;     /* 0x1444 */
    VuMtx toView; /* 0x1450: the camera's directions, without its place */
    u8 isShown;   /* 0x1490 */
    u8 kind;      /* 0x1491: of the ground's dust; 0: the stage has none */
    VuVec color;  /* 0x14A0 */
    TexSet tex;   /* 0x14B0 */
    s32 maxH;     /* 0x16B8 */
    s32 maxI;
    s32 maxB; /* 0x16C0 */
} StageFx;    /* 0x16D0 */

extern StageFx *gStageFx;

#endif
