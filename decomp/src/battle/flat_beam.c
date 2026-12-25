#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A flat beam: one picture from a place into a direction, which turns its flat side to the camera. */

#define BEAM_MAX 20
#define BEAM_FADE_TIME 5.0f
#define BEAM_ALPHA_MAX 128.0f
#define FRAMES 30.0f /* in a second */

/* FlatBeamWork.flags */
#define BEAM_READY 0x1
#define BEAM_STOPS 0x2
#define BEAM_OVER 0x4
#define BEAM_ENDLESS 0x8
#define BEAM_ONE_VIEW 0x10
#define BEAM_FULL 0x20 /* the alpha is there */
#define BEAM_FADES 0x40
#define BEAM_GOES_BACK 0x80

typedef struct {
    TexEntry entry[8];
    s32 num;
    s32 isSent;
    u64 unk88;
} FlatBeamTex; /* 0x90 */

typedef struct {
    void *file;
    FlatBeamTex tex; /* 0x8 */
    u64 unk98;
} FlatBeamMain; /* 0xA0 */

typedef struct {
    s32 side;
    s32 texIdx;
    f32 time; /* 0x8: in seconds, 0: no end */
    f32 width;
    f32 length; /* 0x10 */
    f32 scale;
    VuVec pos; /* 0x20 */
    VuVec dir;
} FlatBeamParam; /* 0x40 */

typedef struct {
    FlatBeamParam param;
    s32 flags; /* 0x40 */
    s32 unk44;
    s32 unk48;
    f32 texWidth;
    f32 texHeight; /* 0x50 */
    f32 unk54;
    f32 life;
    f32 curWidth;
    f32 width; /* 0x60 */
    f32 widthStep;
    f32 length;
    f32 angle;
    f32 alphaStep; /* 0x70 */
    f32 swing;
    f32 swingMax;
    f32 unk7C;
    VuVec color; /* 0x80 */
    VuVec texFrom; /* 0x90: left, right, top, bottom (guess) */
    TexEntry image; /* 0xA0 */
    TexEntry clut;
    u64 tex0; /* 0xC0 */
} FlatBeamWork; /* 0xD0 */

void func_001F3F28(FlatBeamTex *tex, void *file);

void FlatBeam_UseTex(FlatBeamWork *work, FlatBeamTex *tex, s32 image, s32 clut);
void FlatBeam_SendTex(FlatBeamWork *work, FlatBeamParam *param);
void FlatBeam_Step(FlatBeamWork *work);
void FlatBeam_DrawBand(EftTask *task);
void FlatBeam_Init(EftTask *task, void *param);
void FlatBeam_Term(EftTask *task);
void FlatBeam_Update(EftTask *task);
void FlatBeam_PostUpdate(EftTask *task);
void FlatBeam_Reset(EftTask *task);
void FlatBeam_Draw(EftTask *task);
void FlatBeamMain_Init(EftTask *task, void *param);
void FlatBeamMain_Term(EftTask *task);
void FlatBeamMain_Update(EftTask *task);
void FlatBeamMain_Reset(EftTask *task);

EftClass gFlatBeamMainClass = {
    FlatBeamMain_Update, FlatBeamMain_Init, FlatBeamMain_Term, NULL, FlatBeamMain_Reset,
};
EftClass gFlatBeamClass = {
    FlatBeam_Update, FlatBeam_Init, FlatBeam_Term, FlatBeam_PostUpdate, FlatBeam_Reset, FlatBeam_Draw,
};

FlatBeamMain *gFlatBeam = NULL;
EftGroup *gFlatBeamGroup = NULL;

void FlatBeam_UseTex(FlatBeamWork *work, FlatBeamTex *tex, s32 image, s32 clut) {
    memcpy(&work->image, &tex->entry[image], sizeof(TexEntry));
    memcpy(&work->clut, &tex->entry[clut], sizeof(TexEntry));
}

void FlatBeam_SendTex(FlatBeamWork *work, FlatBeamParam *param) {
    FlatBeamMain *beam = gFlatBeam;
    s32 bit = 1;

    if (!(beam->tex.isSent & (bit << param->texIdx))) {
        work->tex0 = EftTex_AddImage(&work->image, 1, 0);
        work->tex0 |= (u64)EftTex_AddClut(&work->clut) << 37;
        beam->tex.entry[param->texIdx].tex0 = work->tex0;
        beam->tex.isSent |= bit << param->texIdx;
    } else {
        work->tex0 = beam->tex.entry[param->texIdx].tex0;
    }
}

