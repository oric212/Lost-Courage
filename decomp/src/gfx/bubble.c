#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/bubble.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Air bubbles under water. They come from the bodies of the fighters, from a fighter who dives in and from anywhere in
 * front of the camera; they rise, sway and vanish at the surface.
 */

#define BUBBLE_NUM 100
#define SIDE_NUM 2
#define BODY_LINE_NUM 20

#define SIDE_HAS_TRAIL 1
#define SIDE_IS_BURST 2

#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

typedef struct {
    s32 from;
    s32 to; /* -1: only the first bone */
} BodyLine;

typedef struct {
    s32 side;
    s32 unk4;
    f32 amount; /* of the burst; falls */
    u8 flags;
} BubbleSide; /* 0x10 */

typedef struct Bubble {
    VuVec pos;
    VuVec speed;
    f32 drag; /* 1 / life, or 0 */
    f32 size;
    f32 angle; /* degrees */
    f32 alpha;
    f32 fade;
    f32 rise;
    f32 riseDrag;
    f32 phase; /* of the swaying */
    f32 sway;
    f32 phaseSpeed;
    s32 side;
    s32 view; /* -1: in both */
    u8 r;
    u8 g;
    u8 b;
    u8 tex;
    u8 layer;
    u8 isUsed;
    struct Bubble *prev;
    struct Bubble *next;
} Bubble; /* 0x60 */

typedef struct {
    u64 tex0;
    u64 unk8;
} BubbleTex;

typedef struct {
    BubbleSide *side;
    Bubble *pool;
    Bubble *first;
    Bubble *last;
    s32 num;
    VuMtx mtx; /* turns the bubbles to the camera */
    f32 timer[SIDE_NUM];
    BubbleTex tex[32];
    s32 unk268;
} BubbleWork; /* 0x270 */

typedef struct {
    VuMtx mtx;
    u8 unk40[0x230];
    VuVec pos;
    u8 unk280[0x80];
} BubbleView; /* 0x300 */

typedef struct {
    f32 s;
    f32 t;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} StripVtx;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    StripVtx vtx[4];
    u64 unused;
} PacketStrip; /* 0x80 */

s32 func_0013B350(f32 *height); /* the water's surface */
void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
void func_001F3B10(BubbleTex *tex, s32 arg1, s32 arg2);
void func_001F3DC8(BubbleTex *tex, void *file);
f32 func_00207EE8(s32 side);
void func_00208798(s32 side, f32 *pos);
void func_00208AA0(s32 side, f32 *speed);
void func_00208BE0(s32 side, f32 *dir);
void func_00208DE8(s32 side, f32 *pos, s32 bone);
s32 func_0020B268(s32 side);
void func_0029D920(VuMtx mtx);
f32 func_0029DFD0(f32 *v); /* the length */

extern VuMtx *D_00387A34; /* the camera: from the world to the view */
extern BubbleView *D_00387A38;
extern VuVec D_00344BE0;
extern BubbleWork *gBubble;

static __inline__ u8 BubbleSide_HasTrail(BubbleSide *side) {
    return side->flags & SIDE_HAS_TRAIL;
}

void Bubble_EmitBody(s32 side, s32 chance, s32 view);
void Bubble_EmitBurst(s32 side, s32 num);
void Bubble_EmitView(s32 view);
void Bubble_UpdateSides(void);
void BubbleSide_UpdateTrail(BubbleSide *side);
void BubbleSide_UpdateBurst(BubbleSide *side);
void Bubble_UpdateViews(void);
Bubble *Bubble_Alloc(void);
void Bubble_Add(f32 *pos, f32 *speed, f32 life, f32 size, f32 alpha, f32 angle, f32 rise, f32 riseLife, f32 phase,
                f32 sway, f32 phaseSpeed, f32 fadeTime, u8 r, u8 g, u8 b, s32 side, s32 view, u8 tex, u8 layer);
void BubbleList_Update(Bubble **first, Bubble **last);
s32 Bubble_Move(Bubble *bubble);
void BubbleList_Draw(Bubble *first);
void Bubble_Project(s32 *out, VuMtx mtx, f32 *in);
s32 Bubble_IsOnScreen(s32 *pos);
void Bubble_GetRandomDir(f32 *out);
void Bubble_DrawQuad(f32 *pos, VuMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, BubbleTex *tex, u8 layer);
void Bubble_BindTexture(s32 arg0, s32 arg1);

