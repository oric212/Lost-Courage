#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/stg_break.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The cut scene in which a stage breaks (guess): the camera follows a recorded path, a model is drawn around it, and
 * rocks, dust and flashes fly out of the middle.
 */

#define PARTICLE_NUM 350
#define LAST_FRAME 150

#define RAND_STEP 0.0078125f /* 1 / 128 */
#define RAND_SIGNED(scale) (((rand() & 0xFF) - 127) * (scale) * RAND_STEP)
#define RAND_BELOW(scale) (-(f32)(rand() & 0x7F) * (scale) * RAND_STEP)

#define PARTICLE_AGES 0x2
#define PARTICLE_ADDS 0x8 /* its colour is added to the picture */
#define PARTICLE_SCALE_X 0x10
#define PARTICLE_SCALE_Y 0x20
#define PARTICLE_HAS_COLOR 0x40
#define PARTICLE_TURNS 0x80
#define PARTICLE_BLENDS 0x100

#define BLOCK_TEX 0x2D00
#define BLOCK_CLUT 0x2A00

#define REG_PACKED_AD 0xE
#define REG_RGBAQ_1 0x3F80000000000000

/* A vector that can be assigned whole. */
typedef struct {
    VuVec v;
} BreakVec;

typedef struct {
    void *image;
    void *clut;
    s32 unk8[2];
    s32 blocks; /* 0x10 */
    s32 clutBlocks;
    s32 unk18[2];
    s32 block; /* 0x20 */
    s32 clutBlock;
    s32 unk28[2];
    u64 tex0; /* 0x30 */
    void *imageData;
    void *clutData;
} BreakTex; /* 0x40 */

typedef struct BreakFace {
    s16 vertex[3];
    s16 st[3][2];
    u16 color[3][2]; /* red and green, blue and alpha */
} BreakFace; /* 0x1E */

typedef struct {
    s32 flags; /* 0x800: has a second picture */
    s32 tex;
    s16 *vertex; /* 3 values each */
    BreakFace *face;
    f32 scale; /* 0x10 */
    s16 faceNum;
} BreakPart; /* 0x18 */

typedef struct {
    s32 unk0;
    s32 partNum;
    BreakPart *part;
    s32 texNum;
    BreakTex *tex; /* 0x10 */
    s32 isReady;
} BreakModel;

typedef struct {
    s32 unk0[4];
    BreakTex *tex; /* 0x10 */
} BreakTexFile;

typedef struct Particle {
    VuVec pos;
    VuVec speed;
    VuVec angle; /* 0x20 */
    VuVec turn;  /* 0x30 */
    s32 life;    /* 0x40 */
    s32 lifeMax;
    BreakTex *tex;
    f32 size;
    s32 flags; /* 0x50 */
    s32 (*update)(struct Particle *particle);
    void (*draw)(struct Particle *particle);
    u32 color;
    s32 alpha; /* 0x60 */
    s32 isUsed;
    f32 grow;
} Particle; /* 0x70 */

typedef struct {
    s32 smokeTimer;
    s32 frame;
    f32 radius;
    f32 unkC;
    f32 wave; /* 0x10: a sum of sines */
    s32 phase;
    EftCamArg cam; /* 0x18 */
    u8 unk24[0x20C];
    BreakTex *lastTex; /* 0x230: the one in the graphics chip's memory */
    s32 unk234[3];
    Particle particle[PARTICLE_NUM]; /* 0x240 */
    s32 soundTimer;                  /* 0x9B60 */
} StgBreakWork;                      /* 0x9B70 */

typedef struct {
    EftGroup *group;
    BreakTexFile *tex;
    s32 *anim;
    BreakModel *model;
    s32 isRequested; /* 0x10 */
    s32 isStopped;
} StgBreak; /* 0x18 */

typedef struct {
    u8 unk0[0x234];
    s32 frame;
} GsDisplay;

u64 *VifList_Begin(void);
void VifList_End(u64 *end);
void TexFile_Fix(void *out, void *file, void *base);
void TexEntry_Send(BreakTex *tex, s32 block, s32 clutBlock);
void Sound_Play(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4); /* plays a sound */
void func_00312518(VuMtx out, VuMtx in);
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312A28(f32 *out, f32 *in, f32 min, f32 max);

extern VuMtx *gCamera;
extern GsDisplay gGfxState;
extern StgBreak gStgBreakScene;

void StgBreak_Update(EftTask *task);
void StgBreak_Init(EftTask *task, void *param);
void StgBreak_Term(EftTask *task);
void StgBreakScene_Update(EftTask *task);
void StgBreakScene_Init(EftTask *task, void *param);
void StgBreakScene_Term(EftTask *task);
void StgBreakScene_Stub1(EftTask *task);
void StgBreakScene_Stub2(EftTask *task);
void StgBreakScene_Draw(EftTask *task);
void StgBreak_InitDust(Particle *particle);
s32 StgBreak_UpdateFlash(Particle *particle);
s32 StgBreak_UpdateRock(Particle *particle);
s32 StgBreak_UpdateSpark(Particle *particle);
s32 StgBreak_UpdatePlain(Particle *particle);
s32 StgBreak_UpdateRing(Particle *particle);
s32 StgBreak_UpdateSmoke(Particle *particle);
s32 StgBreak_UpdateDust(Particle *particle);
void StgBreak_DrawSmoke(Particle *particle);
void StgBreak_DrawFlat(Particle *particle);
void StgBreak_DrawSprite(Particle *particle);
void StgBreak_FixModel(BreakModel *model);
u64 *StgBreak_WriteBegin(u64 *packet);
u64 *StgBreak_WriteEnd(u64 *packet);
void StgBreak_ClearTexAlpha(void);
void StgBreak_DrawModel(BreakModel *model, BreakTex *tex);
void StgBreak_SendTex(BreakTex *tex, s32 block, s32 clutBlock);
Particle *StgBreak_Alloc(void);

