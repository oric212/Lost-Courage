#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The aura of a fighter on the move: flames that stream back along the way the fighter faces, around a cone. Its
 * flames follow with a delay, by the matrices of the last pictures; the colours are chosen as in aura.c.
 */

#define NODE_NUM 10
#define CURVE_NUM 20
#define COLOR_NUM 9
#define COLOR2_NUM 5
#define MTX_NUM 5
#define FLAME_PER_SIDE 70
#define FLAME_SHOWN_MAX 65 /* for one fighter */
#define FLAME_ADD_NUM 14

#define TEX_FILE 4
#define TEX2_FILE 5
#define SETTING_FILE 9

#define NODE_CENTER 3 /* guess */
#define NODE_HEAD 0x2E /* guess */
#define NODE_FOOT 0x30 /* guess */

#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160 /* PRIM, TEX0_1, then RGBAQ, ST, XYZF2 of each corner */
#define PRIM_QUAD 0x5C
#define SCREEN_MAX 0xFFF0

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483600.0f)

/* What Side_GetDashDir says about the way of the fighter. */
#define DIR_UP 3
#define DIR_DOWN 4
#define DIR_BODY 5 /* along the body (guess) */

/* DashAura.flags */
#define AURA_ON 1
#define AURA_ENDS 2
#define AURA_OVER 4
#define AURA_INNER 8 /* an inner flame has been added */
#define AURA_10 0x10
#define AURA_COLOR2 0x20 /* one of the second colours, with moving pictures */

/* DashAura.fade */
#define FADE_IN 1
#define FADE_OUT 2

#define BITS_COLOR2 0x5E /* of the fighter: these have a second colour */

/* DashFlame.flags */
#define FLAME_FADES 1
#define FLAME_ENDS 2 /* added while the aura ends */
#define FLAME_SECOND_STEP 4
#define FLAME_8 8
#define FLAME_COLOR2 0x10
#define FLAME_INNER 0x20
#define FLAME_OTHER 0x40

/* The tables are of this one, without the alignment. */
typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} DashVec;

typedef struct {
    f32 min;
    f32 range;
} DashRange;

/* How a flame looks and moves. */
typedef struct {
    DashRange up;
    DashRange dist;
    DashRange scale; /* 0x10 */
    DashRange widthRate;
    DashRange taper; /* 0x20 */
    DashRange drag;
    f32 spread[3]; /* 0x30 */
} DashKind; /* 0x3C */

typedef struct {
    f32 stepTime; /* parts of the flame's time */
    f32 frameTime;
    f32 up;
    DashRange dist;
    f32 moveRate; /* 0x14 */
    f32 dragRate;
    DashRange time;
    f32 unk24[2];
    f32 width[3]; /* 0x2C */
    f32 widthEnd;
    f32 height[3]; /* 0x3C */
    f32 heightEnd;
    f32 widthColor[2]; /* 0x4C */
    f32 heightColor[2];
    f32 widthRate[3]; /* 0x5C */
    f32 heightRate[3];
    f32 widthEndRate[2][4]; /* 0x74: outer or inner flame */
    f32 heightEndRate[2][4];
    DashKind kind[4]; /* 0xB4 */
} DashFlameSetting; /* 0x1A4 */

typedef struct {
    f32 height;
    f32 width;
    f32 innerHeight;
    f32 innerWidth;
} DashNodeSize; /* 0x10 */

typedef struct {
    s32 node;
    s32 shape;
    DashNodeSize size;
} DashNode; /* 0x18 */

typedef struct {
    VuVec start; /* of the flames */
    VuVec inner[4];
} DashColor; /* 0x50 */

/* The settings, a file. */
typedef struct {
    DashFlameSetting flame;
    f32 pointScale; /* 0x1A4 */
    f32 fadeIn;
    f32 fadeOut;
    f32 dir[3]; /* 0x1B0 */
    f32 unk1BC;
    VuVec point[13]; /* 0x1C0 */
    VuVec corner[2][4]; /* 0x290: outer or inner flame */
    VuVec st[2][2][4]; /* 0x310: turned or not, first or second picture */
    VuVec stInner[2][4]; /* 0x410 */
    DashNode node[NODE_NUM]; /* 0x490 */
    DashNodeSize sizeUpDown[NODE_NUM]; /* 0x580: on the way up or down */
    DashColor color[COLOR_NUM]; /* 0x620 */
    DashColor color2[COLOR2_NUM]; /* 0x8F0 */
} DashSetting; /* 0xA80 */

typedef union {
    s32 all;
    struct {
        s32 bit0 : 1;
        s32 bit1 : 1;
        s32 bit2 : 1;
        s32 bit3 : 1;
        s32 bit4 : 1;
        s32 bit5 : 1;
        s32 bit6 : 1;
        s32 isUp : 1; /* of a flame */
        s32 isDown : 1;
    } b;
} DashBits;

typedef struct DashFlame {
    DashBits flags;
    u8 isInner;
    u8 kind;
    u8 tex;
    u8 side;
    u8 mtx; /* 0x8: the older the flame, the older its matrix */
    u8 isTurned;
    u8 isSecond;
    u8 frame;
    u8 layer;
    u8 node;
    u8 shape;
    f32 time; /* 0x10: that is left */
    f32 timeMax;
    f32 scale;
    f32 width;
    f32 height; /* 0x20 */
    f32 widthRate;
    f32 taper;
    f32 widthStep;
    f32 heightStep; /* 0x30 */
    f32 dist;
    f32 angle;
    f32 up;
    VuVec pos; /* 0x40 */
    VuVec color;
    VuVec colorStep; /* 0x60 */
    VuVec offset; /* 0x70: w: how fast it is dragged */
    VuVec around; /* 0x80 */
    VuVec dir;
    VuVec dirWorld; /* 0xA0 */
    struct DashFlame *next; /* 0xB0 */
} DashFlame; /* 0xC0 */

typedef struct {
    s32 side;
} DashParam;

typedef struct {
    s32 flags;
    s32 otherBits; /* one for each place: the next flame is the other kind */
    DashBits fighterBits;
    s32 dir;
    s32 state; /* 0x10 */
    s32 node; /* that the next flame begins at */
    s32 nodeStep;
    s32 color;
    s32 color2; /* 0x20 */
    s32 colorNum;
    s32 texStart;
    s32 texNum;
    s32 flameNum; /* 0x30 */
    s32 fade;
    f32 fadeTime;
    f32 alpha;
    f32 alphaEnd; /* 0x40 */
    f32 alphaEndInner;
    f32 scale;
    DashParam param;
    VuMtx mtx[MTX_NUM]; /* 0x50: of the last pictures, the newest first */
    VuVec colorStart; /* 0x190 */
    VuVec colorEnd;
    VuVec nodePos[NODE_NUM]; /* 0x1B0 */
    VuVec sway; /* 0x250 */
    DashVec colorInner[4]; /* 0x260 */
    u64 tex0; /* 0x2A0 */
    u64 tex0Moving[6];
} DashAura; /* 0x2E0 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} DashPacket; /* 0x90 */

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} DashPos;

