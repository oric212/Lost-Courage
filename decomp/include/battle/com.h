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
    u32 blast[7]; /* guess: of the other fighter, on its way */
    u8 unk1C[4];
    u8 unk20;
    VuVec unk30;
    u8 unk40[0x30];
    f32 dist; /* to the other fighter */
    u8 unk74[8];
    f32 angle; /* guess */
    u8 unk80[4];
    f32 unk84;
    f32 unk88;
    u32 unk8C;
    s32 motion; /* of the other fighter */
    s32 unk94;
    f32 unk98;
    f32 unk9C;
    f32 unkA0;
    s32 unkA4;
    f32 unkA8;
    f32 unkAC;
    f32 unkB0;
    f32 unkB4;
    f32 unkB8;
    f32 unkBC;
    f32 unkC0;
    f32 unkC4;
    f32 unkC8;
    f32 unkCC;
    f32 unkD0;
    f32 unkD4;
    f32 unkD8;
    f32 unkDC;
    f32 unkE0;
    f32 unkE4;
    f32 unkE8;
    f32 unkEC;
    f32 unkF0;
    f32 unkF4;
    f32 unkF8;
    u8 unkFC[8];
    f32 unk104;
    f32 unk108;
    f32 unk10C;
    f32 unk110;
    f32 unk114;
    s32 unk118;
    s32 unk11C;
    f32 unk120;
    u8 unk124;
    u8 unk125;
    u8 unk126[0xA];
    s32 unk130;
    f32 unk134;
    s32 unk138;
    s32 unk13C;
    s32 unk140;
    s32 unk144;
    u8 unk148;
} ComState; /* 0x150 */

/* What the opponent does with its controller. */
typedef struct {
    u8 stick[4]; /* 0x80: middle */
    u32 pad;     /* buttons */
    s32 frame;
    f32 angle; /* of a stick that is turned round */
    f32 swing;
} ComPad; /* 0x14 */

/* Eight tests and the sequences that follow when all are true. */
typedef struct {
    u8 test[16]; /* kind and number of each */
    u8 seq[8]; /* 0xFF: none */
    u8 group;
    s32 mask;
} ComRule; /* 0x20 */

typedef struct {
    s32 num;
    u8 unk4[0xC];
    ComRule rule[1];
} ComRules;

/* A fighter that the console controls. */
typedef struct {
    s32 side;
    s32 chara;
    s32 speed; /* guess: 0 .. 4, how fast it presses buttons again */
    s32 level; /* guess */
    ComPad pad;
    ComPad prevPad;
    ComSeq seq;
    u8 unk15C[0xA88];
    s32 unkBE4;
    u8 unkBE8[0x448];
    f32 unk1030;
    u8 unk1034[0x1C];
    VuVec unk1050;
    u8 unk1060[0x20];
    ComState state;
    ComRules *rules;
    ComRule *rule;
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

s32 Com_Choose(ComWork *com);
void Com_StartRule(ComWork *com, s32 idx);

void Com_ClearPad(ComWork *com);
void Com_StickTo(ComWork *com, f32 *pos, f32 near, f32 rate);
void Com_Mash(ComWork *com, s32 button);
void Com_SwingStick(ComWork *com);
void Com_TurnStick(ComWork *com);
u32 Com_GetPadState(s32 side, u8 *stick);
void Com_Queue(ComWork *com, s32 id, s32 mask);
void Com_Stop(ComWork *com);
s32 Com_GetMask(ComWork *com);
ComWork *func_00125FF0(s32 idx);
void *func_00126040(ComWork *com);                 /* its fighter */
s32 func_00126058(ComWork *com, s32 word, s32 bit); /* a bit of the fighter's state */

extern ComSys *gCom;

#endif
