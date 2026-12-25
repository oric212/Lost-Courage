#include "common.h"
#include "battle/battle_scene.h"
#include "battle/emitter.h"
#include "sys/lib.h"

/* An effect at the body of a fighter, for as long as a state of the fighter lasts (which one is not known). */

#define BODY_FILE 0x31
#define BODY_KIND_NUM 1
#define BODY_SCALE_MIN 0.7f
#define SIDE_NUM 2
#define NODE_CENTER 3

typedef struct {
    s32 side;
    s32 kind;
    s32 flags;
    s32 node;
    f32 scale; /* 0x10 */
    VuVec pos; /* 0x20 */
    VuVec dir;
    EftTask *task; /* 0x40 */
    EftTask *whirl;
} BodyFxSlot; /* 0x50 */

typedef struct {
    void *file;
    EmitTexSet tex; /* 0x8 */
    s32 unk110[2];
    void *fileA; /* 0x118 */
    void *fileB;
} BodyFxTex; /* 0x120 */

typedef struct {
    BodyFxTex fx;
    BodyFxTex whirl;
} BodyFxGroup; /* 0x240 */

typedef struct {
    BodyFxSlot slot[SIDE_NUM];
    BodyFxGroup group[BODY_KIND_NUM]; /* 0xA0 */
} BodyFx; /* 0x2E0 */

typedef struct {
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *fileA;
    void *fileB;
    s32 side; /* 0x40 */
} BodyFxParam; /* 0x50: as `Fx4Param` in shot_fx.c */

