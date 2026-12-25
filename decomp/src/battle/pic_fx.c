#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "battle/pic_anim.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* An animated picture (pic_anim.c) as an effect of its own, and functions for those who keep one. */

#define PIC_FX_MAX 32
#define PIC_FX_180 180.0f

/* PicFxWork.flags */
#define PIC_FX_ON 0x1
#define PIC_FX_RESTS 0x2 /* its last time is set */
#define PIC_FX_OVER 0x4
#define PIC_FX_FREE 0x8

/* PicFxWork.kind */
#define PIC_FX_ANIM 0
#define PIC_FX_PLAYER 1

/* PicFxInfo.type */
#define PIC_FX_PLAIN 0
#define PIC_FX_FRONT 1
#define PIC_FX_RING 2 /* several, turned */
#define PIC_FX_RING_FRONT 3
#define PIC_FX_DIR 4
#define PIC_FX_DIR_FRONT 5
#define PIC_FX_FRONT_IN_VIEW 6 /* in front only while the fighter is in view */

typedef struct {
    void *animFile; /* one of the two */
    void *playerFile;
    s32 idx; /* 0x8: of the animation in playerFile */
    s32 type;
    f32 scale; /* 0x10 */
    VuVec pos; /* 0x20 */
    TexSet *tex; /* 0x30 */
    s32 side;
} PicFxParam; /* 0x40 */

typedef struct {
    void *animFile;
    void *playerFile;
    s32 idx;
    s32 type;
    TexSet *tex;
    s32 side;
} PicFxInfo; /* 0x18 */

typedef struct {
    s32 flags;
    u8 stopKind; /* see BtlScene_IsEffectStopped */
    s32 kind; /* 0x8 */
    PicFxInfo info; /* 0xC */
    s32 num; /* 0x24 */
    VuVec dir; /* 0x30; for a ring: the place on the screen, the angle and its step */
    PicAnim *anim; /* 0x40 */
    PicPlayer *player;
    union {
        PicAnim anim;
        PicPlayer player;
    } own; /* 0x50 */
} PicFxWork; /* 0x2240 */

typedef struct {
    s32 num;
} PicFxMain;

void PicAnim_InitTex(PicAnim *anim, void *file, TexSet *tex, f32 *pos, f32 scale); /* starts an animation */
void PicAnim_Start(PicAnim *anim); /* switches it on */
s32 PicAnim_Update(PicAnim *anim); /* 0: it is over */
void PicAnim_DrawOwn(PicAnim *anim, u8 isFront); /* draws it */
void PicAnim_DrawAtOwn(PicAnim *anim, u8 isFront, f32 x, f32 y, f32 angle);
void PicAnim_DrawDirOwn(PicAnim *anim, f32 *dir, u8 isFront);
void PicAnim_Stop(PicAnim *anim, s32 time); /* sets its last time */
void PicAnim_SetPos2(PicAnim *anim, f32 *pos);
void PicAnim_SetScale2(PicAnim *anim, f32 scale);
void PicPlayer_Init(PicPlayer *player, void *file, TexSet *tex, u8 idx, f32 scale); /* the same for a player */
void PicPlayer_Start(PicPlayer *player);
s32 PicPlayer_Update(PicPlayer *player);
void PicPlayer_Draw(PicPlayer *player);
void PicPlayer_SetTime(PicPlayer *player, s32 time);
void PicPlayer_SetPos(PicPlayer *player, f32 *pos);
void PicPlayer_SetScale(PicPlayer *player, f32 scale);

void PicTexList_Add(PicPlayer *player, PicAnim *anim, TexSet *tex);
void PicAnim_Nothing(PicAnim *anim);

