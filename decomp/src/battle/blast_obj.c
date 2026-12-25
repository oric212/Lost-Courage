#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The small blasts that are a model instead of light (guess: a bomb and a stone). The bomb falls, bounces off the
 * stage up to three times and bursts, also when its time is over or the other side is near. The stone flies on and
 * bursts into puffs where it hits.
 */

#define BLAST_OBJ_MAX 10
#define PUFF_NUM 5
#define PUFF_TIME 15
#define BOUNCE_MAX 3

/* EffectBlast.look */
#define LOOK_STONE 14
#define LOOK_BOMB 15

#define FILE_BOMB 0x10F
#define FILE_STONE 0x110
#define FILE_PUFF 0x111

#define PI 3.1415926f
#define RAND_FLOAT() ((f32)rand() / 2147483600.0f)
/* From the battle's own random numbers. */
#define RAND_RANGE(min, max) (FightRand_Float() * ((max) - (min)) + (min))

/* BlastObjWork.flags */
#define OBJ_HAS_MOVED 0x2
#define OBJ_TURNED_BACK 0x4
#define OBJ_OVER 0x8
#define OBJ_HAS_HIT 0x10
#define OBJ_IS_RETURNED 0x20
#define OBJ_IS_SHOWN 0x40
#define OBJ_CAN_HIT 0x80
#define OBJ_BURSTS 0x100
#define OBJ_LIES 0x200
#define OBJ_HAS_BURST 0x400
#define OBJ_HAS_PUFFS 0x800
#define OBJ_IS_BOMB 0x1000
#define OBJ_IS_STONE 0x2000

/* EftTask.hit */
#define HIT_FIGHTER 0x1 /* guess */
#define HIT_EFFECT 0x2 /* guess */
#define HIT_STAGE 0x4
#define HIT_WATER 0x10 /* guess */
#define HIT_ANY 0x3F
#define HIT_TURNED_BACK 0x40
#define HIT_REFLECTED 0x80

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

/* A FxTexA without its last word. */
typedef struct {
    TexEntry entry[4];
    s32 num;
    s32 isSent;
} PuffTex; /* 0x48 */

typedef struct {
    EftGroup *group;
    PuffTex tex; /* 0x8 */
    void *bombFile; /* 0x50 */
    void *stoneFile;
} BlastObjSet; /* 0x58 */

typedef struct {
    VuVec pos;
    VuVec move; /* the last is the size */
} StonePuff; /* 0x20 */

typedef struct {
    EffectBlast blast;
    VuVec from; /* 0x40 */
    VuVec pos;
    VuVec prevPos; /* 0x60 */
    VuVec move;
    ColTri tri; /* 0x80: of the stage, where it hit */
    s32 flags; /* 0xC0 */
    s32 time;
    s32 sparkKind; /* 0xC8 */
    f32 speed;
    f32 size; /* 0xD0 */
    f32 radius;
    f32 angle; /* 0xD8 */
    f32 spin; /* in degrees */
    f32 gravity; /* 0xE0 */
    s16 frame;
    s16 life;
    s16 bounceNum; /* 0xE8 */
    s16 burstTime;
    s32 buf[12]; /* 0xEC */
    s32 model; /* 0x11C: -1: none */
    StonePuff puff[PUFF_NUM]; /* 0x120 */
    PuffTex *tex; /* 0x1C0 */
    s16 puffTime;
} BlastObjWork; /* 0x1D0 */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftObj_Create(void *buf, void *file);
void EftObj_Delete(s32 model);
void EftObj_Show(s32 model, s32 isShown);
void EftObj_SetFlag10(s32 model, s32 arg1);
void EftObj_SetMtx(s32 model, VuMtx mtx);
/* A picture that faces the camera. */
void Prim_DrawFacing(s32 r, s32 g, s32 b, s32 a, f32 x, f32 y, f32 z, s32 width, s32 height, f32 u0, f32 v0, f32 u1,
                   f32 v1, s32 arg13, u32 scale, s32 arg15, f32 angle, s32 layer, TexEntry *tex);