EftClass gStgBreakClass = { StgBreak_Update, StgBreak_Init, StgBreak_Term };
EftClass gStgBreakSceneClass = { StgBreakScene_Update, StgBreakScene_Init, StgBreakScene_Term, StgBreakScene_Stub1,
                                 StgBreakScene_Stub2, StgBreakScene_Draw };

StgBreakWork *gStgBreak = NULL;
f32 gStgBreakAngle = 0.0f; /* where the next rock comes from */

/* These use the matrix that stays in the vector unit's registers 24 to 27. */
__inline__ s32 Break_IsOnScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 0;
    }
    if (pos[0] > 0x97FF) {
        return 0;
    }
    if (pos[0] <= 0x6800) {
        return 0;
    }
    if (pos[1] > 0x94FF) {
        return 0;
    }
    if (pos[1] <= 0x6B00) {
        return 0;
    }
    return 1;
}

__inline__ s32 Break_IsInFront(s32 *pos) {
    return pos[2] > 0;
}

__inline__ void Break_FromFixed12(f32 *out, s32 *in) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "vitof12.xyzw $vf5,$vf4\n"
                     "sqc2 $vf5,0(%0)\n"
                     :
                     : "r"(out), "r"(in));
}

__inline__ void Break_Project(s32 *out, f32 *in) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "vmulax.xyzw $ACC,$vf24,$vf4x\n"
                     "vmadday.xyzw $ACC,$vf25,$vf4y\n"
                     "vmaddaz.xyzw $ACC,$vf26,$vf4z\n"
                     "vmaddw.xyzw $vf5,$vf27,$vf4w\n"
                     "vdiv $Q,$vf0w,$vf5w\n"
                     "vwaitq\n"
                     "vmulq.xyz $vf5,$vf5,$Q\n"
                     "vmulq.xyz $vf6,$vf6,$Q\n"
                     "vftoi4.xy $vf4,$vf5\n"
                     "vftoi0.zw $vf4,$vf5\n"
                     "sqc2 $vf4,0(%0)\n"
                     :
                     : "r"(out), "r"(in));
}

__inline__ void Break_ProjectSt(s32 *out, f32 *in, f32 *st) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "lqc2 $vf6,0(%2)\n"
                     "vmulax.xyzw $ACC,$vf24,$vf4x\n"
                     "vmadday.xyzw $ACC,$vf25,$vf4y\n"
                     "vmaddaz.xyzw $ACC,$vf26,$vf4z\n"
                     "vmaddw.xyzw $vf5,$vf27,$vf4w\n"
                     "vmove.z $vf6,$vf13\n"
                     "vdiv $Q,$vf0w,$vf5w\n"
                     "vwaitq\n"
                     "vmulq.xyz $vf5,$vf5,$Q\n"
                     "vmulq.xyz $vf6,$vf6,$Q\n"
                     "vftoi4.xy $vf4,$vf5\n"
                     "vftoi0.zw $vf4,$vf5\n"
                     "sqc2 $vf4,0(%0)\n"
                     "sqc2 $vf6,0(%2)\n"
                     :
                     : "r"(out), "r"(in), "r"(st));
}

__inline__ void Break_ApplyMtx(f32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile("lqc2 $vf1,0(%1)\n"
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
                     "sqc2 $vf6,0(%0)\n"
                     :
                     : "r"(out), "r"(mtx), "r"(in));
}

static __inline__ void Break_SetVec(f32 *v, f32 x, f32 y, f32 z, f32 w) {
    v[0] = x;
    v[1] = y;
    v[2] = z;
    v[3] = w;
}

static __inline__ void Break_SetIVec(s32 *v, s32 x, s32 y, s32 z, s32 w) {
    v[0] = x;
    v[1] = y;
    v[2] = z;
    v[3] = w;
}

/* The end of every update function: whether the particle is still alive. */
#define RETURN_AGE(particle) \
    if ((particle)->flags & PARTICLE_AGES) { \
        if ((particle)->life != 0) { \
            (particle)->life--; \
        } else { \
            return 0; \
        } \
    } \
    return 1

#define WRITE_REG(value, reg) \
    packet[0] = (value); \
    packet[1] = (reg); \
    packet += 2
#define FLOAT_BITS(x) (*(u32 *)&(x))
#define WRITE_ST(st) FLOAT_BITS((st)[0]) | ((u64)FLOAT_BITS((st)[1]) << 32)
#define WRITE_XYZ(pos) (pos)[0] | ((s64)(pos)[1] << 16) | ((s64)(pos)[2] << 32)

void StgBreak_InitSpark(Particle *particle, s32 idx) {
    particle->pos[0] = 0.0f;
    particle->pos[1] = 0.0f;
    particle->pos[2] = -40.0f - idx;
    particle->pos[3] = 0.0f;
    particle->speed[0] = RAND_SIGNED(0.1f);
    particle->speed[1] = RAND_SIGNED(0.1f);
    particle->speed[2] = RAND_BELOW(1.0f) - 1.0f;
    particle->speed[3] = 0.0f;
    sceVu0Normalize(particle->speed, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 1.0f);
    particle->speed[2] -= 0.5f;
    particle->tex = &gStgBreakScene.tex->tex[5];
    particle->size = 17.0f - idx * 0.4f + gStgBreak->wave;
    particle->flags = PARTICLE_AGES | PARTICLE_HAS_COLOR;
    particle->lifeMax = particle->life = 32 - idx;
    particle->color = 0x306070;
    particle->alpha = 0x10;
    particle->update = StgBreak_UpdateSpark;
    particle->draw = StgBreak_DrawSprite;
}