void PicFxMain_Create(void);
void PicFxMain_Free(void);
EftTask *PicFx_Create(PicFxParam *param);
s32 PicFx_GetFlags(EftTask *task);
void PicFx_SetRest(EftTask *task, s32 time);
void PicFx_SetStopKind(EftTask *task, s32 kind);
void PicFx_Free(EftTask *task);
void PicFx_SetPos(EftTask *task, f32 *pos);
void PicFx_SetScale(EftTask *task, f32 scale);
void PicFx_SetRing(EftTask *task, s32 num, f32 x, f32 y, f32 angle, f32 step);
void PicFx_SetDir(EftTask *task, f32 *dir);
void PicFx_Nothing(EftTask *task);
void PicFx_Start(PicFxWork *work, PicFxParam *param);
void PicFx_Step(PicFxWork *work);
void PicFx_SendTex(PicFxWork *work);
void PicFx_DrawPic(PicFxWork *work);
void PicFx_SetInfo(PicFxWork *work, PicFxParam *param);
void PicFx_Init(EftTask *task, void *param);
void PicFx_Term(EftTask *task);
void PicFx_Update(EftTask *task);
void PicFx_Reset(EftTask *task);
void PicFx_Draw(EftTask *task);
void PicFxMain_Init(EftTask *task, void *param);
void PicFxMain_Term(EftTask *task);
void PicFxMain_Update(EftTask *task);

EftClass gPicFxMainClass = { PicFxMain_Update, PicFxMain_Init, PicFxMain_Term };
EftClass gPicFxClass = { PicFx_Update, PicFx_Init, PicFx_Term, NULL, PicFx_Reset, PicFx_Draw };

PicFxMain *gPicFxMain = NULL;
EftGroup *gPicFxGroup = NULL;

void PicFxMain_Create(void) {
    gPicFxMain = EftHeap_Alloc(EftHeap_GetCur(), sizeof(PicFxMain));
    gPicFxMain->num = 0;
}

void PicFxMain_Free(void) {
    EftHeap_Free(EftHeap_GetCur(), gPicFxMain);
    gPicFxMain = NULL;
}

EftTask *PicFx_Create(PicFxParam *param) {
    PicFxParam p = *param;

    return func_001F3398(gPicFxGroup, &gPicFxClass, &p);
}

s32 PicFx_GetFlags(EftTask *task) {
    s32 flags = 0;

    if (task != NULL) {
        flags = ((PicFxWork *)task->work)->flags;
    }
    return flags;
}

#define PIC_FX_IS_RUNNING(work) (((work)->flags & PIC_FX_ON) && !((work)->flags & PIC_FX_OVER))

void PicFx_SetRest(EftTask *task, s32 time) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            if (!(work->flags & PIC_FX_RESTS)) {
                switch (work->kind) {
                case PIC_FX_ANIM:
                    PicAnim_Stop(work->anim, time);
                    break;
                case PIC_FX_PLAYER:
                    PicPlayer_SetTime(work->player, time);
                    break;
                }
                work->flags |= PIC_FX_RESTS;
            }
        }
    }
}

void PicFx_SetStopKind(EftTask *task, s32 kind) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            work->stopKind = kind;
        }
    }
}

void PicFx_Free(EftTask *task) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (work->flags & PIC_FX_ON) {
            work->flags |= PIC_FX_FREE;
        }
    }
}

void PicFx_SetPos(EftTask *task, f32 *pos) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            switch (work->kind) {
            case PIC_FX_ANIM:
                PicAnim_SetPos2(work->anim, pos);
                break;
            case PIC_FX_PLAYER:
                PicPlayer_SetPos(work->player, pos);
                break;
            }
        }
    }
}

void PicFx_SetScale(EftTask *task, f32 scale) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            switch (work->kind) {
            case PIC_FX_ANIM:
                PicAnim_SetScale2(work->anim, scale);
                break;
            case PIC_FX_PLAYER:
                PicPlayer_SetScale(work->player, scale);
                break;
            }
        }
    }
}

void PicFx_SetRing(EftTask *task, s32 num, f32 x, f32 y, f32 angle, f32 step) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            work->num = num;
            work->dir[0] = x;
            work->dir[1] = y;
            work->dir[2] = angle;
            work->dir[3] = step;
        }
    }
}

void PicFx_SetDir(EftTask *task, f32 *dir) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            sceVu0CopyVector(work->dir, dir);
        }
    }
}

void PicFx_Nothing(EftTask *task) {
    if (task != NULL) {
        PicFxWork *work = task->work;

        if (PIC_FX_IS_RUNNING(work)) {
            PicAnim_Nothing(work->anim);
        }
    }
}