void EftTask_SetResetKind(EftTask *task, s32 flags);
void EftTexSet4_Send(PuffTex *tex, s32 arg1, s32 arg2);
void TexSet_Read4(PuffTex *tex, void *file);
void Side_GetShakenPos(s32 side, f32 *pos);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void Side_GetDeflectDir(s16 side, f32 *dir);
s32 Side_GetOther(s32 side); /* the other side */
void Sound_PlayAt(f32 *pos, s32 id); /* a sound */
f32 FightRand_Float(void); /* a random number from 0 to 1 */
f32 Stage_GetBottom(void); /* the lowest place of the stage */
void HitSpark_Emit3(f32 *pos, s32 kind);

void BlastObj_Update(EftTask *task);
void BlastObj_Init(EftTask *task, void *param);
void BlastObj_Term(EftTask *task);
void BlastObj_PostUpdate(EftTask *task);
void BlastObj_Reset(EftTask *task);
void BlastObj_Draw(EftTask *task);
void BlastObjSet_Update(EftTask *task);
void BlastObjSet_Init(EftTask *task, void *param);
void BlastObjSet_Term(EftTask *task);
s32 BlastObj_UpdateBomb(EftTask *task);
void BlastObj_HitBomb(EftTask *task);
void BlastObj_DrawBomb(EftTask *task);
s32 BlastObj_UpdateStone(EftTask *task);
void BlastObj_HitStone(EftTask *task);
void BlastObj_DrawStone(EftTask *task);
void BlastObj_StartPuffs(EftTask *task, f32 *pos);
void BlastObj_UpdatePuffs(EftTask *task);
void BlastObj_DrawPuffs(EftTask *task);

EftClass gBlastObjSetClass = { BlastObjSet_Update, BlastObjSet_Init, BlastObjSet_Term };
EftClass gBlastObjClass = {
    BlastObj_Update, BlastObj_Init, BlastObj_Term, BlastObj_PostUpdate, BlastObj_Reset, BlastObj_Draw,
};

BlastObjSet *gBlastObj = NULL;