typedef struct {
    s32 isSent;
    u8 unk4[0x14];
    void *file; /* 0x18 */
    s32 unk1C;
    TexSet tex; /* 0x20 */
} DashTex; /* 0x228 */

typedef struct {
    s32 num; /* of the fighters */
    s32 flameMax;
    DashFlame *flame;
    DashFlame *flameFree;
    DashFlame *flameUsed; /* 0x10 */
    s32 flameNum;
    s32 auraNum;
    s32 unk1C;
    VuVec curve[CURVE_NUM]; /* 0x20: where a flame of a shape begins */
    DashVec arc[CURVE_NUM]; /* 0x160: and where it points */
    DashTex tex[2]; /* 0x2A0 */
    EftTask **task; /* 0x6F0 */
    DashSetting *setting;
} DashWork; /* 0x700 */

typedef struct {
    VuMtx toWorld; /* the camera, from the world to the view */
    VuMtx unk40[3];
    VuMtx toScreen; /* 0x100 */
} DashCamera;

s32 Aura_IsShown(s32 side);
s32 Aura_CommandSparks(s32 side, s32 command);
s32 func_00126630(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
u64 EftTex_AddImage(TexEntry *entry, s32 arg1, s32 arg2);
u64 EftTex_AddClut(TexEntry *entry);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
s32 Side_GetAuraBits(s32 side); /* bits about the fighter */
s32 Side_GetAuraColor(s32 side); /* the aura's colour */
void Side_GetAngles(s32 side, f32 *angles);
void Side_GetModelMove(s32 side, f32 *move);
void Side_GetMoveDir(s32 side, f32 *dir);
f32 Side_GetSpeedY(s32 side);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsInView(s32 side);
s32 Side_GetDashDir(s32 side);
s32 Side_IsCameraNear(s32 side);
s32 Side_IsHidden(s32 side);
s32 Side_IsCharaChanged(s32 side);
f32 asinf(f32 x); /* arc sine */
void func_00312A28(f32 *out, f32 *in, f32 min, f32 max);

void DashAura_TaskInit(EftTask *task, void *param);
void DashAura_TaskTerm(EftTask *task);
void DashAura_TaskUpdate(EftTask *task);
void DashAura_TaskPostUpdate(EftTask *task);
void DashAura_TaskReset(EftTask *task);
void DashAura_TaskDraw(EftTask *task);
void DashSet_Init(EftTask *task, void *param);
void DashSet_Term(EftTask *task);
void DashSet_Update(EftTask *task);

#define PROJECT_POINT ((s32 (*)(s32 *, f32 *, s32))Vu0Cur_ProjectPoint) /* called with one more argument */

DashWork *gDash = NULL;
DashSetting *gDashSetting = NULL;
DashFlameSetting *gDashFlameSetting = NULL;
EftGroup *gDashGroup = NULL;
extern DashCamera *gCamera;

EftClass gDashSetClass = { DashSet_Update, DashSet_Init, DashSet_Term };
EftClass gDashAuraClass = {
    DashAura_TaskUpdate,     DashAura_TaskInit,  DashAura_TaskTerm,
    DashAura_TaskPostUpdate, DashAura_TaskReset, DashAura_TaskDraw,
};

/* The tables for the shapes: from the front of the fighter to behind. */
void DashAura_MakeTables(void) {
    VuVec point[13];
    VuVec cur[4];
    VuVec out;
    f32 rate[CURVE_NUM];
    f32 start = 20.0f;
    f32 range = 95.0f;
    f32 startZ = start;
    f32 rangeZ = range;
    s32 i;
    s32 j;

    for (i = 0; i < 13; i++) {
        Vec3_Scale(point[i], gDashSetting->point[i], gDashSetting->pointScale);
    }
    Vec4_Copy(cur[0], point[0]);
    Vec4_Copy(cur[1], point[1]);
    Vec4_Copy(cur[2], point[2]);
    Vec4_Copy(cur[3], point[3]);
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 2; j++) {
            Curve_CatmullRomFirst(out, cur, j * 0.5f);
            Vec4_Copy(gDash->curve[i * 2 + j], out);
        }
        Vec4_Copy(cur[0], cur[1]);
        Vec4_Copy(cur[1], cur[2]);
        Vec4_Copy(cur[2], cur[3]);
        Vec4_Copy(cur[3], point[i + 4]);
    }
    for (i = 0; i < 6; i++) {
        rate[i] = i * 0.5f / 6.0f;
    }
    for (i = 6; i < CURVE_NUM; i++) {
        rate[i] = (i - 6) * 0.5f / 14.0f + 0.5f;
    }
    for (i = 0; i < CURVE_NUM; i++) {
        gDash->arc[i].x = 0.0f;
        gDash->arc[i].y = -cosf((start + rate[i] * range) / 180.0f * PI);
        gDash->arc[i].z = sinf((startZ + rate[i] * rangeZ) / 180.0f * PI);
        gDash->arc[i].w = 1.0f;
        Vec3_Normalize(&gDash->arc[i].x, &gDash->arc[i].x);
    }
}

void DashFlame_GetAround(f32 *out, s32 side, s32 shape, f32 dist) {
    Vec3_Scale(out, gDash->curve[shape], dist);
    out[1] *= gDashFlameSetting->up;
    out[3] = 1.0f;
}

void DashFlame_GetDir(f32 *out, s32 side, s32 shape, f32 up) {
    Vec4_Copy(out, &gDash->arc[shape].x);
    out[1] *= up;
}

/* Turns the cone along the way of the fighter. */
void DashAura_GetMtx(VuMtx out, s32 side, s32 dir) {
    VuVec way;
    VuVec head;
    VuVec angle;

    Mtx_StoreIdentity(out);
    if (dir != DIR_BODY) {
        Side_GetMoveDir(side, way);
        if (dir == DIR_UP) {
            way[1] += Side_GetSpeedY(side) + -1.0f;
        } else if (dir == DIR_DOWN) {
            way[1] += Side_GetSpeedY(side) + 1.0f;
        }
        Vec3_Normalize(way, way);
        angle[0] = asinf(way[1]);
        Mtx_RotateX(out, out, angle[0]);
        Side_GetAngles(side, angle);
        angle[1] += PI;
        if (angle[1] > PI) {
            angle[1] -= TWO_PI;
        }
        Mtx_RotateY(out, out, angle[1]);
    } else {
        Side_GetNodePos(side, head, NODE_HEAD);
        Side_GetNodePos(side, way, NODE_CENTER);
        Vec3_Sub(way, way, head);
        Vec3_Normalize(way, way);
        angle[0] = asinf(-way[1]);
        angle[1] = atan2f(way[0], way[2]);
        Mtx_RotateX(out, out, angle[0]);
        Mtx_RotateY(out, out, angle[1]);
    }
}

