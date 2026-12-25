#include "common.h"
#include "battle/battle_scene.h"
#include "battle/stage_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"

/* The last five lists of the ground's effects, and what a fighter close to the ground stirs up (stage_fx.c). */

#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define FRAMES 30.0f /* in a second */
#define SLOW_GROWTH 0.2f
#define TEX_CLOUD 11
#define TEX_RING 9

/* StageFxF.state, StageFxG.state */
#define FLASH_ENDS 0
#define FLASH_WAITS 1
#define FLASH_STARTS 2
#define FLASH_GROWS 3
#define FLASH_FADES 4

/* StageFxH.state */
#define DUST_WAITS 0
#define DUST_STARTS 1
#define DUST_FADES 2
#define DUST_ENDS 3

#define NODE_NUM 10

/* A limb of a fighter. */
typedef struct {
    s32 node;
    s32 to;        /* -1: only the one place */
    u8 isOnlyLong; /* nothing when it is short */
} StageFxLimb;

extern VuPoint D_00344BE0; /* 0, 0, 0, 1 */

f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void func_002088F0(s32 side, f32 *angles);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 StageFx_MakeLeanMtx(VuMtx out, VuPoint dir, VuPoint pos);
f32 StageFx_GetLength(VuPoint v); /* the length */
void StageFx_DrawSprite(VuPoint pos, EmitMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, f32 u0, f32 v0,
                        f32 u1, f32 v1, TexEntry *tex, u8 layer);
void StageFx_DrawTurned(VuPoint pos, EmitMtx turn, EmitMtx mtx, f32 size, f32 arg4, f32 arg5, f32 arg6, u8 r, u8 g,
                        u8 b, u8 a, TexEntry *tex, u8 layer, f32 u0, f32 v0, f32 u1, f32 v1);
void StageFx_DrawStanding(VuPoint pos, EmitMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, TexEntry *tex, u8 layer);
void StageFx_SortListE(void); /* sorts listE by its distance (guess) */

void StageFx_AddB(s32 side, VuPoint pos, VuPoint dir, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag, f32 size,
                  f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 follows, u8 tex, u8 layer, f32 fadeIn,
                  f32 time, f32 delay, f32 light);
void StageFx_AddC(s32 side, VuPoint pos, VuPoint dir, VuPoint up, f32 speed, f32 drag, f32 size, f32 sizeStep,
                  f32 sizeMax, f32 arg9, u8 arg10, u8 arg11, u8 arg12, f32 alpha, f32 rise, u8 follows, f32 fadeIn,
                  f32 time, f32 delay, u8 tex, u8 layer, f32 light);

void StageFx_UpdateE(StageFxE *part);
void StageFx_UpdateF(StageFxF *part);
void StageFx_UpdateG(StageFxG *part);
void StageFx_UpdateH(StageFxH *part);
void StageFx_UpdateI(StageFxI *part);

/* Lets a value of a part go to `to` in `time` seconds, 0: in one step. */
#define START_CHANGE(part, value, valueStep, valueTo, flag, to, time) \
    (part)->valueStep = (to) - (part)->value; \
    if ((time) != 0.0f) { \
        (part)->valueStep = ((to) - (part)->value) / ((time)*FRAMES); \
    } \
    (part)->valueTo = to; \
    (part)->flags |= flag;

/* The same with a value to start from. */
#define START_CHANGE_FROM(part, value, valueStep, valueTo, flag, from, to, time) \
    (part)->value = from; \
    (part)->valueStep = (time) != 0.0f ? ((to) - (from)) / ((time)*FRAMES) : (to) - (from); \
    (part)->valueTo = to; \
    (part)->flags |= flag;

#define RUN_CHANGE(part, value, valueStep, valueTo, flag) \
    if ((part)->flags & flag) { \
        (part)->value += (part)->valueStep; \
        if ((part)->valueStep > 0.0f) { \
            if ((part)->value > (part)->valueTo) { \
                (part)->value = (part)->valueTo; \
                (part)->flags &= ~flag; \
            } \
        } else { \
            if ((part)->value < (part)->valueTo) { \
                (part)->value = (part)->valueTo; \
                (part)->flags &= ~flag; \
            } \
        } \
    }