EftClass gBubbleClass = { Bubble_Update, Bubble_Init, Bubble_Term, Bubble_LoadTexture, NULL, Bubble_Draw };

/* A fighter dives in: the faster, the more bubbles. */
s32 Bubble_StartBurst(s32 side) {
    VuVec speed;
    BubbleSide *work;
    f32 amount;

    if (gBubble == NULL) {
        return 0;
    }
    work = &gBubble->side[side];
    if (work->flags & SIDE_IS_BURST) {
        return 0;
    }
    func_00208AA0(side, speed);
    amount = func_0029DFD0(speed) * 5.0f;
    work->side = side;
    if (amount < 40.0f) {
        work->amount = 40.0f;
    } else if (amount > 60.0f) {
        work->amount = 60.0f;
    } else {
        work->amount = amount;
    }
    work->unk4 = 0;
    work->flags |= SIDE_IS_BURST;
    return 1;
}

void Bubble_Stub(Effect *effect) {
}

void Bubble_Init(EftTask *task, void *param) {
    if (gBubble == NULL) {
        gBubble = func_001EBEB8(func_001EBFD8(), sizeof(BubbleWork));
        memset(gBubble, 0, sizeof(BubbleWork));
    }
    if (gBubble->side == NULL) {
        gBubble->side = func_001EBEB8(func_001EBFD8(), SIDE_NUM * sizeof(BubbleSide));
        memset(gBubble->side, 0, SIDE_NUM * sizeof(BubbleSide));
    }
    if (gBubble->pool == NULL) {
        gBubble->pool = func_001EBEB8(func_001EBFD8(), BUBBLE_NUM * sizeof(Bubble));
        memset(gBubble->pool, 0, BUBBLE_NUM * sizeof(Bubble));
    }
    func_001F3DC8(gBubble->tex, BtlScene_GetCommonEntry(0xED));
}

void Bubble_Term(EftTask *task) {
    if (gBubble->pool != NULL) {
        func_001EBF50(func_001EBFD8(), gBubble->pool);
        gBubble->pool = NULL;
    }
    if (gBubble->side != NULL) {
        func_001EBF50(func_001EBFD8(), gBubble->side);
        gBubble->side = NULL;
    }
    if (gBubble != NULL) {
        func_001EBF50(func_001EBFD8(), gBubble);
        gBubble = NULL;
    }
}

void Bubble_Update(EftTask *task) {
    Bubble_UpdateSides();
    Bubble_UpdateViews();
    BubbleList_Update(&gBubble->first, &gBubble->last);
}

void Bubble_LoadTexture(EftTask *task) {
    Bubble_BindTexture(1, 0);
}

void Bubble_Draw(EftTask *task) {
    if (StageEft_IsVisible()) {
        sceVu0InversMatrix(gBubble->mtx, *D_00387A34);
        gBubble->mtx[3][0] = gBubble->mtx[3][1] = gBubble->mtx[3][2] = 0.0f;
        BubbleList_Draw(gBubble->first);
    }
}