typedef struct {
    void *desc;
    void *color;
    void *tex;
    VuVec pos; /* 0x10 */
    VuVec from;
    VuVec to; /* 0x30 */
    VuVec dir;
    f32 scale; /* 0x50 */
    f32 time;
    s32 texIdx;
    s32 side;
} BodyWhirlParam; /* 0x60: as `EmitParam` */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void TexSet_Read16(EmitTexSet *tex, void *file);
EftTask *Swarm_Create(BodyFxParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetKind(EftTask *task, s32 kind);
EftTask *Whirl_Create(BodyWhirlParam *param);
void Whirl_Stop(EftTask *task);
void Whirl_SetPos(EftTask *task, f32 *pos);
void Whirl_SetKind(EftTask *task, s32 kind);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsStunned(s32 side);

s32 BodyFx_Begin(s32 side, s32 kind);
s32 BodyFx_End(s32 side);
void BodyFx_Init(EftTask *task, void *param);
void BodyFx_Term(EftTask *task);
void BodyFx_TaskUpdate(EftTask *task);
void BodyFx_Reset(EftTask *task);
void BodyFx_Start(s32 side, s32 kind);
void BodyFx_Stop(s32 side);

EftClass gBodyFxClass = { BodyFx_TaskUpdate, BodyFx_Init, BodyFx_Term, NULL, BodyFx_Reset };

BodyFx *gBodyFx = NULL;

s32 BodyFx_GetKind(s32 side) {
    BodyFxSlot *slot = &gBodyFx->slot[side];

    if (slot->flags == 0) {
        return -1;
    }
    return slot->kind;
}

s32 BodyFx_Begin(s32 side, s32 kind) {
    BodyFxSlot *slot = NULL;
    BodyFxGroup *group;

    if (gBodyFx->slot[side].flags == 0) {
        slot = &gBodyFx->slot[side];
    }
    if (slot == NULL) {
        return 0;
    }
    slot->side = side;
    slot->kind = kind;
    slot->flags |= 1;
    slot->scale = Side_GetHeight(side) / 19.35f;
    if (slot->scale < BODY_SCALE_MIN) {
        slot->scale = BODY_SCALE_MIN;
    }
    slot->node = NODE_CENTER;
    Side_GetNodePos(side, slot->pos, NODE_CENTER);
    Vec4_Set(slot->dir, 0.0f, -1.0f, 0.0f, 1.0f);
    group = &gBodyFx->group[kind];
    if (kind == 0) {
        {
            BodyFxParam param;

            param = (BodyFxParam){ 0.0f, slot->scale, { 0.0f }, { 0.0f }, 0, &group->fx.tex, group->fx.fileA,
                                   group->fx.fileB, slot->side };
            Vec4_Copy(param.pos, slot->pos);
            Vec4_Copy(param.dir, slot->dir);
            slot->task = Swarm_Create(&param);
            Swarm_SetKind(slot->task, 2);
        }
        {
            BodyWhirlParam whirl;

            whirl = (BodyWhirlParam){ group->whirl.fileA, group->whirl.fileB, &group->whirl.tex, { 0.0f }, { 0.0f },
                                      { 0.0f }, { 0.0f }, slot->scale, 0.0f, 0, slot->side };
            Vec4_Copy(whirl.pos, slot->pos);
            Vec4_Copy(whirl.from, slot->pos);
            Vec4_Copy(whirl.to, slot->pos);
            Vec4_Copy(whirl.dir, slot->dir);
            slot->whirl = Whirl_Create(&whirl);
            Whirl_SetKind(slot->whirl, 2);
        }
    }
    return 1;
}

s32 BodyFx_End(s32 side) {
    BodyFxSlot *slot = &gBodyFx->slot[side];

    slot->flags = 0;
    if (slot->kind == 0) {
        Swarm_Stop(slot->task);
        slot->task = NULL;
        Whirl_Stop(slot->whirl);
        slot->whirl = NULL;
    }
    return 1;
}

void BodyFx_Update(void) {
    BodyFxGroup *group = gBodyFx->group;
    BodyFxSlot *slot;
    s32 i;

    if (group->fx.file != NULL) {
        group->fx.tex.isSent = 0;
    }
    if (group->whirl.file != NULL) {
        group->whirl.tex.isSent = 0;
    }
    for (i = 0; i < SIDE_NUM; i++) {
        slot = &gBodyFx->slot[i];
        if (slot->flags != 0) {
            Side_GetNodePos(slot->side, slot->pos, slot->node);
            if (slot->kind == 0) {
                Swarm_SetPos(slot->task, slot->pos);
                Whirl_SetPos(slot->whirl, slot->pos);
            }
        }
    }
}

void BodyFx_Init(EftTask *task, void *param) {
    BodyFxGroup *group;

    gBodyFx = EftHeap_Alloc(EftHeap_GetCur(), sizeof(BodyFx));
    memset(gBodyFx, 0, sizeof(BodyFx));
    group = gBodyFx->group;
    group->fx.file = BtlScene_GetCommonEntry(BODY_FILE);
    TexSet_Read16(&group->fx.tex, group->fx.file);
    group->fx.fileA = BtlScene_GetCommonEntry(BODY_FILE + 1);
    group->fx.fileB = BtlScene_GetCommonEntry(BODY_FILE + 2);
    group->whirl.file = BtlScene_GetCommonEntry(BODY_FILE + 3);
    TexSet_Read16(&group->whirl.tex, group->whirl.file);
    group->whirl.fileA = BtlScene_GetCommonEntry(BODY_FILE + 4);
    group->whirl.fileB = BtlScene_GetCommonEntry(BODY_FILE + 5);
}

void BodyFx_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gBodyFx);
    gBodyFx = NULL;
}

void BodyFx_TaskUpdate(EftTask *task) {
    s32 i;

    BodyFx_Update();
    for (i = 0; i < SIDE_NUM; i++) {
        if (Side_IsStunned(i)) {
            if (Side_IsUsingBlast(i)) {
                BodyFx_Stop(i);
            } else {
                BodyFx_Start(i, 0);
            }
        } else if (BodyFx_GetKind(i) == 0) {
            BodyFx_Stop(i);
        }
    }
}

void BodyFx_Reset(EftTask *task) {
}

void BodyFx_Start(s32 side, s32 kind) {
    if (BodyFx_Begin(side, kind)) {
        return;
    }
}

void BodyFx_Stop(s32 side) {
    if (BodyFx_End(side)) {
        return;
    }
}