/* What the flames are bent by: from the feet to the middle, and with the fighter. */
void DashAura_GetWind(f32 *out, s32 side) {
    VuVec foot;
    VuVec center;
    VuVec diff;
    f32 dist = gDashFlameSetting->dist.min + gDashFlameSetting->dist.range * RAND_FLOAT();

    Side_GetNodePos(side, foot, NODE_FOOT);
    foot[3] = 0.0f;
    Side_GetNodePos(side, center, NODE_CENTER);
    center[3] = 0.0f;
    Vec4_Sub(diff, center, foot);
    Vec3_Normalize(diff, diff);
    Vec4_Scale(diff, diff, dist);
    Side_GetModelMove(side, out);
    Vec3_Scale(out, out, gDashFlameSetting->moveRate);
    func_00312A28(out, out, -0.5f, 0.5f);
    Vec4_Add(out, out, diff);
    out[3] = 0.0f;
}

s32 DashAura_GetFlameFlags(DashAura *aura, u8 isInner, u8 isOther) {
    s32 flags = aura->flags & AURA_ENDS;

    if (isInner) {
        flags |= FLAME_INNER;
    } else if (isOther) {
        flags |= FLAME_OTHER;
    }
    if (aura->dir == DIR_UP) {
        flags |= 0x80;
    } else if (aura->dir == DIR_DOWN) {
        flags |= 0x100;
    }
    if (aura->flags & AURA_COLOR2) {
        flags |= FLAME_COLOR2;
    }
    return flags;
}

f32 DashFlame_GetAlpha(DashAura *aura, s32 flags, s32 color) {
    f32 alpha;

    if (flags & FLAME_ENDS) {
        if (flags & FLAME_INNER) {
            alpha = aura->alphaEndInner;
        } else {
            alpha = aura->alphaEnd;
        }
    } else if (flags & FLAME_INNER) {
        alpha = aura->colorInner[color].w;
    } else {
        alpha = aura->colorStart[3];
    }
    if (flags & FLAME_8) {
        alpha *= 1.1f;
    }
    return alpha;
}

f32 DashFlame_GetHeight(DashFlame *flame, s32 step) {
    s32 flags = flame->flags.all;
    f32 *color = gDashFlameSetting->heightColor;
    f32 *rate = gDashFlameSetting->heightRate;
    f32 height = gDashFlameSetting->height[step];

    if (flags & FLAME_ENDS) {
        height = gDashFlameSetting->heightEnd;
        height *= gDashFlameSetting->heightEndRate[flame->isInner][step];
    } else if (flags & FLAME_INNER) {
        height *= rate[2];
        if (flame->flags.b.isUp || flame->flags.b.isDown) {
            height *= gDashSetting->sizeUpDown[flame->node].innerHeight;
        } else {
            height *= gDashSetting->node[flame->node].size.innerHeight;
        }
    } else {
        if (!(flags & FLAME_OTHER)) {
            height *= rate[0];
        }
        if (flame->flags.b.isUp || flame->flags.b.isDown) {
            height *= gDashSetting->sizeUpDown[flame->node].height;
        } else {
            height *= gDashSetting->node[flame->node].size.height;
        }
    }
    if (flags & FLAME_COLOR2) {
        height *= color[0];
    }
    if (flags & FLAME_8) {
        height *= color[1];
    }
    return height;
}

f32 DashFlame_GetWidth(DashFlame *flame, s32 step) {
    s32 flags = flame->flags.all;
    f32 *color = gDashFlameSetting->widthColor;
    f32 *rate = gDashFlameSetting->widthRate;
    f32 width = gDashFlameSetting->width[step];

    if (flags & FLAME_ENDS) {
        width = gDashFlameSetting->widthEnd;
        width *= gDashFlameSetting->widthEndRate[flame->isInner][step];
    } else if (flags & FLAME_INNER) {
        width *= rate[2];
        if (flame->flags.b.isUp || flame->flags.b.isDown) {
            width *= gDashSetting->sizeUpDown[flame->node].innerWidth;
        } else {
            width *= gDashSetting->node[flame->node].size.innerWidth;
        }
    } else {
        if (flags & FLAME_OTHER) {
            width *= rate[0];
        } else {
            width *= rate[1];
        }
        if (flame->flags.b.isUp || flame->flags.b.isDown) {
            width *= gDashSetting->sizeUpDown[flame->node].width;
        } else {
            width *= gDashSetting->node[flame->node].size.width;
        }
    }
    if (flags & FLAME_COLOR2) {
        width *= color[0];
    }
    if (flags & FLAME_8) {
        width *= color[1];
    }
    return width;
}

DashFlame *DashFlame_Alloc(void) {
    DashFlame *flame;

    if (gDash->flameFree) {
        flame = gDash->flameFree;
        gDash->flameFree = flame->next;
    } else if (gDash->flameNum < FLAME_PER_SIDE) {
        flame = &gDash->flame[gDash->flameNum++];
    } else {
        return NULL;
    }
    flame->next = gDash->flameUsed;
    gDash->flameUsed = flame;
    flame->flags.all = 0;
    return flame;
}