void StgBreak_InitRock(Particle *particle) {
    BreakVec v;
    f32 rate;
    f32 rad;
    f32 dist;

    StgBreak_InitDust(particle);
    particle->flags = PARTICLE_TURNS | PARTICLE_HAS_COLOR | PARTICLE_SCALE_Y | PARTICLE_SCALE_X | PARTICLE_AGES;
    particle->tex = &gStgBreakScene.tex->tex[3];
    particle->lifeMax = particle->life = (rand() & 0xF) + 7;
    particle->size = (rand() & 0x1F) * 0.03125f + 2.5f;
    Break_SetVec(particle->turn, 0.0f, 0.0f, 0.0f, 0.0f);
    Break_SetVec(particle->angle, 0.0f, 1.57f, 0.0f, 0.0f);
    rate = gStgBreak->frame * (1.0f / 600.0f);
    rad = gStgBreakAngle * 3.14f / 180.0f;
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    dist = (rand() & 0x1F) * 0.03125f * (rate + 2.0f) + 10.0f;
    v = (BreakVec){ { cosf(rad) * dist, sinf(rad) * dist, -50.0f, 0.0f } };
    sceVu0CopyVector(particle->pos, v.v);
    sceVu0ScaleVector(v.v, v.v, 0.04f);
    v.v[2] = (rand() & 0x1F) / 15.0f * -0.6f + rate * 0.2f;
    sceVu0CopyVector(particle->speed, v.v);
    Break_SetVec(particle->angle, -0.087222215f, 1.57f, gStgBreakAngle * 3.14f / 180.0f, 0.0f);
    if (rand() & 1) {
        particle->color = 0x30;
        particle->alpha = 0x40;
        particle->flags |= PARTICLE_ADDS;
    } else {
        particle->alpha = particle->color = 0x40;
    }
    gStgBreakAngle += rand() & 0x3F;
    if (gStgBreakAngle > 180.0f) {
        gStgBreakAngle -= 360.0f;
    }
    particle->update = StgBreak_UpdateRock;
    particle->draw = StgBreak_DrawFlat;
}

void StgBreak_InitFlash(Particle *particle) {
    particle->flags = PARTICLE_HAS_COLOR | PARTICLE_SCALE_Y | PARTICLE_SCALE_X | PARTICLE_ADDS | PARTICLE_AGES;
    particle->tex = &gStgBreakScene.tex->tex[0];
    particle->lifeMax = particle->life = 10;
    particle->size = 10.0f;
    Break_SetVec(particle->pos, 0.0f, 0.0f, -55.0f, 0.0f);
    Break_SetVec(particle->speed, 0.0f, 0.0f, -0.0f, 0.0f);
    particle->alpha = 0x80;
    particle->color = 0x808080;
    particle->update = StgBreak_UpdateFlash;
    particle->draw = StgBreak_DrawFlat;
}

void StgBreak_InitRing(Particle *particle) {
    particle->flags = PARTICLE_HAS_COLOR | PARTICLE_ADDS | PARTICLE_AGES;
    particle->tex = &gStgBreakScene.tex->tex[1];
    particle->lifeMax = particle->life = 8;
    particle->size = 0.1f;
    particle->color = 0x708080;
    particle->alpha = 0x40;
    particle->grow = 70.0f;
    Break_SetVec(particle->pos, -5.0f, 0.0f, -51.0f, 0.0f);
    Break_SetVec(particle->speed, 0.0f, 0.0f, -0.0f, 0.0f);
    particle->update = StgBreak_UpdateRing;
    particle->draw = StgBreak_DrawFlat;
}

void StgBreak_InitSmoke(Particle *particle) {
    Break_SetVec(particle->pos, 0.0f, 0.0f, -51.0f, 0.0f);
    Break_SetVec(particle->speed, 0.0f, 0.0f, -0.0f, 0.0f);
    particle->tex = &gStgBreakScene.tex->tex[4];
    particle->size = 40.0f;
    particle->flags = PARTICLE_AGES | 1;
    particle->lifeMax = particle->life = (rand() & 0xF) + 47;
    particle->size = 10.0f;
    particle->draw = StgBreak_DrawSmoke;
    particle->update = StgBreak_UpdateSmoke;
}

void StgBreak_InitDust(Particle *particle) {
    particle->flags = PARTICLE_HAS_COLOR | PARTICLE_ADDS | PARTICLE_AGES | 1;
    particle->size = (rand() & 0x7F) * 2.0f * RAND_STEP + 4.0f;
    particle->pos[0] = RAND_SIGNED(8.0f);
    particle->pos[1] = RAND_SIGNED(8.0f);
    particle->pos[2] = RAND_BELOW(2.0f) - 51.0f;
    particle->pos[3] = 0.0f;
    particle->speed[0] = RAND_SIGNED(0.1f);
    particle->speed[1] = RAND_SIGNED(0.1f);
    particle->speed[2] = RAND_BELOW(0.2f);
    particle->speed[3] = 0.0f;
    {
        VuVec v = { 0.0f, 0.0f, 45.0f, 0.0f };

        sceVu0SubVector(v, v, particle->pos);
        v[2] = 0.0f;
        sceVu0Normalize(v, v);
        sceVu0ScaleVector(v, v, -0.1f);
        sceVu0AddVector(particle->speed, particle->speed, v);
    }
    particle->life = particle->lifeMax = (rand() & 3) + 31;
    particle->tex = &gStgBreakScene.tex->tex[3];
    particle->update = StgBreak_UpdateDust;
    particle->draw = StgBreak_DrawSprite;
    particle->color = 0x606060;
    particle->alpha = 0;
}

