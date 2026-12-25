#include "common.h"
#include "battle/battle_scene.h"
#include "battle/stage_fx.h"
#include "battle/stg_break.h"
#include "sys/lib.h"
#include "sys/math3d.h"

/* The first five lists of the ground's effects: coloured dust, clouds, rings and stones (stage_fx.c). */

#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define FRAMES 30.0f /* in a second */
#define COLOR_NUM 7
#define TEX_NO_COLOR 11
#define SLOW_GROWTH 0.2f

s32 Side_IsInHitScene(s32 side);
f32 Side_GetLightRate(s32 side);
void Side_GetShakenPos(s32 side, f32 *pos);
void Prim_DrawFacing(s32 r, s32 g, s32 b, s32 a, f32 x, f32 y, f32 z, s32 width, s32 height, f32 u0, f32 v0, f32 u1,
                   f32 v1, s32 arg13, u32 scale, s32 arg15, f32 angle, s32 layer, TexEntry *tex);
s32 StageFx_AddFork(s32 side, f32 scale);
void StageFx_AddWake(s32 side, f32 angle, f32 dist, f32 scale);
void StageFx_AddLimbDust(s32 side, f32 scale);
f32 StageFx_GetLength(VuPoint v); /* the length */
s32 StageFx_MakeUpMtx(VuMtx out, VuPoint up);
/* In stage_hit.c `tex` stands behind the four floats, but the two lists here match only like this. */
void StageFx_DrawSprite(VuPoint pos, EmitMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, TexEntry *tex, f32 u0,
                        f32 v0, f32 u1, f32 v1, u8 layer);
void StageFx_DrawTurned(VuPoint pos, EmitMtx turn, EmitMtx mtx, f32 size, f32 arg4, f32 arg5, f32 arg6, u8 r, u8 g,
                        u8 b, u8 a, TexEntry *tex, u8 layer, f32 u0, f32 v0, f32 u1, f32 v1);

StageFxA *StageFx_AllocA(void);
void StageFx_AddTrail(VuPoint pos, s32 alpha, s32 delay, s32 colorIdx, f32 size, f32 time, f32 light);
void StageFx_RunSide2(StageFxSide *side);
void StageFx_RunSide3(StageFxSide *side);
void StageFx_AddB(s32 side, VuPoint pos, VuPoint dir, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag, f32 size,
                  f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 follows, u8 tex, u8 layer, f32 fadeIn,
                  f32 time, f32 delay, f32 light);
void StageFx_UpdateB(StageFxB *part);
void StageFx_UpdateC(StageFxC *part);
void StageFx_UpdateD(StageFxD *part);

/* The colours that the coloured dust goes to, and those it starts with. */
VuVec gStageFxColorTo[COLOR_NUM] = {
    { 70.0f, 100.0f, 128.0f, 0.0f }, { 105.0f, 80.0f, 128.0f, 0.0f }, { 128.0f, 128.0f, 66.0f, 0.0f },
    { 128.0f, 75.0f, 69.0f, 0.0f },  { 94.0f, 128.0f, 88.0f, 0.0f },  { 119.0f, 128.0f, 116.0f, 0.0f },
    { 128.0f, 75.0f, 91.0f, 0.0f },
};
VuVec gStageFxColorFrom[COLOR_NUM] = {
    { 30.0f, 80.0f, 128.0f, 128.0f }, { 110.0f, 60.0f, 128.0f, 128.0f }, { 128.0f, 83.0f, 39.0f, 128.0f },
    { 128.0f, 13.0f, 21.0f, 128.0f }, { 34.0f, 128.0f, 61.0f, 128.0f },  { 37.0f, 110.0f, 105.0f, 128.0f },
    { 128.0f, 30.0f, 100.0f, 128.0f },
};