#define START_SIZE(part, to, time) START_CHANGE(part, size, sizeStep, sizeTo, STAGE_FX_GROWS, to, time)
#define START_ALPHA(part, to, time) START_CHANGE(part, alpha, alphaStep, alphaTo, STAGE_FX_FADES, to, time)
#define START_SIZE_FROM(part, from, to, time) \
    START_CHANGE_FROM(part, size, sizeStep, sizeTo, STAGE_FX_GROWS, from, to, time)
#define START_ALPHA_FROM(part, from, to, time) \
    START_CHANGE_FROM(part, alpha, alphaStep, alphaTo, STAGE_FX_FADES, from, to, time)
#define RUN_SIZE(part) RUN_CHANGE(part, size, sizeStep, sizeTo, STAGE_FX_GROWS)
#define RUN_ALPHA(part) RUN_CHANGE(part, alpha, alphaStep, alphaTo, STAGE_FX_FADES)

/* The stage's colour with the light of a part. */
#define SET_DRAW_COLOR(color, light, alpha, limit, alphaMax) \
    color[0] = gStageFx->color[0] * light; \
    color[1] = gStageFx->color[1] * light; \
    color[2] = gStageFx->color[2] * light; \
    color[3] = alpha * (gStageFx->color[3] * (1.0f / 128.0f)); \
    if (color[3] < 0.0f) { \
        color[3] = 0; \
    } \
    if (color[3] > limit) { \
        color[3] = alphaMax; \
    }

void StageFx_UpdateListE(void) {
    if (gStageFx->numE != 0 && !BtlScene_IsTimeStopped()) {
        StageFxE *part = gStageFx->listE;
        s32 i;

        for (i = 0; i < STAGE_FX_E_NUM; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateE(part);
            }
        }
    }
}

void StageFx_UpdateE(StageFxE *part) {
    s32 i;

    switch (part->state) {
        case STAGE_FX_WAITS:
            part->delay -= 1.0f;
            if (!(part->delay <= 0.0f)) {
                break;
            }
            part->delay = 0.0f;
            part->isShown = 1;
            part->state++;
        case STAGE_FX_RUNS:
            part->dir[0] += part->up[0] * part->speed;
            part->dir[1] += part->up[1] * part->speed;
            part->dir[2] += part->up[2] * part->speed;
            part->speed += part->speed * part->speedRate;
            if (part->size > part->sizeMax) {
                part->size += part->sizeStep * SLOW_GROWTH;
            } else {
                part->size += part->sizeStep;
            }
            part->angle += part->turn;
            Vec4_Add(part->color, part->color, part->colorStep);
            for (i = 0; i < 3; i++) {
                if (part->colorStep[i] > 0.0f) {
                    if (part->color[i] >= part->colorTo[i]) {
                        part->color[i] = part->colorTo[i];
                    }
                } else {
                    if (part->color[i] <= part->colorTo[i]) {
                        part->color[i] = part->colorTo[i];
                    }
                }
            }
            if (part->color[3] >= part->colorTo[3]) {
                part->color[3] = part->colorTo[3];
                part->colorStep[3] = -part->colorTo[3] / part->fadeTime;
            }
            part->dir[1] += part->rise;
            break;
    }
    if (part->isShown && part->color[3] <= 0.0f) {
        part->color[3] = 0.0f;
        part->isUsed = 0;
        part->isShown = 0;
        gStageFx->numE--;
    }
}