s32 StgBreak_UpdateFlash(Particle *particle) {
    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.96774194f);
    particle->size = (particle->size + 0.1f) * 1.2f;
    RETURN_AGE(particle);
}

s32 StgBreak_UpdateRock(Particle *particle) {
    VuVec middle = { 0.0f, 0.0f, 0.0f, 0.0f };
    VuVec dir;
    s32 i;

    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.96774194f);
    sceVu0SubVector(dir, middle, particle->pos);
    sceVu0Normalize(dir, dir);
    sceVu0ScaleVector(dir, dir, 0.065333333f);
    sceVu0AddVector(particle->speed, particle->speed, dir);
    particle->speed[3] = 0.0f;
    sceVu0AddVector(particle->angle, particle->angle, particle->turn);
    particle->turn[0] += -0.0087222223f;
    for (i = 0; i < 3; i++) {
        if (particle->angle[i] > 3.14f) {
            particle->angle[i] = -3.14f;
        }
        if (particle->angle[i] < -3.14f) {
            particle->angle[i] = 3.14f;
        }
    }
    if (particle->flags & PARTICLE_AGES) {
        if (particle->life != 0) {
            particle->life--;
            if (particle->life == 0) {
                StgBreak_InitRock(particle);
            }
        } else {
            return 0;
        }
    }
    return 1;
}

s32 StgBreak_UpdateSpark(Particle *particle) {
    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.98f);
    particle->size -= 0.3f;
    if (particle->life < 10) {
        particle->alpha = particle->life;
    }
    RETURN_AGE(particle);
}

s32 StgBreak_UpdatePlain(Particle *particle) {
    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.96774194f);
    RETURN_AGE(particle);
}

s32 StgBreak_UpdateRing(Particle *particle) {
    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.96774194f);
    particle->size = (f32)(particle->lifeMax - particle->life) / particle->lifeMax;
    if (particle->size > 0.5f) {
        particle->size = 1.0f - particle->size;
    }
    particle->size = particle->size * particle->grow + 10.0f;
    RETURN_AGE(particle);
}

s32 StgBreak_UpdateSmoke(Particle *particle) {
    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.96774194f);
    particle->size += 0.35f;
    RETURN_AGE(particle);
}

s32 StgBreak_UpdateDust(Particle *particle) {
    sceVu0AddVector(particle->pos, particle->pos, particle->speed);
    sceVu0ScaleVector(particle->speed, particle->speed, 0.98f);
    particle->alpha = particle->life * 48 / particle->lifeMax;
    if (particle->alpha > 24) {
        particle->alpha = 48 - particle->alpha;
    }
    RETURN_AGE(particle);
}

void StgBreak_DrawSmoke(Particle *particle) {
    VuVec v;
    VuVec corner[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };
    VuVec st[4] = {
        { 0.0f, 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 0.0f }
    };
    IVec4 pos[4];
    f32 size = particle->size;
    s32 life = particle->life;
    s32 lifeMax = particle->lifeMax;
    s32 inFront = 0;
    u64 *packet;
    s32 i;

    for (i = 0; i < 4; i++) {
        sceVu0ScaleVector(v, corner[i], size);
        sceVu0AddVector(v, v, particle->pos);
        v[3] = 1.0f;
        Break_Project(pos[i], v);
        inFront += Break_IsInFront(pos[i]);
    }
    if (inFront == 0) {
        return;
    }
    StgBreak_SendTex(particle->tex, BLOCK_TEX, BLOCK_CLUT);
    packet = VifList_Begin();
    WRITE_REG(0x1000000000008004, REG_PACKED_AD);
    WRITE_REG(0x1310000E0, GS_ZBUF_1);
    WRITE_REG(0x48, GS_ALPHA_1);
    WRITE_REG(particle->tex->tex0 | 0x5400400002D00, GS_TEX0_1);
    WRITE_REG(0x73003, GS_TEST_1);
    WRITE_REG(0x2400000000008001, 0x10);
    packet[0] = 0x54;
    if (life * 2 > lifeMax) {
        packet[1] = ((s64)((lifeMax - life) * 16 / lifeMax) << 24) | 0x3F80000000808080;
    } else {
        packet[1] = ((s64)(life * 16 / lifeMax) << 24) | 0x3F80000000808080;
    }
    packet += 2;
    WRITE_REG(0x8400000000008001, 0x52525252);
    for (i = 0; i < 4; i++) {
        WRITE_REG(WRITE_ST(st[i]), WRITE_XYZ(pos[i]));
    }
    VifList_End(packet);
}

