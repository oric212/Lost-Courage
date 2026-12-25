#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The aura of a fighter: flames that rise from ten places of the body, and sparks from twelve. Each picture is a quad
 * of its own; both kinds come from pools that all fighters share.
 */

#define FLAME_NODE_NUM 10
#define SPARK_NODE_NUM 12
#define NEAR_NODE_NUM 7
#define COLOR_NUM 9
#define COLOR2_NUM 5
#define FLAME_PER_SIDE 50
#define SPARK_PER_SIDE 18
#define FLAME_SECOND_MAX 45

#define TEX_FILE 2
#define TEX2_FILE 3
#define SETTING_FILE 8

#define NODE_CENTER 3 /* guess */
#define NODE_TOP 0x11 /* guess */
#define NODE_FOOT 0x30 /* guess */

#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160 /* PRIM, TEX0_1, then RGBAQ, ST, XYZF2 of each corner */
#define PRIM_QUAD 0x5C
#define SCREEN_MAX 0xFFF0

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

/* Aura.flags */
#define AURA_ON 1
#define AURA_OVER 2
#define AURA_HIDDEN 4
#define AURA_NEW 8
#define AURA_10 0x10
#define AURA_SPARKS_ONLY 0x20
#define AURA_40 0x40
#define AURA_COLOR2 0x80 /* one of the second colours, with moving pictures */

/* Aura.fade */
#define FADE_IN 1
#define FADE_OUT 2
#define FADE_END 3

/* Aura.burst */
#define BURST_GROW 1
#define BURST_FULL 2
#define BURST_FALL 3
#define BURST_END 4

#define BITS_COLOR2 0x5E /* of the fighter: these have a second colour */

/* AuraFlame.flags */
#define FLAME_SHOWN 1
#define FLAME_FADES 2
#define FLAME_FOLLOWED 4 /* the next one has begun */
#define FLAME_SECOND_STEP 8
#define FLAME_LAST_STEP 0x10
#define FLAME_GROW 0x20
#define FLAME_40 0x40
#define FLAME_FULL 0x80
#define FLAME_COLOR2 0x100
#define FLAME_SHORT 0x200
#define FLAME_OTHER 0x400
#define FLAME_INNER 0x800
#define FLAME_NONE 0x1000

/* AuraSpark.flags */
#define SPARK_FADES 1
#define SPARK_GROW 2
#define SPARK_FULL 4
#define SPARK_COLOR2 8
#define SPARK_10 0x10

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) AuraVec;

typedef struct {
    f32 min;
    f32 range;
} AuraRange;

typedef struct {
    f32 min;
    f32 range;
    f32 bySpeed;
} AuraRangeSpeed; /* 0xC */

typedef struct {
    AuraRange side;
    AuraRange push;
    AuraRange out;
    f32 turn; /* 0x18 */
    f32 grow;
} AuraKind; /* 0x20 */

/* How a flame looks and moves. */
typedef struct {
    f32 followTime; /* parts of the flame's time */
    f32 stepTime;
    f32 start;
    f32 up;
    f32 dist; /* 0x10: between two flames of one place */
    f32 lean;
    f32 nearRate;
    struct {
        f32 min;
        f32 range;
        f32 minShort;
        f32 unkC;
    } time; /* 0x1C */
    f32 fadeIn; /* 0x2C */
    f32 fadeOut;
    struct {
        f32 base;
        f32 grow;
        f32 bySpeed;
        f32 inner;
        f32 full;
        f32 burst;
    } length; /* 0x34 */
    AuraRange lengthRange; /* 0x4C */
    AuraRange lengthOther;
    AuraRange lengthInner;
    f32 width[4]; /* 0x64 */
    f32 height[4];
    f32 widthRate[3]; /* 0x84 */
    f32 heightRate[3];
    f32 widthColor[4]; /* 0x9C */
    f32 heightColor[4];
    AuraRangeSpeed widthRange[3]; /* 0xBC */
    AuraRangeSpeed taper[3];
    AuraKind kind[3]; /* 0x104 */
    f32 alpha[2]; /* 0x164 */
    f32 alphaRate[4];
    f32 windFlame; /* 0x17C */
    f32 windSpark;
    f32 pushBySpeed;
    f32 follow;
    f32 outBySpeed;
    f32 outUp; /* 0x190 */
} AuraFlameSetting; /* 0x194 */

typedef struct {
    s32 node;
    s32 to; /* the flames stand between both nodes; -1: at the first */
    s32 away; /* they lean away from the middle to here; -1: they do not */
} AuraFlameNode; /* 0xC */

typedef struct {
    s32 node;
    s32 to;
} AuraSparkNode;

typedef struct {
    f32 size;
    f32 speed;
} AuraSparkSize;

typedef struct {
    VuVec start; /* of the flames */
    VuVec inner[4];
    VuVec spark[4]; /* 0x50 */
    VuVec sparkOnly[4];
} AuraColor; /* 0xD0 */

/* The settings, a file. */
typedef struct {
    AuraFlameSetting flame;
    f32 fadeIn; /* 0x194 */
    f32 fadeOut;
    f32 burstTime;
    f32 burstRate; /* 0x1A0 */
    f32 burstLength;
    f32 sizeIn;
    f32 sizeOut;
    f32 alphaIn; /* 0x1B0 */
    f32 alphaOut;
    f32 sparkFadeIn;
    f32 sparkFadeOut;
    AuraRange sparkTime; /* 0x1C0 */
    AuraRange sparkTimeShort;
    f32 sparkDist; /* 0x1D0 */
    f32 sparkTurn;
    f32 sparkSpeedAdd;
    f32 sparkSpeedRate;
    AuraSparkSize sparkSize[2]; /* 0x1E0: with a first or a second colour */
    AuraSparkSize sparkOnlySize[2];
    f32 sparkFull[2]; /* 0x200 */
    f32 sparkGrow[2];
    VuVec corner[2][2][4]; /* 0x210: first or second colours, outer or inner flame */
    VuVec st[2][2][4]; /* 0x310: outer or inner flame, turned or not */
    AuraFlameNode flameNode[FLAME_NODE_NUM]; /* 0x410 */
    s32 nearNode[NEAR_NODE_NUM - 1]; /* 0x488 */
    struct {
        s32 last;
        AuraSparkNode at[SPARK_NODE_NUM];
    } sparkNode; /* 0x4A0 */
    s32 unk504[3];
    AuraColor color[COLOR_NUM]; /* 0x510 */
    AuraColor color2[COLOR2_NUM]; /* 0xC60 */
} AuraSetting; /* 0x1070 */

typedef struct AuraFlame {
    s32 flags;
    u8 isInner;
    u8 kind;
    u8 tex;
    u8 side;
    u8 node; /* 0x8 */
    u8 idx;
    u8 isTurned;
    u8 layer;
    f32 followTime; /* from here on the next one may begin */
    f32 time; /* 0x10: that is left */
    f32 timeMax;
    f32 scale;
    f32 height;
    f32 width; /* 0x20 */
    f32 heightStep;
    f32 widthStep;
    f32 taper;
    f32 length; /* 0x30 */
    f32 rate; /* where between the two nodes */
    f32 burst;
    s32 unk3C;
    VuVec offset; /* 0x40 */
    VuVec pos;
    VuVec color; /* 0x60 */
    VuVec colorStep;
    VuVec dir; /* 0x80 */
    VuVec dirStart;
    VuVec dirTurn; /* 0xA0 */
    VuVec move;
    struct AuraFlame *next; /* 0xC0 */
} AuraFlame; /* 0xD0 */

typedef struct AuraSpark {
    s32 flags;
    u8 side;
    u8 idx;
    u8 node;
    u8 layer;
    f32 time; /* 0x8 */
    f32 timeMax;
    f32 angle; /* 0x10 */
    f32 turn;
    f32 size;
    f32 speed;
    f32 rate; /* 0x20 */
    s32 unk24[3];
    VuVec pos; /* 0x30 */
    VuVec offset;
    VuVec move; /* 0x50 */
    VuVec dir;
    VuVec color; /* 0x70 */
    VuVec colorStep;
    VuVec axis; /* 0x90 */
    struct AuraSpark *next; /* 0xA0 */
} AuraSpark; /* 0xB0 */

typedef struct {
    s32 side;
    s32 isSparksOnly;
} AuraParam;

typedef struct {
    s32 flags;
    s32 unk4;
} AuraSparkState;

/* What Side_GetAuraBits says about the fighter. */
typedef union {
    s32 all;
    struct {
        s32 bit0 : 1;
        s32 bit1 : 1;
        s32 bit2 : 1;
        s32 bit3 : 1;
        s32 bit4 : 1;
    } b;
} AuraBits;

