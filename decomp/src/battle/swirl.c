#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/swirl.h"
#include "gfx/poly.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* A band whose points turn around an axis and move along it, or fly in a bend. */

#define SWIRL_POINT_MAX 350
#define SWIRL_TASK_MAX 150
#define SWIRL_POINT_MIN 3
#define SWIRL_ALPHA_MAX 255.0f
#define SWIRL_TEX_NUM 2
#define SWIRL_BEND_MIN 0.9f
#define FRAMES 30.0f /* in a second */

/* SwirlDesc.flags */
#define SWIRL_GOES_AROUND 0x1
#define SWIRL_GOES_TO 0x2
#define SWIRL_KEEPS_COLOR 0x10
#define SWIRL_MAY_KEEP_COLOR 0x20
#define SWIRL_SAME_SPEED 0x80
#define SWIRL_EVEN_SPEED 0x100
#define SWIRL_SAME_WIDTH 0x400
#define SWIRL_EVEN_WIDTH 0x800
#define SWIRL_SAME_RADIUS 0x2000
#define SWIRL_EVEN_RADIUS 0x4000
#define SWIRL_SAME_TURN 0x10000
#define SWIRL_EVEN_TURN 0x20000
#define SWIRL_TURNS_BACK 0x80000
#define SWIRL_MAY_TURN_BACK 0x100000
#define SWIRL_NO_GLOW 0x200000

/* SwirlWork.flags */
#define SWIRL_READY 0x1
#define SWIRL_ENDS 0x4
#define SWIRL_FADES 0x8
#define SWIRL_OVER 0x10
#define SWIRL_ONE_VIEW 0x20
#define SWIRL_ONE_COLOR 0x40
#define SWIRL_GLOWS 0x100 /* where the band bends */

typedef struct SwirlPoint {
    VuVec pos;
    f32 dist; /* 0x10: to the last place */
    u16 isUsed;
    struct SwirlPoint *next;
    struct SwirlPoint *prev;
} SwirlPoint; /* 0x20 */

typedef struct {
    SwirlPoint point[SWIRL_POINT_MAX];
    s32 cur; /* 0x2BC0 */
    EftGroup *group;
    EmitTexSet tex;
    void *file; /* 0x2CD0 */
} __attribute__((aligned(16))) SwirlMain; /* 0x2CE0 */

typedef struct {
    SwirlDesc *desc;
    VuMtx mtx; /* 0x10 */
    VuVec color; /* 0x50 */
    VuVec colorStep;
    VuVec offset; /* 0x70: from the axis and along it */
    VuVec pos;
    VuVec dir; /* 0x90 */
    VuVec flyDir;
    VuVec target; /* 0xB0 */
    f32 delay; /* 0xC0 */
    f32 scale;
    f32 speed;
    f32 speedStep[2];
    f32 fadeInStep; /* 0xD4 */
    f32 fadeOutStep;
    f32 turnSign;
    f32 angle; /* 0xE0 */
    f32 turn;
    f32 turnStep[2];
    f32 radius; /* 0xF0 */
    f32 radiusStep[2];
    f32 width;
    f32 widthStep[2]; /* 0x100 */
    f32 age;
    f32 life;
    s32 numMax; /* 0x110 */
    s32 num;
    s32 texIdx[SWIRL_TEX_NUM];
    s32 side; /* 0x120 */
    u16 flags;
    u8 kind;
    EmitTexSet *tex;
    TexEntry entry[SWIRL_TEX_NUM][2]; /* 0x130 */
    u64 tex0[SWIRL_TEX_NUM]; /* 0x170 */
    SwirlPoint *first; /* 0x180 */
    SwirlPoint *last;
} SwirlWork; /* 0x190 */