/* Each part a little nearer to the camera than its place. `alpha` is calculated, but not used. */
void StageFx_DrawListE(void) {
    f32 alpha = 0.0f;

    if (gStageFx->numE != 0) {
        EmitMtx mtx;
        VuMtx camera;
        VuPoint pos;
        VuVec offset;
        VuVec dir;
        StageFxE *part;
        s32 i;

        StageFx_SortListE();
        func_0029D920(mtx.m);
        Mtx_InverseRT(camera, (VuVec *)D_00387A34);
        part = gStageFx->listE;
        for (i = 0; i < STAGE_FX_E_NUM; i++, part++) {
            if (part->isUsed && part->isShown) {
                s32 tex;

                Mtx_MulVec4(offset, gStageFx->toView, part->dir);
                Vec4_Add(pos.f, part->pos, offset);
                Vec4_Sub(dir, camera[3], pos.f);
                Vec3_Normalize(dir, dir);
                Vec4_Scale(dir, dir, 3.0f);
                Vec4_Add(pos.f, pos.f, dir);
                if (part->unk8E != -1) {
                    tex = part->unk8D + part->unk8E;
                } else {
                    tex = part->unk8D;
                }
                alpha = part->color[3] * (gStageFx->color[3] * (1.0f / 128.0f));
                if (alpha < 0.0f) {
                    alpha = 0.0f;
                }
                StageFx_DrawSprite(pos, mtx, part->size, part->angle, part->color[0], part->color[1], part->color[2],
                                   part->color[3], 0.0f, 0.0f, 1.0f, 1.0f, &gStageFx->tex.entry[tex], part->unk8F);
            }
        }
        if (alpha < 0.0f) {
            alpha = 0.0f;
        }
    }
}

StageFxF *StageFx_AllocF(void) {
    StageFxF *part = gStageFx->listF;
    s32 i;

    for (i = 0; i < STAGE_FX_F_NUM; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxF));
            return part;
        }
        part++;
    }
    return NULL;
}

/* `angle`: the direction on the screen in degrees, 0: up or down. Times in seconds. */
void StageFx_AddF(VuPoint pos, VuPoint offset, f32 speed, f32 drag, f32 angle, f32 delay, u8 tex, u8 layer, f32 light) {
    StageFxF *part = StageFx_AllocF();

    if (part != NULL) {
        f32 turn;

        Vec4_Copy(part->pos, pos.f);
        Vec4_Copy(part->offset, offset.f);
        part->speed = speed;
        part->speedRate = drag != 0.0f ? 1.0f / drag : 0.0f;
        part->angle = 0.0f;
        part->turn = rand() % 2 ? -1.0f : 1.0f;
        part->rise = 0.5f;
        part->delay = delay * FRAMES;
        part->r = part->g = part->b = 128;
        part->tex = tex;
        part->layer = layer;
        part->state = FLASH_WAITS;
        part->isUsed = 1;
        part->flags = 0;
        part->isShown = 0;
        turn = Mathf_WrapAngle(angle / 180.0f * PI);
        part->dir[0] = Mathf_SinFast(turn);
        part->dir[1] = Mathf_CosFast(turn);
        part->dir[2] = 0.0f;
        part->dir[3] = 1.0f;
        part->light = light;
        gStageFx->numF++;
    }
}

void StageFx_UpdateListF(void) {
    if (gStageFx->numF != 0 && !BtlScene_IsTimeStopped()) {
        StageFxF *part = gStageFx->listF;
        s32 i;

        for (i = 0; i < STAGE_FX_F_NUM; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateF(part);
            }
        }
    }
}

void StageFx_UpdateF(StageFxF *part) {
    f32 time;

    switch (part->state) {
        case FLASH_ENDS:
            part->isUsed = 0;
            part->isShown = 0;
            gStageFx->numF--;
            break;
        case FLASH_WAITS:
            part->delay -= 1.0f;
            if (!(part->delay <= 0.0f)) {
                break;
            }
            part->delay = 0.0f;
            part->isShown = 1;
            part->state++;
        case FLASH_STARTS:
            part->alpha = 128.0f;
            START_SIZE_FROM(part, 0.0f, 80.0f, 0.15f)
            part->state++;
            break;
        case FLASH_GROWS:
            if (part->flags == 0) {
                time = RAND() * 2.0f + 1.5f;
                START_SIZE(part, 140.0f, time)
                START_ALPHA(part, 0.0f, time)
                part->state++;
            }
            break;
        case FLASH_FADES:
            if (part->flags == 0) {
                part->state = FLASH_ENDS;
            }
            break;
    }
    if (part->isShown) {
        part->offset[0] += part->dir[0] * part->speed;
        part->offset[1] += part->dir[1] * part->speed;
        part->offset[2] += part->dir[2] * part->speed;
        part->speed += part->speed * part->speedRate;
        part->offset[1] += part->rise;
        part->angle += part->turn;
        RUN_ALPHA(part)
        RUN_SIZE(part)
    }
}