/* Along the lines between the bones of a body; one of `chance` places gets a bubble. */
void Bubble_EmitBody(s32 side, s32 chance, s32 view) {
    BodyLine line[BODY_LINE_NUM] = {
        { 11, 10 }, { 10, 9 }, { 9, 8 }, { 8, -1 }, { 15, 14 }, { 14, 13 }, { 13, 12 },
        { 12, -1 }, { 18, 19 }, { 19, 20 }, { 20, 21 }, { 21, -1 }, { 32, 33 }, { 33, 34 },
        { 34, 35 }, { 35, -1 }, { 3, 16 }, { 16, 17 }, { 17, 48 }, { 48, -1 },
    };
    VuVec pos;
    VuVec dir;
    VuVec start;
    VuVec step;
    VuVec diff;
    VuVec speed;
    f32 dist;
    f32 len;
    f32 size;
    f32 sway;
    f32 rise;
    f32 fadeTime;
    s32 num;
    s32 i;
    s32 j;

    func_00208AA0(side, dir);
    dist = func_00207EE8(side) * 0.25f;
    if (dist < 6.0f) {
        dist = 6.0f;
    }
    for (i = 0; i < BODY_LINE_NUM; i++) {
        func_00208DE8(side, pos, line[i].from);
        sceVu0CopyVector(start, pos);
        if (line[i].to >= 0) {
            func_00208DE8(side, diff, line[i].to);
            sceVu0SubVector(diff, diff, pos);
            len = func_0029DFD0(diff);
            if (len > dist) {
                num = len / dist + 1.0f;
                sceVu0ScaleVectorXYZ(step, diff, 1.0f / num);
            } else {
                step[0] = 0.0f;
                step[1] = 0.0f;
                step[2] = 0.0f;
                step[3] = 1.0f;
                num = 1;
            }
        } else {
            step[0] = 0.0f;
            step[1] = 0.0f;
            step[2] = 0.0f;
            step[3] = 1.0f;
            num = 1;
        }
        for (j = 0; j < num; j++) {
            if (rand() % chance == 0) {
                size = RAND_FLOAT() * 0.4f + 0.4f;
                sway = RAND_FLOAT() * 0.2f + 0.1f;
                rise = RAND_FLOAT() * -0.05f - 0.05f;
                fadeTime = RAND_FLOAT() * 0.4f + 0.6f;
                size *= func_00207EE8(side) * 0.05f;
                sway *= func_00207EE8(side) * 0.05f;
                rise *= func_00207EE8(side) * 0.05f;
                sceVu0ScaleVector(speed, dir, RAND_FLOAT() * 0.3f + 0.7f);
                pos[0] = start[0] + j * step[0];
                pos[1] = start[1] + j * step[1];
                pos[2] = start[2] + j * step[2];
                Bubble_Add(pos, speed, -8.0f, size, 128.0f, RAND_FLOAT() * 360.0f, rise, 6.0f,
                           RAND_FLOAT() * 3.1415927f, sway, 0.25f, fadeTime, 0x80, 0x80, 0x80, side, view, 0, 0);
            }
        }
    }
}

void Bubble_EmitBurst(s32 side, s32 num) {
    VuVec center;
    VuVec speed;
    VuVec pos;
    f32 size;
    f32 rise;
    f32 sway;
    f32 dist;
    s32 i;

    func_00208798(side, center);
    func_00208BE0(side, speed);
    for (i = 0; i < num; i++) {
        size = RAND_FLOAT() * 4.5f + 3.0f;
        rise = RAND_FLOAT() * -0.2f - 0.2f;
        sway = RAND_FLOAT() * 0.5f + 0.3f;
        dist = RAND_FLOAT() * 10.0f;
        size *= func_00207EE8(side) * 0.05f;
        rise *= func_00207EE8(side) * 0.05f;
        sway *= func_00207EE8(side) * 0.05f;
        dist *= func_00207EE8(side) * 0.05f;
        Bubble_GetRandomDir(pos);
        sceVu0ScaleVector(pos, pos, dist);
        sceVu0AddVector(pos, pos, center);
        sceVu0ScaleVector(speed, speed, RAND_FLOAT() * 0.3f + 0.7f);
        Bubble_Add(pos, speed, -8.0f, size, 112.0f, RAND_FLOAT() * 360.0f, rise, 6.0f,
                   RAND_FLOAT() * 3.1415927f, sway, 0.5f, -1.0f, 0x80, 0x80, 0x80, side, -1, (rand() & 3) ? 2 : 3, 0);
    }
}