void StgBreak_DrawFlat(Particle *particle) {
    VuVec v;
    VuVec corner[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };
    VuVec st[4] = {
        { 0.0f, 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 0.0f }
    };
    IVec4 pos[4];
    VuMtx mtx;
    VuMtx turn;
    f32 size = particle->size;
    s32 life = particle->life;
    s32 lifeMax = particle->lifeMax;
    s32 flags = particle->flags;
    s32 alpha = particle->alpha;
    s32 inFront = 0;
    u64 *packet;
    s32 i;

    for (i = 0; i < 4; i++) {
        sceVu0CopyVector(v, corner[i]);
        if (flags & PARTICLE_SCALE_X) {
            v[0] *= size;
        }
        if (flags & PARTICLE_SCALE_Y) {
            v[1] *= size;
        }
        if (flags & PARTICLE_TURNS) {
            sceVu0UnitMatrix(mtx);
            sceVu0RotMatrixY(mtx, mtx, particle->angle[1]);
            sceVu0UnitMatrix(turn);
            sceVu0RotMatrixZ(turn, turn, particle->angle[2]);
            sceVu0MulMatrix(mtx, turn, mtx);
            sceVu0UnitMatrix(turn);
            sceVu0RotMatrixY(turn, turn, particle->angle[0]);
            sceVu0MulMatrix(mtx, mtx, turn);
            sceVu0ApplyMatrix(v, mtx, v);
        }
        sceVu0AddVector(v, v, particle->pos);
        v[3] = 1.0f;
        Break_Project(pos[i], v);
        inFront += Break_IsInFront(pos[i]);
    }
    if (inFront == 0) {
        return;
    }
    StgBreak_SendTex(particle->tex, BLOCK_TEX, BLOCK_CLUT);
    packet = VifList_Begin();
    WRITE_REG(0x1000000000008004, REG_PACKED_AD);
    WRITE_REG(0x1310000E0, GS_ZBUF_1);
    if (particle->flags & PARTICLE_ADDS) {
        WRITE_REG(0x44, GS_ALPHA_1);
    } else {
        WRITE_REG(0x48, GS_ALPHA_1);
    }
    WRITE_REG(particle->tex->tex0 | 0x5400400002D00, GS_TEX0_1);
    WRITE_REG(0x73003, GS_TEST_1);
    WRITE_REG(0x2400000000008001, 0x10);
    packet[0] = 0x54;
    if (flags & PARTICLE_HAS_COLOR) {
        packet[1] = particle->color | ((s64)(alpha * life / lifeMax) << 24) | REG_RGBAQ_1;
    } else {
        packet[1] = ((s64)(alpha * life / lifeMax) << 24) | 0x3F80000000805050;
    }
    packet += 2;
    WRITE_REG(0x2400000000008004, 0x52);
    for (i = 0; i < 4; i++) {
        WRITE_REG(WRITE_ST(st[i]), WRITE_XYZ(pos[i]));
    }
    VifList_End(packet);
}

