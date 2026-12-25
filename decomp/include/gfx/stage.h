#ifndef GFX_STAGE_H
#define GFX_STAGE_H

#include "battle/battle_work.h"
#include "gfx/collision.h"
#include "gfx/sprite.h"
#include "sys/vu0.h"

/* A stage's file. Its parts name each other by their distance from the start of the file, in words. */

/* A piece of the stage's model. */
typedef struct {
    u16 idx; /* its place among the marks of what is drawn */
    u8 unk2;
    u8 kind;  /* of the settings that it is drawn with (guess) */
    u8 alpha; /* 0x4 */
    u8 unk5[3];
    s32 model; /* packets for the vector unit */
    s32 mtx;
} StageMesh; /* 0x10 */

/* Pieces that are seen or hidden together. */
typedef struct {
    u16 meshNum;
    u16 flags; /* 1: shown */
    s32 mesh;  /* list of StageMesh */
    s32 body;  /* StageBody of a part that flies off; 0: none */
    f32 radius;
    VuVec center;
} StageBlock; /* 0x20 */

/* A square of the ground; it is divided into four. */
typedef struct {
    s32 unk0;
    s32 child[2][2];
    s32 state; /* 0: seen, 1: in part, 2: not */
    f32 x;     /* 0x18 */
    f32 z;
    s32 level; /* 0x20: 0: the whole stage */
    s32 blockNum;
    s32 block; /* list of StageBlock */
} StageNode;

/* Where a flying part is at a time. */
typedef struct {
    f32 pos[3];
    s32 time;
    f32 angle[3]; /* in degrees */
    s32 unk1C;
} StageKey; /* 0x20 */

typedef struct {
    VuMtx mtx;
    s32 keyNum; /* 0x40: 1: it falls by itself */
    s32 key;
    s32 time; /* 0x48: of the last key */
    s32 sim;  /* 0x4C: number of the falling body; below 0: none */
} StageBody; /* 0x50 */

/* A thing that can be broken. */
typedef struct {
    s32 flags; /* 1: broken, 2: its parts fly off */
    s32 unk4;
    s32 power; /* what it still bears */
    s32 whole; /* StageBlock */
    s32 broken;
    s32 whole2;
    s32 broken2;
    s32 whole3;
    s32 broken3;
    u32 partNum; /* 0x24 */
    s32 part;    /* list of StageBlock */
    s32 end;     /* 0x2C: how long its parts fly */
    s32 time;
    s32 kind; /* 0x34 */
    s32 unk38[2];
    VuVec dir; /* 0x40: of the blow */
} StageObj; /* 0x50 */

#define STAGE_OBJ_BROKEN 1
#define STAGE_OBJ_FLYING 2

typedef struct {
    s32 flags; /* 1: already visited */
    s32 mesh;
    s32 nextNum;
    s32 next; /* list of the zones beside this one */
    s32 unk10[4];
    VuVec center; /* 0x20 */
    VuVec half;
} StageZone; /* 0x40 */

/* Pieces with the same texture. */
typedef struct {
    u16 tex;
    u16 num;
    s32 mesh;
    s32 anim; /* StageTexAnim; 0: none */
    u16 cur;  /* 0xC: the picture that is shown; 0x8000: on the way back */
    u16 unkE;
} StageDraw; /* 0x10 */

typedef struct {
    u16 flags; /* 1: there and back, 4: time for the next picture */
    u16 num;
    s32 tex; /* list of pictures */
    f32 time;
    f32 interval;
} StageTexAnim; /* 0x10 */

typedef struct {
    u16 unk0;
    u16 num;
    s32 draw;
} StageDrawList; /* 8 */

/* A thing in the stage; also the place where it stands and how much it bears. */
typedef struct {
    s32 power;
    s32 kind; /* 0x40000000: it can not be broken, 0x20000000: a thing falls out of it (guess) */
    s32 model; /* above 0: it has an own model, counted from 1 */
    s32 place; /* in bytes from the start of the block: StagePlace or a position */
} StageItem; /* 0x10 */

typedef struct {
    VuVec pos;
    f32 angle[3]; /* in degrees */
    s32 unk1C;
    f32 time; /* 0x20: of its movement */
} StagePlace;

typedef struct {
    f32 from[3];
    f32 unkC;
    f32 to[3]; /* what stands at the first place looks at the second */
    f32 unk1C;
} StageStart; /* 0x20 */

typedef struct {
    u8 isUsed;
    u8 unk1[0x1F];
} StageFxHead; /* 0x20 */

