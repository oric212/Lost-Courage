#ifndef BATTLE_CHARA_POSE_H
#define BATTLE_CHARA_POSE_H

#include "battle/chara.h"
#include "battle/chara_model.h"
#include "sys/vu0.h"

/* Motions of the models and what follows from them: places of the parts, marks, shapes for the hit tests. */

#define POSE_NODES 71 /* parts that a motion moves */

/* A turn is packed into 64 bits, see Quat_Unpack64. */
typedef struct {
    f32 x;
    f32 y;
    f32 z;
    u32 time;
    u32 turnLo;
    u32 turnHi;
} MotionKey; /* 0x18 */

typedef struct {
    u32 lo;
    u32 hi;
} MotionTurn;

/* How one part moves: MotionKey[num], or MotionTurn[num] and then u16[num], their times. */
typedef struct {
    u16 flags; /* 1: only turns */
    u16 num;
    MotionKey key[1];
} MotionTrack;

/* Something that a motion does at some time. */
typedef struct {
    u32 bitsLo; /* 1: an attack begins, 2: it ends, others: see CharaMotion_HasMark */
    u32 bitsHi;
    u16 from;
    u16 to;    /* for an attack: where its size stands in the file, in words */
    s32 nodes; /* one bit for each part of the body */
} MotionMark; /* 0x10 */

typedef struct {
    u8 unk0;
    u8 markNum;
    u16 end;
    u16 unk4;
    u16 track[POSE_NODES]; /* where they stand, in words; 0: none */
    MotionMark mark[1];    /* 0x94 */
} MotionFile;

/* The motion in play, and a second one that is mixed into it. */
typedef struct {
    u32 mode; /* MOTION_* */
    u16 id;
    u16 mixId;
    f32 end;
    f32 mixEnd;
    f32 time; /* 0x10 */
    f32 oldTime;
    f32 speed;
    f32 blend; /* 0x1C: how much of the place before the motion is left */
    f32 blendStep;
    f32 mix; /* 0x24: how much of the second motion */
    MotionFile *file;
    MotionFile *mixFile;
    u16 key[POSE_NODES]; /* 0x30: the last key that was used, for each part */
    u16 mixKey[POSE_NODES];
} CharaMotion; /* 0x14C */

#define MOTION_STOP 0
#define MOTION_ONCE 1
#define MOTION_LOOP 2

#define POSE_MARKS 8

/* The attack of the current motion, and its marks. The first part is CharaAttack. */
typedef struct {
    f32 offset[3];
    s32 nodes;
    f32 size[3];
    s8 num;
    s8 current; /* negative: none */
    s8 markNum;
    u8 isSphere;
    s32 node; /* 0x20: the part that a mark named (guess) */
    f32 scale;
    u64 mark[POSE_MARKS]; /* 0x28 */
    s32 markNodes[POSE_MARKS];
} PoseAttack; /* 0x88 */

/* A part of the model in play, see ModelNode. */
typedef struct PoseNode {
    VuMtx mtx;
    VuMtx unk40; /* before mtx was made (guess) */
    VuVec pos;   /* 0x80 */
    VuVec turn;
    VuVec oldPos; /* 0xA0 */
    VuVec oldTurn;
    VuVec restPos; /* 0xC0: in the space of the model */
    s32 flags;     /* 0xD0; 1: mtx is made */
    s32 id;
    struct PoseNode *prev;
    struct PoseNode *next;
} PoseNode; /* 0xE0 */

/* See ModelPart. */
typedef struct {
    s32 size;
    u16 popNum; /* so many matrices are taken off the stack behind it */
    u16 isLast;
    u16 hasBox;
    u16 id;
    s32 unkC;
    VuVec boxPos; /* 0x10 */
    u8 unk20[0x10];
    VuVec pos;  /* 0x30 */
    VuVec unk40;
    VuVec half; /* 0x50 */
} PosePart;

/* A file of the model with its measures. */
typedef struct {
    u8 unk0[0x40];
    f32 height; /* 0x40 (guess): motions of other models are fitted by it */
    f32 radius; /* 0x44: negative: twice that of the body */
} PoseSize;

/* Turns that are added to single parts. */
typedef struct {
    VuVec turn[3];
    f32 rate[2]; /* of the second and the third one */
    s32 unk38[2];
} PoseTurn; /* 0x40 */

typedef struct {
    VuMtx mtx;
    VuVec pos;
    VuVec angle;
    u16 unk60;
    u16 unk62;
    f32 unk64;
    f32 unk68;
    u8 isOn; /* 0x6C (guess) */
} PoseOld; /* 0x70 */

typedef struct {
    VuVec pos;
    VuVec angle;
    VuVec nodePos; /* 0x20 */
    VuVec oldPos;
    VuVec oldAngle; /* 0x40 */
    s32 unk50;
    f32 scale;
    u8 unk58[8];
    VuMtx mtx;     /* 0x60 */
    VuMtx inverse; /* 0xA0 */
    PoseOld old;   /* 0xE0 */
} PoseCoord; /* 0x150 */