void StgBreak_DrawSprite(Particle *particle) {
    VuVec v;
    VuVec corner[2] = { { -1.0f, -1.0f }, { 1.0f, 1.0f } };
    VuVec st[2] = { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
    IVec4 pos[2];
    VuMtx mtx;
    f32 size = particle->size;
    s32 life = particle->life;
    s32 lifeMax = particle->lifeMax;
    s32 alpha = particle->alpha;
    s32 flags = particle->flags;
    s32 inFront = 0;
    u64 *packet;
    s32 i;

    func_00312518(mtx, *gCamera);
    for (i = 0; i < 2; i++) {
        sceVu0ApplyMatrix(v, mtx, corner[i]);
        sceVu0ScaleVector(v, v, size);
        sceVu0AddVector(v, v, particle->pos);
        v[3] = 1.0f;
        Break_Project(pos[i], v);
        inFront += Break_IsInFront(pos[i]);
    }
    if (inFront == 0) {
        return;
    }
    StgBreak_SendTex(particle->tex, BLOCK_TEX, BLOCK_CLUT);
    packet = VifList_Begin();
    WRITE_REG(0x1000000000008004, REG_PACKED_AD);
    WRITE_REG(0x1310000E0, GS_ZBUF_1);
    if (flags & PARTICLE_ADDS) {
        WRITE_REG(0x44, GS_ALPHA_1);
    } else if (flags & PARTICLE_BLENDS) {
        WRITE_REG(0x42, GS_ALPHA_1);
    } else {
        WRITE_REG(0x48, GS_ALPHA_1);
    }
    WRITE_REG(particle->tex->tex0 | 0x5400400002D00, GS_TEX0_1);
    WRITE_REG(0x33003, GS_TEST_1);
    WRITE_REG(0x6400000000008001, 0x52525210);
    packet[0] = 0x56;
    if (flags & PARTICLE_HAS_COLOR) {
        packet[1] = particle->color | ((s64)alpha << 24) | REG_RGBAQ_1;
    } else {
        packet[1] = ((s64)(life * 5 * 16 / lifeMax) << 24) | 0x3F80000000505050;
    }
    packet += 2;
    WRITE_REG(WRITE_ST(st[0]), WRITE_XYZ(pos[0]));
    WRITE_REG(WRITE_ST(st[1]), WRITE_XYZ(pos[1]));
    VifList_End(packet);
}

void StgBreak_Init(EftTask *task, void *param) {
    gStgBreakScene.group = EftTask_MakeGroup(task, 1, 4);
    gStgBreakScene.isRequested = 0;
    gStgBreakScene.isStopped = 0;
}

void StgBreak_Term(EftTask *task) {
}

void StgBreak_Update(EftTask *task) {
    s32 param;

    if (gStgBreakScene.isRequested) {
        param = 0;
        EftTask_Add(gStgBreakScene.group, &gStgBreakSceneClass, &param);
        gStgBreakScene.isRequested = 0;
    }
}

void StgBreak_Start(void) {
    u32 *file = gBattle->unk2C;

    gStgBreakScene.model = (BreakModel *)(file + (file[1] >> 2));
    StgBreak_FixModel(gStgBreakScene.model);
    gStgBreakScene.tex = (BreakTexFile *)(file + (file[3] >> 2));
    TexFile_Fix(&gStgBreakScene.tex, gStgBreakScene.tex, gStgBreakScene.tex);
    gStgBreakScene.anim = (s32 *)(file + (file[2] >> 2));
    gStgBreakScene.isRequested = 1;
    gStgBreakScene.isStopped = 0;
}

s32 StgBreak_IsRunning(void) {
    if (gStgBreak != NULL && gStgBreak->frame < LAST_FRAME) {
        return 1;
    }
    return 0;
}

void StgBreak_Stop(void) {
    gStgBreakScene.isStopped = 1;
}

/* Turns the offsets in the model's file into pointers. */
void StgBreak_FixModel(BreakModel *model) {
    BreakPart *part;
    BreakTex *tex;
    s32 num = model->partNum;
    s32 i;

    if (model->isReady == 1) {
        return;
    }
    model->isReady = 1;
    model->part = (BreakPart *)((s32)model->part + (s32)model);
    part = model->part;
    for (i = 0; i < num; i++, part++) {
        part->vertex = (s16 *)((s32)part->vertex + (s32)model);
        part->face = (BreakFace *)((s32)part->face + (s32)model);
    }
    model->tex = (BreakTex *)((s32)model->tex + (s32)model);
    tex = model->tex;
    for (i = 0; i < model->texNum; i++, tex++) {
        tex->imageData = (void *)((s32)tex->image + (s32)model);
        tex->clutData = (void *)((s32)tex->clut + (s32)model);
    }
}

u64 *StgBreak_WriteBegin(u64 *packet) {
    WRITE_REG(0x1000000000008006, REG_PACKED_AD);
    WRITE_REG(0x60, GS_TEX1_1);
    WRITE_REG(0x5000D, GS_TEST_1);
    WRITE_REG(0x310000E0, GS_ZBUF_1);
    WRITE_REG(0x44, GS_ALPHA_1);
    WRITE_REG(1, GS_COLCLAMP);
    WRITE_REG(!(gGfxState.frame & 1) ? 0xFF00000000080070 : 0xFF00000000080000, GS_FRAME_1);
    WRITE_REG(0x1000000000008006, REG_PACKED_AD);
    WRITE_REG(0x60, GS_TEX1_2);
    WRITE_REG(0x5000D, GS_TEST_2);
    WRITE_REG(0x310000E0, GS_ZBUF_2);
    WRITE_REG(0x44, GS_ALPHA_2);
    WRITE_REG(1, GS_COLCLAMP);
    WRITE_REG(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_2);
    return packet;
}

u64 *StgBreak_WriteEnd(u64 *packet) {
    WRITE_REG(0x1000000000008005, REG_PACKED_AD);
    WRITE_REG(0, GS_TEX1_1);
    WRITE_REG(0x30000, GS_TEST_1);
    WRITE_REG(0x310000E0, GS_ZBUF_1);
    WRITE_REG(1, GS_COLCLAMP);
    WRITE_REG(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    return packet;
}

/* Clears the picture's alpha values. */
void StgBreak_ClearTexAlpha(void) {
    u64 *packet = VifList_Begin();

    WRITE_REG(0x1000000000008009, REG_PACKED_AD);
    WRITE_REG(0x44, GS_ALPHA_2);
    WRITE_REG(0x60, GS_TEX1_2);
    WRITE_REG(0, GS_FBA_2);
    WRITE_REG(0x30000, GS_TEST_2);
    WRITE_REG(5, GS_CLAMP_2);
    WRITE_REG(0x1310000E0, GS_ZBUF_2);
    WRITE_REG(!(gGfxState.frame & 1) ? 0xFFFFFF00080070 : 0xFFFFFF00080000, GS_FRAME_2);
    WRITE_REG(0x720000007000, GS_XYOFFSET_2);
    WRITE_REG(0x1BF000001FF0000, GS_SCISSOR_2);
    WRITE_REG(0x4400000000008001, 0x5510);
    WRITE_REG(0x206, REG_RGBAQ_1);
    WRITE_REG(0x72007000, 0x8E009000);
    VifList_End(packet);
}

#define PACK_COLOR(color, st) \
    (u64)(color)[0] | ((u64)(color)[1] << 8) | ((u64)(color)[2] << 16) | ((u64)(color)[3] << 24) | \
        ((u64)FLOAT_BITS((st)[2]) << 32)

void StgBreak_DrawModel(BreakModel *model, BreakTex *unused) {
    BreakPart *part = model->part;
    BreakTex *texs = model->tex;
    BreakTex *glowTex = &gStgBreakScene.tex->tex[6];
    VuVec middle = { 0.0f, 0.0f, -50.0f, 0.0f };
    f32 rate = gStgBreak->frame * (1.0f / 60.0f);
    s32 num = model->partNum;
    f32 radius = gStgBreak->radius;
    s32 j;

    if (rate > 1.0f) {
        rate = 1.0f;
    }
    StgBreak_SendTex(NULL, 0, 0);
    StgBreak_ClearTexAlpha();
    VifList_End(StgBreak_WriteBegin(VifList_Begin()));
    for (j = 0; j < num; j++, part++) {
        s16 *vertex = part->vertex;
        BreakFace *face = part->face;
        BreakTex *tex = &texs[part->tex];
        s32 flags = part->flags;
        f32 scale = part->scale;
        s32 block = BLOCK_TEX;
        s32 clutBlock = BLOCK_CLUT;
        u64 *packet;
        s32 i;

        StgBreak_SendTex(tex, block, clutBlock);
        tex->block = block;
        tex->clutBlock = clutBlock;
        block += tex->blocks;
        clutBlock += tex->clutBlocks;
        StgBreak_SendTex(glowTex, block, clutBlock);
        glowTex->block = block;
        glowTex->clutBlock = clutBlock;
        packet = VifList_Begin();
        WRITE_REG(0x1000000000008004, REG_PACKED_AD);
        WRITE_REG(0, GS_CLAMP_1);
        WRITE_REG(0, GS_CLAMP_2);
        WRITE_REG(0x44, GS_ALPHA_1);
        WRITE_REG(0x44, GS_ALPHA_2);
        for (i = 0; i < part->faceNum; i++, face++) {
            VuVec dir;
            IVec4 fixed;
            VuVec pos;
            IVec4 xyz[3];
            VuVec st[3];
            VuVec glowSt[3];
            u64 color[3][2];
            IVec4 rgba;
            s32 k;
            s32 visible = 0;

            for (k = 0; k < 3; k++) {
                s16 *v = &vertex[face->vertex[k] * 3];

                Break_SetIVec(fixed, v[0], v[1], v[2], 0);
                Break_FromFixed12(pos, fixed);
                Break_SetIVec(fixed, face->st[k][0], face->st[k][1], 0, 0);
                Break_FromFixed12(st[k], fixed);
                sceVu0ScaleVector(pos, pos, scale);
                sceVu0SubVector(dir, middle, pos);
                pos[3] = 1.0f;
                Break_ProjectSt(xyz[k], pos, st[k]);
                rgba[0] = face->color[k][0] & 0xFF;
                rgba[1] = face->color[k][0] >> 8;
                rgba[2] = face->color[k][1] & 0xFF;
                rgba[3] = face->color[k][1] >> 8;
                color[k][0] = PACK_COLOR(rgba, st[k]);
                if (flags & 0x800) {
                    sceVu0CopyVector(glowSt[k], st[k]);
                    glowSt[k][0] *= 8.0f;
                    glowSt[k][1] *= 8.0f;
                    if (gStgBreak->frame > 10) {
                        VuVec glow = { 0.0f, 0.0f, 0.0f, 1.0f };
                        VuVec near = { 1.0f, -0.2f, -0.8f, 0.0f };
                        VuVec sum = { 127.0f, 127.0f, 127.0f, 0.0f };
                        VuVec base;
                        f32 dist = sqrtf(sceVu0InnerProduct(dir, dir));
                        f32 power = 255.0f - dist / radius * 255.0f;

                        if (power > 255.0f) {
                            power = 255.0f;
                        }
                        func_00312730(base, rgba);
                        sceVu0ScaleVector(glow, glow, rate * 0.6f * power);
                        sceVu0AddVector(sum, glow, sum);
                        func_00312A28(sum, sum, 0.0f, 255.0f);
                        func_00312710(rgba, sum);
                        color[k][1] = PACK_COLOR(rgba, st[k]);
                        if (dist < radius) {
                            sceVu0ScaleVector(near, near, power);
                            sceVu0AddVector(sum, near, base);
                            func_00312A28(sum, sum, 0.0f, 255.0f);
                            func_00312710(rgba, sum);
                            color[k][0] = PACK_COLOR(rgba, st[k]);
                        }
                    } else {
                        color[k][1] = (u64)FLOAT_BITS(st[k][2]) << 32;
                    }
                }
                if (Break_IsOnScreen(xyz[k])) {
                    visible++;
                }
            }
            if (visible != 0) {
                WRITE_REG(0x1000000000008002, REG_PACKED_AD);
                WRITE_REG(tex->tex0 | 0x5400400002D00, GS_TEX0_1);
                WRITE_REG(0x5B, 0);
                WRITE_REG(0x3400000000008003, 0x521);
                WRITE_REG(color[0][0], WRITE_ST(st[0]));
                WRITE_REG(WRITE_XYZ(xyz[0]), color[1][0]);
                WRITE_REG(WRITE_ST(st[1]), WRITE_XYZ(xyz[1]));
                WRITE_REG(color[2][0], WRITE_ST(st[2]));
                WRITE_REG(WRITE_XYZ(xyz[2]), 0);
                if (flags & 0x800) {
                    WRITE_REG(0x1000000000008002, REG_PACKED_AD);
                    WRITE_REG(glowTex->tex0 | (u64)(u32)glowTex->block | 0x400000000 | ((u64)(u32)glowTex->clutBlock << 37), 7);
                    WRITE_REG(0x25B, 0);
                    WRITE_REG(0x3400000000008003, 0x521);
                    WRITE_REG(color[0][1], WRITE_ST(glowSt[0]));
                    WRITE_REG(WRITE_XYZ(xyz[0]), color[1][1]);
                    WRITE_REG(WRITE_ST(glowSt[1]), WRITE_XYZ(xyz[1]));
                    WRITE_REG(color[2][1], WRITE_ST(glowSt[2]));
                    WRITE_REG(WRITE_XYZ(xyz[2]), 0);
                }
            }
        }
        VifList_End(packet);
    }
    VifList_End(StgBreak_WriteEnd(VifList_Begin()));
}

void StgBreak_SendTex(BreakTex *tex, s32 block, s32 clutBlock) {
    if (gStgBreak->lastTex != tex) {
        gStgBreak->lastTex = tex;
        if (tex != NULL) {
            TexEntry_Send(tex, block, clutBlock);
        }
    }
}

Particle *StgBreak_Alloc(void) {
    Particle *particle = gStgBreak->particle;
    s32 i;

    for (i = PARTICLE_NUM; i != 0; i--, particle++) {
        if (particle->life == 0) {
            return particle;
        }
    }
    return NULL;
}

#define PHASE_SIN(n) sinf(gStgBreak->phase * (n) % 360 * 3.1415926f / 180.0f)

void StgBreakScene_Update(EftTask *task) {
    if (gStgBreakScene.isStopped) {
        EftTask_End(task);
        EftCam_Stop();
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gStgBreak->frame == 0) {
        {
            Particle *particle = StgBreak_Alloc();

            if (particle != NULL) {
                StgBreak_InitRing(particle);
                particle->flags |= PARTICLE_SCALE_X;
                particle->grow = 70.0f;
                particle->alpha = 0x20;
            }
        }
        {
            Particle *particle = StgBreak_Alloc();

            if (particle != NULL) {
                StgBreak_InitRing(particle);
                particle->flags |= PARTICLE_SCALE_X;
                particle->grow = 50.0f;
                particle->alpha = 0x40;
            }
        }
    }
    if (gStgBreak->frame == 7) {
        {
            Particle *particle = StgBreak_Alloc();

            if (particle != NULL) {
                StgBreak_InitFlash(particle);
                particle->alpha = 0x45;
            }
        }
    }
    if (gStgBreak->frame == 10) {
        s32 i;

        for (i = 0; i < 240; i++) {
            {
                Particle *particle = StgBreak_Alloc();

                if (particle != NULL) {
                    StgBreak_InitRock(particle);
                }
            }
        }
    }
    if (gStgBreak->frame == 30) {
        {
            Particle *particle = StgBreak_Alloc();

            if (particle != NULL) {
                StgBreak_InitFlash(particle);
                particle->alpha = 0x20;
            }
        }
    }
    if (gStgBreak->frame > 8) {
        if (gStgBreak->smokeTimer != 0) {
            gStgBreak->smokeTimer--;
        } else {
            {
                Particle *particle = StgBreak_Alloc();

                if (particle != NULL) {
                    StgBreak_InitSmoke(particle);
                }
            }
            gStgBreak->smokeTimer = (rand() & 3) + 5;
        }
    }
    if (gStgBreak->frame == 10) {
        s32 i;

        for (i = 0; i < 32; i++) {
            {
                Particle *particle = StgBreak_Alloc();

                if (particle != NULL) {
                    StgBreak_InitSpark(particle, i);
                }
            }
        }
        for (i = 0; i < 16; i++) {
            {
                Particle *particle = StgBreak_Alloc();

                if (particle != NULL) {
                    StgBreak_InitDust(particle);
                }
            }
        }
    }
    if (gStgBreak->frame > 10) {
        {
            Particle *particle = StgBreak_Alloc();

            if (particle != NULL) {
                StgBreak_InitSpark(particle, 0);
            }
        }
        {
            Particle *particle = StgBreak_Alloc();

            if (particle != NULL) {
                StgBreak_InitDust(particle);
            }
        }
    }
    if (gStgBreak->frame <= LAST_FRAME) {
        gStgBreak->frame++;
    }
    if (gStgBreak->radius < 50.0f) {
        gStgBreak->radius += 0.4f;
    }
    gStgBreak->unkC *= 0.995f;
    gStgBreak->phase += (rand() & 7) + 3;
    if (gStgBreak->phase > 360) {
        gStgBreak->phase -= 360;
    }
    gStgBreak->wave = (sinf(gStgBreak->phase * 3.1415926f / 180.0f) + PHASE_SIN(2) + PHASE_SIN(3) + PHASE_SIN(4) +
                       PHASE_SIN(5) + PHASE_SIN(6)) /
                      6.0f;
    {
        Particle *particle = gStgBreak->particle;
        s32 i;

        for (i = 0; i < PARTICLE_NUM; i++, particle++) {
            particle->isUsed = 0;
            if (particle->update != NULL && particle->update(particle)) {
                particle->isUsed = 1;
            }
        }
    }
    if (gStgBreak->frame == 7) {
        Sound_Play(1, 0x4A, 0x7F, 0x40, -850);
    }
    if (gStgBreak->frame == 30) {
        Sound_Play(1, 0x4A, 0x7F, 0x40, -850);
    }
    if (gStgBreak->frame > 30) {
        if (gStgBreak->frame % 60 == 0 && rand() % 100 < 20) {
            Sound_Play(1, 0x47, 0x7F, 0x40, -500);
        }
        gStgBreak->soundTimer--;
        if (gStgBreak->soundTimer <= 0) {
            Sound_Play(1, 0x4A, 0x7F, 0x40, -850);
            gStgBreak->soundTimer = rand() % 80 + 60;
        }
    }
}

void StgBreakScene_Init(EftTask *task, void *param) {
    s32 i;

    gStgBreak = Mem_Alloc(sizeof(StgBreakWork));
    memset(gStgBreak, 0, sizeof(StgBreakWork));
    gStgBreakScene.isStopped = 0;
    for (i = 0; i < PARTICLE_NUM; i++) {
        Particle *particle = &gStgBreak->particle[i];

        memset(particle, 0, sizeof(Particle));
    }
    gStgBreak->radius = 8.0f;
    gStgBreak->unkC = 20.0f;
    gStgBreak->frame = 0;
    gStgBreak->soundTimer = 60;
    gStgBreak->cam.anim = (s32)gStgBreakScene.anim;
    gStgBreak->cam.side = -1;
    gStgBreak->cam.unk8 = -1;
    EftCam_Start(&gStgBreak->cam);
    EftCam_SetHold(1);
}

void StgBreakScene_Term(EftTask *task) {
    if (gStgBreak != NULL) {
        Mem_Free(gStgBreak);
        gStgBreak = NULL;
    }
}

void StgBreakScene_Draw(EftTask *task) {
    Particle *particle;
    s32 i;

    if (!gStgBreakScene.isStopped) {
        StgBreak_DrawModel(gStgBreakScene.model, NULL);
        StgBreak_SendTex(NULL, 0, 0);
        particle = gStgBreak->particle;
        for (i = 0; i < PARTICLE_NUM; i++, particle++) {
            if (particle->isUsed) {
                particle->draw(particle);
            }
        }
    }
}

void StgBreakScene_Stub1(EftTask *task) {
}

void StgBreakScene_Stub2(EftTask *task) {
}