void StageFx_UpdateListA(void) {
    s32 i;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    for (i = 0; i < STAGE_FX_A_NUM; i++) {
        StageFxA *part = &gStageFx->listA[i];

        if (!part->isUsed) {
            continue;
        }
        if (--part->delay > 0) {
            continue;
        }
        part->delay = 0;
        if (part->kind == STAGE_FX_A_THROWN) {
            if ((s32)part->color[3] < 64) {
                part->leavesTrail = 1;
            }
        }
        part->pos.f[0] += part->move[0];
        part->pos.f[1] += part->move[1];
        part->pos.f[2] += part->move[2];
        if (part->drag != 0.0f) {
            part->move[0] -= part->move[0] / part->drag;
            part->move[1] -= part->move[1] / part->drag;
            part->move[2] -= part->move[2] / part->drag;
        }
        part->move[1] += part->accel;
        part->size += part->sizeStep;
        if (part->size > part->sizeMax) {
            part->size = part->sizeMax;
        }
        if (part->size < 0.0f) {
            part->size = 0.0f;
        }
        part->angle += part->turn;
        if (part->angle >= 360.0f) {
            part->angle = 0.0f;
        }
        if (part->angle <= 0.0f) {
            part->angle = 360.0f;
        }
        part->rate -= part->rateStep;
        if (part->rate < 0.0f) {
            part->rate = 0.0f;
        }
        Vec4_Lerp(part->color, part->colorFrom, part->colorTo, part->rate);
        if (part->rate <= 0.0f) {
            part->isUsed = 0;
            gStageFx->numA--;
        }
        part->age += 1.0f;
    }
}

#define LIGHT(value, light) ((u8)(u32)((u8)(u32)(value) * (light)))

void StageFx_DrawListA(void) {
    StageFxA *part;
    s32 i;

    if (Side_IsInHitScene(0) || Side_IsInHitScene(1) || StgBreak_IsRunning()) {
        return;
    }
    part = gStageFx->listA;
    for (i = 0; i < STAGE_FX_A_NUM; i++, part++) {
        if (part->isUsed == 1 && part->delay <= 0 && part->size > 0.0f) {
            f32 alpha = part->color[3] * (gStageFx->color[3] * (1.0f / 128.0f));
            f32 angle;

            if (alpha < 0.0f) {
                alpha = 0.0f;
            }
            if (alpha >= 255.0f) {
                alpha = 255.0f;
            }
            angle = Mathf_WrapAngle(part->angle / 180.0f * PI);
            Prim_DrawFacing(LIGHT(gStageFx->color[0], part->light), LIGHT(gStageFx->color[1], part->light),
                          LIGHT(gStageFx->color[2], part->light), (u8)(u32)alpha, part->pos.f[0], part->pos.f[1],
                          part->pos.f[2], 64, 64, 0.0078215f, 0.0078215f, 0.9921875f, 0.9921875f, 0, part->size * 4096.0f, 0, angle, part->layer,
                          &gStageFx->tex.entry[part->tex]);
        }
    }
}

/* Any direction, in even steps of the two angles. */
#define SET_ANY_DIR(out) \
    { \
        f32 angle; \
        f32 around; \
        angle = rand() % 360 / 180.0f * PI; \
        around = Mathf_SinFast(angle); \
        (out)[2] = Mathf_CosFast(angle); \
        angle = rand() % 360 / 180.0f * PI; \
        (out)[0] = Mathf_CosFast(angle) * around; \
        (out)[1] = Mathf_SinFast(angle) * around; \
    }

#define SET_COLORS(part, idx, from, to) \
    part->colorIdx = idx; \
    if (idx < 0) { \
        part->layer = 0; \
        part->tex = TEX_NO_COLOR; \
        Vec4_Copy(part->colorFrom, from); \
        Vec4_Copy(part->color, from); \
        Vec4_Copy(part->colorTo, to); \
    } else { \
        part->layer = 1; \
        part->tex = part->colorIdx + 1; \
        Vec4_Copy(part->colorFrom, gStageFxColorFrom[part->colorIdx]); \
        Vec4_Copy(part->color, gStageFxColorFrom[part->colorIdx]); \
        Vec4_Copy(part->colorTo, gStageFxColorTo[part->colorIdx]); \
    }