void BlastObj_AddHit(EftTask *task) {
    BlastObjWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    ColSphere *cur;
    ColSphere *prev;
    f32 radius;

    effect->task = task;
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->unk54 = 0;
    effect->isTurnedBack = (work->flags >> 5) & 1;
    effect->flags |= 2;
    effect->flags |= work->flags & OBJ_IS_BOMB ? 0x200 : 0x400;
    effect->unk54 = (work->flags >> 9) & 1;
    effect->blast = &work->blast;
    radius = work->radius;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    ColSphere_Set(cur, work->pos, radius);
    ColSphere_Set(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

/* It was hit back, and belongs to the other side from now on. */
void BlastObj_TurnBack(EftTask *task, BlastObjWork *work) {
    VuVec dir;

    Vec3_Lerp(work->pos, task->pos, work->prevPos, 0.7f);
    if (task->hit & HIT_TURNED_BACK) {
        Side_GetDeflectDir(work->blast.side ^ 1, dir);
        Vec4_Copy(work->move, dir);
        work->blast.side ^= 1;
        work->flags |= OBJ_TURNED_BACK;
    } else if (task->hit & HIT_REFLECTED) {
        Side_GetDeflectDir(work->blast.side ^ 1, dir);
        Vec4_Copy(work->move, dir);
        work->blast.side ^= 1;
        work->time = work->blast.time;
    }
}

void BlastObj_InitBomb(EftTask *task) {
    BlastObjWork *work = task->work;
    VuMtx mtx;
    f32 spin;

    Side_GetNodePos(work->blast.side, work->from, work->blast.node);
    Side_GetNodePos(work->blast.side, work->pos, work->blast.node);
    Side_GetNodePos(work->blast.side, work->prevPos, NODE_FRONT);
    Vec4_Copy(work->move, (f32 *)&work->blast);
    work->move[0] += RAND_RANGE(-0.2f, 0.2f);
    work->move[1] -= RAND_RANGE(0.0f, 0.3f);
    work->move[2] += RAND_RANGE(-0.2f, 0.2f);
    Vec3_Normalize(work->move, work->move);
    work->size = work->blast.size;
    work->time = work->blast.time;
    work->gravity = 0.5f;
    work->speed = work->blast.speed;
    work->radius = 5.0f;
    work->burstTime = 15;
    work->life = 300;
    work->sparkKind = 3;
    spin = RAND_FLOAT() * 10.0f - 5.0f + 32.0f;
    work->spin = spin;
    work->spin = RAND_FLOAT() < 0.5f ? spin : -spin;
    Vec3_Scale(work->move, work->move, work->speed);
    Mtx_StoreIdentity(mtx);
    work->model = EftObj_Create(work->buf, gBlastObj->bombFile);
    if (work->model != -1) {
        EftObj_SetFlag10(work->model, 0);
        Mtx_SetTrans(mtx, work->pos);
        EftObj_SetMtx(work->model, mtx);
    }
}

void BlastObj_InitStone(EftTask *task) {
    BlastObjWork *work = task->work;
    VuMtx mtx;
    f32 spin;

    Side_GetNodePos(work->blast.side, work->from, work->blast.node);
    Side_GetNodePos(work->blast.side, work->pos, work->blast.node);
    Side_GetNodePos(work->blast.side, work->prevPos, NODE_FRONT);
    Vec4_Copy(work->move, (f32 *)&work->blast);
    work->size = work->blast.size;
    work->gravity = 0.5f;
    work->burstTime = 0;
    work->life = 0;
    work->time = work->blast.time;
    work->radius = work->blast.size * 5.0f;
    work->speed = work->blast.speed;
    spin = RAND_FLOAT() * 10.0f - 5.0f + 32.0f;
    work->spin = spin;
    work->spin = RAND_FLOAT() < 0.5f ? spin : -spin;
    Vec3_Scale(work->move, work->move, work->speed);
    work->sparkKind = 0;
    work->puffTime = PUFF_TIME;
    Mtx_StoreIdentity(mtx);
    work->model = EftObj_Create(work->buf, gBlastObj->stoneFile);
    if (work->model != -1) {
        EftObj_SetFlag10(work->model, 0);
        Mtx_SetTrans(mtx, work->pos);
        EftObj_SetMtx(work->model, mtx);
    }
    work->tex = &gBlastObj->tex;
}

void BlastObj_Init(EftTask *task, void *arg) {
    EffectBlast *param = arg;
    BlastObjWork *work = task->work;

    memset(work, 0, sizeof(BlastObjWork));
    work->blast = *param;
    work->blast.from = param->side;
    switch (work->blast.look) {
    case LOOK_BOMB:
        BlastObj_InitBomb(task);
        work->flags |= OBJ_IS_BOMB;
        break;
    case LOOK_STONE:
        BlastObj_InitStone(task);
        work->flags |= OBJ_IS_STONE;
        break;
    }
    work->flags |= OBJ_IS_SHOWN | OBJ_CAN_HIT;
    EftTask_SetResetKind(task, 0x2000);
}

void BlastObj_Term(EftTask *task) {
    BlastObjWork *work = task->work;

    if (work->model != -1) {
        EftObj_Delete(work->model);
    }
}

void BlastObj_Update(EftTask *task) {
    BlastObjWork *work = task->work;

    if (!((s32 (*)(void))BtlScene_IsAnyStopped)()) {
        switch (work->blast.look) {
        case LOOK_BOMB:
            BlastObj_UpdateBomb(task);
            break;
        case LOOK_STONE:
            BlastObj_UpdateStone(task);
            break;
        }
        if (work->flags & OBJ_CAN_HIT) {
            BlastObj_AddHit(task);
        }
        if (!(work->flags & OBJ_OVER)) {
            return;
        }
        EftTask_End(task);
    }
}

void BlastObj_Reset(EftTask *task) {
    EftTask_End(task);
}

void BlastObj_PostUpdate(EftTask *task) {
    BlastObjWork *work = task->work;

    switch (work->blast.look) {
    case LOOK_BOMB:
        BlastObj_HitBomb(task);
        break;
    case LOOK_STONE:
        BlastObj_HitStone(task);
        break;
    }
}

void BlastObj_Draw(EftTask *task) {
    BlastObjWork *work = task->work;

    switch (work->blast.look) {
    case LOOK_BOMB:
        BlastObj_DrawBomb(task);
        break;
    case LOOK_STONE:
        BlastObj_DrawStone(task);
        break;
    }
}

void BlastObjSet_Init(EftTask *task, void *param) {
    gBlastObj = EftHeap_Alloc(EftHeap_GetCur(), sizeof(BlastObjSet));
    memset(gBlastObj, 0, sizeof(BlastObjSet));
    gBlastObj->bombFile = BtlScene_GetCommonEntry(FILE_BOMB);
    gBlastObj->stoneFile = BtlScene_GetCommonEntry(FILE_STONE);
    TexSet_Read4(&gBlastObj->tex, BtlScene_GetCommonEntry(FILE_PUFF));
    gBlastObj->group = EftTask_MakeGroup(task, BLAST_OBJ_MAX, sizeof(BlastObjWork));
}

void BlastObjSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gBlastObj);
    gBlastObj = NULL;
}