typedef struct {
    s32 flags;
    s32 otherBits; /* one for each place: the next flame is the other kind */
    s32 isAlphaOut;
    s32 isSizeOut;
    AuraBits fighterBits; /* 0x10 */
    s32 color;
    s32 color2;
    s32 colorNum;
    s32 texStart; /* 0x20 */
    s32 texNum;
    s32 begun; /* how many places have flames */
    s32 fade;
    s32 burst; /* 0x30 */
    s32 frame;
    s32 flameNum;
    f32 alpha;
    f32 lengthAdd; /* 0x40 */
    f32 burstTime;
    f32 burstSize;
    f32 alphaMax;
    f32 burstRate; /* 0x50 */
    f32 alpha2;
    f32 alpha2Step;
    f32 size;
    f32 sizeStep; /* 0x60 */
    f32 scale;
    AuraParam param;
    VuVec center; /* 0x70 */
    VuVec prevCenter;
    VuVec node[FLAME_NODE_NUM]; /* 0x90 */
    VuVec prevNode[FLAME_NODE_NUM]; /* 0x130 */
    VuVec nodeTo[FLAME_NODE_NUM]; /* 0x1D0 */
    VuVec nodeAway[FLAME_NODE_NUM]; /* 0x270 */
    VuVec foot; /* 0x310 */
    VuVec top;
    VuVec sparkNode[SPARK_NODE_NUM]; /* 0x330 */
    VuVec colorStart; /* 0x3F0 */
    VuVec colorEnd;
    VuVec colorInner[4]; /* 0x410 */
    VuVec colorSpark[4]; /* 0x450 */
    VuVec colorSparkOnly[4]; /* 0x490 */
    u64 tex0; /* 0x4D0 */
    u64 tex0Moving[6];
    AuraSparkState spark; /* 0x508 */
} Aura; /* 0x510 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} AuraPacket; /* 0x90 */

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} AuraPos;

typedef struct {
    s32 isSent;
    u8 unk4[0x1C];
    void *file; /* 0x20 */
    s32 unk24;
    TexSet tex; /* 0x28 */
} AuraTex; /* 0x230 */

typedef struct {
    s32 num; /* of the fighters */
    s32 flameMax;
    s32 sparkMax;
    AuraFlame *flame;
    AuraFlame *flameFree; /* 0x10 */
    AuraFlame *flameUsed;
    AuraSpark *spark;
    AuraSpark *sparkFree;
    AuraSpark *sparkUsed; /* 0x20 */
    s32 flameNum;
    s32 sparkNum;
    s32 unk2C;
    AuraTex tex[2]; /* 0x30 */
    EftTask **task; /* 0x490 */
    u8 isReady;
    AuraSetting *setting; /* 0x498 */
    s32 unk49C;
} AuraWork; /* 0x4A0 */

typedef struct {
    VuMtx toWorld; /* the camera, from the world to the view */
    VuMtx unk40[3];
    VuMtx toScreen; /* 0x100 */
} AuraCamera;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void Prim_DrawTurnedOffset(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 axisX, f32 axisY, f32 axisZ, f32 axisW, f32 angle,
                   s32 s, s32 t, s32 width, s32 height, s32 arg8, u32 size, s32 arg10, s32 layer, TexSet *tex);
u64 EftTex_AddImage(TexEntry *entry, s32 arg1, s32 arg2);
s32 EftTex_AddClut(TexEntry *entry);
s32 Lightning_Start(s32 side);
s32 Lightning_Stop(s32 side);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
s32 Side_GetAuraBits(s32 side); /* bits about the fighter */
s32 Side_GetAuraColor(s32 side); /* the aura's colour */
void Side_GetModelMove(s32 side, f32 *move);
void Side_GetMoveDir(s32 side, f32 *move);
f32 Side_GetSpeed(s32 side); /* how fast the fighter is (guess) */
f32 Side_GetSpeedY(s32 side);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsInView(s32 side);
s32 Side_GetDashDir(s32 side);
s32 Side_IsCameraNear(s32 side);
s32 Side_IsHidden(s32 side);
s32 Side_IsCharaChanged(s32 side);

void Aura_TaskInit(EftTask *task, void *param);
void Aura_TaskTerm(EftTask *task);
void Aura_TaskUpdate(EftTask *task);
void Aura_TaskPostUpdate(EftTask *task);
void Aura_TaskReset(EftTask *task);
void Aura_TaskDraw(EftTask *task);
void AuraSet_Init(EftTask *task, void *param);
void AuraSet_Term(EftTask *task);
void AuraSet_Update(EftTask *task);
void AuraSet_Reset(EftTask *task);

#define PROJECT_POINT ((s32 (*)(s32 *, f32 *, s32))Vu0Cur_ProjectPoint) /* called with one more argument */

AuraWork *gAura = NULL;
AuraSetting *gAuraSetting = NULL;
AuraFlameSetting *gAuraFlameSetting = NULL;
EftGroup *gAuraGroup = NULL;
extern AuraCamera *gCamera;

EftClass gAuraSetClass = { AuraSet_Update, AuraSet_Init, AuraSet_Term, NULL, AuraSet_Reset };
EftClass gAuraClass = {
    Aura_TaskUpdate, Aura_TaskInit, Aura_TaskTerm, Aura_TaskPostUpdate, Aura_TaskReset, Aura_TaskDraw,
};

/* Against the way the fighter moves, and up. */
void Aura_GetWind(f32 *out, s32 side) {
    VuVec move;

    Side_GetModelMove(side, move);
    Vec4_Scale(move, move, gAuraFlameSetting->windFlame);
    Vec4_Set(out, -move[0], gAuraFlameSetting->up * RAND_FLOAT(), -move[2], 1.0f);
    Vec3_Normalize(out, out);
}

void Aura_GetSparkWind(f32 *out, s32 side) {
    VuVec move;
    s32 state;

    Side_GetModelMove(side, move);
    Vec4_Scale(move, move, gAuraFlameSetting->windSpark);
    state = Side_GetDashDir(side);
    if (state == 3) {
        Vec3_Set(out, 0.0f, 1.0f - Side_GetSpeedY(side), 0.0f);
    } else if (state == 4) {
        Vec3_Set(out, 0.0f, -1.0f - Side_GetSpeedY(side), 0.0f);
    } else {
        Vec3_Set(out, -move[0], gAuraFlameSetting->up * RAND_FLOAT(), -move[2]);
    }
    out[3] = 1.0f;
    Vec3_Normalize(out, out);
}

void Aura_GetPush(Aura *aura, f32 *out, s32 side, f32 burst, f32 rate, f32 push) {
    VuVec move;
    VuVec foot;

    push += gAuraSetting->burstRate * burst * gAuraFlameSetting->pushBySpeed;
    Side_GetMoveDir(side, move);
    move[1] = 0.0f;
    move[3] = 1.0f;
    Vec3_Normalize(move, move);
    if (rand() & 1) {
        push = -push;
    }
    Vec4_Scale(move, move, push);
    Vec4_Set(foot, aura->foot[0], 0.0f, aura->foot[2], 1.0f);
    Vec3_Sub(out, foot, aura->center);
    out[3] = 1.0f;
    Vec3_Normalize(out, out);
    Vec3_Scale(out, out, rate);
    out[0] += move[0];
    out[2] += move[2];
}

/* Against the way the place moves on the body. */
void Aura_GetDrag(Aura *aura, f32 *pos, f32 *out, s32 side, s32 idx) {
    VuVec move;
    VuVec now;
    VuVec prev;

    Vec3_Sub(now, pos, aura->center);
    Vec3_Sub(prev, aura->prevNode[idx], aura->prevCenter);
    Vec3_Sub(move, now, prev);
    move[3] = 1.0f;
    Vec3_Normalize(move, move);
    Vec4_Scale(move, move, sqrtf(Vec3_Dot(move, move)) * gAuraFlameSetting->follow);
    Vec3_Scale(out, move, -1.0f);
    out[3] = 1.0f;
}

/* Away from the middle of the body. */
void Aura_GetOut(Aura *aura, f32 *out, s32 side, s32 idx, f32 burst, f32 rate) {
    VuVec from;
    VuVec diff;
    VuVec dir;
    f32 speed = Side_GetSpeed(side) * gAuraFlameSetting->outBySpeed;
    f32 where = RAND_FLOAT();

    rate += gAuraSetting->burstRate * burst;
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    rate *= 1.0f - speed;
    diff[0] = aura->center[0] - aura->top[0];
    diff[2] = aura->center[2] - aura->top[2];
    from[0] = aura->top[0] + diff[0] * where;
    from[1] = aura->center[1];
    from[2] = aura->top[2] + diff[2] * where;
    from[3] = 0.0f;
    Vec3_Copy(dir, aura->node[idx]);
    dir[3] = 0.0f;
    Vec4_Sub(dir, dir, from);
    Vec3_Normalize(dir, dir);
    Vec4_Set(out, dir[0] * rate, dir[1] * rate * gAuraFlameSetting->outUp, dir[2] * rate, 1.0f);
}

/* `rate`: 1 when it begins, 0 at the end. */
void AuraFlame_Turn(AuraFlame *flame, f32 *pos, f32 rate) {
    VuVec dir;
    VuVec part;
    f32 cube = rate * rate * rate;
    f32 turn = gAuraFlameSetting->kind[flame->kind].turn;

    Vec3_Scale(part, flame->dirStart, (1.0f - cube) * 0.1f * turn);
    Vec3_Add(flame->dir, flame->dir, part);
    Vec3_Scale(part, flame->dirTurn, (1.0f - rate) * 0.08f * turn);
    Vec3_Add(flame->dir, flame->dir, part);
    Vec3_Sub(dir, pos, flame->pos);
    dir[3] = 1.0f;
    Vec3_Normalize(dir, dir);
    Vec3_Scale(part, dir, cube * 0.15f * turn);
    Vec3_Add(flame->dir, flame->dir, part);
    flame->dir[3] = 1.0f;
    Vec3_Normalize(flame->dir, flame->dir);
}

