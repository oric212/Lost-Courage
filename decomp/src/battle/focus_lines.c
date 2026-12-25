#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "battle/focus_lines.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Focus lines (guess): narrow bands around a point that point away from it, as the speed lines of a comic do. They
 * stand in the scene, turned to the camera, or lie flat on the screen; in most kinds they jump to other angles in every
 * picture.
 */

#define FX_MAX 4
#define LINE_MAX 48
#define FILE_TEX 0x22

/* FocusWork.flags */
#define FOCUS_IS_TIMED 1
#define FOCUS_FADES 2
#define FOCUS_IS_FADED 4
#define FOCUS_IS_OVER 8
#define FOCUS_ENDS_ALONE 0x10 /* nobody has to ask for the end */

#define FRAME_TIME 0.033333335f
#define FRAMES 30.0f
#define DEGREES 180.0f
#define RAND_RANGE 2147483647.0f
#define RAND_F() ((f32)rand() / RAND_RANGE)

#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160
#define SCREEN_X 0x7000
#define SCREEN_Y 0x7200

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} ScreenVtx;

typedef struct {
    u8 color[4];
    f32 angle;
    f32 length;
    f32 unkC;
    f32 width; /* 0x10 */
    f32 dist;
} FocusLine; /* 0x18 */

typedef struct {
    FocusLine line[LINE_MAX];
    VuVec pos; /* 0x480 */
    VuVec scale;
    VuMtx mtx;     /* 0x4A0 */
    f32 scaleStep; /* 0x4E0 */
    f32 time;
    f32 alpha;
    f32 alphaStep;
    f32 dist; /* 0x4F0 */
    f32 distRange;
    s32 alphaMax;
    s32 num;
    s32 layer; /* 0x500 */
    s32 space;
    u32 kind;
    s32 side;
    s32 delay; /* 0x510 */
    s32 flags;
    u8 pauseKind;
} FocusWork; /* 0x520 */

typedef struct {
    TexSet tex;
    EftGroup *group; /* 0x208 */
} FocusSet; /* 0x210 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketQuad; /* 0x90 */