void StageFx_DrawListF(void) {
    if (gStageFx->numF != 0) {
        EmitMtx mtx;
        VuMtx camera;
        VuPoint pos;
        VuVec dir;
        s32 color[4];
        StageFxF *part;
        s32 i;

        func_0029D920(mtx.m);
        Mtx_InverseRT(camera, (VuVec *)D_00387A34);
        part = gStageFx->listF;
        for (i = 0; i < STAGE_FX_F_NUM; i++, part++) {
            if (part->isUsed && part->isShown) {
                Mtx_MulVec4(pos.f, gStageFx->toView, part->offset);
                Vec4_Add(pos.f, part->pos, pos.f);
                Vec4_Sub(dir, camera[3], pos.f);
                Vec3_Normalize(dir, dir);
                Vec4_Scale(dir, dir, 20.0f);
                Vec4_Add(pos.f, pos.f, dir);
                SET_DRAW_COLOR(color, part->light, part->alpha, 255.0f, 255)
                StageFx_DrawSprite(pos, mtx, part->size, part->angle, color[0], color[1], color[2], color[3], 0.0f,
                                   0.0f, 1.0f, 1.0f, &gStageFx->tex.entry[part->tex], part->layer);
            }
        }
    }
}

StageFxG *StageFx_AllocG(void) {
    StageFxG *part = gStageFx->listG;
    s32 i;

    for (i = 0; i < STAGE_FX_G_NUM; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxG));
            return part;
        }
        part++;
    }
    return NULL;
}

void StageFx_AddG(VuPoint pos, VuPoint offset, f32 angle, f32 delay, u8 tex, u8 layer, f32 light) {
    StageFxG *part = StageFx_AllocG();

    if (part != NULL) {
        Vec4_Copy(part->pos, pos.f);
        Vec4_Copy(part->offset, offset.f);
        part->angle = angle;
        part->delay = delay * FRAMES;
        part->r = part->g = part->b = 128;
        part->tex = tex;
        part->layer = layer;
        part->state = FLASH_WAITS;
        part->isUsed = 1;
        part->flags = 0;
        part->isShown = 0;
        part->light = light;
        gStageFx->numG++;
    }
}

void StageFx_UpdateListG(void) {
    if (gStageFx->numG != 0 && !BtlScene_IsTimeStopped()) {
        StageFxG *part = gStageFx->listG;
        s32 i;

        for (i = 0; i < STAGE_FX_G_NUM; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateG(part);
            }
        }
    }
}

void StageFx_UpdateG(StageFxG *part) {
    switch (part->state) {
        case FLASH_ENDS:
            part->isUsed = 0;
            part->isShown = 0;
            gStageFx->numG--;
            break;
        case FLASH_WAITS:
            part->delay -= 1.0f;
            if (!(part->delay <= 0.0f)) {
                break;
            }
            part->delay = 0.0f;
            part->isShown = 1;
            part->state++;
        case FLASH_STARTS:
            part->alpha = 128.0f;
            START_SIZE_FROM(part, 0.0f, 120.0f, 0.15f)
            part->state++;
            break;
        case FLASH_GROWS:
            if (part->flags == 0) {
                START_SIZE(part, 150.0f, 0.3f)
                START_ALPHA(part, 0.0f, 0.3f)
                part->state++;
            }
            break;
        case FLASH_FADES:
            if (part->flags == 0) {
                part->state = FLASH_ENDS;
            }
            break;
    }
    if (part->isShown) {
        RUN_ALPHA(part)
        RUN_SIZE(part)
    }
}

/* The alpha is 0 or 255, nothing in between. */
void StageFx_DrawListG(void) {
    if (gStageFx->numG != 0) {
        EmitMtx mtx;
        VuPoint pos;
        s32 color[4];
        StageFxG *part;
        s32 i;

        func_0029D920(mtx.m);
        part = gStageFx->listG;
        for (i = 0; i < STAGE_FX_G_NUM; i++, part++) {
            if (part->isUsed && part->isShown) {
                Vec4_Add(pos.f, part->pos, part->offset);
                SET_DRAW_COLOR(color, part->light, part->alpha, 0.0f, 255)
                StageFx_DrawStanding(pos, mtx, part->size, part->angle, color[0], color[1], color[2], color[3],
                              &gStageFx->tex.entry[part->tex], part->layer);
            }
        }
    }
}