void AuraFlame_Grow(AuraFlame *flame, f32 rate) {
    flame->length += gAuraFlameSetting->length.grow * (1.0f - rate) * gAuraFlameSetting->kind[flame->kind].grow;
    flame->length *= rate * 0.2f + 0.8f;
}

void Aura_GetOffset(Aura *aura, f32 *out, s32 side, s32 idx, f32 rate, f32 rateUp) {
    VuVec from;
    VuVec dir;

    from[0] = aura->top[0];
    from[1] = aura->center[1];
    from[2] = aura->top[2];
    from[3] = 0.0f;
    Vec3_Copy(dir, aura->node[idx]);
    Vec3_Sub(dir, dir, from);
    dir[3] = 1.0f;
    Vec3_Normalize(dir, dir);
    out[0] = dir[0] * rate;
    out[1] = dir[1] * rateUp;
    out[2] = dir[2] * rate;
    out[3] = 0.0f;
}

AuraSpark *AuraSpark_Alloc(void) {
    AuraSpark *spark;

    if (gAura->sparkFree) {
        spark = gAura->sparkFree;
        gAura->sparkFree = spark->next;
    } else if (gAura->sparkNum <= gAura->sparkMax - 1) {
        spark = &gAura->spark[gAura->sparkNum++];
    } else {
        return NULL;
    }
    spark->next = gAura->sparkUsed;
    gAura->sparkUsed = spark;
    spark->flags = 0;
    return spark;
}

void AuraSpark_FreeAll(s32 side) {
    AuraSpark **link = &gAura->sparkUsed;
    AuraSpark *spark;

    while (*link != NULL) {
        spark = *link;
        if (spark->side != side) {
            link = &spark->next;
        } else {
            *link = spark->next;
            spark->next = gAura->sparkFree;
            gAura->sparkFree = spark;
        }
    }
}

s32 AuraSpark_Add(Aura *aura, s32 side, s32 idx, s32 node, f32 *offset, f32 rate) {
    AuraSpark *spark = AuraSpark_Alloc();
    s32 color = rand() % aura->colorNum;
    VuVec dir;
    f32 alpha;

    if (spark == NULL) {
        return 0;
    }
    spark->side = side;
    spark->flags = 0;
    if (aura->flags & AURA_COLOR2) {
        spark->flags = SPARK_COLOR2;
    }
    if (aura->fighterBits.b.bit3 || aura->fighterBits.b.bit4) {
        spark->flags |= SPARK_10;
    }
    if (aura->burst == BURST_GROW) {
        spark->flags |= SPARK_GROW;
    }
    spark->idx = idx;
    spark->node = node;
    spark->time = 0.0f;
    if (spark->flags & SPARK_10) {
        spark->timeMax = gAuraSetting->sparkTimeShort.min + gAuraSetting->sparkTimeShort.range * RAND_FLOAT();
    } else {
        spark->timeMax = gAuraSetting->sparkTime.min + gAuraSetting->sparkTime.range * RAND_FLOAT();
    }
    spark->rate = rate;
    Vec4_Copy(spark->offset, offset);
    Vec4_Set(spark->move, 0.0f, 0.0f, 0.0f, 0.0f);
    spark->layer = 1;
    if (!(aura->flags & AURA_SPARKS_ONLY)) {
        Vec3_Copy(spark->color, aura->colorSpark[color]);
        spark->color[3] = 0.0f;
        alpha = aura->colorSpark[color][3] * aura->alphaMax;
        Aura_GetWind(dir, side);
        if (spark->flags & SPARK_COLOR2) {
            spark->size = gAuraSetting->sparkSize[1].size;
            spark->speed = gAuraSetting->sparkSize[1].speed;
        } else {
            spark->size = gAuraSetting->sparkSize[0].size;
            spark->speed = gAuraSetting->sparkSize[0].speed;
        }
    } else {
        Vec3_Copy(spark->color, aura->colorSparkOnly[color]);
        spark->color[3] = 0.0f;
        alpha = aura->colorSparkOnly[color][3];
        Aura_GetSparkWind(dir, side);
        if (spark->flags & SPARK_COLOR2) {
            spark->size = gAuraSetting->sparkOnlySize[1].size;
            spark->speed = gAuraSetting->sparkOnlySize[1].speed;
        } else {
            spark->size = gAuraSetting->sparkOnlySize[0].size;
            spark->speed = gAuraSetting->sparkOnlySize[0].speed;
        }
    }
    Vec4_Copy(spark->dir, dir);
    spark->dir[3] = 1.0f;
    Vec3_Set(spark->colorStep, 0.0f, 0.0f, 0.0f);
    spark->colorStep[3] = alpha / gAuraSetting->sparkFadeIn;
    Vec4_Set(spark->axis, 0.0f, 0.0f, 1.0f, 1.0f);
    spark->angle = 0.0f;
    spark->turn = gAuraSetting->sparkTurn * PI;
    if (rand() & 1) {
        spark->turn = -spark->turn;
    }
    if (spark->flags & SPARK_FULL) {
        spark->turn *= gAuraSetting->sparkFull[0];
        spark->speed *= gAuraSetting->sparkFull[1];
    } else if (spark->flags & SPARK_GROW) {
        spark->turn *= gAuraSetting->sparkGrow[0];
        spark->speed *= gAuraSetting->sparkGrow[1];
    }
    return 1;
}

/* As many as fit between the two nodes, or only one. */
void AuraSpark_AddAt(Aura *aura, s32 side, s32 idx, u8 isOne) {
    VuVec pos;
    VuVec to;
    VuVec dir;
    VuVec diff;
    VuVec offset;
    s32 num = 1;
    f32 scale;
    f32 dist;
    s32 node;
    s32 nodeTo;
    s32 i;

    memset(offset, 0, sizeof(offset));
    scale = aura->scale;
    dist = gAuraSetting->sparkDist * scale;
    node = gAuraSetting->sparkNode.at[idx].node;
    nodeTo = gAuraSetting->sparkNode.at[idx].to;
    Vec4_Copy(pos, aura->sparkNode[idx]);
    Vec4_Set(dir, 0.0f, 0.0f, 0.0f, 1.0f);
    if (nodeTo >= 0) {
        f32 len;

        Side_GetNodePos(side, to, nodeTo);
        Vec4_Sub(diff, to, pos);
        len = sqrtf(Vec3_Dot(diff, diff));
        Vec4_Copy(dir, diff);
        if (len > dist) {
            num = len / dist + 1.0f;
        }
    }
    for (i = 0; i < num; i++) {
        AuraSpark_Add(aura, side, idx, node, offset, RAND_FLOAT());
        if (isOne) {
            break;
        }
    }
}

void AuraSpark_UpdateAll(Aura *aura, s32 side) {
    VuVec diff;
    VuVec to;
    VuVec part;
    AuraSpark **link;
    AuraSpark *spark;

    memset(diff, 0, sizeof(diff));
    link = &gAura->sparkUsed;
    while (*link != NULL) {
        spark = *link;
        if (spark->side == side) {
            if (!(spark->time < spark->timeMax)) {
                AuraSpark_AddAt(aura, spark->side, spark->idx, 1);
                *link = spark->next;
                spark->next = gAura->sparkFree;
                gAura->sparkFree = spark;
            } else {
                f32 rate;
                f32 fadeOut;

                Vec4_Copy(spark->pos, aura->sparkNode[spark->idx]);
                if (gAuraSetting->sparkNode.at[spark->idx].to >= 0) {
                    Side_GetNodePos(spark->side, to, gAuraSetting->sparkNode.at[spark->idx].to);
                    Vec4_Sub(diff, to, spark->pos);
                    Vec3_Scale(part, diff, spark->rate);
                    Vec4_Add(spark->pos, spark->pos, part);
                }
                spark->pos[3] = 1.0f;
                Vec3_Scale(part, spark->dir, spark->speed);
                Vec4_Add(spark->move, spark->move, part);
                rate = spark->time / spark->timeMax;
                spark->speed += gAuraSetting->sparkSpeedAdd * rate;
                spark->speed *= gAuraSetting->sparkSpeedRate * rate;
                Vec4_Add(spark->pos, spark->pos, spark->move);
                spark->pos[3] = 1.0f;
                spark->angle += spark->turn;
                if (spark->angle >= PI) {
                    spark->angle -= TWO_PI;
                } else if (spark->angle <= -PI) {
                    spark->angle += TWO_PI;
                }
                fadeOut = gAuraSetting->sparkFadeOut;
                if (spark->timeMax - spark->time <= fadeOut) {
                    if (!(spark->flags & SPARK_FADES)) {
                        spark->flags |= SPARK_FADES;
                        spark->colorStep[3] = -spark->color[3] / fadeOut;
                    }
                } else if (spark->time > gAuraSetting->sparkFadeIn) {
                    spark->colorStep[3] = 0.0f;
                }
                spark->color[3] += spark->colorStep[3];
                if (spark->color[3] < 0.0f) {
                    spark->color[3] = 0.0f;
                }
                spark->time += 1.0f;
                link = &spark->next;
            }
        } else {
            link = &spark->next;
        }
    }
}