DashFlame *DashFlame_Add(DashAura *aura, s32 side, f32 angle, f32 *offset, u8 isOther, u8 isInner) {
    DashFlame *flame = DashFlame_Alloc();
    s32 shape = gDashSetting->node[aura->node].shape;
    s32 color = rand() % aura->colorNum;
    VuVec diff;
    DashKind *kind;
    f32 alpha;
    f32 rate;

    if (flame == NULL) {
        return NULL;
    }
    flame->flags.all = DashAura_GetFlameFlags(aura, isInner, isOther);
    if (isInner) {
        flame->isInner = 1;
    } else {
        flame->isInner = 0;
    }
    if (flame->flags.all & FLAME_ENDS) {
        flame->kind = 3;
    } else if (flame->flags.all & FLAME_INNER) {
        flame->kind = 2;
    } else if (flame->flags.all & FLAME_OTHER) {
        flame->kind = 0;
    } else {
        flame->kind = 1;
    }
    flame->time = gDashFlameSetting->time.min + gDashFlameSetting->time.range * RAND_FLOAT();
    if (flame->flags.all & FLAME_8) {
        flame->time *= 0.9f;
    }
    flame->timeMax = flame->time;
    flame->side = side;
    flame->node = aura->node;
    flame->angle = angle;
    Vec4_Set(flame->around, 0.0f, 0.0f, 0.0f, 0.0f);
    flame->width = DashFlame_GetWidth(flame, 0);
    flame->height = DashFlame_GetHeight(flame, 0);
    flame->widthStep = DashFlame_GetWidth(flame, 1) - flame->width;
    flame->widthStep /= flame->time * gDashFlameSetting->stepTime;
    flame->heightStep = DashFlame_GetHeight(flame, 1) - flame->height;
    flame->heightStep /= flame->time * gDashFlameSetting->stepTime;
    if (flame->flags.all & FLAME_COLOR2) {
        flame->tex = rand() % aura->texNum;
    }
    alpha = DashFlame_GetAlpha(aura, flame->flags.all, color);
    kind = &gDashFlameSetting->kind[flame->kind];
    flame->up = kind->up.min + kind->up.range * RAND_FLOAT();
    flame->dist = kind->dist.min + kind->dist.range * RAND_FLOAT();
    flame->scale = (kind->scale.min + kind->scale.range * RAND_FLOAT()) * aura->scale;
    flame->widthRate = kind->widthRate.min + kind->widthRate.range * RAND_FLOAT();
    flame->taper = kind->taper.min + kind->taper.range * RAND_FLOAT();
    flame->offset[3] = kind->drag.min + kind->drag.range * RAND_FLOAT();
    flame->offset[0] = offset[0] * kind->spread[0];
    flame->offset[1] = offset[1] * kind->spread[1];
    flame->offset[2] = offset[2] * kind->spread[2];
    if (flame->flags.all & FLAME_ENDS) {
        if (flame->flags.all & FLAME_INNER) {
            flame->layer = 1;
            Vec3_Scale(flame->color, &aura->colorInner[color].x, 1.0f);
            flame->color[3] = 0.0f;
            Vec4_Sub(diff, &aura->colorInner[color].x, flame->color);
            Vec3_Scale(flame->colorStep, diff, 1.0f / flame->timeMax);
            rate = 1.0f / gDashSetting->fadeIn;
            flame->colorStep[3] = alpha * rate;
        } else {
            flame->layer = 0;
            Vec4_Copy(flame->color, aura->colorStart);
            flame->color[3] = 0.0f;
            Vec4_Sub(diff, aura->colorEnd, flame->color);
            Vec3_Scale(flame->colorStep, diff, 1.0f / flame->timeMax);
            rate = 1.0f / gDashSetting->fadeIn;
            flame->colorStep[3] = alpha * rate;
        }
        flame->offset[2] *= RAND_FLOAT() * 1.5f + 1.0f;
        flame->shape = shape / 2 + rand() % 2;
    } else if (flame->flags.all & FLAME_INNER) {
        flame->layer = 1;
        Vec4_Copy(flame->color, &aura->colorInner[color].x);
        flame->color[3] = 0.0f;
        rate = 1.0f / gDashSetting->fadeIn;
        Vec4_Set(flame->colorStep, 0.0f, 0.0f, 0.0f, alpha * rate);
        if (aura->dir == DIR_UP || aura->dir == DIR_DOWN) {
            flame->dist *= 0.3f;
            if (flame->node == 0) {
                flame->dist *= 0.5f;
            } else if (flame->node == 1) {
                flame->dist *= 0.65f;
            } else if (flame->node == 3 || flame->node == 4) {
                flame->offset[2] *= 0.65f;
                flame->dist *= 0.5f;
            }
        }
        flame->dist += 0.1f;
        flame->scale *= 1.3f;
        flame->shape = shape + rand() % 3;
    } else {
        flame->layer = 0;
        Vec3_Scale(flame->color, aura->colorStart, RAND_FLOAT() * 0.2f + 1.0f);
        flame->color[3] = 0.0f;
        rate = 1.0f / flame->timeMax;
        Vec3_Sub(flame->colorStep, aura->colorEnd, flame->color);
        Vec3_Scale(flame->colorStep, flame->colorStep, rate);
        rate = 1.0f / gDashSetting->fadeIn;
        flame->colorStep[3] = alpha * rate;
        if (aura->dir == DIR_UP || aura->dir == DIR_DOWN) {
            flame->up *= 1.7f;
            flame->dist *= 0.9f;
            if (flame->node == 0) {
                flame->dist *= 0.5f;
            } else if (flame->node == 1) {
                flame->dist *= 0.65f;
            } else if (flame->node == 3 || flame->node == 4) {
                flame->offset[2] *= 0.65f;
                flame->dist *= 0.5f;
            }
        } else if (flame->node == 3 || flame->node == 4) {
            flame->dist *= 0.7f;
        }
        flame->dist *= 0.85f;
        flame->scale *= 1.6f;
        flame->shape = shape + rand() % 4;
    }
    if (flame->shape >= CURVE_NUM) {
        flame->shape = CURVE_NUM - 1;
    }
    DashFlame_GetDir(flame->dir, side, flame->shape, flame->up);
    flame->mtx = 0;
    flame->isTurned = rand() % 2;
    flame->isSecond = rand() % 2;
    flame->frame = rand() % (s32)gDashFlameSetting->frameTime;
    return flame;
}

/* Puts an inner flame into the outer one that was added with it. */
void DashFlame_PutInto(DashAura *aura, DashFlame *flame, DashFlame *outer) {
    s32 color = rand() % aura->colorNum;
    f32 size;

    flame->isTurned = outer->isTurned;
    flame->shape = outer->shape;
    flame->time = outer->time * 1.5f;
    flame->timeMax = outer->timeMax * 1.5f;
    flame->widthStep = (DashFlame_GetWidth(flame, 1) - flame->width) / (flame->time * gDashFlameSetting->stepTime);
    flame->heightStep = (DashFlame_GetHeight(flame, 1) - flame->height) / (flame->time * gDashFlameSetting->stepTime);
    flame->dist = outer->dist;
    flame->up = outer->up;
    Vec4_Copy(flame->dir, outer->dir);
    Vec4_Copy(flame->offset, outer->offset);
    size = aura->scale * 4.0f;
    flame->offset[0] -= flame->dir[0] * size;
    flame->offset[1] -= flame->dir[1] * size;
    flame->offset[2] -= flame->dir[2] * size;
    flame->colorStep[0] = (aura->colorInner[color].x - flame->color[0]) / flame->timeMax;
    flame->colorStep[1] = (aura->colorInner[color].y - flame->color[1]) / flame->timeMax;
    flame->colorStep[2] = (aura->colorInner[color].z - flame->color[2]) / flame->timeMax;
}