/* What the game has to know about the stage: places, light, effects. */
typedef struct {
    s32 unk0;
    u16 unk4;
    u16 itemNum; /* 0x6 */
    s32 fx;      /* 0x8: table of StageFxHead */
    s32 item;    /* 0xC */
    u8 unk10;
    u8 unk11;
    u8 unk12;
    u8 unk13;
    u8 unk14;
    u8 hasWater; /* 0x15 */
    u8 sound;    /* 0x16: number of the sounds around, below 16 */
    u8 unk17;
    f32 waterHeight; /* 0x18 */
    u8 color[4];
    VuVec unk20;
    f32 unk30[4];
    f32 lightDir[4]; /* 0x40 */
    StageStart start[2]; /* 0x50: of each side */
    StageStart startAlone; /* 0x90 (guess) */
    StageStart startAgain; /* 0xB0 (guess) */
    StageStart view[32]; /* 0xD0: places in scenes; their number is a guess */
    u8 geyser[0x1E0]; /* 0x4D0 */
    u8 smoke[0x3C0];  /* 0x6B0 */
    u8 spray[0x10];   /* 0xA70 */
} StageInfo;

typedef struct {
    f32 radius;
    f32 top;
    f32 bottom;
} StageBounds;

/* The head of a stage's file, filled in when it is used. */
typedef struct {
    s32 unk0;
    StageInfo *info;
    s32 flags; /* 0x8: 1: not drawn */
    s32 unkC;
    u32 animNum; /* 0x10 */
    s32 anim;    /* StageTexAnim */
    s32 unk18;
    s32 draw;   /* 0x1C: StageDrawList [7] */
    s32 unk20;
    s32 always; /* 0x24: what is always seen */
    u32 markNum;
    s32 mark; /* 0x2C: a byte for each StageMesh: it is drawn */
    s32 unk30[2];
    u32 zoneNum; /* 0x38 */
    s32 zone;
    s32 bounds; /* 0x40 */
    u32 objNum;
    s32 obj;
    f32 size; /* 0x4C: half of the ground's */
    s32 node; /* the first StageNode */
    s32 texFile;
    SpriteTex *tex; /* 0x58 */
    s32 *file;      /* 0x5C */
} StageWork;

#define STAGE_PART(type, ofs) ((type *)(D_00387AB0->file + (ofs)))
#define STAGE_BLOCK_LIST(ofs, i) STAGE_PART(StageBlock, STAGE_PART(s32, ofs)[i])

#define BATTLE_FLAG_2000 0x2000 /* no stage */
#define STAGE_PI 3.14159265f

extern StageWork *D_00387AB0;

/* 0x271F30: files that hold several parts */
typedef struct {
    s32 unk0[2];
    s32 num;
    s32 isFixed; /* the parts are addresses already */
    void *part[1];
} Pack;

void Pack_Fix(Pack *pack);
void *Pack_Get(Pack *pack, s32 idx);
s32 Pack_GetNum(Pack *pack);

/* stage.c */
s32 Stage_IsUsed(void);
void Stage_Reset(void);
void Stage_Init(StageWork *stage, s32 *file);
void Stage_InitFile(void);
void Stage_Term(void);

/* stage_item.c */
void StageItem_ResetTimes(void);
void StageItem_Init(void);
void StageItem_Term(void);
void StageItem_Update(void);
void StageItem_Draw(void);

/* stage_file.c */
void StageFile_Request(s32 id);
void StageFile_Start(void);
s32 Stage_GetFileId(void);
void Stage_ClearFileId(void);

/* stage_zone.c */
s32 StageZone_Find(f32 *pos);
f32 Stage_GetRadius(void);
f32 Stage_GetInnerRadius(void);
f32 Stage_GetTop(void);
f32 Stage_GetBottom(void);
s32 StageZone_FindNear(s32 zone, f32 *pos);
StageZone *StageZone_Get(s32 zone);
void StageZone_ClearFlags(void);

/* stage_load.c */
s32 StageFile_Load(u8 isFirst, s32 id);
void StageFile_Use(void);

/* stage_obj.c */
void StageObj_ResetAll(s32 flags);
s32 StageObj_Break(s32 obj, f32 *dir);
s32 StageObj_IsBroken(s32 obj);
s32 StageObj_Hit(s32 obj, s32 damage);
s32 StageObj_GetKind(s32 obj);
void StageObj_MarkParts(u8 *mark);
void StageObj_Update(void);

/* stage_info.c */
void Stage_FindInfo(StageWork *stage);
s32 Stage_GetWater(f32 *height);
void StageObj_Reset(StageObj *obj, s32 idx);
s32 Stage_GetKind(void);
s32 Stage_GetView(s32 idx, f32 *pos, f32 *angle);
s32 Stage_HasFlag10(void);
s32 Stage_HasFlag11(void);
s32 Stage_GetNext(void);

/* stage_sound.c */
void StageSound_Start(void);
void StageSound_Update(void);
void StageSound_Term(void);
void StageSound_Stop(void);
void StageSound_Restart(void);

/* stage_draw.c */
void StageDraw_SetEdge(void);

#endif