void AuraSpark_Update(Aura *aura, s32 side, AuraSparkState *state) {
    if (!(state->flags & 1)) {
        s32 i;

        for (i = 0; i < SPARK_NODE_NUM; i++) {
            AuraSpark_AddAt(aura, side, i, 0);
        }
        state->flags |= 1;
    }
    AuraSpark_UpdateAll(aura, side);
}

void AuraSpark_Draw(Aura *aura, s32 side, f32 alpha) {
    f32 rate;
    AuraSpark **link = &gAura->sparkUsed;
    TexSet *tex = &gAura->tex[1].tex;

    if (aura->flags & AURA_SPARKS_ONLY) {
        rate = alpha;
    } else {
        rate = aura->alpha * aura->alpha2 * alpha;
    }
    while (*link != NULL) {
        AuraSpark *spark = *link;

        if (spark->side == side) {
            Prim_DrawTurnedOffset(spark->color[0] * 255.0f, spark->color[1] * 255.0f, spark->color[2] * 255.0f,
                          spark->color[3] * 255.0f * rate, spark->pos[0], spark->pos[1], spark->pos[2], spark->axis[0],
                          spark->axis[1], spark->axis[2], spark->axis[3], spark->angle, 0, 0, 0x40, 0x40, 0,
                          spark->size * 4096.0f, 0, spark->layer, tex);
        }
        link = &spark->next;
    }
}

AuraFlame *AuraFlame_Alloc(void) {
    AuraFlame *flame;

    if (gAura->flameFree) {
        flame = gAura->flameFree;
        gAura->flameFree = flame->next;
    } else if (gAura->flameNum <= gAura->flameMax - 1) {
        flame = &gAura->flame[gAura->flameNum++];
    } else {
        return NULL;
    }
    flame->next = gAura->flameUsed;
    gAura->flameUsed = flame;
    flame->flags = 0;
    return flame;
}

s32 Aura_GetFlameFlags(Aura *aura, s32 side, u8 isInner, u8 isOther) {
    s32 flags = FLAME_INNER;

    if (!isInner) {
        flags = 0;
        if (isOther) {
            flags |= FLAME_OTHER;
        }
    }

    if (aura->flags & AURA_COLOR2) {
        flags |= FLAME_COLOR2;
    }
    if (aura->fighterBits.b.bit3 || aura->fighterBits.b.bit4) {
        flags |= FLAME_SHORT;
    }
    if (aura->burst == BURST_GROW) {
        flags |= FLAME_GROW;
    } else if (aura->burst == BURST_FULL) {
        flags |= FLAME_40;
    }
    if (aura->flags & AURA_SPARKS_ONLY) {
        flags |= FLAME_NONE;
    }
    return flags;
}

f32 AuraFlame_GetTime(s32 flags, f32 burst) {
    f32 *range = &gAuraFlameSetting->time.min;
    f32 time;

    if (flags & FLAME_SHORT) {
        time = range[2] + range[2] * RAND_FLOAT();
    } else {
        time = range[0] + range[1] * RAND_FLOAT();
    }
    if (flags & FLAME_GROW) {
        time *= 1.0f - burst * 0.15f;
    } else if (flags & FLAME_FULL) {
        time *= 0.85f;
    }
    return time;
}

f32 AuraFlame_GetLength(s32 flags, s32 side, f32 rate, f32 burst) {
    f32 *setting = &gAuraFlameSetting->length.base;
    AuraRange *range;
    f32 length = (Side_GetSpeed(side) * setting[2] + setting[0]) * rate;
    s32 isInner = flags & FLAME_INNER;

    if (flags & FLAME_COLOR2) {
        if (isInner) {
            length += setting[3];
        }
    }
    if (flags & FLAME_FULL) {
        length += setting[4];
    } else if (flags & FLAME_GROW) {
        length += setting[5] * burst;
    }
    if (!isInner) {
        if (flags & FLAME_OTHER) {
            range = &gAuraFlameSetting->lengthOther;
        } else {
            range = &gAuraFlameSetting->lengthRange;
        }
    } else {
        range = &gAuraFlameSetting->lengthInner;
    }
    return length * (range->min + range->range * RAND_FLOAT());
}

f32 AuraFlame_GetAlpha(Aura *aura, s32 flags, f32 alpha) {
    s32 isInner = flags & FLAME_INNER;
    f32 *base = gAuraFlameSetting->alpha;
    f32 *rate = gAuraFlameSetting->alphaRate;

    if (!isInner) {
        alpha *= base[0];
    } else {
        alpha *= base[1];
    }
    if (flags & FLAME_FULL) {
        alpha *= rate[2];
    } else if (flags & FLAME_GROW) {
        alpha *= rate[3];
    } else if (!isInner) {
        alpha *= rate[0];
    } else {
        alpha *= rate[1];
    }
    return alpha;
}

/* `step`: 0 when it begins, then three times on its way. */
f32 AuraFlame_GetWidth(AuraFlame *flame, s32 side, s32 step) {
    f32 *base = gAuraFlameSetting->width;
    f32 *rate = gAuraFlameSetting->widthRate;
    f32 *byColor = gAuraFlameSetting->widthColor;
    AuraRangeSpeed *range = &gAuraFlameSetting->widthRange[flame->kind];
    f32 width = base[step];
    f32 part;

    if (flame->flags & FLAME_NONE) {
        return 0.0f;
    }
    if (flame->flags & FLAME_COLOR2) {
        width *= !(flame->flags & FLAME_INNER) ? byColor[2] : byColor[3];
    } else {
        width *= !(flame->flags & FLAME_INNER) ? byColor[0] : byColor[1];
    }
    if (flame->flags & FLAME_FULL) {
        width *= rate[0];
    } else if (flame->flags & FLAME_GROW) {
        width *= rate[1];
    } else if (flame->flags & FLAME_40) {
        width *= rate[2];
    }
    part = range->min + range->range * RAND_FLOAT();
    part += Side_GetSpeed(side) * range->bySpeed;
    if (part > 1.0f) {
        part = 1.0f;
    }
    return width * part;
}

f32 AuraFlame_GetHeight(AuraFlame *flame, s32 side, s32 step) {
    f32 height = gAuraFlameSetting->height[step];

    if (flame->flags & FLAME_NONE) {
        return 0.0f;
    }
    if (flame->flags & FLAME_COLOR2) {
        if (!(flame->flags & FLAME_INNER)) {
            height *= gAuraFlameSetting->heightColor[2];
        } else {
            height *= gAuraFlameSetting->heightColor[2];
        }
    } else {
        height *= gAuraFlameSetting->heightColor[0];
    }
    if (flame->flags & FLAME_FULL) {
        height *= gAuraFlameSetting->heightRate[0];
    } else if (flame->flags & FLAME_GROW) {
        height *= gAuraFlameSetting->heightRate[1];
    } else if (flame->flags & FLAME_40) {
        height *= gAuraFlameSetting->heightRate[2];
    }
    return height;
}

f32 AuraFlame_GetTaper(AuraFlame *flame, s32 side) {
    AuraRangeSpeed *range = &gAuraFlameSetting->taper[flame->kind];
    f32 taper = range->min + range->range * RAND_FLOAT();

    taper -= Side_GetSpeed(side) * range->bySpeed;
    if (!(flame->flags & FLAME_INNER)) {
        if (taper < 0.65f) {
            taper = 0.65f;
        }
    } else {
        if (taper < 0.9f) {
            taper = 0.9f;
        }
    }
    return taper;
}

