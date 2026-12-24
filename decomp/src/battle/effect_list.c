#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The list of the effects that can hit something in this frame, and the shapes the hit tests use for them. */

#define TASK_HIT_FIGHTER 0x1
#define TASK_HIT_STAGE 0x4
#define TASK_IS_SHOWN 0x200
#define TASK_IS_MULTI 0x4000

#define ARENA_SIZE 0x1800

typedef struct {
    u8 *cur;
    u8 *base;
    s32 size;
} EftHitArena;

typedef struct {
    EffectBlast blast;
    VuVec pos;
} BlastImpactArg; /* 0x50 */

void func_00129AE8(f32 *out, f32 *v); /* normalize */
void func_00129B70(f32 *out, f32 *a, f32 *b); /* a - b */
void func_00129C28(f32 *out, f32 *v); /* copy */
void func_001740C0(s32 side);
s32 func_00181ED0(BlastImpactArg *arg);
void func_0019F370(f32 *pos, s32 arg1);
void func_0019F3B0(f32 *pos, s32 arg1);
void func_0019F600(f32 *pos, s32 arg1);
void func_001AC968(EftTask *task, ColTri *tri);
void func_001D1C78(f32 *pos, f32 *dir, s32 side, f32 scale);
void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
void func_001F3710(EftTask *task, s32 flag);
void func_001F3720(EftTask *task, f32 *pos);
void func_00208DE8(s32 side, f32 *pos, s32 arg2);
s32 func_0020B3D0(s32 side); /* the other side */
f32 func_00272FA8(void); /* radius of the stage */
void func_00276478(f32 *height);
s32 func_00276908(s32 arg0);

EffectWork *gEftHit = NULL;
EftHitArena *gEftHitArena = NULL;

void EftHit_Init(void) {
    gEftHit = func_001EBEB8(func_001EBFD8(), sizeof(EffectWork));
    memset(gEftHit, 0, sizeof(EffectWork));
    EftHitArena_Init();
}

void EftHit_Term(void) {
    EftHitArena_Term();
    if (gEftHit != NULL) {
        func_001EBF50(func_001EBFD8(), gEftHit);
        gEftHit = NULL;
    }
}

/* A free place in the list; EftHit_Add makes it count. */
Effect *EftHit_GetNew(void) {
    if (gEftHit->num >= EFFECT_NUM) {
        gEftHit->num = 0;
    }
    memset(&gEftHit->effect[gEftHit->num], 0, sizeof(Effect));
    gEftHit->effect[gEftHit->num].hit.scale = 1.0f;
    return &gEftHit->effect[gEftHit->num];
}

void EftHit_Add(Effect *effect) {
    EffectData *data;
    EffectBlast *blast;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gEftHit->num >= EFFECT_NUM) {
        gEftHit->num = 0;
    }
    data = effect->data;
    if (data != NULL) {
        effect->side = data->side;
        effect->hit.zone = data->unk8;
        effect->hit.unk8 = data->unk24->unk8;
        effect->unk4 = data->param->unkC;
        effect->power = data->param->power;
        effect->type = 1;
        effect->unk54 = (data->param->flags >> 1) & 1;
        effect->hit.scale = EftHit_GetScale(effect);
        EftHit_InitRadius(effect);
        if (effect->data->param->kind == 7) {
            effect->flags |= 8;
        }
        EftHit_InitMultiHit(effect);
    }
    blast = effect->blast;
    if (blast != NULL) {
        effect->side = blast->side;
        effect->hit.zone = blast->unk16;
        effect->hit.unk8 = blast->unk20;
        effect->unk4 = blast->unk1B;
        effect->power = blast->power;
        effect->type = 0;
        effect->unk54 = 0;
        effect->hit.scale = EftHit_GetScale(effect);
    }
    memcpy(&gEftHit->effect[gEftHit->num], effect, sizeof(Effect));
    gEftHit->num++;
}

void EftHit_BeginFrame(void) {
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        EftHitArena_Reset();
        gEftHit->num = 0;
    }
}

EffectWork *EftHit_GetList(void) {
    return gEftHit;
}