void func_001F3FD8(EmitTexSet *tex, void *file);
void func_0029E038(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */

void SwirlMain_Init(EftTask *task, void *param);
void SwirlMain_Update(EftTask *task);
void SwirlMain_Draw(EftTask *task);
void SwirlMain_Reset(EftTask *task);
void SwirlMain_Term(EftTask *task);
void Swirl_Init(EftTask *task, void *arg);
void Swirl_Update(EftTask *task);
void Swirl_Draw(EftTask *task);
void Swirl_Reset(EftTask *task);
void Swirl_Term(EftTask *task);
s32 Swirl_AddPoints(SwirlWork *work);
void Swirl_Step(SwirlWork *work);
void Swirl_MoveAround(SwirlWork *work, u8 half);
void Swirl_MoveTo(SwirlWork *work, u8 half);
void Swirl_DrawBand(SwirlWork *work);
SwirlPoint *SwirlPoint_New(void);
void SwirlPoint_Add(SwirlPoint **first, SwirlPoint **last, SwirlPoint *point);
void SwirlPoint_Remove(SwirlPoint **first, SwirlPoint **last, SwirlPoint *point);
void Swirl_SendTex(SwirlWork *work);
void Swirl_UseTex(SwirlWork *work, EmitTexSet *tex, s32 image, s32 clut);
void Swirl_TurnTo(f32 *out, f32 *pos, f32 *dir, EmitVec target, f32 speed, f32 turnMax);
void Swirl_DrawGlow(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 scale, f32 u0, f32 v0,
                    f32 u1, f32 v1, f32 angle, s32 layer, u8 isFront, u64 tex0);

EftClass gSwirlMainClass = {
    SwirlMain_Update, SwirlMain_Init, SwirlMain_Term, NULL, SwirlMain_Reset, SwirlMain_Draw,
};
EftClass gSwirlClass = {
    Swirl_Update, Swirl_Init, Swirl_Term, NULL, Swirl_Reset, Swirl_Draw,
};

SwirlMain *gSwirl = NULL;

void SwirlMain_Init(EftTask *task, void *param) {
    gSwirl = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SwirlMain));
    memset(gSwirl, 0, sizeof(SwirlMain));
    gSwirl->file = BtlScene_GetCommonEntry(0x26);
    func_001F3FD8(&gSwirl->tex, gSwirl->file);
    gSwirl->group = func_001F3048(task, SWIRL_TASK_MAX, sizeof(SwirlWork));
}

void SwirlMain_Update(EftTask *task) {
    gSwirl->tex.isSent = 0;
}

void SwirlMain_Draw(EftTask *task) {
}

void SwirlMain_Reset(EftTask *task) {
    memset(gSwirl->point, 0, sizeof(gSwirl->point));
    gSwirl->cur = 0;
}

void SwirlMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSwirl);
    gSwirl = NULL;
}

#define RAND_OF(value, i) Rand_FloatRange(value[i], value[i] + value##Range[i])
#define RAND_ONE(value) Rand_FloatRange(value, value + value##Range)