s32 AuraFlame_Add(Aura *aura, s32 side, s32 idx, f32 *pos, f32 *offset, u8 isOther, f32 rate, u8 isInner) {
    AuraFlame *flame = AuraFlame_Alloc();
    VuVec wind;
    AuraVec push = { { 0.0f, 0.0f, 0.0f, 0.0f } };
    AuraVec drag = { { 0.0f, 0.0f, 0.0f, 0.0f } };
    AuraVec out = { { 0.0f, 0.0f, 0.0f, 0.0f } };
    VuVec diff;
    s32 color;
    f32 size;
    f32 alphaMax;
    f32 burst;
    f32 time;
    AuraKind *kind;
    f32 sideRate;
    f32 pushRate;
    f32 outRate;

    color = rand() % aura->colorNum;
    if (flame == NULL) {
        return 0;
    }
    size = aura->burstSize;
    alphaMax = aura->alphaMax;
    burst = aura->burstRate;
    flame->side = side;
    flame->idx = idx;
    flame->node = gAuraSetting->flameNode[idx].node;
    flame->flags = Aura_GetFlameFlags(aura, side, isInner, isOther);
    if (!isInner) {
        flame->isInner = 0;
        if (flame->flags & FLAME_OTHER) {
            flame->kind = 1;
        } else {
            flame->kind = 0;
        }
    } else {
        flame->isInner = 1;
        flame->kind = 2;
    }
    flame->timeMax = flame->time = AuraFlame_GetTime(flame->flags, burst);
    Vec4_Copy(flame->offset, offset);
    flame->rate = rate;
    flame->length = AuraFlame_GetLength(flame->flags, side, alphaMax, burst);
    flame->burst = size * burst;
    flame->scale = aura->scale * alphaMax;
    flame->height = AuraFlame_GetHeight(flame, side, 0);
    flame->width = AuraFlame_GetWidth(flame, side, 0);
    time = flame->timeMax * gAuraFlameSetting->stepTime;
    flame->heightStep = (AuraFlame_GetHeight(flame, side, 1) - flame->height) / time;
    flame->widthStep = (AuraFlame_GetWidth(flame, side, 1) - flame->width) / time;
    flame->taper = AuraFlame_GetTaper(flame, side);
    Aura_GetWind(wind, side);
    Aura_GetDrag(aura, pos, drag.f, side, idx);
    if (flame->flags & FLAME_COLOR2) {
        flame->tex = rand() % aura->texNum;
    }
    if (!(flame->flags & FLAME_INNER)) {
        flame->layer = 0;
        Vec3_Scale(flame->color, aura->colorStart, RAND_FLOAT() * 0.2f + 1.0f);
        flame->color[3] = 0.0f;
        Vec4_Sub(diff, aura->colorEnd, flame->color);
        Vec3_Scale(flame->colorStep, diff, 1.0f / flame->timeMax);
        flame->colorStep[3] =
            AuraFlame_GetAlpha(aura, flame->flags, aura->colorStart[3]) * alphaMax / gAuraFlameSetting->fadeIn;
    } else {
        flame->layer = 1;
        Vec3_Scale(flame->color, aura->colorInner[color], 1.0f);
        flame->color[3] = 0.0f;
        Vec4_Sub(diff, aura->colorInner[color], flame->color);
        Vec3_Scale(flame->colorStep, diff, 1.0f / flame->timeMax);
        flame->colorStep[3] =
            AuraFlame_GetAlpha(aura, flame->flags, aura->colorInner[color][3]) * alphaMax / gAuraFlameSetting->fadeIn;
    }
    kind = &gAuraFlameSetting->kind[flame->kind];
    sideRate = kind->side.min + kind->side.range * RAND_FLOAT();
    pushRate = kind->push.min + kind->push.range * RAND_FLOAT();
    outRate = kind->out.min + kind->out.range * RAND_FLOAT();
    Aura_GetPush(aura, push.f, side, flame->burst, sideRate, pushRate);
    Aura_GetOut(aura, out.f, side, flame->idx, flame->burst, outRate);
    Vec4_Add(flame->dirTurn, wind, drag.f);
    Vec3_Normalize(flame->dirTurn, flame->dirTurn);
    Vec4_Add(wind, wind, push.f);
    Vec4_Add(wind, wind, drag.f);
    Vec3_Normalize(wind, wind);
    Vec4_Add(flame->dir, out.f, wind);
    Vec3_Normalize(flame->dir, flame->dir);
    Vec4_Copy(flame->dirStart, flame->dir);
    Vec4_Sub(flame->dirTurn, flame->dir, flame->dirTurn);
    Vec3_Normalize(flame->dirTurn, flame->dirTurn);
    Vec3_Scale(flame->move, flame->dir, gAuraFlameSetting->start);
    Vec4_Add(flame->pos, pos, offset);
    Vec4_Add(flame->pos, flame->pos, flame->move);
    flame->pos[3] = 1.0f;
    flame->followTime = flame->timeMax * gAuraFlameSetting->followTime;
    flame->isTurned = rand() % 2;
    return 1;
}

s32 AuraFlame_AddAt(Aura *aura, s32 side, s32 idx, u8 isOne) {
    VuVec pos;
    VuVec to;
    VuVec dir;
    VuVec diff;
    VuVec offset;
    VuVec part;
    VuVec out;
    s32 isAdded = 0;
    s32 num = 1;
    f32 scale = aura->scale;
    f32 dist = gAuraFlameSetting->dist * scale;
    s32 nodeTo;
    s32 i;

    Vec4_Copy(pos, aura->node[idx]);
    Vec4_Set(dir, 0.0f, 0.0f, 0.0f, 1.0f);
    nodeTo = gAuraSetting->flameNode[idx].to;
    if (nodeTo >= 0) {
        f32 len;

        Side_GetNodePos(side, to, nodeTo);
        Vec4_Sub(diff, to, pos);
        len = sqrtf(Vec3_Dot(diff, diff));
        Vec4_Copy(dir, diff);
        if (len > dist) {
            num = len / dist + 1.0f;
        }
    }
    for (i = 0; i < num; i++) {
        f32 rate;
        s32 bit;
        s32 isOther;

        if (idx < 2) {
            rate = RAND_FLOAT() * 0.4f + 0.3f;
        } else {
            rate = RAND_FLOAT();
        }
        Vec3_Scale(part, dir, rate);
        Aura_GetOffset(aura, out, side, idx, RAND_FLOAT() * 0.05f + 0.3f, RAND_FLOAT() * 0.05f + 0.3f);
        Vec4_Scale(out, out, scale);
        Vec3_Copy(offset, out);
        bit = 1 << idx;
        if (aura->otherBits & bit) {
            aura->otherBits &= ~bit;
            isOther = 1;
        } else {
            aura->otherBits |= bit;
            isOther = 0;
        }
        if (aura->burst == BURST_GROW || aura->burst == BURST_FULL) {
            isOther = 0;
            if (idx >= 6) {
                isOther = 1;
            }
        }
        isAdded = AuraFlame_Add(aura, side, idx, pos, offset, isOther, rate, 0);
        if (isAdded) {
            aura->flameNum++;
            if (aura->flameNum < FLAME_SECOND_MAX) {
                if (idx < 2 || !(rand() & 1)) {
                    if (AuraFlame_Add(aura, side, idx, pos, offset, 0, rate, 1)) {
                        aura->flameNum++;
                    }
                }
            }
        }
        if (isOne) {
            break;
        }
    }
    return isAdded;
}

void Aura_Begin(Aura *aura, AuraParam *param, u8 isNew) {
    aura->flags |= AURA_ON;
    if (param->isSparksOnly) {
        aura->flags |= AURA_SPARKS_ONLY;
    } else {
        aura->flags |= AURA_10;
    }
    if (isNew) {
        aura->fade = FADE_IN;
        aura->burst = 0;
        aura->burstRate = 0.0f;
        aura->burstSize = 1.0f;
        aura->isAlphaOut = 0;
        aura->alpha2 = 1.0f;
        aura->alpha2Step = 0.0f;
        aura->isSizeOut = 0;
        aura->size = 1.0f;
        aura->sizeStep = 0.0f;
    }
}

void AuraFlame_FreeAll(s32 side) {
    AuraFlame **link = &gAura->flameUsed;
    AuraFlame *flame;

    while (*link != NULL) {
        flame = *link;
        if (flame->side != side) {
            link = &flame->next;
        } else {
            *link = flame->next;
            flame->next = gAura->flameFree;
            gAura->flameFree = flame;
        }
    }
}

void AuraFlame_UpdateAll(Aura *aura, s32 side) {
    VuVec pos;
    VuVec from;
    VuVec to;
    VuVec diff;
    VuVec part;
    AuraFlame **link = &gAura->flameUsed;
    AuraFlame *flame;

    while (*link != NULL) {
        flame = *link;
        if (flame->side == side) {
            if (flame->time > 0.0f) {
                f32 rate;

                Vec4_Copy(from, aura->node[flame->idx]);
                Vec4_Copy(pos, from);
                if (gAuraSetting->flameNode[flame->idx].to >= 0) {
                    Vec4_Copy(to, aura->nodeTo[flame->idx]);
                    Vec4_Sub(diff, to, from);
                    Vec3_Scale(part, diff, flame->rate);
                    Vec4_Add(pos, pos, part);
                }
                Vec4_Add(pos, pos, flame->offset);
                rate = flame->time / flame->timeMax;
                AuraFlame_Turn(flame, pos, rate);
                AuraFlame_Grow(flame, rate);
                Vec3_Scale(part, flame->dir, flame->length + aura->lengthAdd);
                Vec3_Add(flame->move, flame->move, part);
                Vec4_Add(flame->pos, pos, flame->move);
                flame->pos[3] = 1.0f;
                flame->height += flame->heightStep;
                flame->width += flame->widthStep;
                if (flame->height < 0.0f) {
                    flame->height = 0.0f;
                }
                if (flame->width < 0.0f) {
                    flame->width = 0.0f;
                }
                if (!(flame->flags & FLAME_SECOND_STEP) &&
                    1.0f - flame->time / flame->timeMax > gAuraFlameSetting->stepTime) {
                    flame->heightStep = (AuraFlame_GetHeight(flame, flame->side, 2) - flame->height) / flame->time;
                    flame->widthStep = (AuraFlame_GetWidth(flame, flame->side, 2) - flame->width) / flame->time;
                    flame->flags |= FLAME_SECOND_STEP;
                }
                if (!(flame->flags & FLAME_SHOWN) && flame->timeMax - flame->time >= gAuraFlameSetting->fadeIn) {
                    flame->colorStep[3] = 0.0f;
                    flame->flags |= FLAME_SHOWN;
                }
                if (!(flame->flags & FLAME_FADES) && flame->time <= gAuraFlameSetting->fadeOut) {
                    flame->colorStep[3] = -((flame->color[3] - aura->colorEnd[3]) * (1.0f / (flame->time + 1.0f)));
                    flame->flags |= FLAME_FADES;
                }
                Vec4_Add(flame->color, flame->color, flame->colorStep);
                Vec4_Clamp(flame->color, flame->color, 0.0f, 1.0f);
                flame->time -= 1.0f;
                if (flame->time <= flame->followTime) {
                    if (!(flame->flags & FLAME_LAST_STEP)) {
                        flame->heightStep = (AuraFlame_GetHeight(flame, flame->side, 3) - flame->height) / flame->time;
                        flame->widthStep = (AuraFlame_GetWidth(flame, flame->side, 3) - flame->width) / flame->time;
                        flame->flags |= FLAME_LAST_STEP;
                    }
                    if (!(flame->flags & FLAME_FOLLOWED)) {
                        if (flame->flags & FLAME_INNER) {
                            flame->flags |= FLAME_FOLLOWED;
                        } else if (AuraFlame_AddAt(aura, flame->side, flame->idx, 1)) {
                            flame->flags |= FLAME_FOLLOWED;
                        }
                    }
                }
                link = &flame->next;
            } else if (!(flame->flags & FLAME_FOLLOWED)) {
                if (AuraFlame_AddAt(aura, flame->side, flame->idx, 1)) {
                    flame->flags |= FLAME_FOLLOWED;
                }
            } else {
                *link = flame->next;
                flame->next = gAura->flameFree;
                gAura->flameFree = flame;
                aura->flameNum--;
            }
        } else {
            link = &flame->next;
        }
    }
}