/* Somewhere in front of a camera. */
void Bubble_EmitView(s32 view) {
    BubbleView *cam = &D_00387A38[view];
    VuVec pos;
    VuVec move;
    VuMtx mtx;
    f32 x;
    f32 y;
    f32 size;
    s32 tex;

    sceVu0InversMatrix(mtx, cam->mtx);
    sceVu0ScaleVector(pos, mtx[2], 10.0f);
    sceVu0AddVector(pos, pos, cam->pos);
    pos[1] += 20.0f;
    x = (rand() % 2001 - 1000) * 0.015f;
    y = (rand() % 2001 - 1000) * 0.015f;
    sceVu0ScaleVector(move, mtx[0], x);
    sceVu0AddVector(pos, pos, move);
    sceVu0ScaleVector(move, mtx[1], y);
    sceVu0AddVector(pos, pos, move);
    if (rand() % 6 != 0) {
        tex = 0;
        size = RAND_FLOAT() * 0.15f + 0.15f;
    } else {
        tex = 1;
        size = RAND_FLOAT() * 1.5f + 1.5f;
    }
    Bubble_Add(pos, D_00344BE0, 0.0f, size, 128.0f, 0.0f, -0.3f, 0.0f, RAND_FLOAT() * 3.1415927f, 0.1f,
               0.25f, -1.0f, 0x80, 0x80, 0x80, -1, view, tex, 0);
}

void Bubble_UpdateSides(void) {
    BubbleSide *side;
    s32 i;

    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        side = gBubble->side;
        for (i = 0; i < SIDE_NUM; i++) {
            if (BubbleSide_HasTrail(side)) {
                BubbleSide_UpdateTrail(side);
            }
            if (side->flags & SIDE_IS_BURST) {
                BubbleSide_UpdateBurst(side);
            }
            side++;
        }
    }
}

void BubbleSide_UpdateTrail(BubbleSide *side) {
    Bubble_EmitBody(side->side, 20, side->side);
}

void BubbleSide_UpdateBurst(BubbleSide *side) {
    if (side->amount > 0.0f) {
        Bubble_EmitBurst(side->side, side->amount);
        side->amount -= 8.0f;
    } else {
        side->amount = 0.0f;
        side->flags &= ~SIDE_IS_BURST;
    }
}

void Bubble_UpdateViews(void) {
    f32 height = 0.0f;
    BubbleSide *side;
    s32 num;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return;
    }
    func_0013B350(&height);
    num = (gBattle->flags & BATTLE_FLAG_SPLIT) ? 2 : 1;
    side = gBubble->side;
    for (i = 0; i < num; i++) {
        if (!(D_00387A38[i].pos[1] < height)) {
            gBubble->timer[i] += (rand() & 3) ? 0.05f : 0.1f;
            if (gBubble->timer[i] > 1.0f) {
                gBubble->timer[i] -= 1.0f;
                Bubble_EmitView(i);
            }
            if (!(u8)(side[i].flags & SIDE_HAS_TRAIL) && func_0020B268(side[i].side)) {
                Bubble_EmitBody(side[i].side, 120, i);
            }
        }
    }
}

Bubble *Bubble_Alloc(void) {
    Bubble *bubble = gBubble->pool;
    s32 i;

    for (i = 0; i < BUBBLE_NUM; i++) {
        if (!bubble->isUsed) {
            memset(bubble, 0, sizeof(Bubble));
            return bubble;
        }
        bubble++;
    }
    return NULL;
}

void Bubble_Add(f32 *pos, f32 *speed, f32 life, f32 size, f32 alpha, f32 angle, f32 rise, f32 riseLife, f32 phase,
                f32 sway, f32 phaseSpeed, f32 fadeTime, u8 r, u8 g, u8 b, s32 side, s32 view, u8 tex, u8 layer) {
    Bubble *bubble = Bubble_Alloc();

    if (bubble != NULL) {
        if (gBubble->first == NULL) {
            gBubble->first = bubble;
            bubble->prev = NULL;
            bubble->next = NULL;
        } else {
            bubble->prev = gBubble->last;
            bubble->next = NULL;
        }
        if (gBubble->last != NULL) {
            gBubble->last->next = bubble;
        }
        gBubble->last = bubble;
        sceVu0CopyVector(bubble->pos, pos);
        sceVu0CopyVector(bubble->speed, speed);
        if (life == 0.0f) {
            bubble->drag = 0.0f;
        } else {
            bubble->drag = 1.0f / life;
        }
        bubble->angle = angle;
        bubble->size = size;
        bubble->alpha = alpha;
        if (fadeTime <= 0.0f) {
            bubble->fade = 0.0f;
        } else {
            bubble->fade = -alpha / (fadeTime * 30.0f);
        }
        bubble->rise = rise;
        if (riseLife == 0.0f) {
            bubble->riseDrag = 0.0f;
        } else {
            bubble->riseDrag = 1.0f / riseLife;
        }
        bubble->phase = phase;
        bubble->sway = sway;
        bubble->phaseSpeed = phaseSpeed;
        bubble->r = r;
        bubble->g = g;
        bubble->b = b;
        bubble->side = side;
        bubble->view = view;
        bubble->tex = tex;
        bubble->layer = layer;
        bubble->isUsed = 1;
        gBubble->num++;
    }
}

