#ifndef BATTLE_COM_H
#define BATTLE_COM_H

#include "sys/vu0.h"

#define COM_QUEUE_MAX 32

/* What a sequence of buttons waits for before its next step. */
typedef struct {
    u16 hold;  /* buttons */
    u16 press; /* buttons, pressed again and again */
    u16 start; /* also pressed in the first frames */
    u16 flags; /* what ends the sequence */
    s16 motion; /* go on when the fighter is in it; from 10000 on a group of motions; negative: see `cond` */
    s8 cond;
    s8 arg;
} ComStep; /* 0xC */

/* The sequences, from the battle file; offsets until Com_BindData. */
typedef struct {
    s32 num;
    s32 *stepNum;
    ComStep **step;
} ComData;

/* The sequence that is played and those that wait. */
typedef struct {
    s32 id;   /* -1: none */
    s32 mask; /* groups of decisions that may interrupt it */
    s32 queue[COM_QUEUE_MAX];
    s32 queueMask[COM_QUEUE_MAX];
    s32 head;
    s32 tail;
    s32 step;  /* -1: past the last one */
    s32 frame; /* of the step */
    s32 wait;  /* frames in a motion that does not belong to the sequence */
    s32 motion;
    u8 isBusy;
} ComSeq; /* 0x124 */

/* What the opponent knows about the fight. */
typedef struct {
    u8 unk0[0x18];
    u32 unk18;
    u8 unk1C[4];
    u8 unk20;
    VuVec unk30;
    u8 unk40[0x30];
    f32 dist; /* to the other fighter */
    u8 unk74[0x10];
    f32 unk84;
    u8 unk88[4];
    u32 unk8C;
    s32 unk90;
    u8 unk94[0x8C];
    f32 unk120;
    u8 unk124;
    u8 unk125;
    u8 unk126[0xA];
    s32 unk130;
    f32 unk134;
    u8 unk138[0x10];
    u8 unk148;
} ComState; /* 0x150 */

/* A fighter that the console controls. */
typedef struct {
    s32 side;
    s32 chara;
    s32 speed; /* guess: 0 .. 4, how fast it presses buttons again */
    s32 level; /* guess */
    s8 stick[4];
    u32 pad;
    u8 unk18[0xC];
    s8 unk24[4];
    u32 dirs; /* the directions as they are now */
    u8 unk2C[0xC];
    ComSeq seq;
    u8 unk15C[0xA88];
    s32 unkBE4;
    u8 unkBE8[0x448];
    f32 unk1030;
    u8 unk1034[0x4C];
    ComState state;
    void *unk11D0;
    void *unk11D4;
    s32 unk11D8;
    s32 unk11DC;
    s32 unk11E0;
    s32 unk11E4;
    s32 unk11E8;
    u8 unk11EC;
} ComWork; /* 0x11F0 */

typedef struct {
    u8 unk0[8];
    s32 num;
    u8 unkC[0x3C];
    VuVec *point;
} ComNodes;

typedef struct {
    ComWork *work;
    s32 num;
    s32 frame;
    ComData *data;
    ComNodes *nodes;
} ComSys; /* 0x14 */

void Com_BindFiles(void);
void Com_ResetAll(void);
void Com_Rebind(void);
void Com_RebindSide(s32 side);
void Com_Init(s32 num);
void Com_Term(void);
void Com_Update(void);
s32 Com_GetMotion(ComWork *com);
f32 Com_GetMotionRate(ComWork *com);
f32 Com_GetMotionLength(ComWork *com);
f32 Com_GetMotionSpeed(ComWork *com);
f32 Com_GetMotionStep(ComWork *com);

void Com_BindData(void);
void Com_InitSeq(ComWork *com);
u8 Com_RunSeq(ComWork *com);
void Com_BindSide(ComWork *com);
void Com_Think(ComWork *com);
void Com_Queue(ComWork *com, s32 id, s32 mask);
void Com_Stop(ComWork *com);
s32 Com_GetMask(ComWork *com);
ComWork *func_00125FF0(s32 idx);
void *func_00126040(ComWork *com);                 /* its fighter */
s32 func_00126058(ComWork *com, s32 word, s32 bit); /* a bit of the fighter's state */

extern ComSys *gCom;

#endif