void DashAura_AddFlame(DashAura *aura, s32 side) {
    VuVec offset;
    VuVec unused;
    s32 step = aura->nodeStep;
    s32 bit;
    s32 isOther;
    s32 isInner;
    f32 range;
    f32 angle;
    s32 right = 4;
    DashFlame *flame;
    DashFlame *inner;

    if (aura->node == 3) {
        range = -25.0f;
        angle = step * range + -40.0f + RAND_FLOAT() * range;
        if (angle <= -180.0f) {
            angle += 360.0f;
        }
    } else if (aura->node == right) {
        range = 25.0f;
        angle = step * range + 40.0f + RAND_FLOAT() * range;
        if (angle >= 180.0f) {
            angle -= 360.0f;
        }
    } else if (aura->node == 3 || aura->node == 6 || aura->node == 8) {
        range = -35.0f;
        angle = step * range + -20.0f + RAND_FLOAT() * range;
        if (angle <= -180.0f) {
            angle += 360.0f;
        }
    } else if (aura->node == right || aura->node == 7 || aura->node == 9) {
        range = 35.0f;
        angle = step * range + 20.0f + RAND_FLOAT() * range;
        if (angle >= 180.0f) {
            angle -= 360.0f;
        }
    } else {
        range = 25.0f;
        angle = step * range + -25.0f + RAND_FLOAT() * range;
        if (step >= 2) {
            angle += 130.0f;
        }
        if (angle >= 180.0f) {
            angle -= 360.0f;
        }
    }
    Vec3_Set(unused, 0.0f, 1.0f, 0.3f);
    Vec3_Normalize(unused, unused);
    Vec3_Scale(offset, aura->sway, aura->scale);
    offset[3] = 1.0f;
    bit = 1 << aura->node;
    if (aura->otherBits & bit) {
        aura->otherBits &= ~bit;
        isOther = 1;
    } else {
        aura->otherBits |= bit;
        isOther = 0;
    }
    flame = DashFlame_Add(aura, side, angle, offset, (aura->flags & AURA_ENDS) ? 0 : isOther, 0);
    if (flame != NULL) {
        isInner = 0;
        if (aura->flameNum < FLAME_SHOWN_MAX) {
            if (aura->flags & AURA_ENDS) {
                isInner = 1;
            } else if (!(aura->flags & AURA_INNER)) {
                if (aura->nodeStep >= 3) {
                    isInner = 1;
                } else if (rand() % 2 == 0) {
                    isInner = 1;
                }
            } else {
                isInner = rand() % 5 == 0;
            }
            if (isInner) {
                inner = DashFlame_Add(aura, side, angle, offset, 0, 1);
                if (inner != NULL) {
                    aura->flags |= AURA_INNER;
                    if (aura->flags & AURA_ENDS) {
                        DashFlame_PutInto(aura, inner, flame);
                    }
                }
            }
        }
        aura->nodeStep++;
        if (aura->nodeStep >= 4) {
            aura->nodeStep = 0;
            if (aura->flags & AURA_ENDS) {
                aura->node--;
                if (aura->node < 0) {
                    aura->node = 7;
                }
            } else {
                aura->node++;
                aura->flags &= ~AURA_INNER;
                if (aura->node >= NODE_NUM) {
                    aura->node = 0;
                    aura->sway[0] = gDashSetting->dir[0] * (RAND_FLOAT() - RAND_FLOAT());
                    aura->sway[1] = gDashSetting->dir[1] * (RAND_FLOAT() - RAND_FLOAT());
                }
            }
        }
    }
}

void DashAura_Begin(DashAura *aura, DashParam *param) {
    VuMtx mtx;
    s32 i;
    s32 j;

    aura->flags = AURA_ON;
    aura->dir = Side_GetDashDir(param->side);
    aura->state = 0;
    aura->param = *param;
    aura->alphaEnd = 48.0f / 255.0f;
    aura->alphaEndInner = 32.0f / 255.0f;
    aura->nodeStep = 0;
    for (i = 0; i < NODE_NUM; i++) {
        Side_GetNodePos(param->side, aura->nodePos[i], gDashSetting->node[i].node);
    }
    aura->sway[0] = gDashSetting->dir[0] * (RAND_FLOAT() - RAND_FLOAT());
    aura->sway[1] = gDashSetting->dir[1] * (RAND_FLOAT() - RAND_FLOAT());
    aura->sway[2] = gDashSetting->dir[2];
    DashAura_GetMtx(mtx, param->side, aura->dir);
    for (j = MTX_NUM - 1; j >= 0; j--) {
        Mtx_Copy(aura->mtx[j], mtx);
    }
    aura->fade = FADE_IN;
    aura->fadeTime = gDashSetting->fadeIn;
    aura->alpha = 0.0f;
    aura->flameNum = 0;
    aura->scale = Side_GetHeight(param->side) / 19.35f;
}

void DashAura_UpdateMtx(DashAura *aura, s32 side) {
    s32 i;

    if (aura->flags & AURA_ENDS) {
        for (i = MTX_NUM - 1; i > 0; i--) {
            Mtx_Copy(aura->mtx[i], aura->mtx[i - 1]);
        }
    } else {
        DashAura_GetMtx(aura->mtx[0], side, aura->dir);
        for (i = MTX_NUM - 1; i > 0; i--) {
            Mtx_Copy(aura->mtx[i], aura->mtx[i - 1]);
        }
    }
}

void DashAura_AddFlames(DashAura *aura, s32 side) {
    s32 num;

    if (aura->flameNum < FLAME_SHOWN_MAX) {
        num = FLAME_ADD_NUM;
        if (aura->flameNum + num > FLAME_SHOWN_MAX) {
            num = FLAME_SHOWN_MAX - aura->flameNum;
        }
        for (; num > 0; num--) {
            DashAura_AddFlame(aura, side);
        }
    }
}

void DashAura_Update(DashAura *aura, s32 side) {
    f32 rate;
    s32 i;

    if (!(aura->flags & AURA_ENDS) && !Aura_IsShown(side)) {
        Aura_CommandSparks(side, 0);
    }
    for (i = 0; i < NODE_NUM; i++) {
        Side_GetNodePos(side, aura->nodePos[i], gDashSetting->node[i].node);
    }
    DashAura_UpdateMtx(aura, side);
    DashAura_AddFlames(aura, side);
    if (aura->fade) {
        if (aura->fade == FADE_IN) {
            rate = 1.0f / gDashSetting->fadeIn;
            aura->alpha += rate;
            if (aura->alpha >= 1.0f) {
                aura->alpha = 1.0f;
                aura->fade = 0;
            }
        } else {
            rate = 1.0f / gDashSetting->fadeOut;
            aura->alpha -= rate;
            if (aura->alpha <= 0.0f) {
                aura->alpha = 0.0f;
                aura->fade = 0;
                aura->flags |= AURA_OVER;
            }
        }
    }
}

void DashFlame_FreeAll(s32 side) {
    DashFlame **link = &gDash->flameUsed;
    DashFlame *flame;

    while (*link != NULL) {
        flame = *link;
        if (flame->side != side) {
            link = &flame->next;
        } else {
            *link = flame->next;
            flame->next = gDash->flameFree;
            gDash->flameFree = flame;
        }
    }
}