void Swirl_Init(EftTask *task, void *arg) {
    SwirlParam *param = arg;
    SwirlWork *work = task->work;
    SwirlDesc *desc = param->desc;
    EmitColor *color = param->color;
    f32 to[2] = { 0.0f };
    VuVec colorTo;
    f32 timeA;
    f32 timeB;
    f32 alpha;
    s32 i;

    memset(work, 0, sizeof(SwirlWork));
    work->desc = param->desc;
    work->side = param->side;
    work->kind = param->kind;
    work->life = RAND_ONE(desc->life) * FRAMES;
    timeA = work->life * desc->middle;
    timeB = work->life * (1.0f - desc->middle);
    work->angle = RAND_ONE(desc->angle) * TWO_PI;

    work->turn = RAND_OF(desc->turn, 0) * TWO_PI;
    to[0] = RAND_OF(desc->turn, 1) * TWO_PI;
    to[1] = RAND_OF(desc->turn, 2) * TWO_PI;
    if (desc->flags & SWIRL_EVEN_TURN) {
        to[0] = (to[1] + work->turn) * 0.5f;
    }
    work->turnStep[0] = (to[0] - work->turn) / timeA;
    work->turnStep[1] = (to[1] - to[0]) / timeB;

    work->radius = RAND_OF(desc->radius, 0);
    to[0] = RAND_OF(desc->radius, 1);
    to[1] = RAND_OF(desc->radius, 2);
    if (desc->flags & SWIRL_EVEN_RADIUS) {
        to[0] = (to[1] + work->radius) * 0.5f;
    }
    work->radiusStep[0] = (to[0] - work->radius) / timeA;
    work->radiusStep[1] = (to[1] - to[0]) / timeB;

    work->speed = RAND_OF(desc->speed, 0);
    to[0] = RAND_OF(desc->speed, 1);
    to[1] = RAND_OF(desc->speed, 2);
    if (desc->flags & SWIRL_EVEN_SPEED) {
        to[0] = (to[1] + work->speed) * 0.5f;
    }
    work->speedStep[0] = (to[0] - work->speed) / timeA;
    work->speedStep[1] = (to[1] - to[0]) / timeB;

    work->width = RAND_OF(desc->width, 0) * 0.5f;
    to[0] = RAND_OF(desc->width, 1) * 0.5f;
    to[1] = RAND_OF(desc->width, 2) * 0.5f;
    if (desc->flags & SWIRL_EVEN_WIDTH) {
        to[0] = (to[1] + work->width) * 0.5f;
    }
    work->widthStep[0] = (to[0] - work->width) / timeA;
    work->widthStep[1] = (to[1] - to[0]) / timeB;

    work->tex = param->tex;
    work->texIdx[0] = param->texIdx;
    work->texIdx[1] = param->texIdx + 1;
    if (work->tex->num < 2) {
        work->texIdx[1] = param->texIdx;
    }
    for (i = 0; i < work->tex->num; i++) {
        Swirl_UseTex(work, param->tex, work->texIdx[i], work->texIdx[i]);
    }

    work->color[0] = RAND_OF(color->from, 0);
    work->color[1] = RAND_OF(color->from, 1);
    work->color[2] = RAND_OF(color->from, 2);
    work->color[3] = 0.0f;
    colorTo[0] = RAND_OF(color->to, 0);
    colorTo[1] = RAND_OF(color->to, 1);
    colorTo[2] = RAND_OF(color->to, 2);
    colorTo[3] = 0.0f;
    Vec4_Clamp(work->color, work->color, 0.0f, SWIRL_ALPHA_MAX);
    Vec4_Clamp(colorTo, colorTo, 0.0f, SWIRL_ALPHA_MAX);
    Vec3_Sub(work->colorStep, colorTo, work->color);
    Vec3_Div(work->colorStep, work->colorStep, work->life);
    Vec3_Scale(work->colorStep, work->colorStep, 1.0f);
    alpha = RAND_OF(color->from, 3);
    if (alpha > SWIRL_ALPHA_MAX) {
        alpha = SWIRL_ALPHA_MAX;
    }
    work->fadeInStep = alpha / (work->life * desc->fadeInTo);
    work->fadeOutStep = -alpha / (work->life * (1.0f - desc->fadeOutFrom));

    work->scale = param->scale;
    work->target[0] = 0.0f;
    work->target[1] = 0.0f;
    work->target[2] = RAND_ONE(desc->dist);
    work->target[3] = 1.0f;
    work->numMax = Rand_IntRange(desc->num, desc->num + desc->numRange);
    if (work->numMax < SWIRL_POINT_MIN) {
        work->numMax = SWIRL_POINT_MIN;
    }
    work->delay = RAND_ONE(desc->delay) * FRAMES;
    Vec4_Copy(work->dir, &param->dir.x);
    Vec4_Copy(work->pos, &param->pos.x);
    work->offset[0] = cosf(Mathf_WrapAngle(work->angle)) * work->radius;
    work->offset[1] = sinf(Mathf_WrapAngle(work->angle)) * work->radius;
    work->offset[3] = 1.0f;
    Vec3_Normalize(work->flyDir, work->offset);
    work->turnSign = 1.0f;
    if (desc->flags & SWIRL_TURNS_BACK) {
        work->turnSign = -1.0f;
    }
    if (desc->flags & SWIRL_MAY_TURN_BACK) {
        if (!(rand() & 1)) {
            work->turnSign = -1.0f;
        }
    }
    work->first = NULL;
    work->last = NULL;
    work->flags |= SWIRL_READY | SWIRL_GLOWS;
    if (desc->flags & SWIRL_NO_GLOW) {
        work->flags &= ~SWIRL_GLOWS;
    }
    if (desc->flags & SWIRL_KEEPS_COLOR) {
        work->flags |= SWIRL_ONE_COLOR;
    }
    if (desc->flags & SWIRL_MAY_KEEP_COLOR) {
        if (!(rand() & 1)) {
            work->flags |= SWIRL_ONE_COLOR;
        }
    }
}