StageFxH *StageFx_AllocH(void) {
    StageFxH *part = gStageFx->listH;
    u32 i;

    for (i = 0; i < gStageFx->maxH; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxH));
            return part;
        }
        part++;
    }
    return NULL;
}

void StageFx_AddH(VuPoint pos, VuPoint uv, f32 speed, f32 drag, f32 size, f32 sizeTo, f32 time, f32 course,
                  f32 courseStep, f32 courseDrag, f32 angle, f32 turn, f32 rise, u8 r, u8 g, u8 b, u8 tex, u8 layer,
                  f32 delay, f32 light) {
    StageFxH *part = StageFx_AllocH();

    if (part != NULL) {
        Vec4_Copy(part->pos.f, pos.f);
        Vec4_Copy(part->uv.f, uv.f);
        part->speed = speed;
        part->speedRate = drag != 0.0f ? 1.0f / drag : 0.0f;
        part->course = course;
        part->courseStep = courseStep;
        part->courseRate = courseDrag != 0.0f ? 1.0f / courseDrag : 0.0f;
        part->angle = angle;
        part->turn = turn;
        part->rise = rise;
        part->delay = delay * FRAMES;
        part->r = r;
        part->g = g;
        part->b = b;
        part->tex = tex;
        part->layer = layer;
        part->isUsed = 1;
        part->state = DUST_WAITS;
        part->flags = 0;
        part->isShown = 0;
        part->size = size;
        START_SIZE(part, sizeTo, time)
        part->light = light;
        gStageFx->numH++;
    }
}

void StageFx_UpdateListH(void) {
    if (gStageFx->numH != 0 && !BtlScene_IsTimeStopped()) {
        StageFxH *part = gStageFx->listH;
        u32 i;

        for (i = 0; i < gStageFx->maxH; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateH(part);
            }
        }
    }
}

void StageFx_UpdateH(StageFxH *part) {
    switch (part->state) {
        case DUST_WAITS:
            part->delay -= 1.0f;
            if (!(part->delay <= 0.0f)) {
                break;
            }
            part->delay = 0.0f;
            part->isShown = 1;
            part->state++;
        case DUST_STARTS:
            START_ALPHA_FROM(part, 200.0f, 0.0f, RAND() * 0.5f + 0.5f)
            part->state++;
            break;
        case DUST_FADES:
            if (part->flags == 0) {
                part->state = DUST_ENDS;
            }
            break;
        case DUST_ENDS:
        default:
            part->isUsed = 0;
            part->isShown = 0;
            gStageFx->numH--;
            break;
    }
    if (part->isShown) {
        VuVec dir;
        f32 course = Mathf_WrapAngle(part->course / 180.0f * PI);

        dir[0] = Mathf_SinFast(course);
        dir[1] = 0.0f;
        dir[2] = Mathf_CosFast(course);
        dir[3] = 1.0f;
        part->course += part->courseStep;
        part->courseStep += part->courseStep * part->courseRate;
        part->pos.f[0] += dir[0] * part->speed;
        part->pos.f[1] += dir[1] * part->speed;
        part->pos.f[2] += dir[2] * part->speed;
        part->speed += part->speed * part->speedRate;
        part->angle += part->turn;
        part->pos.f[1] += part->rise;
        RUN_ALPHA(part)
        RUN_SIZE(part)
    }
}

void StageFx_DrawListH(void) {
    if (gStageFx->numH != 0) {
        EmitMtx mtx;
        s32 color[4];
        StageFxH *part;
        u32 i;

        func_0029D920(mtx.m);
        part = gStageFx->listH;
        for (i = 0; i < gStageFx->maxH; i++, part++) {
            if (part->isUsed && part->isShown) {
                SET_DRAW_COLOR(color, part->light, part->alpha, 255.0f, 255)
                StageFx_DrawSprite(part->pos, mtx, part->size, part->angle, color[0], color[1], color[2], color[3],
                                   part->uv.f[0], part->uv.f[1], part->uv.f[2], part->uv.f[3],
                                   &gStageFx->tex.entry[part->tex], part->layer);
            }
        }
    }
}