s32 EftHit_GetTaskFlags(u32 idx) {
    Effect *effect = &gEftHit->effect[idx];

    if (idx >= gEftHit->num) {
        return 0;
    }
    if (effect->task == NULL) {
        return 0;
    }
    return effect->task->flags;
}

void EftHit_SetTaskFlag(u32 idx, s32 flag, f32 *pos) {
    Effect *effect = &gEftHit->effect[idx];

    if (idx >= gEftHit->num) {
        return;
    }
    if (effect->task != NULL) {
        func_001F3710(effect->task, flag);
        func_001F3720(effect->task, pos);
    }
}

/* Shows the impact of everything that hit something in this frame. */
void EftHit_SpawnImpacts(void) {
    Effect *effect;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < gEftHit->num; i++) {
        effect = &gEftHit->effect[i];
        if (effect->task == NULL) {
            continue;
        }
        if (effect->task->flags & TASK_IS_SHOWN) {
            continue;
        }
        if (effect->flags & 2) {
            continue;
        }
        if (effect->task->flags & 0x20) {
            continue;
        }
        if (!(effect->task->flags & 0x3F)) {
            continue;
        }
        if (effect->blast != NULL) {
            EftHit_SpawnBlastImpact(effect);
        }
        if (effect->data != NULL) {
            EftHit_SpawnTechImpact(effect);
        }
        effect->task->flags |= TASK_IS_SHOWN;
    }
}

s32 EftHit_CanHit(Effect *effect, s32 what) {
    s32 canHit = 1;
    s32 flags;
    EffectParam *param;

    if (effect->task == NULL) {
        return 0;
    }
    flags = effect->task->flags;
    if (effect->type == 0) {
        if (what == 0) {
            if (!(effect->flags & 0x20)) {
                if (effect->flags & 0x40) {
                    canHit = 0;
                } else if (flags & 4) {
                    canHit = 0;
                }
            }
        } else {
            canHit = (flags & 9) == 0;
        }
        if (flags & 0x40) {
            canHit = 0;
        }
    } else {
        param = effect->data->param;
        switch (what) {
        case 0:
            if (effect->flags & 0x20) {
                break;
            }
            if (effect->flags & 0x40) {
                canHit = 0;
            } else if (param->class != 0) {
                if (flags & 0x104) {
                    canHit = 0;
                }
            } else if (param->kind != 4) {
                canHit = 0;
            }
            break;
        case 1:
            if (effect->flags & 0x80) {
                canHit = 0;
            } else if (!(flags & TASK_IS_MULTI)) {
                if (flags & 0x109) {
                    canHit = 0;
                }
            }
            break;
        case 2:
            canHit = (flags & 0x10D) == 0;
            break;
        }
    }
    return canHit;
}

s32 EftHit_IsStoppedByHit(Effect *effect) {
    s32 isStopped = 1;
    EffectParam *param;

    if (effect->type == 1) {
        param = effect->data->param;
        if (param->class == 0) {
            if (param->kind == 4) {
                isStopped = 0;
            }
        } else {
            isStopped = param->kind != 7;
            if (param->id == 0xD9) {
                isStopped = 0;
            }
        }
    }
    return isStopped;
}