void BlastObjSet_Update(EftTask *task) {
    if (task->group->first != NULL) {
        EftTexSet4_Send(&gBlastObj->tex, 1, 0);
    }
}

void BlastObj_Create(EffectBlast *param) {
    EffectBlast blast;

    if (gBlastObj == NULL) {
        return;
    }
    blast = *param;
    switch (blast.look) {
    case LOOK_BOMB:
        EftTask_Add(gBlastObj->group, &gBlastObjClass, &blast);
        EftTask_Add(gBlastObj->group, &gBlastObjClass, &blast);
        break;
    case LOOK_STONE:
        EftTask_Add(gBlastObj->group, &gBlastObjClass, &blast);
        break;
    }
}

void BlastObj_SetStageTri(EftTask *task, ColTri *tri) {
    if (task != NULL && !(task->flags & 1) && task->cls->update == BlastObj_Update) {
        BlastObjWork *work = task->work;

        work->tri = *tri;
    }
}

/* The direction after it bounced off. */
void BlastObj_Reflect(f32 *out, f32 *dir, f32 *normal) {
    VuVec in;
    f32 scale;

    in[0] = -normal[0];
    in[1] = -normal[1];
    in[2] = -normal[2];
    scale = (dir[0] * in[0] + dir[1] * in[1] + dir[2] * in[2]) * -2.0f;
    out[0] = dir[0] + scale * in[0];
    out[1] = dir[1] + scale * in[1];
    out[2] = dir[2] + scale * in[2];
    out[3] = 1.0f;
    Vec3_Normalize(out, out);
}

s32 BlastObj_UpdateBomb(EftTask *task) {
    BlastObjWork *work = task->work;
    VuVec diff;
    VuVec other;

    work->frame++;
    if (work->model == -1) {
        work->flags |= OBJ_OVER;
    }
    if (work->flags & OBJ_HAS_MOVED) {
        Vec4_Copy(work->prevPos, work->pos);
    }
    work->flags |= OBJ_HAS_MOVED;
    Vec3_Add(work->pos, work->pos, work->move);
    work->move[1] += work->gravity;
    work->life--;
    if (work->life <= 0) {
        work->flags |= OBJ_BURSTS;
    }
    if (Stage_GetBottom() < work->pos[1]) {
        work->flags |= OBJ_BURSTS;
    }
    Side_GetShakenPos(Side_GetOther(work->blast.side), other);
    diff[0] = other[0] - work->pos[0];
    diff[1] = other[1] - work->pos[1];
    diff[2] = other[2] - work->pos[2];
    if (sqrtf(diff[0] * diff[0] + diff[1] * diff[1] + diff[2] * diff[2]) < 28.0f) {
        work->flags |= OBJ_BURSTS;
    }
    if (!(work->flags & OBJ_LIES)) {
        work->angle = Mathf_WrapAngle((work->frame * (s32)work->spin % 360) / 180.0f * PI);
    }
    if (work->flags & OBJ_LIES) {
        work->time -= 1.0f;
    }
    if (!(work->flags & OBJ_HAS_BURST)) {
        if (work->time <= 0.0f || (work->flags & OBJ_BURSTS)) {
            f32 radius = 28.0f;

            work->time = 0;
            HitSpark_Emit3(work->pos, work->sparkKind);
            Sound_PlayAt(work->pos, rand() & 2 ? 0x1B : 0x11);
            work->flags &= ~OBJ_IS_SHOWN;
            work->radius = radius;
            work->flags |= OBJ_HAS_BURST;
        }
    }
    if (work->flags & OBJ_HAS_BURST) {
        work->burstTime -= 1.0f;
        if (work->burstTime <= 0.0f) {
            work->burstTime = 0;
            work->flags |= OBJ_OVER;
            return 1;
        }
    }
    return 0;
}