StageFxI *StageFx_AllocI(void) {
    StageFxI *part = gStageFx->listI;
    u32 i;

    for (i = 0; i < gStageFx->maxI; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxI));
            return part;
        }
        part++;
    }
    return NULL;
}

void StageFx_AddI(VuPoint pos, VuPoint arg1, VuPoint up, f32 tilt, f32 size, f32 sizeStep, f32 sizeStepDrag, f32 alpha,
                  f32 time, f32 arg8, f32 arg9, u8 r, u8 g, u8 b, u8 tex, u8 layer, f32 delay, f32 light) {
    StageFxI *part = StageFx_AllocI();

    if (part != NULL) {
        Vec4_Copy(part->pos.f, pos.f);
        Vec4_Copy(part->unk10, arg1.f);
        Vec4_Copy(part->up, up.f);
        part->tilt = tilt;
        part->size = size;
        part->sizeStep = sizeStep;
        if (sizeStepDrag != 0.0f) {
            part->sizeStepRate = 1.0f / sizeStepDrag;
        } else {
            part->sizeStepRate = 0.0f;
        }
        part->unk4C = arg8;
        part->unk50 = arg9;
        part->delay = delay * FRAMES;
        part->r = r;
        part->g = g;
        part->b = b;
        part->tex = tex;
        part->layer = layer;
        part->isUsed = 1;
        part->state = STAGE_FX_WAITS;
        part->flags = 0;
        part->isShown = 0;
        part->alpha = alpha;
        START_ALPHA(part, 0.0f, time)
        part->light = light;
        gStageFx->numI++;
    }
}

void StageFx_UpdateListI(void) {
    if (gStageFx->numI != 0 && !BtlScene_IsTimeStopped()) {
        StageFxI *part = gStageFx->listI;
        u32 i;

        for (i = 0; i < gStageFx->maxI; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateI(part);
            }
        }
    }
}

void StageFx_UpdateI(StageFxI *part) {
    switch (part->state) {
        case STAGE_FX_WAITS:
            part->delay -= 1.0f;
            if (!(part->delay <= 0.0f)) {
                break;
            }
            part->delay = 0.0f;
            part->isShown = 1;
            part->state++;
        case STAGE_FX_RUNS:
            part->state++;
            break;
    }
    if (part->isShown) {
        part->size += part->sizeStep;
        part->sizeStep += part->sizeStep * part->sizeStepRate;
        if (part->sizeStep < 0.4f) {
            part->sizeStep = 0.4f;
        }
        part->unk50 += 0.005f;
        RUN_ALPHA(part)
        if (part->alpha <= 0.0f) {
            part->alpha = 0.0f;
            part->isUsed = 0;
            part->isShown = 0;
            gStageFx->numI--;
        }
    }
}

/* With two pictures on the screen the rings vanish near the camera. */
void StageFx_DrawListI(void) {
    EmitMtx turn;
    EmitMtx mtx;
    VuMtx camera;
    VuPoint dir;
    VuVec down;
    f32 rate = 1.0f;

    Vec4_Set(down, 0.0f, -1.0f, 0.0f, 1.0f);
    if (gStageFx->numI != 0) {
        StageFxI *part;
        u32 i;

        func_0029D920(mtx.m);
        Mtx_InverseRT(camera, (VuVec *)D_00387A34);
        part = gStageFx->listI;
        for (i = 0; i < gStageFx->maxI; i++, part++) {
            if (part->isUsed && part->isShown) {
                VuVec diff;
                s32 color[4];

                if (!BtlScene_IsWholeScreen()) {
                    f32 dist;

                    sceVu0SubVector(diff, part->pos.f, camera[3]);
                    dist = sqrtf(diff[0] * diff[0] + diff[1] * diff[1] + diff[2] * diff[2]);
                    rate = (dist - 80.0f) / 70.0f;
                    if (dist > 150.0f) {
                        rate = 1.0f;
                    }
                    if (dist < 80.0f) {
                        rate = 0.0f;
                    }
                }
                Vec3_Lerp(dir.f, down, part->up, part->tilt);
                StageFx_MakeLeanMtx(turn.m, dir, D_00344BE0);
                SET_DRAW_COLOR(color, part->light, part->alpha, 128.0f, 128)
                StageFx_DrawTurned(part->pos, turn, mtx, part->size, part->unk4C, 0.0f, part->unk50, color[0], color[1],
                              color[2], color[3] * rate, &gStageFx->tex.entry[part->tex], part->layer, 0.0f, 0.0f, 1.0f,
                              1.0f);
            }
        }
    }
}