void DashFlame_UpdateAll(DashAura *aura, s32 side) {
    VuMtx turn;
    VuMtx mtx;
    VuVec offset;
    VuVec around;
    VuVec wind;
    VuVec drag;
    DashFlame **link;
    DashFlame *flame;

    aura->flameNum = 0;
    DashAura_GetWind(wind, side);
    link = &gDash->flameUsed;
    while (*link != NULL) {
        flame = *link;
        if (flame->side == side) {
            if (flame->time > 0.0f) {
                Mtx_Copy(mtx, aura->mtx[flame->mtx]);
                flame->mtx++;
                if (flame->mtx >= MTX_NUM) {
                    flame->mtx = MTX_NUM - 1;
                }
                Mtx_MulVec4(offset, mtx, flame->offset);
                Vec4_Add(flame->pos, aura->nodePos[flame->node], offset);
                DashFlame_GetAround(flame->around, side, flame->shape, aura->scale * flame->dist);
                DashFlame_GetDir(flame->dir, side, flame->shape, flame->up);
                Mtx_StoreIdentity(turn);
                Mtx_RotateZ(turn, turn, flame->angle / 180.0f * PI);
                Mtx_MulVec4(around, turn, flame->around);
                Mtx_MulVec4(flame->dir, turn, flame->dir);
                Mtx_MulVec4(around, mtx, around);
                Vec4_Add(flame->pos, flame->pos, around);
                flame->pos[3] = 1.0f;
                Mtx_MulVec4(flame->dirWorld, mtx, flame->dir);
                if (!(flame->flags.all & FLAME_ENDS)) {
                    Vec4_Add(flame->dirWorld, flame->dirWorld, wind);
                    Vec3_Normalize(flame->dirWorld, flame->dirWorld);
                }
                flame->width += flame->widthStep;
                flame->height += flame->heightStep;
                if (flame->width < 0.0f) {
                    flame->width = 0.0f;
                }
                if (flame->height < 0.0f) {
                    flame->height = 0.0f;
                }
                if (!(flame->flags.all & FLAME_SECOND_STEP) &&
                    1.0f - flame->time / flame->timeMax > gDashFlameSetting->stepTime) {
                    flame->widthStep = (DashFlame_GetWidth(flame, 2) - flame->width) / flame->time;
                    flame->heightStep = (DashFlame_GetHeight(flame, 2) - flame->height) / flame->time;
                    flame->flags.all |= FLAME_SECOND_STEP;
                }
                if (!(flame->timeMax - flame->time < gDashSetting->fadeIn)) {
                    if (flame->time <= gDashSetting->fadeOut) {
                        if (!(flame->flags.all & FLAME_FADES)) {
                            flame->colorStep[3] = -((flame->color[3] - aura->colorEnd[3])) * (1.0f / (flame->time + 1.0f));
                            flame->flags.all |= FLAME_FADES;
                        }
                    } else {
                        flame->colorStep[3] = 0.0f;
                    }
                }
                Vec4_Add(flame->color, flame->color, flame->colorStep);
                Vec4_Clamp(flame->color, flame->color, 0.0f, 1.0f);
                if (flame->flags.all & FLAME_ENDS) {
                    f32 rate = flame->time / flame->timeMax;

                    rate = rate * (rate * rate * rate);
                    Vec3_Scale(drag, flame->dir,
                               gDashFlameSetting->dragRate * (rate * (flame->offset[3] * aura->scale)));
                    Vec4_Add(flame->offset, flame->offset, drag);
                }
                flame->frame++;
                if (flame->frame >= gDashFlameSetting->frameTime) {
                    flame->frame = 0;
                    flame->isSecond++;
                    if (flame->isSecond >= 2) {
                        flame->isSecond = 0;
                    }
                }
                flame->time -= 1.0f;
                link = &flame->next;
                aura->flameNum++;
            } else {
                *link = flame->next;
                flame->next = gDash->flameFree;
                gDash->flameFree = flame;
            }
        } else {
            link = &flame->next;
        }
    }
}

/* The plane of a flame: along its way and turned to the camera. */
void DashFlame_GetMtx(VuMtx out, f32 *dir, f32 *pos) {
    VuVec axisX;
    VuVec axisY;
    VuVec axisZ;
    VuVec view;
    VuVec lean;
    f32 rate = 0.0f;
    f32 dot;

    view[0] = gCamera->toWorld[0][2];
    view[1] = gCamera->toWorld[1][2];
    view[2] = gCamera->toWorld[2][2];
    view[3] = 1.0f;
    dot = Vec3_Dot(view, dir);
    if (dot < 0.0f) {
        dot = -dot;
        rate = dot * 0.4f;
        Vec3_Set(lean, -view[0], -view[1], -view[2]);
    } else {
        rate = dot * 0.4f;
        Vec3_Set(lean, view[0], view[1], view[2]);
    }
    Vec4_Sub(lean, dir, lean);
    Vec3_Normalize(lean, lean);
    Vec4_Scale(lean, lean, rate);
    Vec4_Add(axisZ, dir, lean);
    Vec3_Normalize(axisZ, axisZ);
    Vec3_Cross(axisX, view, axisZ);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisY, axisZ, axisX);
    Vec3_Normalize(axisY, axisY);
    Mtx_StoreIdentity(out);
    out[0][0] = axisX[0];
    out[1][0] = axisY[0];
    out[2][0] = axisZ[0];
    out[0][1] = axisX[1];
    out[1][1] = axisY[1];
    out[2][1] = axisZ[1];
    out[0][2] = axisX[2];
    out[1][2] = axisY[2];
    out[2][2] = axisZ[2];
    out[3][0] = pos[0];
    out[3][1] = pos[1];
    out[3][2] = pos[2];
}