void BlastObj_HitBomb(EftTask *task) {
    VuVec normal = { 0.0f, -1.0f, 0.0f, 1.0f };
    f32 angle[3] = { 0.0f, 90.0f, 270.0f };
    BlastObjWork *work = task->work;

    if (work->model == -1) {
        return;
    }
    if (task->hit & HIT_EFFECT) {
        Vec4_Copy(work->pos, task->pos);
        work->flags |= OBJ_BURSTS;
        work->flags &= ~OBJ_CAN_HIT;
    } else if (task->hit & HIT_FIGHTER) {
        Vec4_Copy(work->pos, task->pos);
        work->flags |= OBJ_BURSTS;
    } else if (task->hit & (HIT_STAGE | HIT_WATER)) {
        Vec3_Normalize(work->move, work->move);
        work->pos[0] = task->pos[0] + -work->move[0] * work->radius;
        work->pos[1] = task->pos[1] + -work->move[1] * work->radius;
        work->pos[2] = task->pos[2] + -work->move[2] * work->radius;
        if (work->bounceNum < BOUNCE_MAX) {
            VuVec dir;
            f32 dist;

            if (task->hit & HIT_WATER) {
                Vec3_Scale(normal, work->pos, -1.0f);
                Vec3_Normalize(normal, normal);
            } else {
                Vec4_Copy(normal, work->tri.normal);
            }
            BlastObj_Reflect(dir, work->move, normal);
            work->speed *= 0.5f;
            work->spin *= 0.5f;
            dist = work->radius + 1.0f;
            work->pos[0] = task->pos[0] + normal[0] * dist;
            work->pos[1] = task->pos[1] + normal[1] * dist;
            work->pos[2] = task->pos[2] + normal[2] * dist;
            work->move[0] = dir[0] * work->speed;
            work->move[1] = dir[1] * work->speed;
            work->move[2] = dir[2] * work->speed;
            work->bounceNum++;
            if (task->hit & HIT_STAGE) {
                task->hit &= ~HIT_STAGE;
            }
            if (task->hit & HIT_WATER) {
                task->hit &= ~HIT_WATER;
            }
        } else {
            work->move[0] = 0.0f;
            work->move[1] = 0.0f;
            work->move[2] = 0.0f;
            work->gravity = 0.0f;
            work->spin = 0.0f;
            work->pos[0] = task->pos[0];
            work->pos[1] = task->pos[1] - work->radius;
            work->pos[2] = task->pos[2];
            Vec4_Copy(normal, work->tri.normal);
            work->pos[0] = task->pos[0] + normal[0] * work->radius;
            work->pos[1] = task->pos[1] + normal[1] * work->radius;
            work->pos[2] = task->pos[2] + normal[2] * work->radius;
            if (!(work->flags & OBJ_LIES)) {
                work->angle = Mathf_WrapAngle(angle[rand() % 3] / 180.0f * PI);
                task->hit &= ~HIT_STAGE;
            }
            work->flags |= OBJ_LIES;
        }
    }
}

void BlastObj_DrawBomb(EftTask *task) {
    BlastObjWork *work = task->work;
    VuMtx mtx;
    VuMtx scale;
    VuVec pos;

    if (work->model == -1) {
        return;
    }
    if (work->flags & OBJ_IS_SHOWN) {
        EftObj_Show(work->model, 1);
    } else {
        EftObj_Show(work->model, 0);
    }
    Mtx_StoreIdentity(mtx);
    Mtx_StoreIdentity(scale);
    scale[0][0] = work->size * 3.5f;
    scale[1][1] = work->size * 3.5f;
    scale[2][2] = work->size * 3.5f;
    Mtx_Mul(mtx, mtx, scale);
    Mtx_RotateX(mtx, mtx, Mathf_WrapAngle(-work->angle));
    Vec4_Set(pos, work->pos[0], work->pos[1] + 1.5f, work->pos[2], 1.0f);
    Mtx_SetTrans(mtx, pos);
    EftObj_SetMtx(work->model, mtx);
}

s32 BlastObj_UpdateStone(EftTask *task) {
    BlastObjWork *work = task->work;

    work->frame++;
    if (work->model == -1) {
        work->flags |= OBJ_OVER;
    }
    if (!(work->flags & OBJ_HAS_HIT)) {
        if (work->flags & OBJ_HAS_MOVED) {
            Vec4_Copy(work->prevPos, work->pos);
        }
        work->flags |= OBJ_HAS_MOVED;
        Vec3_Add(work->pos, work->pos, work->move);
        work->move[1] += work->gravity;
    }
    work->angle = Mathf_WrapAngle((work->frame * (s32)work->spin % 360) / 180.0f * PI);
    if (work->puffTime <= 0) {
        work->flags |= OBJ_OVER;
    }
    BlastObj_UpdatePuffs(task);
    return 0;
}