/* Dust that flies off in any direction. */
void StageFx_AddA(VuPoint pos, s32 delay, f32 speed, f32 size, f32 sizeStep, f32 sizeMax, f32 angle,
                  f32 turn, f32 accel, f32 drag, s32 alpha, f32 time, f32 light, s32 colorIdx) {
    VuVec from = { 128.0f, 128.0f, 128.0f, alpha };
    VuVec to = { 128.0f, 128.0f, 128.0f, 0.0f };
    StageFxA *part = StageFx_AllocA();

    if (part != NULL) {
        part->pos.f[0] = pos.f[0];
        part->pos.f[1] = pos.f[1];
        part->pos.f[2] = pos.f[2];
        part->speed = speed;
        SET_ANY_DIR(part->move)
        part->move[0] *= part->speed;
        part->move[1] *= part->speed;
        part->move[2] *= part->speed;
        part->drag = drag;
        part->size = size;
        part->sizeStep = sizeStep;
        part->sizeMax = sizeMax;
        part->angle = angle;
        part->turn = turn;
        part->accel = accel;
        part->rate = 1.0f;
        part->rateStep = 1.0f / (time * FRAMES);
        SET_COLORS(part, colorIdx, from, to)
        part->age = 0.0f;
        part->delay = delay;
        part->kind = STAGE_FX_A_PLAIN;
        part->leavesTrail = 0;
        part->isUsed = 1;
        part->light = light;
        gStageFx->numA++;
    }
}

/* The same, but it starts at some distance and leaves a trail. */
void StageFx_AddThrownA(VuPoint pos, s32 delay, f32 speed, f32 size, f32 sizeStep, f32 sizeMax, f32 angle,
                        f32 turn, f32 accel, f32 drag, s32 alpha, f32 dist, f32 time, f32 light, s32 colorIdx) {
    VuVec from;
    VuVec to;
    StageFxA *part;

    Vec4_Set(from, 128.0f, 128.0f, 128.0f, alpha);
    Vec4_Set(to, 128.0f, 128.0f, 128.0f, 0.0f);
    part = StageFx_AllocA();
    if (part != NULL) {
        part->speed = speed;
        SET_ANY_DIR(part->move)
        part->pos.f[0] = pos.f[0] + part->move[0] * dist;
        part->pos.f[1] = pos.f[1] + part->move[1] * dist;
        part->pos.f[2] = pos.f[2] + part->move[2] * dist;
        part->move[0] *= part->speed;
        part->move[1] *= part->speed;
        part->move[2] *= part->speed;
        part->drag = drag;
        part->size = size;
        part->sizeStep = sizeStep;
        part->sizeMax = sizeMax;
        part->angle = angle;
        part->turn = turn;
        part->accel = accel;
        part->rate = 1.0f;
        part->rateStep = 1.0f / (time * FRAMES);
        SET_COLORS(part, colorIdx, from, to)
        part->age = 0.0f;
        part->delay = delay;
        part->kind = STAGE_FX_A_THROWN;
        part->leavesTrail = 0;
        part->isUsed = 1;
        part->light = light;
        gStageFx->numA++;
    }
}

/* What such a part leaves: it stays where it is and turns slowly. */
void StageFx_AddTrail(VuPoint pos, s32 alpha, s32 delay, s32 colorIdx, f32 size, f32 time, f32 light) {
    VuVec from;
    VuVec to;
    StageFxA *part;

    Vec4_Set(from, 128.0f, 128.0f, 128.0f, alpha);
    Vec4_Set(to, 128.0f, 128.0f, 128.0f, 0.0f);
    part = StageFx_AllocA();
    if (part != NULL) {
        part->pos.f[0] = pos.f[0];
        part->pos.f[1] = pos.f[1];
        part->pos.f[2] = pos.f[2];
        part->move[0] = part->move[1] = part->move[2] = part->speed = 0.0f;
        part->drag = 0.0f;
        part->size = size + 0.1f;
        part->sizeStep = 0.0f;
        part->sizeMax = 3.0f;
        part->angle = RAND() * 360.0f;
        part->turn = RAND() > 0.5f ? 0.5f : -0.5f;
        part->accel = 0.0f;
        part->rate = 1.0f;
        part->rateStep = 1.0f / (time * FRAMES);
        SET_COLORS(part, colorIdx, from, to)
        part->age = 0.0f;
        part->delay = delay;
        part->kind = STAGE_FX_A_TRAIL;
        part->leavesTrail = 0;
        part->isUsed = 1;
        part->light = light;
        gStageFx->numA++;
    }
}