void BubbleList_Update(Bubble **first, Bubble **last) {
    Bubble *bubble;
    Bubble *next;
    s32 isGone;

    if (gBubble->num != 0 && !(gBattle->flags & BATTLE_FLAG_100)) {
        next = *first;
        while (next != NULL) {
            bubble = next;
            isGone = Bubble_Move(bubble);
            next = bubble->next;
            if (isGone) {
                bubble->isUsed = 0;
                if (bubble->prev == NULL) {
                    *first = bubble->next;
                } else {
                    bubble->prev->next = bubble->next;
                }
                if (bubble->next == NULL) {
                    *last = bubble->prev;
                } else {
                    bubble->next->prev = bubble->prev;
                }
                bubble->prev = NULL;
                bubble->next = NULL;
                gBubble->num--;
            }
        }
    }
}

/* Returns 1 when the bubble is gone. */
s32 Bubble_Move(Bubble *bubble) {
    f32 height;

    sceVu0AddVector(bubble->pos, bubble->pos, bubble->speed);
    bubble->speed[0] += bubble->speed[0] * bubble->drag;
    bubble->speed[1] += bubble->speed[1] * bubble->drag;
    bubble->speed[2] += bubble->speed[2] * bubble->drag;
    bubble->pos[1] += bubble->rise;
    bubble->rise += bubble->rise * bubble->riseDrag;
    bubble->pos[0] += Mathf_CosFast(bubble->phase) * bubble->sway;
    bubble->pos[2] += Mathf_SinFast(bubble->phase) * bubble->sway;
    bubble->phase += bubble->phaseSpeed;
    if (bubble->phase > 3.1415927f) {
        bubble->phase -= 6.2831852f;
    }
    bubble->alpha += bubble->fade;
    if (bubble->alpha <= 0.0f) {
        bubble->alpha = 0.0f;
        return 1;
    }
    if (!func_0013B350(&height)) {
        height = 5.0f;
    }
    if (bubble->pos[1] - bubble->size * 0.5f < height) {
        return 1;
    }
    if (bubble->view != -1 && D_00387A38[bubble->view].pos[1] < height) {
        return 1;
    }
    return 0;
}

void BubbleList_Draw(Bubble *first) {
    VuMtx mtx;
    VuVec pos;
    Bubble *bubble;

    func_0029D920(mtx);
    for (bubble = first; bubble != NULL; bubble = bubble->next) {
        if (bubble->isUsed) {
            sceVu0CopyVector(pos, bubble->pos);
            if (bubble->view == BtlScene_IsSecondView() || bubble->view == -1) {
                Bubble_DrawQuad(pos, mtx, bubble->size, bubble->angle, bubble->r, bubble->g, bubble->b, (u32)bubble->alpha,
                                &gBubble->tex[bubble->tex], bubble->layer);
            }
        }
    }
}

void Bubble_Project(s32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,16(%1)\n"
        "lqc2 $vf3,32(%1)\n"
        "lqc2 $vf4,48(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmulax.xyzw $ACC,$vf1,$vf5x\n"
        "vmadday.xyzw $ACC,$vf2,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n"
        "vmaddw.xyzw $vf6,$vf4,$vf0w\n"
        "vdiv $Q,$vf0w,$vf6w\n"
        "vwaitq\n"
        "vmulq.xyz $vf6,$vf6,$Q\n"
        "vftoi4.xy $vf7,$vf6\n"
        "vftoi0.zw $vf7,$vf6\n"
        ".align 2\n"
        ".set reorder\n"
        "sqc2 $vf7,0(%0)\n"
        :
        : "r"(out), "r"(mtx), "r"(in)
        : "memory");
}