void *EftHeap_Alloc(s32 heap, s32 size);
s32 EftHeap_GetCur(void);
void EftHeap_Free(s32 heap, void *mem);
void EftTask_SetResetKind(EftTask *task, s32 flags);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsInBeamStruggle(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

void FocusSet_Init(EftTask *task, void *param);
void FocusSet_Term(EftTask *task);
void FocusSet_Update(EftTask *task);
void FocusLines_Init(EftTask *task, void *param);
void FocusLines_Term(EftTask *task);
void FocusLines_Update(EftTask *task);
void FocusLines_Reset(EftTask *task);
void FocusLines_TaskDraw(EftTask *task);
void FocusSet_ClearSent(void);
void FocusLines_Start(FocusWork *work, FocusParam *param);
void FocusLines_Draw(FocusWork *work);
void FocusLine_DrawClipped(VuVec *pos, u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, f32 num, s32 layer,
                           u64 *tex0);
void FocusLine_DrawScreen(VuVec *pos, s32 z, u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, f32 num, s32 layer,
                          u64 *tex0);
void FocusLine_DrawTris(ClipVtx *vtx, s32 layer, u64 tex0);

EftClass gFocusSetClass = { FocusSet_Update, FocusSet_Init, FocusSet_Term };
EftClass gFocusLinesClass = {
    FocusLines_Update, FocusLines_Init, FocusLines_Term, NULL, FocusLines_Reset, FocusLines_TaskDraw,
};

FocusSet *gFocus = NULL;

static __inline__ u8 EftTask_IsFreed(EftTask *task) {
    return task->flags & 1;
}

EftTask *FocusLines_Create(FocusParam *param) {
    EftTask *task = NULL;

    if (gFocus != NULL) {
        FocusParam p = *param;

        task = EftTask_Add(gFocus->group, &gFocusLinesClass, &p);
    }
    return task;
}

s32 FocusLines_SetPos(EftTask *task, f32 *pos) {
    FocusWork *work;

    if (gFocus == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    if (EftTask_IsFreed(task)) {
        return 0;
    }
    if (task->cls->update != FocusLines_Update) {
        return 0;
    }
    work = task->work;
    if ((work->flags & FOCUS_IS_FADED) || (work->flags & FOCUS_IS_OVER)) {
        return 0;
    }
    Vec4_Copy(work->pos, pos);
    return 1;
}

/* The lines fade out and are gone. */
s32 FocusLines_Stop(EftTask *task) {
    FocusWork *work;

    if (gFocus == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    if (EftTask_IsFreed(task)) {
        return 0;
    }
    if (task->cls->update != FocusLines_Update) {
        return 0;
    }
    work = task->work;
    work->flags |= FOCUS_FADES | FOCUS_ENDS_ALONE;
    return 1;
}

s32 FocusLines_SetPauseKind(EftTask *task, s32 kind) {
    FocusWork *work;

    if (gFocus == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    if (EftTask_IsFreed(task)) {
        return 0;
    }
    if (task->cls->update != FocusLines_Update) {
        return 0;
    }
    work = task->work;
    work->pauseKind = kind;
    return 1;
}

/* Once the lines have faded, the answer is 0 and they may go. */
s32 FocusLines_IsBusy(EftTask *task) {
    FocusWork *work;

    if (gFocus == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    if (EftTask_IsFreed(task)) {
        return 0;
    }
    if (task->cls->update != FocusLines_Update) {
        return 0;
    }
    work = task->work;
    if (work->flags & FOCUS_IS_FADED) {
        work->flags |= FOCUS_IS_OVER;
        return 0;
    }
    return 1;
}

EftTask *FocusLines_AddShort(s32 side, f32 *pos) {
    return FocusLines_AddFlash(side, pos, 0, 10, 0, 0.5f);
}

EftTask *FocusLines_AddFlash(s32 side, f32 *pos, s32 delay, s32 fadeTime, s32 unused, f32 time) {
    FocusParam p = { { 0.0f }, { 0xC0, 0xC0, 0xC0, 0x70 }, time, 60.0f, 0.3f, -1.2f, 0.3f, FOCUS_TURN, 36, side, 1,
                     FOCUS_IN_SCENE, (f32)delay, (f32)fadeTime, 1 };

    sceVu0CopyVector(p.pos, pos);
    return FocusLines_Create(&p);
}

EftTask *FocusLines_AddScreen(s32 side, s32 delay, s32 fadeTime, f32 time) {
    FocusParam p = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 0xC0, 0xC0, 0xC0, 0x80 }, time, 800.0f, 1.5f, 0.0f, 0.0f,
                     FOCUS_TURN_NO_CAM, 36, side, 1, FOCUS_IN_SCREEN, (f32)delay, (f32)fadeTime, 1 };

    return FocusLines_CreateScreen(&p);
}

EftTask *FocusLines_CreateScreen(FocusParam *param) {
    FocusParam p = *param;

    return FocusLines_Create(&p);
}

void FocusSet_Init(EftTask *task, void *param) {
    gFocus = EftHeap_Alloc(EftHeap_GetCur(), sizeof(FocusSet));
    memset(gFocus, 0, sizeof(FocusSet));
    TexSet_Read(&gFocus->tex, BtlScene_GetCommonEntry(FILE_TEX));
    gFocus->group = EftTask_MakeGroup(task, FX_MAX, sizeof(FocusWork));
}

void FocusSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gFocus);
    gFocus = NULL;
}

void FocusSet_Update(EftTask *task) {
    if (task->group->first != NULL) {
        FocusSet_ClearSent();
    }
}

void FocusLines_Init(EftTask *task, void *arg) {
    FocusParam *param = arg;
    FocusWork *work = task->work;

    memset(work, 0, sizeof(FocusWork));
    work->pauseKind = 2;
    FocusLines_Start(work, param);
    if (param->side == 0 || param->side == 1) {
        EftTask_SetResetKind(task, param->side == 0 ? 0x800 : 0x1000);
    }
}

void FocusLines_Term(EftTask *task) {
    memset(task->work, 0, sizeof(FocusWork));
}

/* Other angles and other shades for all lines. */

void FocusLines_Update(EftTask *task) {
    FocusWork *work = task->work;
    s32 isOver;
    FocusLine *line;
    f32 turn;
    s32 i;

    if (BtlScene_IsEffectStopped(work->side, work->pauseKind)) {
        return;
    }
    if (work->delay > 0) {
        work->delay--;
        return;
    }
    if (work->flags & FOCUS_IS_TIMED) {
        work->time -= FRAME_TIME;
        if (work->time < 0.0f) {
            work->time = 0.0f;
            work->flags |= FOCUS_FADES;
        }
    }
    if (work->flags & FOCUS_FADES) {
        work->alpha -= work->alphaStep;
        if (work->alpha < 0.0f) {
            work->alpha = 0.0f;
            work->flags |= FOCUS_IS_FADED;
            if (work->flags & FOCUS_ENDS_ALONE) {
                work->flags |= FOCUS_IS_OVER;
            }
        }
    }
    if (work->flags & FOCUS_IS_OVER) {
        EftTask_End(task);
        return;
    }
    switch (work->kind) {
    case FOCUS_NARROW:
        work->scale[0] -= work->scaleStep;
        if (work->scale[0] < 0.0f) {
            work->scale[0] = 0.0f;
        }
        break;
    case FOCUS_TURN:
        turn = Mathf_WrapAngle((f32)(rand() % 360) / DEGREES * PI);
        for (i = 0, line = work->line; i < work->num; i++, line++) {
            line->color[3] = rand() % work->alphaMax;
            line->angle = Mathf_WrapAngle(line->angle + turn);
        }
        break;
    case FOCUS_TURN_FIGHT:
        isOver = Side_IsUsingBlast(work->side);
        if (Side_GetOther(work->side) >= 0) {
            isOver += Side_IsUsingBlast(Side_GetOther(work->side));
        }
        if (isOver) {
            work->time = -1.0f;
            work->alpha = -1.0f;
        }
        turn = Mathf_WrapAngle((f32)(rand() % 360) / DEGREES * PI);
        for (i = 0, line = work->line; i < work->num; i++, line++) {
            line->color[3] = rand() % work->alphaMax;
            line->angle = Mathf_WrapAngle(line->angle + turn);
        }
        break;
    case FOCUS_TURN_NO_CAM:
        if (EftCam_IsActive()) {
            work->time = -1.0f;
            work->alpha = -1.0f;
        }
        turn = Mathf_WrapAngle((f32)(rand() % 360) / DEGREES * PI);
        for (i = 0, line = work->line; i < work->num; i++, line++) {
            line->color[3] = rand() % work->alphaMax;
            line->angle = Mathf_WrapAngle(line->angle + turn);
        }
        break;
    }
}

void FocusLines_Reset(EftTask *task) {
    EftTask_End(task);
}

void FocusLines_TaskDraw(EftTask *task) {
    FocusLines_Draw(task->work);
}

void FocusSet_ClearSent(void) {
    TexSet_Send(&gFocus->tex, 1, 0);
}

void FocusLines_Start(FocusWork *work, FocusParam *param) {
    FocusLine *line;
    f32 step;
    f32 angle;
    u32 i;

    Vec4_Copy(work->pos, param->pos);
    work->pos[3] = 1.0f;
    Mtx_StoreIdentity(work->mtx);
    Vec4_Set(work->scale, 1.0f, 1.0f, 1.0f, 1.0f);
    work->time = param->time;
    work->scaleStep = 1.0f / (param->time * 0.9f * FRAMES);
    work->alphaMax = param->color[3];
    work->alpha = 1.0f;
    work->alphaStep = 1.0f / param->fadeTime;
    work->kind = param->kind;
    work->dist = param->dist;
    work->distRange = param->distRange;
    work->num = param->num;
    work->layer = param->layer;
    work->space = param->space;
    work->side = param->side;
    work->delay = param->delay;
    if (work->time > 0.0f) {
        work->flags |= FOCUS_IS_TIMED;
    }
    if (param->endsAlone) {
        work->flags |= FOCUS_ENDS_ALONE;
    }
    line = work->line;
    step = 360.0f / param->num;
    for (i = 0; i < param->num; i++, line++) {
        angle = Mathf_WrapAngle(step * (s32)i / DEGREES * PI + (f32)(rand() % 5) / DEGREES * PI);
        line->color[0] = param->color[0];
        line->color[1] = param->color[1];
        line->color[2] = param->color[2];
        line->color[3] = param->color[3] - rand() % 16;
        line->angle = angle;
        line->length = param->length + RAND_F() * 20.0f;
        line->width = param->width * (RAND_F() * 5.0f);
        if (line->width < 0.4f) {
            line->width = 0.4f;
        }
        if (work->space == FOCUS_IN_SCREEN) {
            line->width = param->width + RAND_F() * 4.0f;
        }
        line->dist = RAND_F() * work->distRange;
    }
}

void FocusLines_Draw(FocusWork *work) {
    VuVec ofs;
    VuVec quad[4];
    VuMtx mtx;
    VuVec corner[4] = {
        { -1.0f, -1.0f, 0.0f, 1.0f },
        { 1.0f, -1.0f, 0.0f, 1.0f },
        { -1.0f, 0.0f, 0.0f, 1.0f },
        { 1.0f, 0.0f, 0.0f, 1.0f },
    };
    VuVec node;
    IVec4 screen;
    VuVec pos;
    VuVec turned;
    FocusLine *line;
    s32 i;
    s32 j;

    if (work->side >= 0) {
        if (!EftCam_IsActive() && !BtlScene_IsCharInView(work->side)) {
            return;
        }
        if (Side_IsInBeamStruggle(work->side)) {
            return;
        }
    }
    switch (work->space) {
    case FOCUS_IN_SCENE:
        Mtx_StoreIdentity(mtx);
        Mtx_StoreIdentity(work->mtx);
        Mtx_InverseRT(mtx, (f32(*)[4])gCamera);
        mtx[3][0] = 0.0f;
        mtx[3][1] = 0.0f;
        mtx[3][2] = 0.0f;
        mtx[3][3] = 1.0f;
        Mtx_Mul(work->mtx, work->mtx, mtx);
        Vec4_Copy(work->mtx[3], work->pos);
        break;
    case FOCUS_IN_SCREEN:
        if (work->kind == FOCUS_TURN_FIGHT || work->kind == FOCUS_TURN_NO_CAM) {
            Side_GetNodePos(Side_GetOther(work->side), node, 3);
            func_00312F18(screen, gCamera->toScreen, node, 1);
            if (screen[2] < 0) {
                return;
            }
            work->pos[0] = (screen[0] - SCREEN_X) >> 4;
            work->pos[1] = (screen[1] - SCREEN_Y) >> 4;
            work->pos[2] = 0.0f;
            work->pos[3] = 1.0f;
        }
        Mtx_StoreIdentity(work->mtx);
        Vec4_Copy(work->mtx[3], work->pos);
        break;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    line = work->line;
    for (i = 0; i < work->num; i++, line++) {
        for (j = 0; j < 4; j++) {
            pos[0] = corner[j][0] * line->width * work->scale[0];
            pos[1] = corner[j][1] * line->length * work->scale[1];
            pos[2] = corner[j][2];
            pos[3] = corner[j][3];
            Vec4_Set(ofs, 0.0f, -(work->dist + line->dist), 0.0f, 0.0f);
            Vec4_Add(pos, pos, ofs);
            Mtx_StoreIdentity(mtx);
            Mtx_RotateZ(mtx, mtx, line->angle);
            Mtx_MulVec4(turned, mtx, pos);
            Mtx_MulVec4(quad[j], work->mtx, turned);
        }
        if (work->space == FOCUS_IN_SCENE) {
            FocusLine_DrawClipped(quad, line->color[0], line->color[1], line->color[2], line->color[3] * work->alpha,
                                  line->color[0], line->color[1], line->color[2], line->color[3] * work->alpha, 4.0f,
                                  work->layer, &gFocus->tex.entry[0].tex0);
        } else {
            FocusLine_DrawScreen(quad, 0, line->color[0], line->color[1], line->color[2], line->color[3] * work->alpha,
                                 line->color[0], line->color[1], line->color[2], line->color[3] * work->alpha, 4.0f,
                                 work->layer, &gFocus->tex.entry[0].tex0);
        }
    }
    Vu0Cur_Pop();
}

#ifdef NON_MATCHING
/* As two triangles, cut at the borders of the view. */
void FocusLine_DrawClipped(VuVec *pos, u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, f32 num, s32 layer,
                           u64 *tex0) {
    ClipVtx vtx[POLY_MAX];
    VuVec st[4] = {
        { 0.0f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.0f, 0.0f, 1.0f, 1.0f },
        { 1.0f, 0.0f, 1.0f, 1.0f },
    };
    VuVec color[4] = {
        { r0, g0, b0, a0 },
        { r0, g0, b0, a0 },
        { r1, g1, b1, a1 },
        { r1, g1, b1, a1 },
    };

    ClipVtx_SetArray(vtx, pos, st, color, 3);
    FocusLine_DrawTris(vtx, layer, *tex0);
    ClipVtx_SetArray(vtx, pos + 1, st + 1, color + 1, 3);
    FocusLine_DrawTris(vtx, layer, *tex0);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/focus_lines", FocusLine_DrawClipped);
/* `st` of the function above; after it, as INCLUDE_ASM leaves the section behind the compiler's back. */
const VuVec D_0036EBA0[4] = {
    { 0.0f, 1.0f, 1.0f, 1.0f },
    { 1.0f, 1.0f, 1.0f, 1.0f },
    { 0.0f, 0.0f, 1.0f, 1.0f },
    { 1.0f, 0.0f, 1.0f, 1.0f },
};
#endif

/* Straight to the screen, in `num` pieces from the inner end to the outer one. */
void FocusLine_DrawScreen(VuVec *pos, s32 z, u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, f32 num, s32 layer,
                          u64 *tex0) {
    VuVec st[4];
    VuVec quad[4];
    VuVec step[2];
    IVec4 screen[4];
    VuVec corner[4] = {
        { 0.0f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.0f, 0.0f, 1.0f, 1.0f },
        { 1.0f, 0.0f, 1.0f, 1.0f },
    };
    PacketQuad *packet;
    s32 alpha;
    s32 last;
    s32 alphaStep;
    f32 t = 1.0f / num;
    f32 rate = t;
    f32 stStepA;
    f32 stStepB;

    Vec4_Sub(step[0], pos[2], pos[0]);
    Vec4_Sub(step[1], pos[3], pos[1]);
    Vec3_Div(step[0], step[0], num);
    Vec3_Div(step[1], step[1], num);
    Vec4_Copy(quad[0], pos[0]);
    Vec4_Copy(quad[1], pos[1]);
    st[0][1] = corner[0][1];
    st[1][1] = corner[1][1];
    stStepA = (corner[2][1] - corner[0][1]) / num;
    stStepB = (corner[3][1] - corner[1][1]) / num;
    alphaStep = (a1 - a0) / num;
    alpha = a0;
    last = alpha;
    quad[3][3] = 1.0f;
    quad[2][3] = 1.0f;
    quad[1][3] = 1.0f;
    quad[0][3] = 1.0f;
    for (; !(t > 1.0f); t += rate) {
        alpha += alphaStep;
        Vec3_Add(quad[2], quad[0], step[0]);
        Vec3_Add(quad[3], quad[1], step[1]);
        st[2][1] = st[0][1] + stStepA;
        st[3][1] = st[1][1] + stStepB;
        Vec4_ToInt(screen[0], quad[0]);
        Vec4_ToInt(screen[1], quad[1]);
        Vec4_ToInt(screen[2], quad[2]);
        Vec4_ToInt(screen[3], quad[3]);
        packet = (PacketQuad *)gPacketCur;
        gPacketCur += sizeof(PacketQuad);
        packet->prim = 0x1C | POLY_ALPHA_BLEND;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = PACKET_GIF_QUAD;
        packet->gifRegs = PACKET_QUAD_REGS;
        packet->vtx[0].r = r0;
        packet->vtx[0].g = g0;
        packet->vtx[0].b = b0;
        packet->vtx[0].a = last;
        packet->vtx[0].q = 1.0f;
        packet->vtx[1].r = r0;
        packet->vtx[1].g = g0;
        packet->vtx[1].b = b0;
        packet->vtx[1].a = last;
        packet->vtx[1].q = 1.0f;
        packet->vtx[2].r = r1;
        packet->vtx[2].g = g1;
        packet->vtx[2].b = b1;
        packet->vtx[2].a = alpha;
        packet->vtx[2].q = 1.0f;
        packet->vtx[3].r = r1;
        packet->vtx[3].g = g1;
        packet->vtx[3].b = b1;
        packet->vtx[3].a = alpha;
        packet->vtx[3].q = 1.0f;
        packet->vtx[0].s = corner[0][0];
        packet->vtx[0].t = st[0][1];
        packet->vtx[1].s = corner[1][0];
        packet->vtx[1].t = st[1][1];
        packet->vtx[2].s = corner[2][0];
        packet->vtx[2].t = st[2][1];
        packet->vtx[3].s = corner[3][0];
        packet->vtx[3].t = st[3][1];
        packet->vtx[0].x = (screen[0][0] << 4) + SCREEN_X;
        packet->vtx[0].y = (screen[0][1] << 4) + SCREEN_Y;
        packet->vtx[0].z = ORDER_Z_MAX;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = (screen[1][0] << 4) + SCREEN_X;
        packet->vtx[1].y = (screen[1][1] << 4) + SCREEN_Y;
        packet->vtx[1].z = ORDER_Z_MAX;
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = (screen[2][0] << 4) + SCREEN_X;
        packet->vtx[2].y = (screen[2][1] << 4) + SCREEN_Y;
        packet->vtx[2].z = ORDER_Z_MAX;
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = (screen[3][0] << 4) + SCREEN_X;
        packet->vtx[3].y = (screen[3][1] << 4) + SCREEN_Y;
        packet->vtx[3].z = ORDER_Z_MAX;
        packet->vtx[3].f = 0xFF;
        packet->tex0 = *tex0;
        Packet_Add(packet, z, layer);
        Vec4_Copy(quad[0], quad[2]);
        last = alpha;
        Vec4_Copy(quad[1], quad[3]);
        st[0][1] = st[2][1];
        st[1][1] = st[3][1];
    }
}

/* Cuts the triangle in `vtx` at the borders of the view and draws what is left. */
void FocusLine_DrawTris(ClipVtx *vtx, s32 layer, u64 tex0) {
    ScreenVtx screen[POLY_MAX];
    VuVec st[POLY_MAX];
    s32 num = 3;
    VuVec *plane = ViewClip_GetPlanes();
    s32 z;
    s32 i;

    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)vtx, vtx, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur((IVec4 *)screen, st, vtx, num);
    for (i = 2; i < num; i++) {
        z = (screen[0].z + screen[i - 1].z + screen[i].z) / 3 >> 8;
        screen[0].z = ORDER_Z_MAX;
        screen[i - 1].z = ORDER_Z_MAX;
        screen[i].z = ORDER_Z_MAX;
        ClipPoly_DrawTri(&screen[0].x, &screen[i - 1].x, &screen[i].x, vtx[0].color, vtx[i - 1].color, vtx[i].color,
                         st[0], st[i - 1], st[i], 0, 0, layer, z, tex0);
    }
}