void FlatBeam_Step(FlatBeamWork *work) {
    if (!(work->flags & BEAM_FULL)) {
        work->color[3] += work->alphaStep;
        if (work->color[3] >= BEAM_ALPHA_MAX) {
            work->color[3] = BEAM_ALPHA_MAX;
            work->flags |= BEAM_FULL;
        }
    }
    if (work->flags & BEAM_STOPS) {
        if (!(work->flags & BEAM_FADES)) {
            work->flags |= BEAM_FADES;
            work->alphaStep = -work->color[3] / BEAM_FADE_TIME;
            work->widthStep = -work->param.width / BEAM_FADE_TIME;
        }
        work->color[3] += work->alphaStep;
    }
    work->angle += 0.0f;
    if (work->angle >= PI) {
        work->angle -= TWO_PI;
    } else if (work->angle <= -PI) {
        work->angle += TWO_PI;
    }
    work->curWidth = work->width * work->param.scale;
    work->width += work->widthStep;
    if (work->width < 0.0f) {
        work->width = 0.0f;
    }
    work->length = work->param.length * work->param.scale;
    if (!(work->flags & BEAM_GOES_BACK)) {
        work->swing += 1.0f;
        if (work->swing >= work->swingMax) {
            work->swing = work->swingMax;
            work->flags |= BEAM_GOES_BACK;
        }
    } else {
        work->swing -= 1.0f;
        if (work->swing <= 0.0f) {
            work->swing = 0.0f;
            work->flags &= ~BEAM_GOES_BACK;
        }
    }
    if (work->flags & BEAM_STOPS) {
        if (work->color[3] <= 0.0f) {
            work->flags |= BEAM_OVER;
        }
    }
    if (!(work->flags & BEAM_ENDLESS)) {
        work->life -= 1.0f;
        if (work->life <= 0.0f) {
            work->flags |= BEAM_STOPS;
        }
    }
}

void FlatBeam_DrawBand(EftTask *task) {
    ClipVtx vtx[POLY_MAX];
    VuVec pos[4];
    EmitCorner st[4];
    VuVec eye;
    VuVec side;
    VuVec half;
    VuVec along;
    IVec4 screen[POLY_MAX];
    VuVec stq[POLY_MAX];
    VuVec color[4];
    FlatBeamWork *work = task->work;
    VuVec *plane = ViewClip_GetPlanes();
    s32 num;
    s32 i;

    Vec4_Copy(eye, D_00387A34->pos);
    Vec3_Sub(side, work->param.pos, eye);
    Vec3_Cross(side, work->param.dir, side);
    Vec3_Normalize(side, side);
    Vec3_Scale(half, side, work->curWidth);
    Vec3_Add(pos[0], work->param.pos, half);
    Vec3_Sub(pos[1], work->param.pos, half);
    Vec3_Scale(along, work->param.dir, work->length);
    Vec3_Add(pos[2], pos[0], along);
    Vec3_Add(pos[3], pos[1], along);
    for (i = 0; i < 4; i++) {
        st[i].x = (i % 2) * work->texWidth + work->texFrom[0];
        st[i].y = (i / 2) * work->texHeight + work->texFrom[2];
        st[i].z = 1.0f;
        st[i].w = 0.0f;
    }
    Vec4_Copy(color[0], work->color);
    Vec4_Copy(color[1], work->color);
    Vec4_Copy(color[2], work->color);
    Vec4_Copy(color[3], work->color);
    ClipVtx_SetArray(vtx, pos, (VuVec *)st, color, 3);
    num = 3;
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)vtx, vtx, plane[i], num);
    }
    if (num != 0) {
        ClipPoly_ProjectCur(screen, stq, vtx, num);
        for (i = 2; i < num; i++) {
            ClipPoly_DrawTri(screen[0], screen[i - 1], screen[i], vtx[0].color, vtx[i - 1].color, vtx[i].color, stq[0],
                             stq[i - 1], stq[i], 0, 0, 1, screen[0][2] >> 8, work->tex0);
        }
    }
    ClipVtx_SetArray(vtx, pos + 1, (VuVec *)st + 1, color + 1, 3);
    num = 3;
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)vtx, vtx, plane[i], num);
    }
    if (num != 0) {
        ClipPoly_ProjectCur(screen, stq, vtx, num);
        for (i = 2; i < num; i++) {
            ClipPoly_DrawTri(screen[0], screen[i - 1], screen[i], vtx[0].color, vtx[i - 1].color, vtx[i].color, stq[0],
                             stq[i - 1], stq[i], 0, 0, 1, screen[0][2] >> 8, work->tex0);
        }
    }
}