void BlastObj_HitStone(EftTask *task) {
    BlastObjWork *work = task->work;

    if (work->model == -1) {
        return;
    }
    if (task->hit & HIT_ANY) {
        work->time = 0;
        if (!(work->flags & OBJ_HAS_HIT)) {
            Vec3_Copy(work->pos, task->pos);
            BlastObj_StartPuffs(task, work->pos);
            work->flags |= OBJ_HAS_HIT;
            work->flags &= ~OBJ_IS_SHOWN;
            work->flags &= ~OBJ_CAN_HIT;
        }
    } else if (task->hit & (HIT_TURNED_BACK | HIT_REFLECTED)) {
        if (!(work->flags & OBJ_TURNED_BACK)) {
            BlastObj_TurnBack(task, work);
            work->pos[0] = task->pos[0];
            work->pos[1] = task->pos[1];
            work->pos[2] = task->pos[2];
            work->flags |= OBJ_IS_RETURNED;
            task->hit &= ~(HIT_TURNED_BACK | HIT_REFLECTED);
        }
    }
}

void BlastObj_DrawStone(EftTask *task) {
    BlastObjWork *work = task->work;
    VuMtx mtx;
    VuMtx scale;
    VuVec pos;

    if (work->model == -1) {
        return;
    }
    if (work->flags & OBJ_IS_SHOWN) {
        EftObj_Show(work->model, 1);
    } else {
        EftObj_Show(work->model, 0);
    }
    Mtx_StoreIdentity(mtx);
    Mtx_StoreIdentity(scale);
    scale[0][0] = work->size;
    scale[1][1] = work->size;
    scale[2][2] = work->size;
    Mtx_Mul(mtx, mtx, scale);
    Mtx_RotateX(mtx, mtx, Mathf_WrapAngle(-work->angle));
    Vec4_Set(pos, work->pos[0], work->pos[1], work->pos[2], 1.0f);
    Mtx_SetTrans(mtx, pos);
    EftObj_SetMtx(work->model, mtx);
    BlastObj_DrawPuffs(task);
}

void BlastObj_StartPuffs(EftTask *task, f32 *pos) {
    BlastObjWork *work = task->work;
    StonePuff *puff = work->puff;
    s32 i;

    for (i = 0; i < PUFF_NUM; i++, puff++) {
        Vec4_Copy(puff->pos, pos);
        puff->move[0] = RAND_FLOAT() * 2.0f - 1.0f;
        puff->move[1] = -RAND_FLOAT();
        puff->move[2] = RAND_FLOAT() * 2.0f - 1.0f;
        puff->move[3] = 1.0f;
        Vec3_Normalize(puff->move, puff->move);
        Vec3_Scale(puff->move, puff->move, 4.0f);
        puff->move[1] *= 1.3f;
        puff->move[3] = RAND_FLOAT() * 0.5f + 0.5f;
    }
    work->flags |= OBJ_HAS_PUFFS;
}

void BlastObj_UpdatePuffs(EftTask *task) {
    BlastObjWork *work = task->work;
    StonePuff *puff = work->puff;
    s32 i;

    if (work->flags & OBJ_HAS_PUFFS) {
        work->puffTime--;
        if (work->puffTime <= 0) {
            work->puffTime = 0;
            work->flags &= ~OBJ_HAS_PUFFS;
        } else {
            for (i = 0; i < PUFF_NUM; i++, puff++) {
                Vec3_Add(puff->pos, puff->pos, puff->move);
                puff->move[1] += work->gravity;
            }
        }
    }
}

void BlastObj_DrawPuffs(EftTask *task) {
    BlastObjWork *work = task->work;
    StonePuff *puff = work->puff;
    s32 i;

    if (work->flags & OBJ_HAS_PUFFS) {
        for (i = 0; i < PUFF_NUM; i++, puff++) {
            Prim_DrawFacing(0x80, 0x80, 0x80, 0x80, puff->pos[0], puff->pos[1], puff->pos[2], 0x40, 0x40, 0.0f, 0.0f, 1.0f,
                          1.0f, 0, work->size * 0.4f * 4096.0f * puff->move[3], 0, work->angle, 0,
                          work->tex->entry);
        }
    }
}