s32 Bubble_IsOnScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 0;
    }
    if (pos[0] >= 0x9800) {
        return 0;
    }
    if (pos[0] <= 0x6800) {
        return 0;
    }
    if (pos[1] >= 0x9500) {
        return 0;
    }
    if (pos[1] <= 0x6B00) {
        return 0;
    }
    return 1;
}

void Bubble_GetRandomDir(f32 *out) {
    VuMtx mtx;
    f32 angle;

    angle = RAND_FLOAT() * 6.2831852f;
    out[0] = Mathf_SinFast(angle);
    out[1] = Mathf_CosFast(angle);
    out[2] = out[3] = 0.0f;
    angle = RAND_FLOAT() * 6.2831852f;
    sceVu0UnitMatrix(mtx);
    sceVu0RotMatrixY(mtx, mtx, Mathf_WrapAngle(angle));
    sceVu0ApplyMatrix(out, mtx, out);
}

/* A strip of two triangles that faces the camera. */
void Bubble_DrawQuad(f32 *pos, VuMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, BubbleTex *tex, u8 layer) {
    VuMtx world;
    VuVec corner[4];
    IVec4 out[4];
    VuMtx rot;
    PacketStrip *packet;
    f32 half;
    s32 z;
    s32 i;

    sceVu0CopyMatrix(world, gBubble->mtx);
    if (angle != 0.0f) {
        sceVu0UnitMatrix(rot);
        sceVu0RotMatrixZ(rot, rot, Mathf_WrapAngle(angle / 180.0f * 3.1415927f));
        sceVu0MulMatrix(world, world, rot);
    }
    sceVu0CopyVector(world[3], pos);
    half = size * 0.5f;
    corner[0][0] = -half;
    corner[0][1] = -half;
    corner[0][2] = 0.0f;
    corner[0][3] = 1.0f;
    corner[1][0] = half;
    corner[1][1] = -half;
    corner[1][2] = 0.0f;
    corner[1][3] = 1.0f;
    corner[2][0] = -half;
    corner[2][1] = half;
    corner[2][2] = 0.0f;
    corner[2][3] = 1.0f;
    corner[3][0] = half;
    corner[3][1] = half;
    corner[3][2] = 0.0f;
    corner[3][3] = 1.0f;
    for (i = 0; i < 4; i++) {
        sceVu0ApplyMatrix(corner[i], world, corner[i]);
        Bubble_Project(out[i], mtx, corner[i]);
        if (!Bubble_IsOnScreen(out[i])) {
            return;
        }
    }
    packet = (PacketStrip *)gPacketCur;
    gPacketCur += sizeof(PacketStrip);
    if (packet == NULL) {
        return;
    }
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = 0xF42424242160;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->vtx[0].s = 0.0f;
    packet->vtx[0].t = 0.0f;
    packet->vtx[1].s = 1.0f;
    packet->vtx[1].t = 0.0f;
    packet->vtx[2].s = 0.0f;
    packet->vtx[2].t = 1.0f;
    packet->vtx[3].s = 1.0f;
    packet->vtx[3].t = 1.0f;
    packet->vtx[0].x = out[0][0];
    packet->vtx[0].y = out[0][1];
    packet->vtx[0].z = out[0][2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = out[1][0];
    packet->vtx[1].y = out[1][1];
    packet->vtx[1].z = out[1][2];
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = out[2][0];
    packet->vtx[2].y = out[2][1];
    packet->vtx[2].z = out[2][2];
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = out[3][0];
    packet->vtx[3].y = out[3][1];
    packet->vtx[3].z = out[3][2];
    packet->vtx[3].f = 0xFF;
    z = (out[0][2] + out[1][2] + out[2][2] + out[3][2]) >> 10;
    packet->tex0 = tex->tex0;
    Packet_Add(packet, z, layer);
}

void Bubble_BindTexture(s32 arg0, s32 arg1) {
    if (gBubble->num != 0) {
        func_001F3B10(gBubble->tex, arg0, arg1);
    }
}