void FlatBeam_Init(EftTask *task, void *arg) {
    FlatBeamParam *param = arg;
    FlatBeamWork *work = task->work;

    memset(work, 0, sizeof(FlatBeamWork));
    work->param = *param;
    work->flags |= BEAM_READY;
    if (param->time <= 0.0f) {
        work->flags |= BEAM_ENDLESS;
    } else {
        work->life = param->time * FRAMES;
    }
    work->width = work->curWidth = param->width;
    work->widthStep = 0.0f;
    work->length = param->length;
    work->swing = 0.0f;
    work->swingMax = 0.0f;
    work->unk7C = 0.0f;
    {
        VuVec color = { 128.0f, 128.0f, 128.0f, 128.0f };

        Vec4_Copy(work->color, color);
    }
    work->alphaStep = 0.0f;
    Vec4_Set(work->texFrom, 0.0f, 1.0f, 0.0f, 1.0f);
    work->unk48 = 0;
    work->texHeight = work->texWidth = 1.0f;
    FlatBeam_UseTex(work, &gFlatBeam->tex, 0, param->texIdx);
}

void FlatBeam_Term(EftTask *task) {
    FlatBeamWork *work = task->work;

    work->flags = 0;
}

void FlatBeam_Update(EftTask *task) {
    FlatBeamWork *work = task->work;

    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        FlatBeam_Step(work);
    }
    if (work->flags & BEAM_OVER) {
        EftTask_End(task);
    } else {
        FlatBeam_SendTex(work, &work->param);
    }
}

void FlatBeam_PostUpdate(EftTask *task) {
}

void FlatBeam_Reset(EftTask *task) {
    EftTask_End(task);
}

void FlatBeam_Draw(EftTask *task) {
    FlatBeamWork *work = task->work;

    if (!(work->flags & BEAM_ONE_VIEW) || BtlScene_IsCharInView(work->param.side)) {
        Vu0Cur_Push();
        Vu0Cur_LoadMtx(D_00387A34->toScreen);
        FlatBeam_DrawBand(task);
        Vu0Cur_Pop();
    }
}

void FlatBeamMain_Init(EftTask *task, void *param) {
    gFlatBeam = EftHeap_Alloc(EftHeap_GetCur(), sizeof(FlatBeamMain));
    memset(gFlatBeam, 0, sizeof(FlatBeamMain));
    {
        FlatBeamMain *beam = gFlatBeam;

        beam->file = BtlScene_GetCommonEntry(0x112);
        func_001F3F28(&beam->tex, beam->file);
    }
    gFlatBeamGroup = EftTask_MakeGroup(task, BEAM_MAX, sizeof(FlatBeamWork));
}

void FlatBeamMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gFlatBeam);
    gFlatBeam = NULL;
}

void FlatBeamMain_Update(EftTask *task) {
    gFlatBeam->tex.isSent = 0;
}

void FlatBeamMain_Reset(EftTask *task) {
}

EftTask *FlatBeam_Create(FlatBeamParam *param) {
    FlatBeamParam copy = *param;

    return EftTask_Add(gFlatBeamGroup, &gFlatBeamClass, &copy);
}

s32 FlatBeam_Stop(EftTask *task) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & BEAM_READY)) {
        return 0;
    }
    work->flags |= BEAM_STOPS;
    return 1;
}

s32 FlatBeam_End(EftTask *task) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & BEAM_READY)) {
        return 0;
    }
    work->flags |= BEAM_OVER;
    return 1;
}

s32 FlatBeam_IsReady(EftTask *task) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    return (work->flags & BEAM_READY) && work->flags;
}

s32 FlatBeam_SetPos(EftTask *task, f32 *pos) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & BEAM_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

s32 FlatBeam_SetDir(EftTask *task, f32 *dir) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & BEAM_READY)) {
        return 0;
    }
    Vec3_Normalize(work->param.dir, dir);
    work->param.dir[3] = 1.0f;
    return 1;
}

s32 FlatBeam_SetTex(EftTask *task, FlatBeamTex *tex, s32 image, s32 clut) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & BEAM_READY)) {
        return 0;
    }
    FlatBeam_UseTex(work, tex, image, clut);
    return 1;
}

/* Shows it only where the fighter is in view. */
s32 FlatBeam_SetOneView(EftTask *task) {
    FlatBeamWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlatBeam_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & BEAM_READY)) {
        return 0;
    }
    work->flags |= BEAM_ONE_VIEW;
    return 1;
}