void DashFlame_DrawAll(DashAura *aura, s32 side, f32 alpha) {
    VuMtx mtx;
    VuVec *corner[2];
    VuVec *st[2][2];
    VuVec *stInner[2];
    VuVec stq[4];
    VuVec world;
    VuVec local;
    DashPos pos[4];
    s32 color[4];
    TexSet *tex;
    DashFlame **link;
    DashFlame *flame;
    DashPacket *packet;
    f32 a;
    s32 z;
    s32 i;

    tex = &gDash->tex[1].tex;
    corner[0] = gDashSetting->corner[0];
    corner[1] = gDashSetting->corner[1];
    st[0][0] = gDashSetting->st[0][0];
    st[0][1] = gDashSetting->st[1][0];
    st[1][0] = gDashSetting->st[0][1];
    st[1][1] = gDashSetting->st[1][1];
    stInner[0] = gDashSetting->stInner[0];
    stInner[1] = gDashSetting->stInner[1];
    for (link = &gDash->flameUsed; *link != NULL; link = &flame->next) {
        s32 isOff;
        f32 width;
        f32 height;
        f32 q;

        flame = *link;
        if (flame->side != side) {
            continue;
        }
        isOff = 0;
        if (flame->flags.all & FLAME_ENDS) {
            isOff = 1;
        }
        if (isOff) {
            continue;
        }
        DashFlame_GetMtx(mtx, flame->dirWorld, flame->pos);
        width = flame->scale * flame->width * flame->widthRate;
        height = flame->scale * flame->height;
        for (i = 0; i < 4; i++) {
            local[0] = corner[flame->isInner][i][0] * width;
            local[1] = corner[flame->isInner][i][1] * flame->scale;
            local[2] = corner[flame->isInner][i][2] * height;
            local[3] = 1.0f;
            if (i >= 2) {
                local[2] *= flame->taper;
            }
            Mtx_MulVec4(world, mtx, local);
            PROJECT_POINT((s32 *)&pos[i], world, 1);
            if ((u32)pos[i].x > SCREEN_MAX) {
                isOff = 1;
                break;
            }
            if ((u32)pos[i].y > SCREEN_MAX) {
                isOff = 1;
                break;
            }
            if (pos[i].z < 0) {
                isOff = 1;
                break;
            }
            q = 1.0f / pos[i].w;
            if (flame->flags.all & FLAME_INNER) {
                Vec4_Scale(stq[i], stInner[flame->isTurned][i], q);
            } else {
                Vec4_Scale(stq[i], st[flame->isSecond][flame->isTurned][i], q);
            }
        }
        if (isOff) {
            continue;
        }
        color[0] = flame->color[0] * 255.0f;
        color[1] = flame->color[1] * 255.0f;
        color[2] = flame->color[2] * 255.0f;
        a = flame->color[3] * 255.0f * aura->alpha * alpha;
        packet = (DashPacket *)gPacketCur;
        gPacketCur += sizeof(DashPacket);
        if (packet == NULL) {
            return;
        }
        packet->prim = PRIM_QUAD;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = PACKET_GIF_QUAD;
        packet->gifRegs = PACKET_QUAD_REGS;
        packet->vtx[0].r = color[0];
        packet->vtx[0].g = color[1];
        packet->vtx[0].b = color[2];
        packet->vtx[0].a = a;
        packet->vtx[0].q = stq[0][2];
        packet->vtx[1].r = color[0];
        packet->vtx[1].g = color[1];
        packet->vtx[1].b = color[2];
        packet->vtx[1].a = a;
        packet->vtx[1].q = stq[1][2];
        packet->vtx[2].r = color[0];
        packet->vtx[2].g = color[1];
        packet->vtx[2].b = color[2];
        packet->vtx[2].a = a;
        packet->vtx[2].q = stq[2][2];
        packet->vtx[3].r = color[0];
        packet->vtx[3].g = color[1];
        packet->vtx[3].b = color[2];
        packet->vtx[3].a = a;
        packet->vtx[3].q = stq[3][2];
        packet->vtx[0].s = stq[0][0];
        packet->vtx[0].t = stq[0][1];
        packet->vtx[1].s = stq[1][0];
        packet->vtx[1].t = stq[1][1];
        packet->vtx[2].s = stq[2][0];
        packet->vtx[2].t = stq[2][1];
        packet->vtx[3].s = stq[3][0];
        packet->vtx[3].t = stq[3][1];
        packet->vtx[0].x = pos[0].x;
        packet->vtx[0].y = pos[0].y;
        packet->vtx[0].z = pos[0].z;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = pos[1].x;
        packet->vtx[1].y = pos[1].y;
        packet->vtx[1].z = pos[1].z;
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = pos[2].x;
        packet->vtx[2].y = pos[2].y;
        packet->vtx[2].z = pos[2].z;
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = pos[3].x;
        packet->vtx[3].y = pos[3].y;
        packet->vtx[3].z = pos[3].z;
        packet->vtx[3].f = 0xFF;
        if (flame->flags.all & FLAME_INNER) {
            packet->tex0 = tex->entry[0].tex0;
        } else if (aura->flags & AURA_COLOR2) {
            packet->tex0 = aura->tex0Moving[flame->tex];
        } else {
            packet->tex0 = aura->tex0;
        }
        z = (pos[0].z + pos[1].z + pos[2].z + pos[3].z) >> 10;
        if (func_00126630()) {
            Packet_Add(packet, z, 1);
        } else {
            Packet_Add(packet, z, flame->layer);
        }
    }
}

void DashAura_SendTex(DashAura *aura) {
    TexSet *tex = &gDash->tex[0].tex;
    DashTex *inner;
    s32 i;

    if (aura->flags & AURA_COLOR2) {
        u64 tex0 = EftTex_AddImage(&tex->entry[8], 1, 0);

        for (i = aura->texStart; i < aura->texStart + aura->texNum; i++) {
            aura->tex0Moving[i - aura->texStart] = tex0 | ((u64)EftTex_AddClut(&tex->entry[i]) << 37);
        }
    } else {
        aura->tex0 = EftTex_AddImage(&tex->entry[0], 1, 0);
        aura->tex0 |= (u64)EftTex_AddClut(&tex->entry[aura->color]) << 37;
    }
    inner = &gDash->tex[1];
    if (!inner->isSent) {
        tex = &gDash->tex[1].tex;
        for (i = 0; i < tex->num; i++) {
            tex->entry[i].tex0 = EftTex_Add(&tex->entry[i], 1, 0);
        }
        inner->isSent = 1;
    }
}

static __inline__ void Color_FromBytes(f32 *out, f32 *color) {
    Vec4_Scale(out, color, 1.0f / 255.0f);
}

static __inline__ DashColor *DashColor_Get1(s32 idx) {
    return &gDashSetting->color[idx];
}

static __inline__ DashColor *DashColor_Get2(s32 idx) {
    return &gDashSetting->color2[idx];
}

void DashAura_SetColor(DashAura *aura, s32 side, s32 color, s32 bits) {
    s32 idx = 0;
    s32 i;

    aura->fighterBits.all = bits;
    aura->flags &= ~AURA_COLOR2;
    if (bits & BITS_COLOR2) {
        aura->flags |= AURA_COLOR2;
        color = 8;
        aura->texNum = 1;
        aura->texStart = 8;
        if (aura->fighterBits.b.bit1 || aura->fighterBits.b.bit2 || aura->fighterBits.b.bit6) {
            aura->texNum = 2;
        } else if (bits & 8) {
            aura->texStart = 10;
            aura->texNum = 2;
        } else if (bits & 0x10) {
            aura->texStart = 12;
            aura->texNum = 2;
        }
    } else if (color >= 8) {
        aura->flags |= AURA_COLOR2;
        aura->texStart = 8;
        aura->texNum = 2;
    }
    aura->color = color;
    aura->color2 = color;
    aura->colorNum = 1;
    if (aura->flags & AURA_COLOR2) {
        aura->colorNum = 2;
    }
    if (aura->fighterBits.all & 2) {
        idx = 0;
    } else if (aura->fighterBits.all & 4) {
        idx = 1;
    } else if (aura->fighterBits.all & 8) {
        idx = 2;
    } else if (aura->fighterBits.all & 0x10) {
        idx = 3;
    } else if (aura->fighterBits.all & 0x40) {
        idx = 4;
    } else if (aura->flags & AURA_COLOR2) {
        idx = 0;
    }
    if (aura->flags & AURA_COLOR2) {
        Color_FromBytes(aura->colorStart, DashColor_Get2(idx)->start);
        Color_FromBytes(aura->colorEnd, DashColor_Get2(idx)->start);
        aura->colorEnd[3] = 0.0f;
    } else {
        Color_FromBytes(aura->colorStart, DashColor_Get1(aura->color)->start);
        Color_FromBytes(aura->colorEnd, DashColor_Get1(aura->color)->start);
        aura->colorEnd[3] = 0.0f;
    }
    for (i = 0; i < 4; i++) {
        if (aura->flags & AURA_COLOR2) {
            Color_FromBytes(&aura->colorInner[i].x, gDashSetting->color2[idx].inner[i]);
        } else {
            s32 part = (aura->color >= 8) ? i : 0;

            Color_FromBytes(&aura->colorInner[i].x, gDashSetting->color[aura->color].inner[part]);
        }
    }
}