void PicFx_Start(PicFxWork *work, PicFxParam *param) {
    switch (work->kind) {
    case PIC_FX_ANIM:
        PicAnim_InitTex(work->anim, param->animFile, param->tex, param->pos, param->scale);
        PicAnim_Start(work->anim);
        break;
    case PIC_FX_PLAYER:
        PicPlayer_Init(work->player, param->playerFile, param->tex, param->idx, param->scale);
        PicPlayer_SetPos(work->player, param->pos);
        PicPlayer_Start(work->player);
        break;
    }
}

void PicFx_Step(PicFxWork *work) {
    if (!(work->flags & PIC_FX_OVER)) {
        switch (work->kind) {
        case PIC_FX_ANIM:
            if (!PicAnim_Update(work->anim)) {
                work->flags |= PIC_FX_OVER;
            }
            break;
        case PIC_FX_PLAYER:
            if (!PicPlayer_Update(work->player)) {
                work->flags |= PIC_FX_OVER;
            }
            break;
        }
    }
}

void PicFx_SendTex(PicFxWork *work) {
    PicFxInfo *info = &work->info;

    switch (work->kind) {
    case PIC_FX_ANIM:
        PicTexList_Add(NULL, work->anim, info->tex);
        break;
    case PIC_FX_PLAYER:
        PicTexList_Add(work->player, NULL, info->tex);
        break;
    }
}

#define IS_OUT_OF_VIEW(side) ((u32)(side) < 2 && !EftCam_IsActive() && !BtlScene_IsCharInView(side))

#define DRAW_RING(isFront) \
    { \
        f32 angle = dir[2]; \
\
        for (i = 0; i < work->num; i++) { \
            PicAnim_DrawAtOwn(work->anim, isFront, dir[0], dir[1], angle * PIC_FX_180 / PI); \
            angle += dir[3]; \
            if (angle >= PI) { \
                angle -= TWO_PI; \
            } \
        } \
    }

void PicFx_DrawPic(PicFxWork *work) {
    VuVec dir;
    PicFxInfo *info = &work->info;
    s32 i;

    sceVu0CopyVector(dir, work->dir);
    switch (work->kind) {
    case PIC_FX_ANIM:
        switch (info->type) {
        case PIC_FX_FRONT:
            if (IS_OUT_OF_VIEW(info->side)) {
                break;
            }
            PicAnim_DrawOwn(work->anim, 1);
            break;
        case PIC_FX_FRONT_IN_VIEW:
            if (IS_OUT_OF_VIEW(info->side)) {
                PicAnim_DrawOwn(work->anim, 0);
            } else {
                PicAnim_DrawOwn(work->anim, 1);
            }
            break;
        case PIC_FX_RING:
            DRAW_RING(0)
            break;
        case PIC_FX_RING_FRONT:
            if (IS_OUT_OF_VIEW(info->side)) {
                break;
            }
            DRAW_RING(1)
            break;
        case PIC_FX_DIR:
            PicAnim_DrawDirOwn(work->anim, dir, 0);
            break;
        case PIC_FX_DIR_FRONT:
            if (IS_OUT_OF_VIEW(info->side)) {
                break;
            }
            PicAnim_DrawDirOwn(work->anim, dir, 1);
            break;
        case PIC_FX_PLAIN:
        default:
            PicAnim_DrawOwn(work->anim, 0);
            break;
        }
        break;
    case PIC_FX_PLAYER:
        PicPlayer_Draw(work->player);
        break;
    }
}

void PicFx_SetInfo(PicFxWork *work, PicFxParam *param) {
    work->info.animFile = param->animFile;
    work->info.playerFile = param->playerFile;
    work->info.idx = param->idx;
    work->info.type = param->type;
    work->info.tex = param->tex;
    work->info.side = param->side;
    work->num = 1;
    work->dir[0] = 0.0f;
    work->dir[1] = 0.0f;
    work->dir[2] = 0.0f;
    work->dir[3] = 0.0f;
}

void PicFx_Init(EftTask *task, void *arg) {
    PicFxWork *work = task->work;
    PicFxParam *param = arg;

    memset(work, 0, sizeof(PicFxWork));
    if (param->animFile != NULL) {
        work->kind = PIC_FX_ANIM;
        work->anim = &work->own.anim;
    } else if (param->playerFile != NULL) {
        work->kind = PIC_FX_PLAYER;
        work->player = &work->own.player;
    }
    work->flags = PIC_FX_ON;
    PicFx_SetInfo(work, param);
    PicFx_Start(work, param);
    gPicFxMain->num++;
}