void Swirl_Update(EftTask *task) {
    SwirlWork *work = task->work;

    if (!BtlScene_IsEffectStopped(work->side, work->kind)) {
        switch (task->state) {
        case 0:
            if (work->delay >= 0.0f) {
                work->delay -= 1.0f;
            } else if (Swirl_AddPoints(work)) {
                task->state++;
            } else {
                work->flags |= SWIRL_OVER;
            }
            break;
        case 1:
            if (work->flags & SWIRL_ENDS) {
                task->state = 2;
            }
            break;
        case 2:
            work->flags |= SWIRL_OVER;
            break;
        }
        if (task->state != 0 && !(work->flags & SWIRL_OVER)) {
            Swirl_Step(work);
        }
    }
    Swirl_SendTex(work);
    if (work->flags & SWIRL_OVER) {
        do {
            func_001F3638(task);
        } while (0);
    }
}

void Swirl_Draw(EftTask *task) {
    SwirlWork *work = task->work;

    if (!BtlScene_IsEffectHidden(work->side, work->kind)) {
        Swirl_DrawBand(work);
    }
}

void Swirl_Reset(EftTask *task) {
    func_001F3638(task);
}

void Swirl_Term(EftTask *task) {
    SwirlWork *work = task->work;
    SwirlPoint *point;

    for (point = work->first; point != NULL; point = point->next) {
        point->isUsed = 0;
        SwirlPoint_Remove(&work->first, &work->last, point);
    }
}

s32 Swirl_AddPoints(SwirlWork *work) {
    s32 i;

    for (i = 0; i < work->numMax; i++) {
        SwirlPoint *point = SwirlPoint_New();

        if (point == NULL) {
            return 0;
        }
        Vec3_Scale(point->pos, work->offset, work->scale);
        point->isUsed = 1;
        point->next = NULL;
        point->prev = NULL;
        SwirlPoint_Add(&work->first, &work->last, point);
        work->num++;
    }
    return 1;
}