void Aura_Update(Aura *aura, s32 side) {
    f32 step;

    while (aura->begun < FLAME_NODE_NUM) {
        AuraFlame_AddAt(aura, side, aura->begun, 0);
        aura->begun++;
    }
    if (aura->burst) {
        if (aura->burst == BURST_GROW) {
            aura->burstRate += 0.15f;
            aura->burstSize = 1.2f;
            if (aura->burstRate >= 1.0f) {
                aura->burstRate = 1.0f;
            }
        } else if (aura->burst == BURST_FULL) {
            aura->burstRate = 1.0f;
            aura->burstTime += 1.0f;
            if (aura->burstTime >= gAuraSetting->burstTime) {
                aura->burst = BURST_FALL;
                aura->burstTime = 0.0f;
                aura->isAlphaOut = 1;
                aura->isSizeOut = 1;
            }
        } else {
            aura->burstRate -= 0.1f;
            if (aura->burstRate <= 0.0f) {
                aura->burstRate = 0.0f;
                aura->burstSize -= 0.2f;
                if (aura->burstSize <= 1.0f) {
                    aura->burstSize = 1.0f;
                }
            }
            if (aura->burstSize <= 1.0f && aura->burstRate <= 0.0f) {
                aura->burst = 0;
            }
        }
    }
    aura->lengthAdd = gAuraSetting->burstLength * aura->burstRate;
    if (aura->isAlphaOut == 1) {
        if (aura->alpha2 > 0.0f) {
            aura->alpha2 -= 1.0f / gAuraSetting->alphaOut;
            if (aura->alpha2 <= 0.0f) {
                aura->alpha2 = 0.0f;
                aura->alpha2Step = 0.0f;
                aura->isAlphaOut = 0;
            }
        }
    } else if (aura->alpha2 < 1.0f) {
        aura->alpha2Step += 1.0f / gAuraSetting->alphaIn;
        aura->alpha2 += aura->alpha2Step;
        if (aura->alpha2 >= 1.0f) {
            aura->alpha2 = 1.0f;
            aura->alpha2Step = 0.0f;
        }
    }
    if (aura->isSizeOut == 1) {
        if (aura->size > 0.0f) {
            aura->size -= 1.0f / gAuraSetting->sizeOut;
            if (aura->size <= 0.0f) {
                aura->size = 0.0f;
                aura->sizeStep = 0.0f;
                aura->isSizeOut = 0;
            }
        }
    } else if (aura->size < 1.0f) {
        aura->sizeStep += 1.0f / gAuraSetting->sizeIn;
        aura->size += aura->sizeStep;
        if (aura->size >= 1.0f) {
            aura->size = 1.0f;
            aura->sizeStep = 0.0f;
        }
    }
    if (aura->fade) {
        if (aura->fade == FADE_IN) {
            step = 1.0f / gAuraSetting->fadeIn;
            aura->alpha += step;
            if (aura->alpha >= 1.0f) {
                aura->alpha = 1.0f;
                aura->fade = 0;
            }
        } else {
            step = 1.0f / gAuraSetting->fadeOut;
            aura->alpha -= step;
            if (aura->alpha <= 0.0f) {
                if (aura->fade == FADE_END) {
                    aura->flags |= AURA_OVER;
                }
                aura->alpha = 0.0f;
                aura->fade = 0;
            }
        }
    }
    AuraFlame_UpdateAll(aura, side);
}

/* Stands along `dir` and is turned to the camera. */
void AuraFlame_GetMtx(VuMtx out, f32 *dir, f32 *pos) {
    VuVec lean;
    VuVec axisX;
    VuVec axisY;
    VuVec axisZ;
    VuVec view;
    f32 rate = 0.0f;
    f32 dot;

    view[0] = gCamera->toWorld[0][2];
    view[1] = gCamera->toWorld[1][2];
    view[2] = gCamera->toWorld[2][2];
    view[3] = 1.0f;
    dot = Vec3_Dot(view, dir);
    if (dot < 0.0f) {
        dot = -dot;
        rate = dot * gAuraFlameSetting->lean;
        Vec3_Scale(lean, view, -1.0f);
        lean[3] = 1.0f;
    } else {
        rate = dot * gAuraFlameSetting->lean;
        Vec3_Copy(lean, view);
        lean[3] = 1.0f;
    }
    Vec4_Sub(lean, dir, lean);
    Vec3_Normalize(lean, lean);
    Vec3_Scale(lean, lean, rate);
    axisZ[0] = dir[0] + lean[0];
    axisZ[1] = dir[1] + lean[1];
    axisZ[2] = dir[2] + lean[2];
    axisZ[3] = 1.0f;
    Vec3_Normalize(axisZ, axisZ);
    Vec3_Cross(axisX, view, axisZ);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisY, axisX, axisZ);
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

/* How much is seen of a corner: less near the body. */
f32 Aura_GetNearAlpha(s32 side, f32 *pos, VuVec *node, f32 scale) {
    VuVec diff;
    f32 near[2] = { -1.0f, -1.0f }; /* the two shortest */
    f32 dist = 0.0f;
    f32 rate = 1.0f;
    f32 max;
    s32 i;

    for (i = 0; i < NEAR_NODE_NUM; i++) {
        Vec4_Sub(diff, pos, node[i]);
        if (i == 0) {
            dist = sqrtf(Vec3_Dot(diff, diff));
        } else {
            f32 len = sqrtf(Vec3_Dot(diff, diff));

            if (len < dist) {
                dist = len;
            }
        }
        if (near[0] < 0.0f) {
            near[0] = dist;
        } else if (near[1] < 0.0f) {
            if (dist < near[0]) {
                near[1] = near[0];
                near[0] = dist;
            } else {
                near[1] = dist;
            }
        } else if (dist < near[0]) {
            near[1] = near[0];
            near[0] = dist;
        } else if (dist < near[1]) {
            near[1] = dist;
        }
    }
    dist = near[0] * gAuraFlameSetting->nearRate + near[1] * (1.0f - gAuraFlameSetting->nearRate);
    max = scale * 4.5f;
    if (dist < max) {
        rate = dist / max;
        max = rate * rate;
        max *= rate;
        rate = max * max;
    }
    return rate * 0.5f + 0.5f;
}