void PicFx_Term(EftTask *task) {
    PicFxWork *work = task->work;

    work->flags = 0;
    gPicFxMain->num--;
}

void PicFx_Update(EftTask *task) {
    PicFxWork *work = task->work;
    PicFxInfo *info = &work->info;

    if (!BtlScene_IsEffectStopped(info->side, work->stopKind)) {
        if ((u32)info->side < 2) {
            PicFx_Step(work);
        } else {
            PicFx_Step(work);
        }
    }
    if (work->flags & PIC_FX_FREE) {
        func_001F3638(task);
        return;
    }
    PicFx_SendTex(work);
}

void PicFx_Reset(EftTask *task) {
    func_001F3638(task);
}

void PicFx_Draw(EftTask *task) {
    VuMtx mtx;
    PicFxWork *work = task->work;

    if (!BtlScene_IsEffectHidden(work->info.side, work->stopKind)) {
        Vu0Cur_Push();
        func_0029D920(mtx);
        Vu0Cur_LoadMtx(mtx);
        PicFx_DrawPic(work);
        Vu0Cur_Pop();
    }
}

void PicFxMain_Init(EftTask *task, void *param) {
    PicFxMain_Create();
    gPicFxGroup = func_001F3048(task, PIC_FX_MAX, sizeof(PicFxWork));
}

void PicFxMain_Term(EftTask *task) {
    PicFxMain_Free();
}

void PicFxMain_Update(EftTask *task) {
}

/* For those who keep one: `pic` is NULL while there is none. */
void PicRef_Init(EftTask **pic) {
    *pic = NULL;
}

void PicRef_Free(EftTask **pic) {
    if (*pic != NULL) {
        PicFx_Free(*pic);
        *pic = NULL;
    }
}

/* 0: there is one already, or no room. */
s32 PicRef_Create(EftTask **pic, void *animFile, void *playerFile, s32 idx, s32 type, f32 scale, f32 *pos, TexSet *tex,
                  s32 side) {
    EftTask *task;

    if (*pic == NULL) {
        PicFxParam param = { animFile, playerFile, idx, type, scale, { 0.0f }, tex, side };

        sceVu0CopyVector(param.pos, pos);
        task = PicFx_Create(&param);
        *pic = task;
        if (task == NULL) {
            return 0;
        }
    } else {
        return 0;
    }
    return 1;
}

/* Frees it when it is over; 1: it still runs. */
s32 PicRef_Update(EftTask **pic) {
    s32 isRunning = 0;

    if (*pic != NULL) {
        if (PicFx_GetFlags(*pic) & PIC_FX_OVER) {
            PicFx_Free(*pic);
            *pic = NULL;
        } else {
            isRunning = 1;
        }
    }
    return isRunning;
}

void PicRef_SetRest(EftTask **pic, s32 time) {
    if (*pic != NULL) {
        PicFx_SetRest(*pic, time);
    }
}

void PicRef_SetStopKind(EftTask **pic, s32 kind) {
    if (*pic != NULL) {
        PicFx_SetStopKind(*pic, kind);
    }
}

void PicRef_SetPos(EftTask **pic, f32 *pos) {
    if (*pic != NULL) {
        PicFx_SetPos(*pic, pos);
    }
}

void PicRef_SetScale(EftTask **pic, f32 scale) {
    if (*pic != NULL) {
        PicFx_SetScale(*pic, scale);
    }
}

void PicRef_SetRing(EftTask **pic, s32 num, f32 x, f32 y, f32 angle, f32 step) {
    if (*pic != NULL) {
        PicFx_SetRing(*pic, num, x, y, angle, step);
    }
}

void PicRef_Nothing(EftTask **pic) {
    if (*pic != NULL) {
        PicFx_Nothing(*pic);
    }
}

void PicRef_SetDir(EftTask **pic, f32 *dir) {
    if (*pic != NULL) {
        PicFx_SetDir(*pic, dir);
    }
}
