#ifndef BATTLE_STG_COL_H
#define BATTLE_STG_COL_H

#include "battle/chara.h"

/* A stage file is addressed in words. It is divided into rectangular zones, each with its own mesh. */
typedef struct {
    s32 flags; /* 1: already visited by the search */
    s32 mesh;
    s32 nextNum;
    s32 next; /* the zones beside this one */
    s32 unk10;
    s32 objNum;
    s32 obj;
    s32 unk1C;
    VuVec center;
    VuVec half;
} StgZone; /* 0x40 */

/* A mesh of an object that can be broken. */
typedef struct {
    s32 isBroken; /* the mesh is that of the broken object */
    s32 obj;
    s32 mesh;
    s32 unkC;
} StgZoneObj; /* 0x10 */

typedef struct {
    s32 flags; /* 1: broken */
    s32 unk4[0x13];
} StgObj; /* 0x50 */

typedef struct {
    u8 unk0[8];
    s32 flags; /* 0x8: bit 0 hides the moving surfaces (guess) */
    u8 unkC[0x2C];
    u32 zoneNum;
    s32 zone;
    u8 unk40[8];
    s32 obj;
    u8 unk4C[0x10];
    s32 *file;
} StgWork;

/* What a query touched. */
typedef struct {
    u8 isHit;
    u8 isZoneHit;
    u8 isObjHit;
    u8 isWholeObjHit;
    u64 meshMask;
    u64 objMask; /* unbroken objects */
} StgColResult; /* 0x18 */

typedef struct {
    u32 num;
    s32 unk4[3];
    ColTri tri[0x40];
} StgColList;

typedef struct {
    u8 isHit;
    VuVec pos;
    ColPoly poly;
    s32 obj; /* -1: none */
} StgColHit; /* 0x50 */

/* A shadow on the ground. */
typedef struct {
    u8 unk0[0x10];
    u32 num;
    u8 unk14[0xAC];
    ColTri tri[0x80];
} StgShadowOut;

typedef struct {
    StgShadowOut *out;
    ColBox box; /* of what casts it */
    ColBox area;
} StgShadow;

void StgGround_UpdateFighter(Chara *chara);
void StgCol_SetModeAll(void);
void StgCol_SetModeObjects(void);
s32 StgCol_QueryZone(StgColResult *result, StgZone *zone, ColBox *box, void *work, ColFunc func);
s32 StgCol_FirstBit(u64 mask); /* -1: none is set */
s32 StgCol_TraceSphere(s32 zone, ColCapsule *path, f32 *pos, f32 *time, ColTri *tri);
void StgCol_UpdateFighter(Chara *chara, u8 isReset);
s32 StgCol_TraceSegment(ColSeg *seg);
s32 StgCol_GetHitPos(f32 *pos);
StgColHit *StgCol_GetHit(void);
s32 StgCol_CollectSphere(ColSphere *sphere, StgColList *list);
void StgShadow_Collect(s32 zone, StgShadow *shadow);

s32 StageZone_FindNear(s32 zone, f32 *pos); /* the zone of a place */
StgZone *StageZone_Get(s32 zone);
void StageZone_ClearFlags(void); /* no zone visited */
void StageObj_Break(s32 obj, f32 *dir); /* breaks an object */
s32 StageObj_IsBroken(s32 obj); /* is broken */
s32 StageObj_Hit(s32 obj, s32 damage); /* returns whether that breaks it */
s32 StageObj_GetKind(s32 obj); /* its kind */

extern StgWork *D_00387AB0;

#endif