void AuraFlame_DrawAll(Aura *aura, s32 side, f32 alpha) {
    VuMtx mtx;
    VuVec *corner[2];
    VuVec *st[2][2];
    VuVec stq[4];
    VuVec dir;
    VuVec dirUnit;
    VuVec world;
    VuVec local;
    VuVec view;
    VuVec lean;
    s32 color[4];
    AuraPos pos[4];
    f32 near[4];
    s32 cornerAlpha[4];
    VuVec node[NEAR_NODE_NUM];
    TexSet *tex;
    AuraFlame **link;
    AuraFlame *flame;
    f32 rate;
    AuraPacket *packet;
    s32 z;
    s32 i;

    view[0] = gCamera->toWorld[0][2];
    view[1] = gCamera->toWorld[1][2];
    view[2] = gCamera->toWorld[2][2];
    view[3] = 1.0f;
    tex = &gAura->tex[1].tex;
    if (aura->flags & AURA_COLOR2) {
        corner[0] = gAuraSetting->corner[1][0];
        corner[1] = gAuraSetting->corner[1][1];
    } else {
        corner[0] = gAuraSetting->corner[0][0];
        corner[1] = gAuraSetting->corner[0][1];
    }
    st[0][0] = gAuraSetting->st[0][0];
    st[0][1] = gAuraSetting->st[0][1];
    st[1][0] = gAuraSetting->st[1][0];
    st[1][1] = gAuraSetting->st[1][1];
    for (i = 0; i < NEAR_NODE_NUM; i++) {
        Side_GetNodePos(side, node[i], gAuraSetting->nearNode[i]);
    }
    link = &gAura->flameUsed;
    rate = aura->alpha * aura->alpha2 * alpha;
    for (; *link != NULL; link = &flame->next) {
        s32 isOff;
        f32 width;
        f32 height;

        flame = *link;
        if (flame->side != side) {
            continue;
        }
        isOff = 0;
        dir[0] = flame->dir[0];
        dir[1] = flame->dir[1];
        dir[2] = flame->dir[2];
        dir[3] = 1.0f;
        if (gAuraSetting->flameNode[flame->idx].away >= 0) {
            f32 dot = fabsf(Vec3_Dot(view, dir));

            Vec4_Sub(lean, aura->nodeAway[flame->idx], aura->center);
            lean[1] = 0.0f;
            Vec3_Normalize(lean, lean);
            dir[0] += lean[0] * dot * 0.5f;
            dir[2] += lean[2] * dot * 0.5f;
        }
        Vec3_Normalize(dirUnit, dir);
        AuraFlame_GetMtx(mtx, dirUnit, flame->pos);
        width = flame->width * flame->scale * aura->size;
        height = flame->height * flame->scale * aura->size;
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
            Vec4_Scale(stq[i], st[flame->isInner][flame->isTurned][i], 1.0f / pos[i].w);
            near[i] = Aura_GetNearAlpha(flame->side, world, node, aura->scale);
            if (i < 2) {
                near[i] *= 0.1f;
            }
        }
        if (isOff) {
            continue;
        }
        color[0] = flame->color[0] * 255.0f;
        color[1] = flame->color[1] * 255.0f;
        color[2] = flame->color[2] * 255.0f;
        for (i = 0; i < 4; i++) {
            cornerAlpha[i] = near[i] * (flame->color[3] * 255.0f * rate);
        }
        packet = (AuraPacket *)gPacketCur;
        gPacketCur += sizeof(AuraPacket);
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
        packet->vtx[0].a = cornerAlpha[0];
        packet->vtx[0].q = stq[0][2];
        packet->vtx[1].r = color[0];
        packet->vtx[1].g = color[1];
        packet->vtx[1].b = color[2];
        packet->vtx[1].a = cornerAlpha[1];
        packet->vtx[1].q = stq[1][2];
        packet->vtx[2].r = color[0];
        packet->vtx[2].g = color[1];
        packet->vtx[2].b = color[2];
        packet->vtx[2].a = cornerAlpha[2];
        packet->vtx[2].q = stq[2][2];
        packet->vtx[3].r = color[0];
        packet->vtx[3].g = color[1];
        packet->vtx[3].b = color[2];
        packet->vtx[3].a = cornerAlpha[3];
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
        if (flame->flags & FLAME_INNER) {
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

void Aura_SendTex(Aura *aura) {
    TexSet *tex = &gAura->tex[0].tex;
    AuraTex *spark;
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
    spark = &gAura->tex[1];
    if (!spark->isSent) {
        tex = &gAura->tex[1].tex;
        for (i = 0; i < tex->num; i++) {
            tex->entry[i].tex0 = EftTex_Add(&tex->entry[i], 1, 0);
        }
        spark->isSent = 1;
    }
}

void Aura_PreloadSide(s32 side) {
    if (Side_GetAuraBits(side) & 0xC) {
        Lightning_Start(side);
    } else {
        Lightning_Stop(side);
    }
}

static __inline__ void Color_FromBytes(f32 *out, f32 *color) {
    Vec4_Scale(out, color, 1.0f / 255.0f);
}

static __inline__ AuraColor *Aura_Color1(s32 idx) {
    return &gAuraSetting->color[idx];
}

static __inline__ AuraColor *Aura_Color2(s32 idx) {
    return &gAuraSetting->color2[idx];
}

void Aura_SetColor(Aura *aura, s32 side, s32 color, s32 bits) {
    s32 idx = 0;
    s32 i;

    aura->fighterBits.all = bits;
    aura->flags &= ~AURA_COLOR2;
    if (bits & BITS_COLOR2) {
        aura->flags |= AURA_COLOR2;
        color = 8;
        aura->texNum = 1;
        aura->texStart = 8;
        if (bits & 0x46) {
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
    if (bits & 2) {
        idx = 0;
    } else if (bits & 4) {
        idx = 1;
    } else if (bits & 8) {
        idx = 2;
    } else if (bits & 0x10) {
        idx = 3;
    } else if (bits & 0x40) {
        idx = 4;
    } else if (aura->flags & AURA_COLOR2) {
        idx = 0;
    }
    if (aura->flags & AURA_COLOR2) {
        Color_FromBytes(aura->colorStart, Aura_Color2(idx)->start);
        Color_FromBytes(aura->colorEnd, Aura_Color2(idx)->start);
        aura->colorEnd[3] = 0.0f;
    } else {
        Color_FromBytes(aura->colorStart, Aura_Color1(aura->color)->start);
        Color_FromBytes(aura->colorEnd, Aura_Color1(aura->color)->start);
        aura->colorEnd[3] = 0.0f;
    }
    for (i = 0; i < 4; i++) {
        if (aura->flags & AURA_COLOR2) {
            Color_FromBytes(aura->colorInner[i], gAuraSetting->color2[idx].inner[i]);
            Color_FromBytes(aura->colorSpark[i], gAuraSetting->color2[idx].spark[i]);
            Color_FromBytes(aura->colorSparkOnly[i], gAuraSetting->color2[idx].sparkOnly[i]);
        } else {
            s32 part = (aura->color >= 8) ? i : 0;

            Color_FromBytes(aura->colorInner[i], gAuraSetting->color[aura->color].inner[part]);
            Color_FromBytes(aura->colorSpark[i], gAuraSetting->color[aura->color].spark[part]);
            Color_FromBytes(aura->colorSparkOnly[i], gAuraSetting->color[aura->color].sparkOnly[part]);
        }
    }
}

void Aura_SetFighter(Aura *aura, s32 side) {
    s32 bits = Side_GetAuraBits(side);

    Aura_SetColor(aura, side, Side_GetAuraColor(side), bits);
    aura->scale = Side_GetHeight(side) / 19.35f;
    if (aura->scale < 0.7f) {
        aura->scale = 0.7f;
    }
}

void Aura_TaskInit(EftTask *task, void *arg) {
    AuraParam *param = arg;
    Aura *aura = task->work;

    memset(aura, 0, sizeof(Aura));
    aura->param = *param;
    aura->alphaMax = 1.0f;
    aura->alpha = 0.0f;
    aura->flags |= AURA_NEW;
    aura->begun = 0;
    aura->flameNum = 0;
    Aura_SetFighter(aura, param->side);
    Aura_Begin(aura, param, 1);
}

void Aura_TaskTerm(EftTask *task) {
    Aura *aura = task->work;
    AuraParam *param = &aura->param;

    aura->flags = 0;
    AuraFlame_FreeAll(param->side);
    AuraSpark_FreeAll(param->side);
    gAura->task[param->side] = NULL;
}

void Aura_TaskUpdate(EftTask *task) {
    Aura *aura = task->work;
    AuraParam *param = &aura->param;
    s32 i;

    if (Side_IsCharaChanged(param->side)) {
        aura->flags |= AURA_40;
    }
    Aura_SetFighter(aura, param->side);
    aura->flags &= ~AURA_40;
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        for (i = 0; i < SPARK_NODE_NUM; i++) {
            Side_GetNodePos(param->side, aura->sparkNode[i], gAuraSetting->sparkNode.at[i].node);
        }
        Side_GetNodePos(param->side, aura->center, NODE_CENTER);
        Side_GetNodePos(param->side, aura->foot, NODE_FOOT);
        Side_GetNodePos(param->side, aura->top, NODE_TOP);
        for (i = 0; i < FLAME_NODE_NUM; i++) {
            Side_GetNodePos(param->side, aura->node[i], gAuraSetting->flameNode[i].node);
        }
        for (i = 0; i < FLAME_NODE_NUM; i++) {
            Side_GetNodePos(param->side, aura->nodeTo[i], gAuraSetting->flameNode[i].to);
        }
        for (i = 0; i < FLAME_NODE_NUM; i++) {
            Side_GetNodePos(param->side, aura->nodeAway[i], gAuraSetting->flameNode[i].away);
        }
        if (aura->flags & AURA_NEW) {
            Vec4_Copy(aura->prevCenter, aura->center);
            for (i = 0; i < FLAME_NODE_NUM; i++) {
                Vec4_Copy(aura->prevNode[i], aura->node[i]);
            }
            aura->flags &= ~AURA_NEW;
        }
        Aura_Update(aura, param->side);
        AuraSpark_Update(aura, param->side, &aura->spark);
        Vec4_Copy(aura->prevCenter, aura->center);
        for (i = 0; i < FLAME_NODE_NUM; i++) {
            Vec4_Copy(aura->prevNode[i], aura->node[i]);
        }
        aura->frame++;
    }
    if (aura->flags & AURA_OVER) {
        EftTask_End(task);
    } else {
        Aura_SendTex(aura);
    }
}

void Aura_TaskPostUpdate(EftTask *task) {
}

void Aura_TaskReset(EftTask *task) {
    EftTask_End(task);
}

void Aura_TaskDraw(EftTask *task) {
    Aura *aura = task->work;
    AuraParam *param = &aura->param;
    f32 alpha = 1.0f;

    if (Side_IsHidden(param->side) || (aura->flags & AURA_HIDDEN)) {
        return;
    }
    if (Side_IsInView(param->side) && Side_IsCameraNear(param->side)) {
        alpha = 0.3f;
    }
    AuraSpark_Draw(aura, param->side, alpha);
    if (aura->flags & AURA_SPARKS_ONLY) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    AuraFlame_DrawAll(aura, param->side, alpha);
    Vu0Cur_Pop();
}

void AuraSet_Init(EftTask *task, void *param) {
    s32 i;

    gAura = EftHeap_Alloc(EftHeap_GetCur(), sizeof(AuraWork));
    memset(gAura, 0, sizeof(AuraWork));
    gAura->num = BtlScene_GetCharCount();
    gAura->flameMax = gAura->num * FLAME_PER_SIDE;
    gAura->sparkMax = gAura->num * SPARK_PER_SIDE;
    gAura->flameFree = NULL;
    gAura->flameUsed = NULL;
    gAura->flameNum = 0;
    gAura->flame = EftHeap_Alloc(EftHeap_GetCur(), gAura->flameMax * sizeof(AuraFlame));
    memset(gAura->flame, 0, gAura->flameMax * sizeof(AuraFlame));
    gAura->sparkFree = NULL;
    gAura->sparkUsed = NULL;
    gAura->sparkNum = 0;
    gAura->spark = EftHeap_Alloc(EftHeap_GetCur(), gAura->sparkMax * sizeof(AuraSpark));
    memset(gAura->spark, 0, gAura->sparkMax * sizeof(AuraSpark));
    gAura->task = EftHeap_Alloc(EftHeap_GetCur(), gAura->num * sizeof(EftTask *));
    memset(gAura->task, 0, gAura->num * sizeof(EftTask *));
    gAura->tex[0].file = BtlScene_GetCommonEntry(TEX_FILE);
    gAura->tex[1].file = BtlScene_GetCommonEntry(TEX2_FILE);
    for (i = 0; i < 2; i++) {
        TexSet_Read(&gAura->tex[i].tex, gAura->tex[i].file);
    }
    gAura->setting = (AuraSetting *)BtlScene_GetCommonEntry(SETTING_FILE);
    gAuraFlameSetting = (AuraFlameSetting *)(gAuraSetting = gAura->setting);
    for (i = 0; i < gAura->num; i++) {
        gAura->task[i] = NULL;
    }
    gAuraGroup = EftTask_MakeGroup(task, gAura->num, sizeof(Aura));
}

void AuraSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gAura->task);
    EftHeap_Free(EftHeap_GetCur(), gAura->flame);
    EftHeap_Free(EftHeap_GetCur(), gAura->spark);
    EftHeap_Free(EftHeap_GetCur(), gAura);
    gAura = NULL;
}

void AuraSet_Update(EftTask *task) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gAura->tex[i].isSent = 0;
    }
    for (i = 0; i < gAura->num; i++) {
        Aura_PreloadSide(i);
    }
    gAura->isReady = 1;
}