/* One that grows quickly in half a second. */
void StageFx_AddFlash(VuPoint pos, s32 delay, s32 colorIdx, s32 alpha, f32 light) {
    VuVec from;
    VuVec to;
    StageFxA *part;

    Vec4_Set(from, 128.0f, 128.0f, 128.0f, alpha);
    Vec4_Set(to, 128.0f, 128.0f, 128.0f, 0.0f);
    part = StageFx_AllocA();
    if (part != NULL) {
        part->pos.f[0] = pos.f[0];
        part->pos.f[1] = pos.f[1];
        part->pos.f[2] = pos.f[2];
        part->move[0] = part->move[1] = part->move[2] = part->speed = 0.0f;
        part->drag = 0.0f;
        part->size = 0.1f;
        part->sizeStep = 0.5f;
        part->sizeMax = 8.0f;
        part->angle = RAND() * 360.0f;
        part->turn = RAND() > 0.5f ? 0.5f : -0.5f;
        part->accel = 0.0f;
        part->rate = 1.0f;
        part->rateStep = 1.0f / (0.5f * FRAMES);
        SET_COLORS(part, colorIdx, from, to)
        part->age = 0.0f;
        part->delay = delay;
        part->kind = STAGE_FX_A_FLASH;
        part->leavesTrail = 0;
        part->isUsed = 1;
        part->light = light;
        gStageFx->numA++;
    }
}

/* Dust behind the thrown parts and the stones. */
void StageFx_LeaveTrails(void) {
    StageFxA *part = gStageFx->listA;
    StageFxD *stone;
    s32 i;

    if (gStageFx->numA != 0) {
        for (i = 0; i < STAGE_FX_A_NUM; i++, part++) {
            if (part->isUsed && part->leavesTrail) {
                f32 all = part->sizeMax / 0.3f;
                f32 now = part->age * (all * 0.2f);
                f32 high = 96.0f;
                s32 alpha = high - high * (part->age * 8.0f) / high;
                f32 size;

                part->leavesTrail = 0;
                all *= 2.0f;
                size = all - all * now / all;
                if (all < now) {
                    size = 0.1f;
                }
                if (alpha > 0) {
                    StageFx_AddTrail(part->pos, alpha, 0, part->colorIdx, size, 0.8f, part->light);
                }
            }
        }
    }
    stone = gStageFx->listD;
    if (gStageFx->numD != 0) {
        for (i = 0; i < STAGE_FX_D_NUM; i++, stone++) {
            if (stone->isUsed && stone->leavesDust) {
                VuPoint from;
                VuPoint to;
                f32 angle;
                f32 turn;

                stone->leavesDust = 0;
                Vec4_Set(from.f, stone->r, stone->g, stone->b, 0.0f);
                Vec4_Set(to.f, stone->r, stone->g, stone->b, stone->alpha);
                angle = RAND() * 360.0f;
                turn = stone->turn * (rand() % 2) != 0.0f ? 1.0f : -1.0f;
                StageFx_AddB(0, stone->pos, stone->move, from, to, 0.0f, 0.0f, stone->size * 1.5f,
                             stone->sizeStep * -2.5f, stone->size * (5.0f - stone->frame * 0.1f), angle,
                             turn, 0.0f, 0, stone->tex, stone->layer, 0.0f, stone->life / FRAMES,
                             0.0f, stone->light);
            }
        }
    }
}