void DashAura_SetFighter(DashAura *aura, s32 side) {
    s32 bits = Side_GetAuraBits(side);

    DashAura_SetColor(aura, side, Side_GetAuraColor(side), bits);
    aura->scale = Side_GetHeight(side) / 19.35f;
}

void DashAura_TaskInit(EftTask *task, void *arg) {
    DashParam *param = arg;
    DashAura *aura = task->work;

    memset(aura, 0, sizeof(DashAura));
    DashAura_SetFighter(aura, param->side);
    DashAura_Begin(aura, param);
    gDash->auraNum++;
}

void DashAura_TaskTerm(EftTask *task) {
    DashAura *aura = task->work;
    DashParam *param = &aura->param;

    DashFlame_FreeAll(param->side);
    aura->flags = 0;
    gDash->auraNum--;
    gDash->task[param->side] = NULL;
}

void DashAura_TaskUpdate(EftTask *task) {
    DashAura *aura = task->work;
    DashParam *param = &aura->param;

    if (Side_IsCharaChanged(param->side)) {
        aura->flags |= AURA_10;
    }
    DashAura_SetFighter(aura, param->side);
    aura->flags &= ~AURA_10;
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        DashAura_Update(aura, param->side);
        switch (aura->state) {
            case 0:
                aura->state = 1;
                break;
            case 1:
                aura->state = 2;
                break;
            case 2:
                break;
        }
        DashFlame_UpdateAll(aura, param->side);
    }
    if (aura->flags & AURA_OVER) {
        EftTask_End(task);
    } else {
        DashAura_SendTex(aura);
    }
}

void DashAura_TaskPostUpdate(EftTask *task) {
}

void DashAura_TaskReset(EftTask *task) {
    EftTask_End(task);
}

void DashAura_TaskDraw(EftTask *task) {
    DashAura *aura = task->work;
    DashParam *param = &aura->param;
    f32 alpha = 1.0f;

    if (Side_IsHidden(param->side)) {
        return;
    }
    if (Side_IsInView(param->side) && Side_IsCameraNear(param->side)) {
        alpha = 0.3f;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    DashFlame_DrawAll(aura, param->side, alpha);
    Vu0Cur_Pop();
}

void DashSet_Init(EftTask *task, void *param) {
    s32 i;

    gDash = EftHeap_Alloc(EftHeap_GetCur(), sizeof(DashWork));
    memset(gDash, 0, sizeof(DashWork));
    gDash->num = BtlScene_GetCharCount();
    gDash->flameMax = gDash->num * FLAME_PER_SIDE;
    gDash->flameFree = NULL;
    gDash->flameUsed = NULL;
    gDash->flameNum = 0;
    gDash->flame = EftHeap_Alloc(EftHeap_GetCur(), gDash->flameMax * sizeof(DashFlame));
    memset(gDash->flame, 0, gDash->flameMax * sizeof(DashFlame));
    gDash->task = EftHeap_Alloc(EftHeap_GetCur(), gDash->num * sizeof(EftTask *));
    memset(gDash->task, 0, gDash->num * sizeof(EftTask *));
    gDash->tex[0].file = BtlScene_GetCommonEntry(TEX_FILE);
    gDash->tex[1].file = BtlScene_GetCommonEntry(TEX2_FILE);
    for (i = 0; i < 2; i++) {
        TexSet_Read(&gDash->tex[i].tex, gDash->tex[i].file);
    }
    gDash->setting = (DashSetting *)BtlScene_GetCommonEntry(SETTING_FILE);
    gDashFlameSetting = (DashFlameSetting *)(gDashSetting = gDash->setting);
    for (i = 0; i < gDash->num; i++) {
        gDash->task[i] = NULL;
    }
    DashAura_MakeTables();
    gDashGroup = EftTask_MakeGroup(task, gDash->num, sizeof(DashAura));
}

void DashSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gDash->task);
    EftHeap_Free(EftHeap_GetCur(), gDash->flame);
    EftHeap_Free(EftHeap_GetCur(), gDash);
    gDash = NULL;
}

void DashSet_Update(EftTask *task) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gDash->tex[i].isSent = 0;
    }
}

s32 DashAura_Start(s32 side) {
    EftTask *task = gDash->task[side];

    if (task == NULL) {
        DashParam param;
        EftTask *added;

        param.side = side;
        added = EftTask_Add(gDashGroup, &gDashAuraClass, &param);
        if (added == NULL) {
            return 0;
        }
        gDash->task[side] = added;
    } else {
        DashAura *aura = task->work;

        DashAura_Begin(aura, &aura->param);
    }
    Aura_CommandSparks(side, 0);
    return 1;
}

s32 DashAura_Stop(s32 side) {
    EftTask *task = gDash->task[side];

    if (task != NULL) {
        DashAura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        if (aura->flags & AURA_ENDS) {
            return 0;
        }
        aura->flags |= AURA_ENDS;
        aura->fade = FADE_OUT;
        aura->fadeTime = gDashSetting->fadeOut;
        aura->alpha = 1.0f;
        aura->node = NODE_NUM - 1;
    }
    Aura_CommandSparks(side, 1);
    return 1;
}

s32 DashAura_Kill(s32 side) {
    EftTask *task = gDash->task[side];

    if (task != NULL) {
        DashAura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        aura->flags |= AURA_OVER;
    }
    Aura_CommandSparks(side, 2);
    return 1;
}

s32 DashAura_Command(s32 side, s32 command) {
    if (gDash == NULL) {
        return 0;
    }
    switch (command) {
        case 0:
            DashAura_Start(side);
            break;
        case 1:
            DashAura_Stop(side);
            break;
        case 2:
            DashAura_Kill(side);
            break;
    }
    return 1;
}

s32 DashAura_IsShown(s32 side) {
    s32 isShown = 1;
    EftTask *task;

    if (gDash == NULL) {
        return 0;
    }
    task = gDash->task[side];
    if (task != NULL) {
        DashAura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            isShown = 0;
        }
    } else {
        return 0;
    }
    return isShown;
}

void DashAura_ChangeColor(s32 side, s32 color, s32 bits) {
    EftTask *task;

    if (side >= 2) {
        return;
    }
    if (gDash == NULL) {
        return;
    }
    if (color < 0) {
        return;
    }
    task = gDash->task[side];
    if (task != NULL) {
        DashAura_SetColor(task->work, side, color, bits);
    }
}

DashColor *DashAura_GetColor(s32 color, s32 bits) {
    if (gDash == NULL) {
        return NULL;
    }
    if (color < 0) {
        return NULL;
    }
    if (!(bits & BITS_COLOR2)) {
        if (color >= COLOR_NUM) {
            return NULL;
        }
        return &gDashSetting->color[color];
    }
    if (color >= COLOR2_NUM) {
        return NULL;
    }
    return &gDashSetting->color2[color];
}
