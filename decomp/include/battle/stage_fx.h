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

typedef struct {
    u8 unk0[0x99];
    u8 isUsed; /* 0x99 */
    u8 unk9A[6];
} StageFxA; /* 0xA0 */

typedef struct {
    s32 idx;
    s32 unk4;
    u8 state; /* 0x8: 2 and 3 set by StageFx_SetKind */
    u8 unk9[3];
    u32 mask; /* 0xC */
    u8 unk10[4];
} StageFxSide; /* 0x14 */

typedef struct {
    u8 unk0[0x90];
    u8 isUsed; /* 0x90 */
    u8 unk91[0xF];
} StageFxB; /* 0xA0 */

typedef struct {
    u8 unk0[0x7B];
    u8 isUsed; /* 0x7B */
    u8 unk7C[4];
} StageFxC; /* 0x80 */

typedef struct {
    u8 unk0[0x5B];
    u8 isUsed; /* 0x5B */
    u8 unk5C[4];
} StageFxD; /* 0x60 */

typedef struct {
    u8 unk0[0x70];
} StageFxH;

typedef struct {
    StageFxA listA[STAGE_FX_A_NUM];
    StageFxSide *side; /* 0x1400: two */
    StageFxB *listB;
    StageFxC *listC; /* 0x1408 */
    StageFxD *listD;
    void *listE; /* 0x1410 */
    void *listF;
    void *listG; /* 0x1418 */
    StageFxH *listH;
    StageFxH *listI; /* 0x1420 */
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