/* What the fighters do to the ground. */
void StageFx_UpdateSides(void) {
    s32 i;
    s32 j;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    for (i = 0; i < 2; i++) {
        switch (gStageFx->side[i].state) {
            case 2:
                StageFx_RunSide2(&gStageFx->side[i]);
                break;
            case 3:
                StageFx_RunSide3(&gStageFx->side[i]);
                break;
        }
        for (j = 0; j < 1; j++) {
            if (gStageFx->side[i].mask & (1 << j)) {
                gStageFx->side[i].timer[j] -= 1.0f;
                if (gStageFx->side[i].timer[j] <= 0.0f) {
                    switch (j) {
                        case 0:
                            StageFx_AddFork(gStageFx->side[i].idx, Side_GetLightRate(gStageFx->side[i].idx));
                            gStageFx->side[i].mask &= ~1;
                            break;
                    }
                }
            }
        }
    }
}

void StageFx_RunSide2(StageFxSide *side) {
    u32 step = 6;

    if (side->frame % step == 0) {
        f32 dist = 80.0f;
        f32 scale = Side_GetLightRate(side->idx);

        StageFx_AddWake(side->idx, 45.0f, dist, scale);
        StageFx_AddWake(side->idx, -45.0f, dist, scale);
    }
    side->frame++;
}

void StageFx_RunSide3(StageFxSide *side) {
    if (side->frame % 4 == 0) {
        StageFx_AddLimbDust(side->idx, Side_GetLightRate(side->idx));
    }
    side->frame++;
}

StageFxB *StageFx_AllocB(void) {
    StageFxB *part = gStageFx->listB;
    u32 i;

    for (i = 0; i < gStageFx->maxB; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxB));
            return part;
        }
        part++;
    }
    return NULL;
}

/* Times in seconds. */
void StageFx_AddB(s32 side, VuPoint pos, VuPoint dir, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag, f32 size,
                  f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 follows, u8 tex, u8 layer, f32 fadeIn,
                  f32 time, f32 delay, f32 light) {
    StageFxB *part = StageFx_AllocB();

    if (part != NULL) {
        f32 r;
        f32 g;
        f32 b;

        part->side = side;
        Vec4_Copy(part->pos, pos.f);
        Vec4_Copy(part->dir, dir.f);
        part->color[0] = colorFrom.f[0];
        part->color[1] = colorFrom.f[1];
        part->color[2] = colorFrom.f[2];
        part->color[3] = fadeIn != 0.0f ? colorFrom.f[3] : colorTo.f[3];
        Vec4_Copy(part->colorTo, colorTo.f);
        r = colorTo.f[0] - colorFrom.f[0];
        g = colorTo.f[1] - colorFrom.f[1];
        b = colorTo.f[2] - colorFrom.f[2];
        part->colorStep[0] = r != 0.0f ? r / (time * FRAMES) : 0.0f;
        part->colorStep[1] = g != 0.0f ? g / (time * FRAMES) : 0.0f;
        part->colorStep[2] = b != 0.0f ? b / (time * FRAMES) : 0.0f;
        part->colorStep[3] = fadeIn != 0.0f ? colorTo.f[3] / (fadeIn * FRAMES) : -colorTo.f[3] / (time * FRAMES);
        part->speed = speed;
        part->speedRate = drag != 0.0f ? 1.0f / drag : 0.0f;
        part->size = size;
        part->sizeStep = sizeStep;
        part->sizeMax = sizeMax;
        part->angle = angle;
        part->turn = turn;
        part->rise = rise;
        part->fadeTime = fadeIn != 0.0f ? (time - fadeIn) * FRAMES : time * FRAMES;
        part->delay = delay * FRAMES;
        part->follows = follows;
        part->tex = tex;
        part->layer = layer;
        part->isUsed = 1;
        part->state = STAGE_FX_WAITS;
        part->isShown = 0;
        part->light = light;
        gStageFx->numB++;
    }
}

void StageFx_UpdateListB(void) {
    if (gStageFx->numB != 0 && !BtlScene_IsTimeStopped()) {
        StageFxB *part = gStageFx->listB;
        u32 i;

        for (i = 0; i < gStageFx->maxB; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateB(part);
            }
        }
    }
}