#define ABS(x) ((x) < 0.0f ? -(x) : (x))
#define SIDE_SCALE(side) (Side_GetHeight(side) * 0.05f)

/* A ring and a cloud that a fighter throws behind, `angle` and `angle2` in degrees. */
void StageFx_AddWake(s32 side, f32 angle, f32 angle2, f32 light) {
    VuPoint pos;
    VuPoint dir;
    VuPoint up;
    VuVec across;
    VuVec along;
    VuPoint colorFrom;
    VuPoint colorTo;
    VuVec down;
    VuVec right;
    VuVec angles;
    f32 yaw;
    f32 rate;
    f32 rate2;
    f32 speed;
    f32 size;
    f32 sizeStep;
    f32 sizeMax;
    f32 time;
    f32 rise;
    f32 roll;
    f32 turn;

    Vec4_Set(down, 0.0f, -1.0f, 0.0f, 1.0f);
    yaw = RAND() * 0.3f - 0.15f;
    func_002088F0(side, angles);
    dir.f[0] = -Mathf_SinFast(angles[1] + yaw);
    dir.f[1] = 0.0f;
    dir.f[2] = -Mathf_CosFast(angles[1] + yaw);
    dir.f[3] = 1.0f;
    Vec3_Cross(right, dir.f, down);
    Vec3_Normalize(right, right);
    rate = angle != 0.0f ? angle / 90.0f : 0.0f;
    rate2 = angle2 != 0.0f ? angle2 / 90.0f : 0.0f;
    Vec4_Scale(across, right, rate < 0.0f ? -1.0f : 1.0f);
    Vec4_Scale(along, dir.f, rate2 < 0.0f ? -1.0f : 1.0f);
    Vec3_Lerp(across, across, down, ABS(rate));
    Vec3_Lerp(along, along, down, ABS(rate2));
    Vec4_Add(up.f, across, along);
    Vec3_Normalize(up.f, up.f);

    speed = RAND() * 2.0f + 1.5f;
    size = RAND() + 1.0f;
    sizeStep = RAND() * 1.5f + 1.5f;
    sizeMax = RAND() * 5.0f + 9.0f;
    time = RAND() * 0.3f + 0.4f;
    rise = -0.05f;
    speed *= SIDE_SCALE(side);
    size *= SIDE_SCALE(side);
    sizeStep *= SIDE_SCALE(side);
    sizeMax *= SIDE_SCALE(side);
    rise *= SIDE_SCALE(side);
    Vec4_Set(pos.f, 0.0f, 0.0f, 0.0f, 1.0f);
    pos.f[0] -= dir.f[0] * 6.0f * SIDE_SCALE(side);
    pos.f[1] -= 0.0f;
    pos.f[2] -= dir.f[2] * 6.0f * SIDE_SCALE(side);
    pos.f[3] = 1.0f;
    StageFx_AddC(side, pos, dir, up, speed, -10.0f, size, sizeStep, sizeMax, 0.0f, 128, 128, 128, 96 - rand() % 32, rise,
                 1, 0.2f, time, 0.0f, TEX_RING, 0, light);

    speed = RAND() * 2.0f + 1.5f;
    size = RAND() + 1.0f;
    sizeStep = RAND() + 0.5f;
    sizeMax = RAND() * 5.0f + 11.0f;
    time = RAND() * 0.25f + 0.5f;
    rise = -0.08f;
    speed *= SIDE_SCALE(side);
    size *= SIDE_SCALE(side);
    sizeStep *= SIDE_SCALE(side);
    sizeMax *= SIDE_SCALE(side);
    rise *= SIDE_SCALE(side);
    Vec4_Set(pos.f, 0.0f, 0.0f, 0.0f, 1.0f);
    pos.f[0] -= dir.f[0] * 6.0f * SIDE_SCALE(side);
    pos.f[1] -= 3.0f * SIDE_SCALE(side);
    pos.f[2] -= dir.f[2] * 6.0f * SIDE_SCALE(side);
    pos.f[3] = 1.0f;
    Vec4_Set(colorFrom.f, 128.0f, 128.0f, 128.0f, 0.0f);
    Vec4_Set(colorTo.f, 128.0f, 128.0f, 128.0f, 96 - rand() % 32);
    roll = RAND() * 360.0f;
    turn = rand() % 2 ? 1.5f : -1.5f;
    StageFx_AddB(side, pos, dir, colorFrom, colorTo, speed, -10.0f, size, sizeStep, sizeMax, roll, turn, rise, 1,
                 TEX_CLOUD, 0, 0.2f, time, 0.0f, light);
}