/* Every point takes the place of the one before it. */
#ifdef NON_MATCHING
/* Differs: the original keeps `half` in $s3 (here $s0), so other registers follow; $f0 and $f1 of the first division swapped. */
void Swirl_Step(SwirlWork *work) {
    VuVec last;
    SwirlDesc *desc = work->desc;
    VuVec cur;
    VuVec diff;
    SwirlPoint *point;
    u8 half = 0;
    f32 rate;
    f32 pitch;
    f32 yaw;

    memset(last, 0, sizeof(last));
    memset(cur, 0, sizeof(cur));
    memset(diff, 0, sizeof(diff));
    rate = work->age / work->life;
    if (rate >= desc->middle && rate < 1.0f) {
        half = 1;
    }
    if (desc->flags & SWIRL_GOES_AROUND) {
        Swirl_MoveAround(work, half);
    }
    if (desc->flags & SWIRL_GOES_TO) {
        Swirl_MoveTo(work, half);
    }
    Vec3_Scale(cur, work->offset, work->scale);
    Mtx_StoreIdentity(work->mtx);
    pitch = Mathf_WrapAngle(func_0030D610(-work->dir[1]));
    yaw = Mathf_WrapAngle(atan2f(work->dir[0], work->dir[2]));
    Mtx_RotateX(work->mtx, work->mtx, pitch);
    Mtx_RotateY(work->mtx, work->mtx, yaw);
    Mtx_Translate(work->mtx, work->mtx, work->pos);
    if (!(work->flags & SWIRL_ONE_COLOR)) {
        Vec3_Add(work->color, work->color, work->colorStep);
    }
    if (rate < desc->fadeInTo) {
        work->color[3] += work->fadeInStep;
    }
    if (work->flags & SWIRL_FADES) {
        work->color[3] += work->fadeOutStep;
        if (work->color[3] <= 0.0f) {
            work->color[3] = 0.0f;
            work->flags |= SWIRL_ENDS;
        }
    } else if (rate >= desc->fadeOutFrom && rate < 1.0f) {
        work->color[3] += work->fadeOutStep;
    }
    Vec4_Clamp(work->color, work->color, 0.0f, SWIRL_ALPHA_MAX);
    for (point = work->first; point != NULL; point = point->next) {
        Vec4_Copy(last, point->pos);
        Vec4_Copy(point->pos, cur);
        Vec4_Copy(cur, last);
        Vec3_Sub(diff, point->pos, last);
        point->dist = sqrtf(Vec3_Dot(diff, diff));
    }
    work->age += 1.0f;
    if (work->age >= work->life) {
        work->flags |= SWIRL_ENDS;
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/swirl", Swirl_Step);
#endif

void Swirl_MoveAround(SwirlWork *work, u8 half) {
    SwirlDesc *desc = work->desc;

    if (!(desc->flags & SWIRL_SAME_TURN)) {
        work->turn += work->turnStep[half];
    }
    if (!(desc->flags & SWIRL_SAME_RADIUS)) {
        work->radius += work->radiusStep[half];
    }
    if (!(desc->flags & SWIRL_SAME_WIDTH)) {
        work->width += work->widthStep[half];
    }
    if (!(desc->flags & SWIRL_SAME_SPEED)) {
        work->speed += work->speedStep[half];
    }
    work->angle += work->turnSign * work->turn;
    work->offset[0] = cosf(Mathf_WrapAngle(work->angle)) * work->radius;
    work->offset[1] = sinf(Mathf_WrapAngle(work->angle)) * work->radius;
    work->offset[2] += work->speed;
    work->offset[3] = 1.0f;
}

void Swirl_MoveTo(SwirlWork *work, u8 half) {
    SwirlDesc *desc = work->desc;

    if (!(desc->flags & SWIRL_SAME_SPEED)) {
        work->speed += work->speedStep[half];
    }
    Swirl_TurnTo(work->flyDir, work->offset, work->flyDir, *(EmitVec *)work->target, work->speed, 0.5f);
    Vec3_ScaleAdd(work->offset, work->flyDir, work->speed, work->offset);
}

#ifdef NON_MATCHING
/* Differs: only where the start values are set between the calls of memset at the top. */
void Swirl_DrawBand(SwirlWork *work) {
    IVec4 screen[4];
    IVec4 rgba;
    VuVec along;
    VuVec toEye;
    VuVec side;
    VuVec lastSide;
    VuVec pos[4];
    VuVec last[2];
    VuVec from;
    VuVec to = { 0.0f };
    VuVec eye = { 0.0f };
    f32 glowSize = 0.0f;
    VuVec half = { 0.0f };
    VuVec mid = { 0.0f };
    VuVec st[4] = {
        { 1.0f, 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 1.0f, 0.0f },
    };
    s32 idx = 0;
    s32 isFirst = 1;
    u8 isFront = 0;
    PolyVtx poly = { { { 0.0f } } };
    f32 u[2] = { 1.0f, 0.0f };
    SwirlPoint *point;
    SwirlPoint *next;
    s32 isGap;
    f32 uStep;
    f32 size;
    s32 z;
    s32 i;

    if (work->flags & SWIRL_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    uStep = -1.0f / work->num;
    u[1] = u[0] + uStep;
    Vec4_ToInt(rgba, work->color);
    size = work->width * 18.0f * work->scale;
    Vec4_Copy(eye, D_00387A34->pos);
    for (point = work->first; point != NULL; point = point->next) {
        next = point->next;
        rgba[3] = work->color[3] * sinf((f32)idx / (f32)work->numMax * PI);
        if (next != NULL) {
            isGap = 0;
            Mtx_MulVec4(from, work->mtx, point->pos);
            Mtx_MulVec4(to, work->mtx, next->pos);
            Vec4_Sub(along, to, from);
            Vec4_Sub(toEye, from, eye);
            Vec3_Cross(side, toEye, along);
            Vec3_Normalize(side, side);
            Vec3_Scale(half, side, work->width * work->scale);
            if (isFirst) {
                Vec3_Add(pos[0], from, half);
                Vec3_Sub(pos[1], from, half);
                pos[0][3] = pos[1][3] = 1.0f;
                isFirst = 0;
            } else {
                if (Vec3_Dot(side, lastSide) < 0.0f) {
                    Vec3_Scale(side, side, -1.0f);
                    Vec3_Scale(half, half, -1.0f);
                }
                if ((work->flags & SWIRL_GLOWS) && Vec3_Dot(side, lastSide) < SWIRL_BEND_MIN) {
                    if (point->dist > 0.0f) {
                        glowSize = size;
                        mid[0] = (from[0] + to[0]) * 0.5f;
                        mid[1] = (from[1] + to[1]) * 0.5f;
                        mid[2] = (from[2] + to[2]) * 0.5f;
                        mid[3] = 1.0f;
                        Swirl_DrawGlow(rgba[0], rgba[1], rgba[2], rgba[3], from[0], from[1], from[2], glowSize, glowSize, 0x1000,
                                       0.0f, 0.0f, 1.0f, 1.0f, 0.0f, work->desc->layer, isFront,
                                       work->tex->entry[work->texIdx[1]].tex0);
                        Swirl_DrawGlow(rgba[0], rgba[1], rgba[2], rgba[3], mid[0], mid[1], mid[2], glowSize, glowSize, 0x1000,
                                       0.0f, 0.0f, 1.0f, 1.0f, 0.0f, work->desc->layer, isFront,
                                       work->tex->entry[work->texIdx[1]].tex0);
                        Swirl_DrawGlow(rgba[0], rgba[1], rgba[2], rgba[3], to[0], to[1], to[2], glowSize, glowSize, 0x1000,
                                       0.0f, 0.0f, 1.0f, 1.0f, 0.0f, work->desc->layer, isFront,
                                       work->tex->entry[work->texIdx[1]].tex0);
                    }
                    isGap = 1;
                }
                Vec4_Copy(pos[0], last[0]);
                Vec4_Copy(pos[1], last[1]);
            }
            Vec3_Add(pos[2], to, half);
            Vec3_Sub(pos[3], to, half);
            pos[2][3] = pos[3][3] = 1.0f;
            Vec4_Copy(last[0], pos[2]);
            Vec4_Copy(last[1], pos[3]);
            Vec4_Copy(lastSide, side);
            if (!isGap) {
                Vu0Cur_ProjectPoints(screen[0], pos, 4, 1);
                z = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
                st[1][0] = st[0][0] = u[0];
                st[3][0] = st[2][0] = u[1];
                for (i = 0; i < 2; i++) {
                    Vec4_Copy(poly.pos[0], pos[i]);
                    Vec4_Copy(poly.pos[1], pos[i + 1]);
                    Vec4_Copy(poly.pos[2], pos[i + 2]);
                    Vec4_Copy(poly.st[0], st[i]);
                    Vec4_Copy(poly.st[1], st[i + 1]);
                    Vec4_Copy(poly.st[2], st[i + 2]);
                    Vec4_Copy(poly.color[0], work->color);
                    Vec4_Copy(poly.color[1], work->color);
                    Vec4_Copy(poly.color[2], work->color);
                    if (!isFront) {
                        PolyVtx_Draw(&poly, D_00387A34->toScreen, work->desc->layer, 0, 0, 0,
                                     work->tex0[work->texIdx[0]], z);
                    } else {
                        PolyVtx_DrawFixedZ(&poly, D_00387A34->toScreen, &work->tex->entry[work->texIdx[0]],
                                           work->desc->layer, ORDER_Z_MAX);
                    }
                }
            }
        }
        u[0] += uStep;
        u[1] += uStep;
        if (idx >= work->num - 2) {
            u[1] = 0.0f;
        }
        idx++;
    }
}
#else
__asm__(".section .lit4\n"
        ".globl D_003856C8\nD_003856C8: .word 0x40490FDA\n"
        ".globl D_003856CC\nD_003856CC: .word 0x3F666666\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/swirl", Swirl_DrawBand);
const VuVec D_0036F260[4] = {
    { 1.0f, 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 1.0f, 0.0f },
};
f32 D_00387900[2] __attribute__((aligned(8))) = { 1.0f, 0.0f };
#endif

SwirlPoint *SwirlPoint_New(void) {
    s32 i;
    s32 idx = gSwirl->cur;

    for (i = 0; i < SWIRL_POINT_MAX; i++) {
        SwirlPoint *point = &gSwirl->point[idx];

        if (!point->isUsed) {
            gSwirl->cur = idx + 1;
            if (gSwirl->cur >= SWIRL_POINT_MAX) {
                gSwirl->cur = 0;
            }
            return point;
        }
        idx++;
        if (idx >= SWIRL_POINT_MAX) {
            idx = 0;
        }
    }
    return NULL;
}

void SwirlPoint_Add(SwirlPoint **first, SwirlPoint **last, SwirlPoint *point) {
    if (*first == NULL) {
        *first = point;
        *last = point;
    } else {
        point->prev = *last;
        (*last)->next = point;
        *last = point;
    }
}

void SwirlPoint_Remove(SwirlPoint **first, SwirlPoint **last, SwirlPoint *point) {
    SwirlPoint *next = NULL;
    SwirlPoint *prev = NULL;

    if (*first == NULL) {
        return;
    }
    if (point->prev == NULL) {
        if (point->next == NULL) {
            *first = NULL;
            *last = NULL;
        } else {
            *first = point->next;
            (*first)->prev = NULL;
        }
    } else if (point->next == NULL) {
        *last = point->prev;
        (*last)->next = NULL;
    } else {
        next = point->next;
        prev = point->prev;
        next->prev = prev;
        prev->next = next;
    }
}

/* The first swirl of a picture sends it, the others take the place from the set. */
void Swirl_SendTex(SwirlWork *work) {
    s32 i;

    for (i = 0; i < work->tex->num; i++) {
        s32 mask = 1 << i;

        if (!(work->tex->isSent & mask)) {
            work->tex0[i] = func_001F3918(&work->entry[i][0], 1, 0);
            work->tex0[i] |= (u64)func_001F39D8(&work->entry[i][1]) << 37;
            work->tex->entry[i].tex0 = work->tex0[i];
            work->tex->isSent |= mask;
        } else {
            work->tex0[i] = work->tex->entry[i].tex0;
        }
    }
}

void Swirl_UseTex(SwirlWork *work, EmitTexSet *tex, s32 image, s32 clut) {
    memcpy(&work->entry[image][0], &tex->entry[image], sizeof(TexEntry));
    memcpy(&work->entry[image][1], &tex->entry[clut], sizeof(TexEntry));
}

/* Turns a direction so far to the target that it gets there in a bend. */
void Swirl_TurnTo(f32 *out, f32 *pos, f32 *dir, EmitVec target, f32 speed, f32 turnMax) {
    VuVec turned;
    VuVec front;
    VuVec diff;
    VuVec axis;
    f32 steps;
    f32 dot;

    Vec3_Sub(diff, &target.x, pos);
    steps = sqrtf(Vec3_Dot(diff, diff)) / speed;
    Vec3_Normalize(diff, diff);
    Vec3_Normalize(front, dir);
    dot = Vec3_Dot(diff, front);
    if (dot < 0.0f) {
        Vec4_Copy(turned, front);
    } else {
        f32 angle;
        f32 turn;

        if (dot > 1.0f) {
            dot = 1.0f;
        }
        angle = acosf(dot);
        if (steps > 2.0f) {
            angle /= steps * 0.5f;
        }
        turn = turnMax;
        if (!(turn < angle)) {
            turn = angle;
        }
        Vec3_Cross(axis, front, diff);
        Vec3_Normalize(axis, axis);
        func_0029E038(turned, front, axis, turn);
        Vec3_Normalize(turned, turned);
    }
    Vec4_Copy(out, turned);
}

/* A picture that faces the camera. The unit of `scale` is 1 / 4096, that of the sizes 1 / 16. */
void Swirl_DrawGlow(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 scale, f32 u0, f32 v0,
                    f32 u1, f32 v1, f32 angle, s32 layer, u8 isFront, u64 tex0) {
    IVec4 screen[4];
    EmitCorner pos[4];
    VuVec center;
    VuVec dir;
    VuMtx mtx;
    PacketSprite *packet;
    f32 w;
    f32 h;
    s32 i;

    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }
    w = ((width * scale) >> 12) * 0.0625f;
    h = ((height * scale) >> 12) * 0.0625f;
    Vec4_Set(center, x, y, z, 1.0f);
    Vec4_Sub(dir, D_00387A34->pos, center);
    Vec3_Normalize(dir, dir);
    Mtx_MakeFromDirDown(mtx, dir, angle);
    Vec4_Set(&pos[0].x, -w, -h, 0.0f, 1.0f);
    Vec4_Set(&pos[1].x, w, -h, 0.0f, 1.0f);
    Vec4_Set(&pos[2].x, -w, h, 0.0f, 1.0f);
    Vec4_Set(&pos[3].x, w, h, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(&pos[i].x, mtx, &pos[i].x);
        Vec3_Add(&pos[i].x, &pos[i].x, center);
        pos[i].w = 1.0f;
    }
    Mtx_ProjectPoints(screen[0], D_00387A34->toScreen, (VuVec *)pos, 4, 1);
    if (ClipPoly_IsOffScreen(screen[0]) || ClipPoly_IsOffScreen(screen[1]) || ClipPoly_IsOffScreen(screen[2]) ||
        ClipPoly_IsOffScreen(screen[3])) {
        return;
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = 0xC400000000008001;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->tex0 = tex0;
    packet->vtx[0].s = u0;
    packet->vtx[0].t = v0;
    packet->vtx[1].s = u1;
    packet->vtx[1].t = v0;
    packet->vtx[2].s = u0;
    packet->vtx[2].t = v1;
    packet->vtx[3].s = u1;
    packet->vtx[3].t = v1;
    packet->vtx[0].x = screen[0][0];
    packet->vtx[0].y = screen[0][1];
    packet->vtx[0].z = screen[0][2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = screen[1][0];
    packet->vtx[1].y = screen[1][1];
    packet->vtx[1].z = screen[1][2];
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = screen[2][0];
    packet->vtx[2].y = screen[2][1];
    packet->vtx[2].z = screen[2][2];
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = screen[3][0];
    packet->vtx[3].y = screen[3][1];
    packet->vtx[3].z = screen[3][2];
    packet->vtx[3].f = 0xFF;
    if (isFront) {
        screen[0][2] = ORDER_Z_MAX;
    }
    Packet_Add(packet, screen[0][2] >> 8, layer);
}

EftTask *Swirl_Create(SwirlParam *param) {
    SwirlParam copy = *param;

    if (gSwirl == NULL) {
        return NULL;
    }
    return func_001F3398(gSwirl->group, &gSwirlClass, &copy);
}

static __inline__ u16 Swirl_HasFlag(SwirlWork *work, u16 flag) {
    return work->flags & flag;
}

void Swirl_End(EftTask *task) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        work->flags |= SWIRL_ENDS;
    }
}

void Swirl_Fade(EftTask *task) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        work->flags |= SWIRL_FADES;
    }
}