void StageFx_UpdateB(StageFxB *part) {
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
            part->pos[0] += part->dir[0] * part->speed;
            part->pos[1] += part->dir[1] * part->speed;
            part->pos[2] += part->dir[2] * part->speed;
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
            part->pos[1] += part->rise;
            break;
    }
    if (part->isShown && part->color[3] <= 0.0f) {
        part->color[3] = 0.0f;
        part->isUsed = 0;
        part->isShown = 0;
        gStageFx->numB--;
    }
}

/* The stage's colour with the light of a part. */
#define SET_DRAW_COLOR(color, light, alpha, alphaMax) \
    color[0] = gStageFx->color[0] * light; \
    color[1] = gStageFx->color[1] * light; \
    color[2] = gStageFx->color[2] * light; \
    color[3] = alpha * (gStageFx->color[3] * (1.0f / 128.0f)); \
    if (color[3] < 0.0f) { \
        color[3] = 0; \
    } \
    if (color[3] > alphaMax) { \
        color[3] = alphaMax; \
    }

void StageFx_DrawListB(void) {
    if (gStageFx->numB != 0) {
        EmitMtx mtx;
        VuPoint pos;
        s32 color[4];
        StageFxB *part;
        u32 i;

        Mtx24_Get(mtx.m);
        part = gStageFx->listB;
        for (i = 0; i < gStageFx->maxB; i++, part++) {
            if (part->isUsed && part->isShown) {
                switch (part->follows) {
                    case 0:
                        Vec4_Copy(pos.f, part->pos);
                        break;
                    case 1:
                        Side_GetShakenPos(part->side, pos.f);
                        Vec4_Add(pos.f, pos.f, part->pos);
                        break;
                }
                SET_DRAW_COLOR(color, part->light, part->color[3], 128.0f)
                StageFx_DrawSprite(pos, mtx, part->size, part->angle, color[0], color[1], color[2], color[3],
                              &gStageFx->tex.entry[part->tex], 0.0f, 0.0f, 1.0f, 1.0f, part->layer);
            }
        }
    }
}

StageFxC *StageFx_AllocC(void) {
    StageFxC *part = gStageFx->listC;
    s32 i;

    for (i = 0; i < STAGE_FX_C_NUM; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxC));
            return part;
        }
        part++;
    }
    return NULL;
}

void StageFx_AddC(s32 side, VuPoint pos, VuPoint dir, VuPoint up, f32 speed, f32 drag, f32 size, f32 sizeStep,
                  f32 sizeMax, f32 arg9, u8 arg10, u8 arg11, u8 arg12, f32 alpha, f32 rise, u8 follows, f32 fadeIn,
                  f32 time, f32 delay, u8 tex, u8 layer, f32 light) {
    StageFxC *part = StageFx_AllocC();

    if (part != NULL) {
        part->side = side;
        Vec4_Copy(part->pos, pos.f);
        Vec4_Copy(part->dir, dir.f);
        Vec4_Copy(part->up.f, up.f);
        part->speed = speed;
        part->speedRate = drag != 0.0f ? 1.0f / drag : 0.0f;
        part->size = size;
        part->sizeStep = sizeStep;
        part->sizeMax = sizeMax;
        part->unk54 = arg9;
        part->alphaMax = alpha;
        part->alpha = fadeIn == 0.0f ? alpha : 0.0f;
        part->alphaStep = fadeIn != 0.0f ? alpha / (fadeIn * FRAMES) : -alpha / (time * FRAMES);
        part->rise = rise;
        part->fadeTime = fadeIn != 0.0f ? (time - fadeIn) * FRAMES : time * FRAMES;
        part->delay = delay * FRAMES;
        part->unk74 = arg10;
        part->unk75 = arg11;
        part->unk76 = arg12;
        part->follows = follows;
        part->tex = tex;
        part->layer = layer;
        part->isUsed = 1;
        part->state = STAGE_FX_WAITS;
        part->isShown = 0;
        part->light = light;
        gStageFx->numC++;
    }
}

void StageFx_UpdateListC(void) {
    if (gStageFx->numC != 0 && !BtlScene_IsTimeStopped()) {
        StageFxC *part = gStageFx->listC;
        s32 i;

        for (i = 0; i < STAGE_FX_C_NUM; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateC(part);
            }
        }
    }
}