void AuraSet_Reset(EftTask *task) {
}

s32 Aura_Start(s32 side, s32 isSparksOnly) {
    EftTask *task = gAura->task[side];

    if (task == NULL) {
        AuraParam param;
        EftTask *added;

        param.side = side;
        param.isSparksOnly = isSparksOnly;
        added = EftTask_Add(gAuraGroup, &gAuraClass, &param);
        if (added == NULL) {
            return 0;
        }
        gAura->task[side] = added;
    } else {
        Aura *aura = task->work;

        aura->param.isSparksOnly = isSparksOnly;
        Aura_Begin(aura, &aura->param, 0);
    }
    return 1;
}

/* Only when it is of the same kind; an aura of sparks gets its flames back instead. */
s32 Aura_Stop(s32 side, s32 isSparksOnly) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        if (aura->fade == FADE_END) {
            return 0;
        }
        if (!isSparksOnly) {
            if (!(aura->flags & AURA_SPARKS_ONLY)) {
                aura->fade = FADE_END;
                aura->burst = 0;
                aura->burstTime = 0.0f;
            }
        } else if (aura->flags & AURA_SPARKS_ONLY) {
            aura->flags &= ~AURA_SPARKS_ONLY;
        }
    }
    return 1;
}

s32 Aura_Kill(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        aura->flags = AURA_OVER;
    }
    return 1;
}

void Aura_SetAlphaMax(s32 side, f32 alphaMax) {
    if (gAura != NULL) {
        EftTask *task = gAura->task[side];

        if (task != NULL) {
            Aura *aura = task->work;

            aura->alphaMax = alphaMax;
        }
    }
}

s32 Aura_IsShown(s32 side) {
    s32 isShown = 0;
    EftTask *task;

    if (gAura == NULL) {
        return 0;
    }
    task = gAura->task[side];
    if (task != NULL) {
        Aura *aura = task->work;

        if ((aura->flags & AURA_ON) && !(aura->alpha <= 0.0f)) {
            isShown = 1;
        }
    }
    return isShown;
}

s32 Aura_IsBurstGrowing(s32 side) {
    s32 isGrowing = 0;
    EftTask *task;

    if (gAura == NULL) {
        return 0;
    }
    task = gAura->task[side];
    if (task != NULL) {
        Aura *aura = task->work;

        if ((aura->flags & AURA_ON) && !(aura->alpha <= 0.0f)) {
            isGrowing = aura->burst == BURST_GROW;
        }
    }
    return isGrowing;
}

s32 Aura_BeginBurst(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        aura->burst = BURST_GROW;
        aura->burstTime = 0.0f;
    }
    return 1;
}

s32 Aura_EndBurst(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        aura->burst = BURST_END;
        aura->burstTime = 0.0f;
    }
    return 1;
}

s32 Aura_BurstNow(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        aura->burstTime = 0.0f;
        aura->burstSize = 1.2f;
        aura->burstRate = 1.0f;
        aura->burst = BURST_FULL;
    }
    return 1;
}

s32 Aura_FadeIn(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        if (aura->fade == FADE_END) {
            return 0;
        }
        aura->fade = FADE_IN;
    }
    return 1;
}

s32 Aura_FadeOut(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        if (!(aura->flags & AURA_ON)) {
            return 0;
        }
        if (aura->fade == FADE_END) {
            return 0;
        }
        aura->fade = FADE_OUT;
    }
    return 1;
}

s32 Aura_Command(s32 side, s32 command) {
    if (gAura == NULL) {
        return 0;
    }
    switch (command) {
        case 0:
            Aura_Start(side, 0);
            break;
        case 1:
            Aura_Stop(side, 0);
            break;
        case 2:
            Aura_BeginBurst(side);
            break;
        case 3:
            Aura_EndBurst(side);
            break;
        case 4:
            Aura_BurstNow(side);
            break;
        case 5:
            Aura_FadeIn(side);
            break;
        case 6:
            Aura_FadeOut(side);
            break;
        case 7:
            Aura_Kill(side);
            break;
    }
    return 1;
}

void Aura_Show(s32 side) {
    if (gAura != NULL && side < 2) {
        EftTask *task = gAura->task[side];

        if (task != NULL) {
            Aura *aura = task->work;

            if (aura->flags & AURA_ON) {
                aura->flags &= ~AURA_HIDDEN;
            }
        }
    }
}

void Aura_Hide(s32 side) {
    if (gAura != NULL && side < 2) {
        EftTask *task = gAura->task[side];

        if (task != NULL) {
            Aura *aura = task->work;

            if (aura->flags & AURA_ON) {
                aura->flags |= AURA_HIDDEN;
            }
        }
    }
}

void Aura_Set40(s32 side) {
    if (gAura != NULL && side < 2) {
        EftTask *task = gAura->task[side];

        if (task != NULL) {
            Aura *aura = task->work;

            if (aura->flags & AURA_ON) {
                aura->flags |= AURA_40;
            }
        }
    }
}

void Aura_ChangeColor(s32 side, s32 color, s32 bits) {
    EftTask *task;

    if (side >= 2) {
        return;
    }
    if (gAura == NULL) {
        return;
    }
    if (color < 0) {
        return;
    }
    task = gAura->task[side];
    if (task != NULL) {
        Aura_SetColor(task->work, side, color, bits);
    }
}

AuraColor *Aura_GetColor(s32 color, s32 bits) {
    if (gAura == NULL) {
        return NULL;
    }
    if (color < 0) {
        return NULL;
    }
    if (!(bits & BITS_COLOR2)) {
        if (color >= COLOR_NUM) {
            return NULL;
        }
        return &gAuraSetting->color[color];
    }
    if (color >= COLOR2_NUM) {
        return NULL;
    }
    return &gAuraSetting->color2[color];
}

s32 Aura_End(s32 side) {
    EftTask *task = gAura->task[side];

    if (task != NULL) {
        Aura *aura = task->work;

        aura->flags |= AURA_OVER;
    }
    return 1;
}

s32 Aura_CommandSparks(s32 side, s32 command) {
    switch (command) {
        case 0:
            Aura_Start(side, 1);
            break;
        case 1:
            Aura_Stop(side, 1);
            break;
        case 2:
            Aura_End(side);
            break;
    }
    return 1;
}