#ifdef NON_MATCHING
/* 4 of 14 instructions differ: the original has the 1 to compare with in v1 and copies it to the result. */
s32 EftHit_RearmImpact(Effect *effect) {
    EftTask *task;

    if (effect->type != 1) {
        return 1;
    }
    task = effect->task;
    if (!(task->flags & TASK_IS_MULTI)) {
        return 1;
    }
    task->flags &= ~TASK_IS_SHOWN;
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/effect_list", EftHit_RearmImpact);
#endif

/* Two techniques of the same power meet. */
s32 EftHit_ClashTech(Effect *a, Effect *b) {
    EffectParam *paramA;
    EffectParam *paramB;
    VuVec moveA;
    VuVec moveB;
    VuVec way;
    f32 angle;
    s32 result;

    if (a->blast != NULL) {
        return 1;
    }
    if (b->blast != NULL) {
        return 2;
    }
    paramA = a->data->param;
    paramB = b->data->param;
    if (paramA->kind != paramB->kind) {
        return 3;
    }
    if ((u32)paramA->kind >= 3) {
        return 3;
    }
    if ((paramA->flags & 0x100) || (paramB->flags & 0x100)) {
        return 3;
    }
    if (paramA->unk34 >= 2 || paramB->unk34 >= 2) {
        return 3;
    }
    sceVu0SubVector(moveA, a->pos, a->prevPos);
    sceVu0SubVector(moveB, b->pos, b->prevPos);
    sceVu0SubVector(way, b->prevPos, a->prevPos);
    if (sceVu0InnerProduct(moveA, way) > 0.0f && sceVu0InnerProduct(moveA, moveB) < 0.0f) {
        result = 4;
        func_001740C0(0);
        func_001740C0(1);
    } else {
        sceVu0SubVector(way, a->pos, b->pos);
        sceVu0Normalize(moveA, moveA);
        sceVu0Normalize(way, way);
        angle = sceVu0InnerProduct(way, moveA);
        sceVu0SubVector(way, b->pos, a->pos);
        sceVu0Normalize(moveB, moveB);
        sceVu0Normalize(way, way);
        result = angle < sceVu0InnerProduct(way, moveB) ? 2 : 1;
    }
    return result;
}

s32 EftHit_Clash(Effect *a, Effect *b) {
    s32 result;

    if (a->power > b->power) {
        result = 2;
    } else if (a->power < b->power) {
        result = 1;
    } else if (a->blast != NULL && b->blast != NULL) {
        result = 3;
    } else {
        result = EftHit_ClashTech(a, b);
    }
    return result;
}

s32 EftHit_IsMultiHit(Effect *effect) {
    s32 isMulti = 0;

    if (effect->task != NULL) {
        if (effect->task->flags & TASK_IS_MULTI) {
            isMulti = 1;
        }
    }
    return isMulti;
}

void EftHit_IncHitCount(Effect *effect) {
    effect->task->hitCount++;
}

s32 EftHit_GetHitCount(Effect *effect) {
    s32 count = 0;

    if (effect->task != NULL) {
        count = effect->task->hitCount;
    }
    return count;
}

s32 EftHit_GetMaxHits(Effect *effect) {
    if (effect->blast != NULL) {
        return 0;
    }
    if (effect->data != NULL) {
        return effect->data->param->maxHits;
    }
    return 0;
}

s32 EftHit_GetDefUnk37(Effect *effect) {
    if (effect->blast != NULL) {
        return 0;
    }
    if (effect->data != NULL) {
        return effect->data->param->unk37;
    }
    return 0;
}

void EftHit_IncCountA(Effect *effect) {
    if (effect->task != NULL) {
        effect->task->countA++;
    }
}

void EftHit_SetCountA(Effect *effect, s32 count) {
    if (effect->task != NULL) {
        effect->task->countA = count;
    }
}

s32 EftHit_GetCountA(Effect *effect) {
    s32 count = 0;

    if (effect->task != NULL) {
        count = effect->task->countA;
    }
    return count;
}

s32 EftHit_HasDefFlag20(Effect *effect) {
    if (effect->blast != NULL) {
        return 0;
    }
    if (effect->data != NULL) {
        if (effect->data->param->flags & 0x20) {
            return 1;
        }
    }
    return 0;
}

s32 EftHit_HasDefFlag8(Effect *effect) {
    if (effect->blast != NULL) {
        return 0;
    }
    if (effect->data != NULL) {
        if (effect->data->param->flags2 & 8) {
            return 1;
        }
    }
    return 0;
}

void EftHit_NotifyBlastTask(u32 idx, ColTri *tri) {
    Effect *effect;

    if (gEftHit == NULL) {
        return;
    }
    if (idx >= gEftHit->num) {
        return;
    }
    effect = &gEftHit->effect[idx];
    if (effect->task == NULL) {
        return;
    }
    if (effect->type == 0) {
        func_001AC968(effect->task, tri);
    }
}

s32 EftHit_IsRushHit(Effect *effect) {
    s32 isRush = 0;
    EffectParam *param;

    if (effect->blast != NULL) {
        return 0;
    }
    if (effect->data != NULL) {
        param = effect->data->param;
        if (param->class == 0) {
            if (param->kind == 4) {
                isRush = 1;
            }
        } else {
            isRush = param->kind == 7;
        }
    }
    return isRush;
}

f32 EftHit_GetRadiusA(Effect *effect) {
    switch (effect->hit.shape) {
    case 0:
        return effect->hit.cur.sphere->radius;
    case 1:
        return effect->hit.cur.beam->radius;
    }
    return 0.0f;
}

f32 EftHit_GetRadiusB(Effect *effect) {
    switch (effect->hit.shape) {
    case 0:
        return effect->hit.prev.sphere->radius;
    case 1:
        return effect->hit.prev.beam->radius;
    }
    return 0.0f;
}

void EftHit_SetRadiusA(Effect *effect, f32 radius) {
    switch (effect->hit.shape) {
    case 0:
        effect->hit.cur.sphere->radius = radius;
        break;
    case 1:
        effect->hit.cur.beam->radius = radius;
        break;
    }
}

void EftHit_SetRadiusB(Effect *effect, f32 radius) {
    switch (effect->hit.shape) {
    case 0:
        effect->hit.prev.sphere->radius = radius;
        break;
    case 1:
        effect->hit.prev.beam->radius = radius;
        break;
    }
}

void EftHit_UpdateResults(void) {
    EffectWork *work = EftHit_GetList();
    Effect *effect;
    s32 i;

    for (i = 0; i < work->num; i++) {
        effect = &work->effect[i];
        if (effect->task != NULL) {
            effect->task->result = EftHit_CalcResult(effect);
        }
    }
}

/* What the hits of this frame mean for the task; also ends what leaves the stage. */
s32 EftHit_CalcResult(Effect *effect) {
    s32 result = 0;
    s32 count;
    f32 radius;
    f32 dist;

    if (effect->task->flags & TASK_HIT_STAGE) {
        result = 5;
    }
    if (effect->task->flags & 0x8000) {
        effect->task->flags &= ~0x8000;
        result = 1;
    }
    if (effect->task->flags & TASK_HIT_FIGHTER) {
        if (effect->task->flags & TASK_IS_MULTI) {
            count = EftHit_GetHitCount(effect);
            if (EftHit_GetMaxHits(effect) < count) {
                if (!EftHit_HasDefFlag20(effect)) {
                    result = 5;
                }
            }
        } else {
            result = 4;
        }
    }
    if (effect->task->flags & 8) {
        result = 4;
    }
    if (effect->task->flags & 2) {
        if (!(effect->task->flags & TASK_IS_MULTI)) {
            result = 5;
        }
    }
    if (effect->task->flags & 0x20) {
        result = 5;
    }
    if (effect->task->flags & 0x100) {
        result = 3;
    }
    radius = func_00272FA8() + 0.0f;
    dist = sqrtf(effect->pos[0] * effect->pos[0] + effect->pos[2] * effect->pos[2]);
    if (!(effect->task->flags & TASK_HIT_STAGE)) {
        if (radius < dist) {
            result = 5;
            if (!(effect->task->flags & 0x10)) {
                sceVu0CopyVector(effect->task->pos, effect->pos);
                dist = sqrtf(effect->task->pos[0] * effect->task->pos[0] + effect->task->pos[2] * effect->task->pos[2]);
                effect->task->pos[0] *= func_00272FA8() / dist;
                effect->task->pos[2] *= func_00272FA8() / dist;
                effect->task->flags |= 0x10;
            }
        }
    }
    return result;
}

void EftHitArena_Init(void) {
    gEftHitArena = func_001EBEB8(func_001EBFD8(), sizeof(EftHitArena));
    memset(gEftHitArena, 0, sizeof(EftHitArena));
    gEftHitArena->size = ARENA_SIZE;
    gEftHitArena->base = func_001EBEB8(func_001EBFD8(), gEftHitArena->size);
    memset(gEftHitArena->base, 0, gEftHitArena->size);
    gEftHitArena->cur = gEftHitArena->base;
}

void EftHitArena_Term(void) {
    if (gEftHitArena->base != NULL) {
        func_001EBF50(func_001EBFD8(), gEftHitArena->base);
        gEftHitArena->base = NULL;
    }
    if (gEftHitArena != NULL) {
        func_001EBF50(func_001EBFD8(), gEftHitArena);
        gEftHitArena = NULL;
    }
}

void EftHitArena_Reset(void) {
    gEftHitArena->cur = gEftHitArena->base;
}

void *EftHitArena_Alloc20A(void) {
    u8 *cur = gEftHitArena->cur;
    void *ret = (void *)cur;

    cur += 0x20;
    gEftHitArena->cur = cur;
    return ret;
}

void *EftHitArena_Alloc20B(void) {
    u8 *cur = gEftHitArena->cur;
    void *ret = (void *)cur;

    cur += 0x20;
    gEftHitArena->cur = cur;
    return ret;
}

void *EftHitArena_Alloc40(void) {
    u8 *cur = gEftHitArena->cur;
    void *ret = (void *)cur;

    cur += 0x40;
    gEftHitArena->cur = cur;
    return ret;
}

ColSphere *EftHitArena_AllocSphere(void) {
    u8 *cur = gEftHitArena->cur;
    ColSphere *ret = (ColSphere *)cur;

    cur += sizeof(ColSphere);
    gEftHitArena->cur = cur;
    return ret;
}

void *EftHitArena_Alloc20C(void) {
    u8 *cur = gEftHitArena->cur;
    void *ret = (void *)cur;

    cur += 0x20;
    gEftHitArena->cur = cur;
    return ret;
}

ColObb *EftHitArena_AllocRec(void) {
    u8 *cur = gEftHitArena->cur;
    ColObb *ret = (ColObb *)cur;

    cur += sizeof(ColObb);
    gEftHitArena->cur = cur;
    return ret;
}

ColCapsule *EftHitArena_AllocBeam(void) {
    u8 *cur = gEftHitArena->cur;
    ColCapsule *ret = (ColCapsule *)cur;

    cur += sizeof(ColCapsule);
    gEftHitArena->cur = cur;
    return ret;
}

void EftHit_SetShape3(Effect *effect, void *cur, void *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 3;
    hit->cur.any = cur;
    hit->prev.any = prev;
}

void EftHit_SetShape4(Effect *effect, void *cur, void *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 4;
    hit->cur.any = cur;
    hit->prev.any = prev;
}

void EftHit_SetShape5(Effect *effect, void *cur, void *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 5;
    hit->cur.any = cur;
    hit->prev.any = prev;
}

void EftHit_SetShapeSpheres(Effect *effect, ColSphere *cur, ColSphere *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 0;
    hit->cur.sphere = cur;
    hit->prev.sphere = prev;
}

void EftHit_SetShape6(Effect *effect, void *cur, void *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 6;
    hit->cur.any = cur;
    hit->prev.any = prev;
}

void EftHit_SetShape2(Effect *effect, void *cur, void *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 2;
    hit->cur.any = cur;
    hit->prev.any = prev;
}

void EftHit_SetShapeBeams(Effect *effect, ColCapsule *cur, ColCapsule *prev) {
    EffectHit *hit = &effect->hit;

    hit->shape = 1;
    hit->cur.beam = cur;
    hit->prev.beam = prev;
}

f32 EftHit_GetScale(Effect *effect) {
    f32 scale = 1.0f;

    if (effect->data != NULL) {
        scale = 0.3f;
        switch (effect->data->param->id) {
        case 0x36:
        case 0x37:
        case 0x38:
        case 0x3A:
        case 0x3D:
        case 0x49:
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
        case 0x4E:
        case 0x4F:
        case 0x50:
        case 0x77:
        case 0x7B:
        case 0x7C:
        case 0x7D:
        case 0x87:
        case 0x89:
        case 0x8E:
        case 0x8F:
        case 0xB4:
        case 0xB5:
        case 0xB9:
        case 0xE1:
        case 0xE6:
        case 0x10C:
        case 0x112:
        case 0x13A:
        case 0x13D:
        case 0x13E:
        case 0x141:
        case 0x142:
        case 0x143:
        case 0x145:
        case 0x146:
        case 0x148:
        case 0x149:
        case 0x14F:
            scale = 0.1f;
            break;
        }
    }
    if (effect->blast != NULL) {
        scale = 0.5f;
    }
    return scale;
}

f32 EftHit_InitRadius(Effect *effect) {
    if (effect->data != NULL) {
        if (effect->data->param->id == 0x153) {
            EftHit_SetRadiusA(effect, 9.0f);
            EftHit_SetRadiusB(effect, 9.0f);
        }
    }
    return 0.0f;
}

void EftHit_InitMultiHit(Effect *effect) {
    s32 isMulti = 0;
    s32 count;
    s32 kind;

    if (effect->data == NULL) {
        return;
    }
    if (effect->data->param->class == 0) {
        if (effect->data->param->kind == 4) {
            isMulti = 1;
        }
    } else {
        kind = effect->data->param->kind;
        if ((u32)kind < 3 || kind == 7) {
            isMulti = 1;
        } else {
            isMulti = effect->data->param->id == 0x150;
        }
    }
    if (isMulti == 1) {
        if (effect->data->param->maxHits > 0) {
            effect->task->flags |= TASK_IS_MULTI;
            if (effect->task->flags & TASK_HIT_FIGHTER) {
                effect->task->flags &= ~TASK_HIT_FIGHTER;
            }
            if (EftHit_GetHitCount(effect) > 0) {
                if (EftHit_HasDefFlag20(effect)) {
                    effect->flags |= 0x10;
                } else {
                    count = EftHit_GetHitCount(effect);
                    if (count >= EftHit_GetMaxHits(effect)) {
                        effect->flags |= 0x10;
                    }
                }
            }
        }
    }
}

void EftHit_SpawnBlastImpact(Effect *effect) {
    EffectBlast *blast;
    BlastImpactArg arg;

    effect->task->pos[3] = 1.0f;
    blast = effect->blast;
    switch (blast->unk1A) {
    case 0:
        func_0019F370(effect->task->pos, effect->unk4);
        break;
    case 0x12:
        if (effect->task->flags & 3) {
            func_0019F3B0(effect->task->pos, effect->unk4);
        } else {
            memset(&arg, 0, sizeof(arg));
            arg.blast = *blast;
            func_00129C28(arg.pos, effect->task->pos);
            if (!func_00181ED0(&arg)) {
                func_0019F3B0(effect->task->pos, effect->unk4);
            }
        }
        break;
    default:
        func_0019F3B0(effect->task->pos, effect->unk4);
        break;
    }
}

void EftHit_SpawnTechImpact(Effect *effect) {
    EffectData *data;
    VuVec pos;
    VuVec dir;
    f32 height;

    effect->task->pos[3] = 1.0f;
    data = effect->data;
    if (data->param->class == 0) {
        if (data->param->flags2 & 1) {
            func_0019F3B0(effect->task->pos, effect->unk4);
        }
    } else if (effect->task->flags & TASK_IS_MULTI) {
        if (EftHit_IsRushHit(effect)) {
            func_00208DE8(func_0020B3D0(effect->side), pos, 0x11);
            func_0019F3B0(pos, effect->unk4);
        } else if (EftHit_GetHitCount(effect) == 1 && !(data->param->flags2 & 1)) {
            func_0019F600(effect->task->pos, effect->unk4);
        } else {
            func_0019F3B0(effect->task->pos, effect->unk4);
        }
    } else if (data->param->flags2 & 1) {
        func_0019F3B0(effect->task->pos, effect->unk4);
    } else {
        func_0019F600(effect->task->pos, effect->unk4);
    }
    if (effect->task->flags & TASK_HIT_STAGE) {
        func_00276478(&height);
        func_00129B70(dir, effect->prevPos, effect->pos);
        func_00129AE8(dir, dir);
        if (func_00276908(7)) {
            if (height > effect->task->pos[1]) {
                func_001D1C78(effect->task->pos, dir, effect->side, 1.0f);
            }
        } else {
            func_001D1C78(effect->task->pos, dir, effect->side, 1.0f);
        }
    }
}