void StageFx_UpdateC(StageFxC *part) {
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
            part->pos[0] += part->dir[0] * part->speed;
            part->pos[1] += part->dir[1] * part->speed;
            part->pos[2] += part->dir[2] * part->speed;
            part->speed += part->speed * part->speedRate;
            if (part->size > part->sizeMax) {
                part->size += part->sizeStep * SLOW_GROWTH;
            } else {
                part->size += part->sizeStep;
            }
            part->alpha += part->alphaStep;
            part->pos[1] += part->rise;
            if (part->alpha >= part->alphaMax) {
                part->alpha = part->alphaMax;
                part->alphaStep = -part->alphaMax / part->fadeTime;
            }
            break;
    }
    if (part->isShown && part->alpha <= 0.0f) {
        part->alpha = 0.0f;
        part->isUsed = 0;
        part->isShown = 0;
        gStageFx->numC--;
    }
}

void StageFx_DrawListC(void) {
    if (gStageFx->numC != 0) {
        EmitMtx mtx;
        VuPoint pos;
        EmitMtx turn;
        s32 color[4];
        StageFxC *part;
        s32 i;

        Mtx24_Get(mtx.m);
        part = gStageFx->listC;
        for (i = 0; i < STAGE_FX_C_NUM; i++, part++) {
            if (part->isUsed && part->isShown) {
                switch (part->follows) {
                    case 0:
                        Vec4_Copy(pos.f, part->pos);
                        break;
                    case 1:
                        Side_GetShakenPos(part->side, pos.f);
                        Vec4_Add(pos.f, pos.f, part->pos);
                        break;
                }
                Mtx_StoreIdentity(turn.m);
                StageFx_MakeUpMtx(turn.m, part->up);
                SET_DRAW_COLOR(color, part->light, part->alpha, 255.0f)
                StageFx_DrawTurned(pos, turn, mtx, part->size, 1.0f, 0.0f, 0.6f, color[0], color[1], color[2], color[3],
                              &gStageFx->tex.entry[part->tex], part->layer, 0.0f, 0.0f, 1.0f, 1.0f);
            }
        }
    }
}

StageFxD *StageFx_AllocD(void) {
    StageFxD *part = gStageFx->listD;
    s32 i;

    for (i = 0; i < STAGE_FX_D_NUM; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxD));
            return part;
        }
        part++;
    }
    return NULL;
}

void StageFx_AddD(VuPoint pos, VuPoint dir, f32 speed, f32 drag, f32 size, f32 sizeEnd, f32 angle, f32 turn, u8 r, u8 g,
                  u8 b, f32 alpha, f32 accel, u8 tex, u8 layer, f32 time, f32 delay, f32 light) {
    StageFxD *part = StageFx_AllocD();

    if (part != NULL) {
        Vec4_Copy(part->pos.f, pos.f);
        Vec4_Copy(part->move.f, dir.f);
        part->speed = speed;
        Vec4_Scale(part->move.f, part->move.f, speed);
        part->speedRate = drag != 0.0f ? 1.0f / drag : 0.0f;
        part->size = size;
        part->sizeStep = (sizeEnd - size) / (time * FRAMES);
        part->angle = angle;
        part->turn = turn;
        part->alpha = alpha;
        part->alphaStep = alpha / (time * FRAMES);
        part->accel = accel;
        part->life = time * FRAMES;
        part->delay = delay * FRAMES;
        part->r = r;
        part->g = g;
        part->b = b;
        part->tex = tex;
        part->layer = layer;
        part->isUsed = 1;
        part->frame = 0;
        part->state = STAGE_FX_WAITS;
        part->leavesDust = 0;
        part->isShown = 0;
        part->light = light;
        gStageFx->numD++;
    }
}

void StageFx_UpdateListD(void) {
    if (gStageFx->numD != 0 && !BtlScene_IsTimeStopped()) {
        StageFxD *part = gStageFx->listD;
        s32 i;

        for (i = 0; i < STAGE_FX_D_NUM; i++, part++) {
            if (part->isUsed) {
                StageFx_UpdateD(part);
            }
        }
    }
}