/* The corners of a ColObb, first unturned. */
typedef struct {
    VuVec center;
    VuVec half;
    VuVec axis[3];
    VuMtx mtx; /* 0x50 */
    VuVec corner[8];
    VuVec point[8]; /* 0x110 */
} PoseObb; /* 0x190 */

/* A part of the body for the hit tests, see CharaPart. */
typedef struct {
    s32 flags; /* 1: the last one */
    s32 id;
    PosePart *part;
    PoseNode *node;
    VuVec center; /* 0x10 */
    ColSphere sphere;
    PoseObb obb; /* 0x40 */
} PoseShape; /* 0x1D0 */

typedef struct {
    s32 num;
    f32 radius;
    s32 unk8[2];
    PoseShape shape[1];
} PoseShapeFile;

/* See CharaBody. */
typedef struct {
    PoseShape *shape;
    s32 unk4[3];
    ColSphere stage[2]; /* 0x10: against the stage, this picture and the last one in turn */
    ColSphere *sphere;  /* 0x50 */
    ColSphere *oldSphere;
    s32 current; /* 0x58 */
    s32 unk5C;
    VuVec push;
    ColBox box; /* 0x70 */
    ColBox moveBox;
    ColBox drawBox; /* 0xA0: around the parts of the model */
    f32 height;     /* 0xB8 (guess): radius of the shapes' file */
    f32 unkBC[3];
    f32 radius; /* 0xC8 */
    f32 stageRadius;
} PoseBody; /* 0xD0 */

/* The same as CharaModel, and the parts of a fighter behind it. */
typedef struct {
    s32 idx;
    s32 chara;
    s32 variant;
    s32 isUsed;
    s32 view; /* 0x10 */
    s32 unk14;
    ModelDesc *desc;
    ModelFiles files; /* 0x1C */
    u8 unk994[0xC];
    PoseCoord coord; /* 0x9A0 */
    ModelDraw draw;  /* 0xAF0 */
    u8 unkBC0[0x10];
    CharaMotion motion; /* 0xBD0 */
    PoseTurn turn;      /* 0xD20 */
    PoseAttack attack;  /* 0xD60 */
    ModelNodeList nodes; /* 0xDE8 */
    u8 unkDF0[0x50];
    VuVec addTurn; /* 0xE40: an angle for part 0x31 */
    u8 unkE50[0xC];
    u8 isBorrowed; /* 0xE5C (guess): its motions are made for another size */
    u8 unkE5D[0x93];
    PoseBody body; /* 0xEF0 */
    u8 unkFC0[0x560];
    u8 unk1520[0x2060];
    u8 motionBuf[0xA800]; /* 0x3580: the motion unpacked */
    u8 mixBuf[0xA800];    /* 0xDD80 */
} PoseChara; /* 0x18580 */

/* CharaModelWork, with the fields that this file uses. */
typedef struct {
    u8 (*chara)[CHARA_SIZE];
    s32 charaNum;
    CharaModel *model;
    s32 modelNum;
    ModelNode node[MODEL_NODES];
    ModelNode *freeNodes; /* 0x38010 */
    s32 nodeNum;
    s32 unk38018[2];
    s32 slotMask;
    s32 unk38024[3];
    f32 light[4]; /* 0x38030 (guess): a direction */
    u8 unk38040[0x40];
    ModelTex *tex; /* 0x38080 */
    u8 color[256];
    CharaModel *view[MODEL_VIEWS]; /* 0x38184 */
    u8 *still;                     /* 0x38204: for each of the first 49 motions of a scene, what to clear */
    f32 (*restPos)[3];             /* 0x38208: places of the parts in the model that motions are made for */
    s32 unk3820C;
} PoseWork; /* 0x38210 */

#define POSE_WORK ((PoseWork *)gCharaModels)

void CharaWork_Init(s32 kind);
void CharaWork_Term(void);
void CharaMotion_FitChara(PoseChara *chara, PoseChara *other);
void CharaMotion_Fit(PoseChara *chara, MotionFile *file);
void MotionTrack_Get(MotionTrack *track, f32 *pos, f32 *turn, u16 *key, f32 time);
void MotionTrack_GetTurn(MotionTrack *track, f32 *turn, u16 *key, f32 time);
MotionFile *CharaMotion_Unpack(PoseChara *chara, u8 *buf, s32 motion, s32 *out);
void CharaPose_Reset(PoseChara *chara);
void CharaMotion_Play(PoseChara *chara, s32 id, s32 mode, u8 isFromStart, u8 isExtra);
void CharaMotion_SetMode(PoseChara *chara, s32 mode);
void SceneMotion_FixAll(PoseChara *chara);
void CharaPose_MakeMatrix(PoseChara *chara);

#endif