void Swirl_SetPos(EftTask *task, EmitVec pos) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        Vec4_Copy(work->pos, &pos.x);
    }
}

/* The same as Swirl_SetPos. */
void Swirl_JumpTo(EftTask *task, EmitVec pos) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        Vec4_Copy(work->pos, &pos.x);
    }
}

void Swirl_SetScale(EftTask *task, f32 scale) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        work->scale = scale;
    }
}

/* Shows it only where the fighter is in view. */
void Swirl_SetOneView(EftTask *task) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        work->flags |= SWIRL_ONE_VIEW;
    }
}

void Swirl_SetTex(EftTask *task, EmitTexSet *tex, s32 texIdx) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        work->tex = tex;
        work->texIdx[0] = texIdx;
        if (tex->num < 2) {
            work->texIdx[1] = texIdx;
        } else {
            work->texIdx[1] = texIdx + 1;
        }
    }
}

void Swirl_SetDir(EftTask *task, EmitVec dir) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        Vec4_Copy(work->dir, &dir.x);
    }
}

s32 Swirl_IsReady(EftTask *task) {
    SwirlWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swirl_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!Swirl_HasFlag(work, SWIRL_READY)) {
        return 0;
    }
    if (work->flags & SWIRL_OVER) {
        return 0;
    }
    return 1;
}

void Swirl_SetGlow(EftTask *task, u8 isOn) {
    SwirlWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Swirl_Update) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (Swirl_HasFlag(work, SWIRL_READY)) {
        if (isOn) {
            work->flags |= SWIRL_GLOWS;
        } else {
            work->flags &= ~SWIRL_GLOWS;
        }
    }
}