void StageFx_UpdateD(StageFxD *part) {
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
            Vec4_Add(part->pos.f, part->pos.f, part->move.f);
            part->move.f[0] += part->move.f[0] * part->speedRate;
            part->move.f[1] += part->move.f[1] * part->speedRate;
            part->move.f[2] += part->move.f[2] * part->speedRate;
            part->size += part->sizeStep;
            if (part->size < 0.0f) {
                part->size = 0.0f;
            }
            part->angle += part->turn;
            part->alpha -= part->alphaStep;
            part->move.f[1] += part->accel;
            part->life -= -1.0f;
            part->frame++;
            if (StageFx_GetLength(part->move) > 1.0f && !(part->frame & 1)) {
                part->leavesDust = 1;
            }
            break;
    }
    if (part->isShown && part->alpha <= 0.0f) {
        part->alpha = 0.0f;
        part->isUsed = 0;
        part->isShown = 0;
        gStageFx->numD--;
    }
}

void StageFx_DrawListD(void) {
    if (gStageFx->numD != 0) {
        EmitMtx mtx;
        s32 color[4];
        StageFxD *part;
        s32 i;

        Mtx24_Get(mtx.m);
        part = gStageFx->listD;
        for (i = 0; i < STAGE_FX_D_NUM; i++, part++) {
            if (part->isUsed && part->isShown) {
                SET_DRAW_COLOR(color, part->light, part->alpha, 255.0f)
                StageFx_DrawSprite(part->pos, mtx, part->size, part->angle, color[0], color[1], color[2], color[3],
                              &gStageFx->tex.entry[part->tex], 0.0f, 0.0f, 1.0f, 1.0f, part->layer);
            }
        }
    }
}

StageFxE *StageFx_AllocE(void) {
    StageFxE *part = gStageFx->listE;
    s32 i;

    for (i = 0; i < STAGE_FX_E_NUM; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxE));
            return part;
        }
        part++;
    }
    return NULL;
}

void StageFx_AddE(VuPoint pos, VuPoint dir, VuPoint up, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag,
                  f32 size, f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 arg13, s8 arg14, u8 arg15,
                  f32 fadeIn, f32 time, f32 delay) {
    StageFxE *part = StageFx_AllocE();

    if (part != NULL) {
        s32 i;

        Vec4_Copy(part->pos, pos.f);
        Vec4_Copy(part->dir, dir.f);
        Vec4_Copy(part->up, up.f);
        part->color[0] = colorFrom.f[0];
        part->color[1] = colorFrom.f[1];
        part->color[2] = colorFrom.f[2];
        part->color[3] = fadeIn != 0.0f ? colorFrom.f[3] : colorTo.f[3];
        Vec4_Copy(part->colorTo, colorTo.f);
        for (i = 0; i < 3; i++) {
            f32 diff = colorTo.f[i] - colorFrom.f[i];

            if (diff != 0.0f) {
                part->colorStep[i] = diff / (time * FRAMES);
            } else {
                part->colorStep[i] = 0.0f;
            }
        }
        part->colorStep[3] = fadeIn != 0.0f ? colorTo.f[3] / (fadeIn * FRAMES) : -colorTo.f[3] / (time * FRAMES);
        part->speed = speed;
        part->speedRate = drag != 0.0f ? 1.0f / drag : 0.0f;
        part->size = size;
        part->sizeStep = sizeStep;
        part->sizeMax = sizeMax;
        part->angle = angle;
        part->turn = turn;
        part->rise = rise;
        part->fadeTime = fadeIn != 0.0f ? (time - fadeIn) * FRAMES : time * FRAMES;
        part->delay = delay * FRAMES;
        part->unk8D = arg13;
        part->unk8E = arg14;
        part->unk8F = arg15;
        part->isUsed = 1;
        part->state = STAGE_FX_WAITS;
        part->isShown = 0;
        gStageFx->numE++;
    }
}