/* Clouds along the limbs of a fighter. */
void StageFx_AddLimbDust(s32 side, f32 light) {
    StageFxLimb limb[NODE_NUM] = {
        { 3, -1, 0 },  { 11, 8, 0 },  { 15, 12, 0 }, { 21, -1, 0 }, { 35, -1, 0 },
        { 18, 21, 1 }, { 32, 35, 1 }, { 8, 18, 1 },  { 12, 32, 1 }, { 48, -1, 0 },
    };
    VuPoint pos;
    VuPoint down;
    VuVec from;
    VuVec step;
    VuPoint to;
    VuPoint colorFrom;
    VuPoint colorTo;
    s32 i;
    s32 j;
    s32 num;
    f32 dist = Side_GetHeight(side) * 0.25f;

    if (dist < 6.0f) {
        dist = 6.0f;
    }
    Vec4_Set(down.f, 0.0f, -1.0f, 0.0f, 1.0f);
    for (i = 0; i < NODE_NUM; i++) {
        Side_GetNodePos(side, pos.f, limb[i].node);
        Vec4_Copy(from, pos.f);
        if (limb[i].to >= 0) {
            f32 len;

            Side_GetNodePos(side, to.f, limb[i].to);
            Vec4_Sub(to.f, to.f, pos.f);
            len = StageFx_GetLength(to);
            if (len > dist) {
                num = len / dist + 1.0f;
                Vec3_Scale(step, to.f, 1.0f / num);
            } else {
                Vec4_Set(step, 0.0f, 0.0f, 0.0f, 1.0f);
                num = 1;
                if (limb[i].isOnlyLong) {
                    num = 0;
                }
            }
        } else {
            Vec4_Set(step, 0.0f, 0.0f, 0.0f, 1.0f);
            num = 1;
        }
        for (j = 0; j < num; j++) {
            f32 speed = RAND() * 1.5f + 2.0f;
            f32 size = RAND() * 1.5f + dist;
            f32 sizeStep = RAND() + 1.5f;
            f32 time = RAND() * 0.3f + 0.8f;
            f32 angle;
            f32 turn;

            pos.f[0] = from[0] + j * step[0];
            pos.f[1] = from[1] + j * step[1];
            pos.f[2] = from[2] + j * step[2];
            pos.f[1] += 6.0f;
            Vec4_Set(colorFrom.f, 128.0f, 128.0f, 128.0f, 0.0f);
            Vec4_Set(colorTo.f, 128.0f, 128.0f, 128.0f, 128 - rand() % 32);
            angle = RAND() * 360.0f;
            turn = rand() % 2 ? 2.0f : -2.0f;
            StageFx_AddB(0, pos, down, colorFrom, colorTo, speed, -3.0f, size, sizeStep, size * 4.0f, angle, turn,
                         -0.02f, 0, TEX_CLOUD, 0, 0.0f, time, 0.0f, light);
        }
    }
}
