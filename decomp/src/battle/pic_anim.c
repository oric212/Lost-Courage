#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Animated pictures: up to 20 parts, each a picture whose size, colour and angle run through three values, at the
 * start, in the middle and at the end. A part turns to the camera or has a direction in the scene, and may consist of
 * four mirrored quarters.
 */

#define PIC_PART_MAX 20
#define PIC_CLIP_MAX 8
#define PIC_DEGREE 0.017453292f
#define PIC_SIZE_UNIT 0.18f /* a pixel in the scene (guess) */
#define PIC_FRONT_Z 0xFFFFFF
#define PIC_SCALE_SHIFT 12
#define PIC_RAND_RANGE 2147483600.0f

/* PicKeys.flags */
#define PIC_STRETCHES 0x1 /* guess: gets its times when it first ends */
#define PIC_STRETCHED 0x2

/* PicKeys.grid: how a texture is cut into frames */
#define PIC_GRID_2X2 0
#define PIC_GRID_4X2 1
#define PIC_GRID_4X4 2
#define PIC_GRID_3X3 3

/* What is drawn. */
typedef struct {
    VuVec start;
    VuVec pos; /* 0x10 */
    VuVec size; /* 0x20 */
    VuVec color; /* 0x30 */
    u32 scale; /* 0x40 */
    f32 angle; /* 0x44: in degrees */
    s32 blend;
    u8 tex; /* 0x4C */
} PicState; /* 0x50 */

/* A: from the start to the middle, B: from there to the end. */
typedef struct {
    f32 spanA;
    f32 spanB;
    f32 start; /* 0x8 */
    f32 middle;
    f32 end; /* 0x10 */
    f32 angleStepA;
    f32 angleStepB; /* 0x18 */
    f32 angleFrom;
    f32 angle[3]; /* 0x20 */
    VuVec colorStepA; /* 0x30 */
    VuVec colorStepB;
    VuVec colorFrom; /* 0x50 */
    VuVec color[3]; /* 0x60 */
    VuVec sizeStepA; /* 0x90 */
    VuVec sizeStepB;
    VuVec sizeFrom; /* 0xB0 */
    VuVec size[3]; /* 0xC0 */
    VuVec pos; /* 0xF0 */
    s32 unk100;
    s32 flags; /* 0x104 */
    u8 tex; /* 0x108 */
    u8 clut; /* behind the picture */
    u8 hasClut;
    u8 isOn;
    u8 isFourfold; /* 0x10C */
    u8 unk10D;
    u8 hasFrames;
    s32 grid; /* 0x110 */
    s32 blinkTime[2]; /* 0x114: off, on */
    s32 blink; /* 0x11C: negative while it is off */
    u8 everyTime; /* 0x120: a new frame each time, not every second one */
    s32 order; /* 0x124: 1: any frame */
    s32 unk128;
    s32 unk12C;
} PicKeys; /* 0x130 */

typedef struct {
    s32 kind;
    PicState state; /* 0x10 */
    PicKeys keys; /* 0x60 */
    s32 frameNum; /* 0x190 */
    s32 frame;
    s32 timer; /* 0x198 */
    u8 loops;
    s32 num; /* 0x1A0: in the first part: how many there are */
    f32 end; /* 0x1A4 */
    s32 stretch;
} PicPart; /* 0x1B0 */

typedef struct {
    PicPart part[PIC_PART_MAX];
    TexEntry *tex; /* 0x21C0 */
    f32 end;
    f32 time; /* 0x21C8 */
    u8 num;
    f32 scale; /* 0x21D0 */
    s32 unk21D4;
    u8 unk21D8;
    u8 loops;
    u8 isOn;
} __attribute__((aligned(16))) PicAnim; /* 0x21E0 */

/* An animation in a file. */
typedef struct {
    VuVec unk0;
    PicPart part[PIC_PART_MAX]; /* 0x10 */
    f32 time; /* 0x21D0 */
    f32 end;
    u8 num; /* 0x21D8: in the first one: how many there are */
    u8 unk21D9[3];
    u8 isShown;
    u8 isOn;
} PicClip; /* 0x21E0 */

typedef struct {
    PicClip clip[PIC_CLIP_MAX];
    u8 num; /* 0x10F00 */
    f32 scale[PIC_CLIP_MAX];
} PicBank;

/* One animation out of a file, with its own time. */
typedef struct {
    PicClip clip;
    f32 scale; /* 0x21E0 */
    u8 idx;
    u8 isOn;
    TexEntry *tex; /* 0x21E8 */
} PicPlayer; /* 0x21F0 */

f32 func_0030D3C0(f32 x); /* floorf */
void *func_0032512C(void *dst, void *src, u32 size); /* memcpy */
void func_00312A28(f32 *out, f32 *in, f32 min, f32 max); /* sceVu0ClampVector (guess) */
void func_00312698(VuMtx out, VuMtx in, f32 *pos); /* sceVu0TransMatrix (guess) */
void func_00312EC0(IVec4 *out, VuMtx mtx, VuVec *in, s32 num, s32 mode); /* sceVu0RotTransPersN (guess) */
void func_0029C8A8(void);
void func_0029D5B0(VuMtx out);
s32 func_001E4FB8(PicAnim *anim, PicPart *part); /* stretches a part's times, 0: it is over */
void func_001E65C8(f32 *out, TexEntry *tex, u8 idx); /* gets the size of a picture */
void func_001E6400(VuVec *pos, f32 *stA, f32 *stB, u8 r, u8 g, u8 b, u8 a, s32 blend, s32 unused, u64 tex0, s32 z,
                   u8 isFront);
void func_001F23B8(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 shiftX, f32 shiftY, u32 width, u32 height, f32 dist,
                   s32 unused, u32 scale, f32 left, f32 top, f32 right, f32 bottom, f32 angle, s32 unused2, s32 blend,
                   u8 isFront, TexEntry *tex);

s32 PicAnim_SetFrom(f32 a, f32 b, f32 c);
s32 PicAnim_Step(PicAnim *anim);
void PicAnim_Draw(PicAnim *anim, TexEntry *tex, u8 isFront);
void PicAnim_DrawDir(PicAnim *anim, f32 *dir, TexEntry *tex, u8 isFront);
void PicAnim_DrawNear(PicAnim *anim, TexEntry *tex, u8 isFront, f32 dist);
void PicAnim_DrawDir4(PicAnim *anim, f32 *dir, TexEntry *tex, u8 isFront);
void PicAnim_DrawAt(PicAnim *anim, TexEntry *tex, u8 isFront, f32 x, f32 y, f32 angle);
void PicAnim_Draw4(PicAnim *anim, TexEntry *tex, u8 isFront);
s32 PicClip_Step(PicClip *clip);
void PicClip_Draw(PicClip *clip, TexEntry *tex, f32 scale);
void PicPlayer_SetSize(PicPlayer *player, f32 scale);
void PicPart_Init(PicPart *part, PicPart from, f32 *pos, f32 *colorA, f32 *colorB, f32 *colorC, f32 scale, f32 angle);
void PicPart_SetSteps(PicPart *part);
void PicPart_Step(PicPart *part, PicAnim *anim, f32 time);
void PicPart_Draw(PicPart *part, f32 scale, TexEntry *tex, u8 isFront);
void PicPart_DrawNear(PicPart *part, TexEntry *tex, f32 scale, f32 dist, u8 isFront);
void PicPart_DrawDir(PicPart *part, f32 *dir, TexEntry *tex, f32 scale, u8 isFront);
void PicPart_DrawDir4(PicPart *part, f32 *dir, f32 scale, TexEntry *tex, u8 isFront);
void PicPart_DrawAt(PicPart *part, TexEntry *tex, u8 isFront, f32 x, f32 y, f32 scale);
void PicPart_Draw4(PicPart *part, TexEntry *tex, u8 isFront, f32 scale);
void PicAnim_SetTime(PicAnim *anim, s32 time);
void PicPart_SetTime(PicPart *part, f32 angle, s32 now, s32 end, f32 *color, f32 *size);
void PicState_Start(PicState *state, PicKeys keys);
void PicState_Step(PicState *state, PicKeys keys, f32 *colorStep, f32 *sizeStep, f32 angleStep);
void PicState_Draw(PicState state, PicKeys keys, TexEntry *tex, s32 frame, f32 scale, u8 isFront);
void PicState_DrawNear(PicState state, PicKeys keys, TexEntry *tex, s32 frame, f32 scale, f32 dist, u8 isFront);
void PicState_DrawAt(PicState state, PicKeys keys, s32 frame, TexEntry *tex, f32 x, f32 y, f32 scale, u8 isFront);
void PicState_Draw4(PicState state, PicKeys keys, TexEntry *tex, f32 scale, u8 isFront);
void PicState_DrawNear4(PicState state, PicKeys keys, TexEntry *tex, f32 scale, f32 dist, u8 isFront);
void PicState_DrawDir(PicState state, PicKeys keys, f32 *pos, f32 *size, f32 *dir, f32 *stA, f32 *stB, u8 isFront,
                      f32 scale, TexEntry *tex);
void Pic_Rotate(f32 *vec, f32 *axis, f32 angle);
void Pic_DrawRectAt(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 shiftX, s32 shiftY, u32 width, u32 height, f32 left,
                    f32 top, f32 right, f32 bottom, f32 angle, s32 unused, u32 scale, s32 unused2, s32 blend, u8 isFront,
                    s32 hasDepth, s32 *depth, TexEntry *tex);
void Pic_DrawRectClut(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 shiftX, s32 shiftY, u32 width, u32 height,
                      f32 left, f32 top, f32 right, f32 bottom, f32 angle, s32 unused, u32 scale, s32 unused2, s32 blend,
                      s32 clut, u8 isFront, TexEntry *tex);
void Pic_DrawRect(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, f32 left, f32 top, f32 right,
                  f32 bottom, f32 angle, s32 unused, u32 scale, s32 unused2, s32 blend, u8 isFront, TexEntry *tex);

f32 gPicGrid2x2[4][4] = {
    { 0.0f, 0.0f, 0.5f, 0.5f },
    { 0.5f, 0.0f, 1.0f, 0.5f },
    { 0.0f, 0.5f, 0.5f, 1.0f },
    { 0.5f, 0.5f, 1.0f, 1.0f },
};
f32 gPicGrid4x2[8][4] = {
    { 0.0f, 0.0f, 0.25f, 0.5f },
    { 0.25f, 0.0f, 0.5f, 0.5f },
    { 0.5f, 0.0f, 0.75f, 0.5f },
    { 0.75f, 0.0f, 1.0f, 0.5f },
    { 0.0f, 0.5f, 0.25f, 1.0f },
    { 0.25f, 0.5f, 0.5f, 1.0f },
    { 0.5f, 0.5f, 0.75f, 1.0f },
    { 0.75f, 0.5f, 1.0f, 1.0f },
};
f32 gPicGrid3x3[9][4] = {
    { 0.0f, 0.0f, 0.33f, 0.33f },
    { 0.33f, 0.0f, 0.66f, 0.33f },
    { 0.66f, 0.0f, 0.99f, 0.33f },
    { 0.0f, 0.33f, 0.33f, 0.66f },
    { 0.33f, 0.33f, 0.66f, 0.66f },
    { 0.66f, 0.33f, 0.99f, 0.66f },
    { 0.0f, 0.66f, 0.33f, 0.99f },
    { 0.33f, 0.66f, 0.66f, 0.99f },
    { 0.66f, 0.66f, 0.99f, 0.99f },
};
f32 gPicGrid4x4[16][4] = {
    { 0.0f, 0.0f, 0.25f, 0.25f },
    { 0.25f, 0.0f, 0.5f, 0.25f },
    { 0.5f, 0.0f, 0.75f, 0.25f },
    { 0.75f, 0.0f, 1.0f, 0.25f },
    { 0.0f, 0.25f, 0.25f, 0.5f },
    { 0.25f, 0.25f, 0.5f, 0.5f },
    { 0.5f, 0.25f, 0.75f, 0.5f },
    { 0.75f, 0.25f, 1.0f, 0.5f },
    { 0.0f, 0.5f, 0.25f, 0.75f },
    { 0.25f, 0.5f, 0.5f, 0.75f },
    { 0.5f, 0.5f, 0.75f, 0.75f },
    { 0.75f, 0.5f, 1.0f, 0.75f },
    { 0.0f, 0.75f, 0.25f, 1.0f },
    { 0.25f, 0.75f, 0.5f, 1.0f },
    { 0.5f, 0.75f, 0.75f, 1.0f },
    { 0.75f, 0.75f, 1.0f, 1.0f },
};

s32 PicAnim_SetFrom(f32 a, f32 b, f32 c) {
    return 0;
}

s32 PicAnim_SetFromOne(f32 value) {
    return PicAnim_SetFrom(0.0f, 0.0f, value);
}

#define INIT_ANIM(anim, from) \
    { \
        (anim)->end = (from)[0].end; \
        (anim)->num = (from)[0].num; \
        (anim)->time = 0.0f; \
        (anim)->loops = (from)[0].loops; \
        (anim)->scale = 1.0f; \
        (anim)->isOn = 1; \
        (anim)->tex = NULL; \
    }

void PicAnim_Init(PicAnim *anim, PicPart *from, f32 *pos, f32 scale, f32 angle) {
    VuVec none;
    s32 i;

    memset(none, 0, sizeof(VuVec));
    memset(anim, 0, sizeof(PicAnim));
    INIT_ANIM(anim, from)
    for (i = 0; i < anim->num; i++) {
        PicPart_Init(&anim->part[i], from[i], pos, none, none, none, scale, angle);
    }
}

/* With other colours for the start, the middle and the end; a value of 0 leaves the file's. */
void PicAnim_InitColors(PicAnim *anim, PicPart *from, f32 *pos, f32 *colorA, f32 *colorB, f32 *colorC, f32 scale,
                        f32 angle) {
    s32 i;

    memset(anim, 0, sizeof(PicAnim));
    INIT_ANIM(anim, from)
    for (i = 0; i < anim->num; i++) {
        PicPart_Init(&anim->part[i], from[i], pos, colorA, colorB, colorC, scale, angle);
    }
}

void PicAnim_InitPlain(PicAnim *anim, PicPart *from, f32 *pos, f32 scale) {
    VuVec none;
    s32 i;

    memset(anim, 0, sizeof(PicAnim));
    none[0] = 0.0f;
    none[1] = 0.0f;
    none[2] = 0.0f;
    none[3] = 0.0f;
    INIT_ANIM(anim, from)
    for (i = 0; i < anim->num; i++) {
        PicPart_Init(&anim->part[i], from[i], pos, none, none, none, scale, 0.0f);
    }
}

void PicAnim_InitTex(PicAnim *anim, PicPart *from, TexEntry *tex, f32 *pos, f32 scale) {
    PicAnim_InitPlain(anim, from, pos, scale);
    anim->tex = tex;
    anim->isOn = 0;
}

/* 0: it is over. */
s32 PicAnim_Step(PicAnim *anim) {
    s32 i;

    if (!anim->isOn) {
        return 0;
    }
    for (i = 0; i < anim->num; i++) {
        PicPart_Step(&anim->part[i], anim, anim->time);
    }
    anim->time += 1.0f;
    if (anim->end < anim->time) {
        if (!anim->loops) {
            anim->isOn = 0;
            return 0;
        }
        for (i = 0; i < anim->num; i++) {
            PicState_Start(&anim->part[i].state, anim->part[i].keys);
        }
        anim->time = 0.0f;
    }
    anim->isOn = 1;
    return 1;
}

s32 PicAnim_Update(PicAnim *anim) {
    PicAnim_Step(anim);
    return anim->isOn;
}

void PicAnim_Draw(PicAnim *anim, TexEntry *tex, u8 isFront) {
    s32 i;

    if (anim->isOn) {
        for (i = 0; i < anim->num; i++) {
            PicPart_Draw(&anim->part[i], anim->scale, tex, isFront);
        }
    }
}

void PicAnim_DrawOwn(PicAnim *anim, u8 isFront) {
    PicAnim_Draw(anim, anim->tex, isFront);
}

void PicAnim_DrawDir(PicAnim *anim, f32 *dir, TexEntry *tex, u8 isFront) {
    s32 i;

    if (anim->isOn) {
        for (i = 0; i < anim->num; i++) {
            PicPart_DrawDir(&anim->part[i], dir, tex, anim->scale, isFront);
        }
    }
}

void PicAnim_DrawDirOwn(PicAnim *anim, f32 *dir, u8 isFront) {
    PicAnim_DrawDir(anim, dir, anim->tex, isFront);
}

void PicAnim_DrawNear(PicAnim *anim, TexEntry *tex, u8 isFront, f32 dist) {
    s32 i;

    if (anim->isOn) {
        for (i = 0; i < anim->num; i++) {
            PicPart_DrawNear(&anim->part[i], tex, anim->scale, dist, isFront);
        }
    }
}

void PicAnim_DrawNearOwn(PicAnim *anim, u8 isFront, f32 dist) {
    PicAnim_DrawNear(anim, anim->tex, isFront, dist);
}

void PicAnim_DrawDir4(PicAnim *anim, f32 *dir, TexEntry *tex, u8 isFront) {
    s32 i;

    if (anim->isOn) {
        for (i = 0; i < anim->num; i++) {
            PicPart_DrawDir4(&anim->part[i], dir, anim->scale, tex, isFront);
        }
    }
}

void PicAnim_DrawDir4Own(PicAnim *anim, f32 *dir, u8 isFront) {
    PicAnim_DrawDir4(anim, dir, anim->tex, isFront);
}

/* Moved by `x` and `y` times its size and turned. */
void PicAnim_DrawAt(PicAnim *anim, TexEntry *tex, u8 isFront, f32 x, f32 y, f32 angle) {
    s32 i;

    if (anim->isOn) {
        for (i = 0; i < anim->num; i++) {
            anim->part[i].state.angle = angle;
            PicPart_DrawAt(&anim->part[i], tex, isFront, anim->part[i].state.size[0] * x,
                           anim->part[i].state.size[1] * y, anim->scale);
        }
    }
}

void PicAnim_DrawAtOwn(PicAnim *anim, u8 isFront, f32 x, f32 y, f32 angle) {
    PicAnim_DrawAt(anim, anim->tex, isFront, x, y, angle);
}

void PicAnim_Draw4(PicAnim *anim, TexEntry *tex, u8 isFront) {
    s32 i;

    if (anim->isOn) {
        for (i = 0; i < anim->num; i++) {
            PicPart_Draw4(&anim->part[i], tex, isFront, anim->scale);
        }
    }
}

void PicAnim_Draw4Own(PicAnim *anim, u8 isFront) {
    PicAnim_Draw4(anim, anim->tex, isFront);
}

f32 PicAnim_GetTime(PicAnim anim) {
    return anim.time;
}

f32 PicAnim_GetTime2(PicAnim anim) {
    return anim.time;
}

void PicAnim_Start(PicAnim *anim) {
    anim->isOn = 1;
}

s32 PicAnim_IsOn(PicAnim *anim) {
    return anim->isOn;
}

void PicBank_Init(PicBank *bank, PicClip *from) {
    s32 i;
    s32 j;

    func_0032512C(bank, from, from->num * sizeof(PicClip));
    bank->num = from->num;
    for (i = 0; i < bank->num; i++) {
        PicClip *clip = &bank->clip[i];
        PicPart *part = clip->part;

        bank->clip[i].isOn = 1;
        bank->clip[i].time = 0.0f;
        bank->scale[i] = 1.0f;
        for (j = 0; j < clip->part->num; j++, part++) {
            PicPart_SetSteps(part);
            PicState_Start(&part->state, part->keys);
        }
    }
}

s32 PicBank_Update(PicBank *bank, u8 idx) {
    PicClip *clip;

    if (idx >= bank->num) {
        return 0;
    }
    clip = &bank->clip[idx];
    if (clip->isOn) {
        clip->isOn = PicClip_Step(clip);
    }
    return clip->isOn;
}

void PicBank_Draw(PicBank *bank, TexEntry *tex, u8 idx) {
    if (idx < bank->num) {
        PicClip *clip = &bank->clip[idx];

        if (!clip->isOn) {
            return;
        }
        PicClip_Draw(clip, tex, bank->scale[idx]);
    }
}

/* 0: it is over. */
s32 PicClip_Step(PicClip *clip) {
    PicPart *part = clip->part;
    PicPart *first = part;
    u8 loops = part->loops;
    s32 i;

    for (i = 0; i < clip->part[0].num; i++, part++) {
        PicPart_Step(part, NULL, clip->time);
    }
    clip->time += 1.0f;
    if (clip->end < clip->time) {
        if (loops) {
            part = first;
            for (i = 0; i < clip->part[0].num; i++, part++) {
                PicState_Start(&part->state, part->keys);
            }
            clip->time = 0.0f;
        } else {
            return 0;
        }
    }
    return 1;
}

void PicClip_Draw(PicClip *clip, TexEntry *tex, f32 scale) {
    s32 i;

    if (clip->isShown) {
        PicPart *part = clip->part;

        for (i = 0; i < clip->part[0].num; i++, part++) {
            PicPart_Draw(part, scale, tex, 0);
        }
    }
}

void PicBank_SetPos(PicBank *bank, u8 idx, f32 *pos) {
    s32 i;

    if (idx < bank->num) {
        PicClip *clip = &bank->clip[idx];
        PicPart *part = clip->part;

        for (i = 0; i < clip->part[0].num; i++, part++) {
            COPY_VEC(part->keys.pos, pos)
            COPY_VEC(part->state.pos, pos)
        }
    }
}

#define SCALE_PART(part, scale) \
    { \
        sceVu0ScaleVectorXYZ((part)->keys.sizeFrom, (part)->keys.sizeFrom, scale); \
        sceVu0ScaleVectorXYZ((part)->keys.size[0], (part)->keys.size[0], scale); \
        sceVu0ScaleVectorXYZ((part)->keys.size[1], (part)->keys.size[1], scale); \
        sceVu0ScaleVectorXYZ((part)->keys.size[2], (part)->keys.size[2], scale); \
        PicPart_SetSteps(part); \
        PicState_Start(&(part)->state, (part)->keys); \
    }

void PicBank_SetSize(PicBank *bank, u8 idx, f32 scale) {
    s32 i;

    if (idx < bank->num) {
        PicClip *clip = &bank->clip[idx];
        PicPart *part = clip->part;

        for (i = 0; i < clip->part[0].num; i++, part++) {
            SCALE_PART(part, scale)
        }
    }
}

void PicBank_SetScale(PicBank *bank, u8 idx, f32 scale) {
    if (idx < bank->num) {
        bank->scale[idx] = scale;
    }
}

/* The part ends with its last size and without alpha. */
/* color[3] is set as a word: as a float the compiler drops the copy before it. */
#define SET_PART_TIME(part, now, whole, time) \
    { \
        VuVec size; \
        VuVec color; \
        f32 rate; \
        f32 angle; \
\
        COPY_VEC(size, (part)->keys.size[2]) \
        COPY_VEC(color, (part)->keys.color[2]) \
        rate = (part)->keys.end / (whole); \
        *(s32 *)&color[3] = 0; \
        angle = (part)->keys.angle[2]; \
        PicPart_SetTime(part, angle, now, func_0030D3C0((time) * rate + 0.5f), color, size); \
        (part)->loops = 0; \
    }

/* Makes it end after `time`. */
void PicBank_SetTime(PicBank *bank, u8 idx, s32 time) {
    s32 i;

    if (idx < bank->num) {
        PicClip *clip = &bank->clip[idx];
        PicPart *part = clip->part;

        for (i = 0; i < clip->part[0].num; i++, part++) {
            SET_PART_TIME(part, clip->time, clip->end, time)
        }
        clip->end = time;
        clip->time = 0.0f;
    }
}

s32 PicPlayer_Init(PicPlayer *player, PicClip *from, TexEntry *tex, u8 idx, f32 scale) {
    PicPart *part;
    s32 i;

    if (idx >= from->num) {
        return 0;
    }
    player->clip = from[idx];
    part = player->clip.part;
    player->idx = idx;
    player->scale = 1.0f;
    player->tex = tex;
    player->isOn = 0;
    player->clip.time = 0.0f;
    PicPlayer_SetSize(player, scale);
    for (i = 0; i < player->clip.part[0].num; i++, part++) {
        part->frame = 0;
        part->timer = 0;
        PicPart_SetSteps(part);
        PicState_Start(&part->state, part->keys);
    }
    return 1;
}

s32 PicPlayer_Update(PicPlayer *player) {
    if (player->isOn) {
        return player->isOn = PicClip_Step(&player->clip);
    }
    return player->isOn;
}

void PicPlayer_Draw(PicPlayer *player) {
    if (player->isOn) {
        PicClip_Draw(&player->clip, player->tex, player->scale);
    }
}

void PicPlayer_SetPos(PicPlayer *player, f32 *pos) {
    PicPart *part = player->clip.part;
    s32 i;

    for (i = 0; i < player->clip.part[0].num; i++) {
        COPY_VEC(part[i].keys.pos, pos)
        COPY_VEC(part[i].state.pos, pos)
    }
}

void PicPlayer_SetSize(PicPlayer *player, f32 scale) {
    PicPart *part = player->clip.part;
    s32 i;

    for (i = 0; i < player->clip.part[0].num; i++, part++) {
        SCALE_PART(part, scale)
    }
}

void PicPlayer_SetScale(PicPlayer *player, f32 scale) {
    player->scale = scale;
}

void PicPlayer_SetTime(PicPlayer *player, s32 time) {
    PicPart *part = player->clip.part;
    s32 i;

    for (i = 0; i < player->clip.part[0].num; i++, part++) {
        SET_PART_TIME(part, player->clip.time, player->clip.end, time)
    }
    player->clip.end = time;
    player->clip.time = 0.0f;
}

void PicPlayer_Start(PicPlayer *player) {
    player->isOn = 1;
}

void PicPart_Init(PicPart *part, PicPart from, f32 *pos, f32 *colorA, f32 *colorB, f32 *colorC, f32 scale, f32 angle) {
    s32 i;

    *part = from;
    if (scale == 0.0f) {
        scale = 1.0f;
    }
    if (part->kind < 4) {
        part->keys.flags = 0;
        part->stretch = 0;
    }
    COPY_VEC(part->keys.pos, pos)
    sceVu0ScaleVector(part->keys.size[0], part->keys.size[0], scale);
    sceVu0ScaleVector(part->keys.size[1], part->keys.size[1], scale);
    sceVu0ScaleVector(part->keys.size[2], part->keys.size[2], scale);
    sceVu0ScaleVector(part->keys.sizeFrom, part->keys.sizeFrom, scale);
    part->keys.angle[2] += angle;
    PicPart_SetSteps(part);
    for (i = 0; i < 4; i++) {
        if (colorA[i] != 0.0f) {
            part->keys.colorFrom[i] = colorA[i];
            part->keys.color[0][i] = colorA[i];
        }
        if (colorB[i] != 0.0f) {
            part->keys.color[1][i] = colorB[i];
        }
        if (colorC[i] != 0.0f) {
            part->keys.color[2][i] = colorC[i];
        }
    }
    part->frame = 0;
    part->timer = 0;
    PicState_Start(&part->state, part->keys);
}

/* The change in one step, from the values and their times. */
void PicPart_SetSteps(PicPart *part) {
    f32 speed = 1.0f;

    if (part->keys.flags & PIC_STRETCHED) {
        return;
    }
    part->keys.spanA = part->keys.middle - part->keys.start;
    part->keys.spanB = part->keys.end - part->keys.middle;
    if (part->keys.spanA < 1.0f) {
        part->keys.spanA = 1.0f;
    }
    if (part->keys.spanB < 1.0f) {
        part->keys.spanB = 1.0f;
    }
    sceVu0SubVector(part->keys.colorStepA, part->keys.color[1], part->keys.color[0]);
    sceVu0SubVector(part->keys.colorStepB, part->keys.color[2], part->keys.color[1]);
    sceVu0DivVector(part->keys.colorStepA, part->keys.colorStepA, part->keys.spanA);
    sceVu0DivVector(part->keys.colorStepB, part->keys.colorStepB, part->keys.spanB);
    sceVu0ScaleVector(part->keys.colorStepA, part->keys.colorStepA, speed);
    sceVu0ScaleVector(part->keys.colorStepB, part->keys.colorStepB, speed);
    sceVu0SubVector(part->keys.sizeStepA, part->keys.size[1], part->keys.size[0]);
    sceVu0SubVector(part->keys.sizeStepB, part->keys.size[2], part->keys.size[1]);
    sceVu0DivVector(part->keys.sizeStepA, part->keys.sizeStepA, part->keys.spanA);
    sceVu0DivVector(part->keys.sizeStepB, part->keys.sizeStepB, part->keys.spanB);
    sceVu0ScaleVector(part->keys.sizeStepA, part->keys.sizeStepA, speed);
    sceVu0ScaleVector(part->keys.sizeStepB, part->keys.sizeStepB, speed);
    part->keys.angleStepA = (part->keys.angle[1] - part->keys.angle[0]) / part->keys.spanA;
    part->keys.angleStepB = (part->keys.angle[2] - part->keys.angle[1]) / part->keys.spanB;
}

void PicPart_Step(PicPart *part, PicAnim *anim, f32 time) {
    if (time < part->keys.start) {
        return;
    }
    if (part->keys.end <= time) {
        if (!func_001E4FB8(anim, part)) {
            return;
        }
    }
    if (part->keys.start <= time && time < part->keys.middle) {
        PicState_Step(&part->state, part->keys, part->keys.colorStepA, part->keys.sizeStepA, part->keys.angleStepA);
    }
    if (part->keys.middle <= time && time < part->keys.end) {
        PicState_Step(&part->state, part->keys, part->keys.colorStepB, part->keys.sizeStepB, part->keys.angleStepB);
    }
    if (!part->keys.hasFrames) {
        return;
    }
    if (part->keys.blinkTime[0] && part->keys.blinkTime[1]) {
        s32 isOn = part->keys.blink >= 0;

        if (part->timer >= part->keys.blinkTime[isOn]) {
            part->timer = 0;
            part->keys.blink = -part->keys.blink;
        }
        if (part->keys.blink < 0) {
            part->keys.isOn = 0;
        } else {
            part->keys.isOn = 1;
        }
    }
    if (part->keys.everyTime || !((s32)time & 1)) {
        switch (part->keys.order) {
            case 0:
            default:
                part->frame++;
                part->timer++;
                break;
            case 1:
                part->frame += (s32)(rand() / PIC_RAND_RANGE * part->frameNum);
                part->timer++;
                break;
        }
    }
    if (part->frame >= part->frameNum) {
        part->frame = 0;
    }
    if (part->state.color[3] <= 0.0f) {
        part->keys.isOn = 0;
    }
}

void PicPart_Draw(PicPart *part, f32 scale, TexEntry *tex, u8 isFront) {
    if (part->keys.isOn) {
        if (!part->keys.isFourfold) {
            PicState_Draw(part->state, part->keys, tex, part->frame, scale, isFront);
        } else {
            PicState_Draw4(part->state, part->keys, tex, scale, isFront);
        }
    }
}

void PicPart_DrawNear(PicPart *part, TexEntry *tex, f32 scale, f32 dist, u8 isFront) {
    if (part->keys.isOn) {
        if (!part->keys.isFourfold) {
            PicState_DrawNear(part->state, part->keys, tex, part->frame, scale, dist, isFront);
        } else {
            PicState_DrawNear4(part->state, part->keys, tex, scale, dist, isFront);
        }
    }
}

/* The part of the texture that a frame shows. */
#define SET_FRAME(rect, grid, idx) \
    { \
        (rect)[0] = (grid)[idx][0]; \
        (rect)[1] = (grid)[idx][1]; \
        (rect)[2] = (grid)[idx][2]; \
        (rect)[3] = (grid)[idx][3]; \
    }

void PicPart_DrawDir(PicPart *part, f32 *dir, TexEntry *tex, f32 scale, u8 isFront) {
    VuVec texSize;
    VuVec origin;
    VuVec stA;
    VuVec stB;
    VuVec size;
    VuVec rect;
    f32 high;
    f32 low;

    func_001E65C8(texSize, tex, part->state.tex);
    high = (texSize[0] - 1.0f) / texSize[0];
    low = 1.0f / texSize[1];
    if (part->keys.hasFrames) {
        switch (part->keys.grid) {
            case PIC_GRID_2X2:
                SET_FRAME(rect, gPicGrid2x2, part->frame)
                break;
            case PIC_GRID_4X2:
                SET_FRAME(rect, gPicGrid4x2, part->frame)
                break;
            case PIC_GRID_4X4:
                SET_FRAME(rect, gPicGrid4x4, part->frame)
                break;
            case PIC_GRID_3X3:
                SET_FRAME(rect, gPicGrid3x3, part->frame)
                break;
        }
    } else {
        rect[0] = low;
        rect[1] = low;
        rect[2] = high;
        rect[3] = high;
    }
    origin[0] = 0.0f;
    origin[1] = 0.0f;
    origin[2] = 0.0f;
    origin[3] = 1.0f;
    if (part->keys.isOn) {
        if (!part->keys.isFourfold) {
            stA[0] = rect[0];
            stA[1] = rect[1];
            stA[2] = rect[2];
            stA[3] = rect[1];
            stB[0] = rect[0];
            stB[1] = rect[3];
            stB[2] = rect[2];
            stB[3] = rect[3];
            sceVu0ScaleVector(size, part->state.size, scale);
            PicState_DrawDir(part->state, part->keys, origin, size, dir, stA, stB, isFront, scale, tex);
        } else {
            PicPart_DrawDir4(part, dir, scale, tex, isFront);
        }
    }
}

#define SET_ST(st, a, b, c, d) \
    { \
        (st)[0] = a; \
        (st)[1] = b; \
        (st)[2] = c; \
        (st)[3] = d; \
    }

void PicPart_DrawDir4(PicPart *part, f32 *dir, f32 scale, TexEntry *tex, u8 isFront) {
    VuVec texSize;
    VuVec up;
    VuVec side;
    VuVec front;
    VuVec quad[4];
    VuVec st[4][2];
    VuVec half;
    VuVec size;
    f32 high;
    f32 low;
    s32 i;

    func_001E65C8(texSize, tex, part->state.tex);
    high = (texSize[0] - 1.0f) / texSize[0];
    low = 1.0f / texSize[1];
    COPY_VEC(front, dir)
    SET_ST(up, 0.0f, -1.0f, 0.0f, 1.0f)
    sceVu0ScaleVector(size, part->state.size, scale);
    if (part->keys.isOn) {
        VuVec sideStep;
        VuVec upStep;
        VuVec right;
        VuVec left;
        VuVec origin;

        SET_ST(st[0][0], low, low, high, low)
        SET_ST(st[0][1], low, high, high, high)
        SET_ST(st[1][0], high, low, low, low)
        SET_ST(st[1][1], high, high, low, high)
        SET_ST(st[2][0], low, high, high, high)
        SET_ST(st[2][1], low, low, high, low)
        SET_ST(st[3][0], high, high, low, high)
        SET_ST(st[3][1], high, low, low, low)
        sceVu0OuterProduct(side, front, up);
        sceVu0OuterProduct(up, side, front);
        sceVu0Normalize(side, side);
        sceVu0Normalize(up, up);
        SET_ST(origin, 0.0f, 0.0f, 0.0f, 1.0f)
        sceVu0ScaleVector(half, size, 0.5f);
        sceVu0ScaleVector(sideStep, side, half[0] * part->state.scale * PIC_SIZE_UNIT * 0.5f);
        sceVu0ScaleVector(upStep, up, half[1] * part->state.scale * PIC_SIZE_UNIT * 0.5f);
        sceVu0AddVector(right, origin, sideStep);
        sceVu0SubVector(left, origin, sideStep);
        sceVu0AddVector(quad[0], right, upStep);
        sceVu0AddVector(quad[1], left, upStep);
        sceVu0SubVector(quad[2], right, upStep);
        sceVu0SubVector(quad[3], left, upStep);
        for (i = 0; i < 4; i++) {
            PicState_DrawDir(part->state, part->keys, quad[i], half, dir, st[i][0], st[i][1], isFront, scale, tex);
        }
    }
}

void PicPart_DrawAt(PicPart *part, TexEntry *tex, u8 isFront, f32 x, f32 y, f32 scale) {
    if (part->keys.isOn) {
        PicState_DrawAt(part->state, part->keys, part->frame, tex, x, y, scale, isFront);
    }
}

void PicPart_Draw4(PicPart *part, TexEntry *tex, u8 isFront, f32 scale) {
    if (part->keys.isOn) {
        PicState_Draw4(part->state, part->keys, tex, scale, isFront);
    }
}

void PicAnim_SetPos(PicAnim *anim, f32 *pos) {
    s32 i;

    for (i = 0; i < anim->num; i++) {
        COPY_VEC(anim->part[i].state.pos, pos)
        COPY_VEC(anim->part[i].keys.pos, pos)
    }
}

void PicAnim_SetPos2(PicAnim *anim, f32 *pos) {
    s32 i;

    for (i = 0; i < anim->num; i++) {
        COPY_VEC(anim->part[i].state.pos, pos)
        COPY_VEC(anim->part[i].keys.pos, pos)
    }
}

void PicAnim_SetScale(PicAnim *anim, f32 scale) {
    anim->scale = scale;
}

void PicAnim_SetScale2(PicAnim *anim, f32 scale) {
    anim->scale = scale;
}

/* Makes it end after `time`. */
void PicAnim_SetTime(PicAnim *anim, s32 time) {
    PicPart *part = anim->part;
    s32 i;

    for (i = 0; i < anim->part[0].num; i++, part++) {
        SET_PART_TIME(part, anim->time, anim->end, time)
    }
    anim->end = time;
    anim->time = 0.0f;
    anim->loops = 0;
}

void PicAnim_Stop(PicAnim *anim, s32 time) {
    PicAnim_SetTime(anim, time);
}

/* From what is shown now to `color` in `end` steps. */
void PicPart_SetTime(PicPart *part, f32 angle, s32 now, s32 end, f32 *color, f32 *size) {
    VuVec way;
    PicKeys *keys = &part->keys;
    s32 isLate = 0;

    if (!(now < keys->middle)) {
        isLate = 1;
    }
    keys->start = 0.0f;
    keys->middle = func_0030D3C0(end * 0.5f + 0.5f);
    keys->end = end;
    COPY_VEC(keys->colorFrom, part->state.color)
    COPY_VEC(keys->color[0], part->state.color)
    COPY_VEC(keys->color[2], color)
    sceVu0SubVector(way, part->keys.color[2], part->keys.color[0]);
    sceVu0ScaleVector(way, way, 0.5f);
    sceVu0AddVector(part->keys.color[1], part->keys.color[0], way);
    keys->spanA = keys->middle - keys->start;
    if (!((s32)keys->end & 1)) {
        keys->spanB = keys->end - 1.0f - keys->middle;
    } else {
        keys->spanB = keys->end - keys->middle;
    }
    sceVu0SubVector(keys->colorStepA, part->keys.color[1], part->keys.color[0]);
    sceVu0SubVector(keys->colorStepB, part->keys.color[2], part->keys.color[1]);
    sceVu0DivVector(keys->colorStepA, keys->colorStepA, keys->spanA);
    sceVu0DivVector(keys->colorStepB, keys->colorStepB, keys->spanB);
    sceVu0ScaleVector(keys->colorStepA, keys->colorStepA, 1.0f);
    sceVu0ScaleVector(keys->colorStepB, keys->colorStepB, 1.0f);
    if (!isLate) {
        COPY_VEC(keys->sizeStepB, keys->sizeStepA)
    } else {
        COPY_VEC(keys->sizeStepA, keys->sizeStepB)
    }
    if (!isLate) {
        keys->angleStepB = keys->angleStepA;
    } else {
        keys->angleStepA = keys->angleStepB;
    }
}

void PicState_Start(PicState *state, PicKeys keys) {
    state->scale = 1;
    COPY_VEC(state->size, keys.sizeFrom)
    COPY_VEC(state->color, keys.colorFrom)
    state->angle = keys.angleFrom;
    state->tex = keys.tex;
    COPY_VEC(state->start, keys.pos)
    COPY_VEC(state->pos, keys.pos)
}

void PicState_Step(PicState *state, PicKeys keys, f32 *colorStep, f32 *sizeStep, f32 angleStep) {
    VuVec colorMove;
    VuVec sizeMove;

    sceVu0ScaleVectorXYZ(colorMove, colorStep, 1.0f);
    sceVu0ScaleVectorXYZ(sizeMove, sizeStep, 1.0f);
    sceVu0AddVector(state->color, state->color, colorMove);
    sceVu0AddVector(state->size, state->size, sizeMove);
    state->angle += angleStep;
    func_00312A28(state->color, state->color, 0.0f, 255.0f);
}

void PicState_Draw(PicState state, PicKeys keys, TexEntry *tex, s32 frame, f32 scale, u8 isFront) {
    VuVec texSize;
    VuVec rect;
    VuVec size;
    f32 high;
    f32 low;

    func_001E65C8(texSize, tex, state.tex);
    high = (texSize[0] - 1.0f) / texSize[0];
    low = 1.0f / texSize[1];
    sceVu0ScaleVector(size, state.size, scale);
    if (keys.hasFrames) {
        switch (keys.grid) {
            case PIC_GRID_2X2:
                SET_FRAME(rect, gPicGrid2x2, frame)
                break;
            case PIC_GRID_4X2:
                SET_FRAME(rect, gPicGrid4x2, frame)
                break;
            case PIC_GRID_4X4:
                SET_FRAME(rect, gPicGrid4x4, frame)
                break;
            case PIC_GRID_3X3:
                SET_FRAME(rect, gPicGrid3x3, frame)
                break;
        }
    } else {
        rect[0] = low;
        rect[1] = low;
        rect[2] = high;
        rect[3] = high;
    }
    if (!keys.hasClut) {
        Pic_DrawRect((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3], state.pos[0],
                     state.pos[1], state.pos[2], size[0], size[1], rect[0], rect[1], rect[2], rect[3],
                     state.angle * PI / 180.0f, 0, state.scale << PIC_SCALE_SHIFT, 0, state.blend, isFront,
                     &tex[state.tex]);
    } else {
        Pic_DrawRect((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3], state.pos[0],
                     state.pos[1], state.pos[2], size[0], size[1], rect[0], rect[1], rect[2], rect[3],
                     state.angle * PI / 180.0f, 0, state.scale << PIC_SCALE_SHIFT, 0, state.blend, isFront,
                     &tex[keys.tex + keys.clut]);
    }
}

/* Moved by `dist` towards the camera. */
void PicState_DrawNear(PicState state, PicKeys keys, TexEntry *tex, s32 frame, f32 scale, f32 dist, u8 isFront) {
    VuVec texSize;
    VuVec rect;
    VuVec size;
    f32 high;
    f32 low;

    func_001E65C8(texSize, tex, state.tex);
    high = (texSize[0] - 1.0f) / texSize[0];
    low = 1.0f / texSize[1];
    sceVu0ScaleVector(size, state.size, scale);
    if (keys.hasFrames) {
        switch (keys.grid) {
            case PIC_GRID_2X2:
                SET_FRAME(rect, gPicGrid2x2, frame)
                break;
            case PIC_GRID_4X2:
                SET_FRAME(rect, gPicGrid4x2, frame)
                break;
            case PIC_GRID_4X4:
                SET_FRAME(rect, gPicGrid4x4, frame)
                break;
            case PIC_GRID_3X3:
                SET_FRAME(rect, gPicGrid3x3, frame)
                break;
        }
    } else {
        rect[0] = low;
        rect[1] = low;
        rect[2] = high;
        rect[3] = high;
    }
    func_001F23B8((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3], state.pos[0],
                  state.pos[1], state.pos[2], 0.0f, 0.0f, size[0], size[1], dist, 0, state.scale << PIC_SCALE_SHIFT,
                  rect[0], rect[1], rect[2], rect[3], state.angle * PI / 180.0f, 0, state.blend, isFront,
                  &tex[state.tex]);
}

#define SET_FRAME_TURNED(rect, grid, idx) \
    { \
        (rect)[2] = (grid)[idx][0]; \
        (rect)[3] = (grid)[idx][1]; \
        (rect)[0] = (grid)[idx][2]; \
        (rect)[1] = (grid)[idx][3]; \
    }

/* Upside down, and with its middle moved. */
void PicState_DrawAt(PicState state, PicKeys keys, s32 frame, TexEntry *tex, f32 x, f32 y, f32 scale, u8 isFront) {
    VuVec texSize;
    VuVec rect;
    VuVec size;
    s32 depth;
    f32 high;
    f32 low;

    func_001E65C8(texSize, tex, state.tex);
    high = (texSize[0] - 1.0f) / texSize[0];
    low = 1.0f / texSize[1];
    sceVu0ScaleVector(size, state.size, scale);
    if (keys.hasFrames) {
        switch (keys.grid) {
            case PIC_GRID_2X2:
                SET_FRAME_TURNED(rect, gPicGrid2x2, frame)
                break;
            case PIC_GRID_4X2:
                SET_FRAME_TURNED(rect, gPicGrid4x2, frame)
                break;
            case PIC_GRID_4X4:
                SET_FRAME_TURNED(rect, gPicGrid4x4, frame)
                break;
            case PIC_GRID_3X3:
                SET_FRAME(rect, gPicGrid3x3, frame)
                break;
        }
    } else {
        rect[2] = low;
        rect[3] = low;
        rect[0] = high;
        rect[1] = high;
    }
    if (!keys.hasClut) {
        Pic_DrawRectAt((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3], state.pos[0],
                       state.pos[1], state.pos[2], x, y, size[0], size[1], rect[0], rect[1], rect[2], rect[3],
                       state.angle * PI / 180.0f, 0, state.scale << PIC_SCALE_SHIFT, 0, state.blend, isFront, 0, &depth,
                       &tex[state.tex]);
    } else {
        Pic_DrawRectClut((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3],
                         state.pos[0], state.pos[1], state.pos[2], x, y, size[0], size[1], rect[0], rect[1],
                         rect[2], rect[3], state.angle * PI / 180.0f, 0, state.scale << PIC_SCALE_SHIFT, 0,
                         state.blend, keys.clut, isFront, &tex[state.tex]);
    }
}

/* Four times, mirrored around its place. */
void PicState_Draw4(PicState state, PicKeys keys, TexEntry *tex, f32 scale, u8 isFront) {
    VuVec texSize;
    VuVec size;
    VuVec edge;
    s32 i;

    func_001E65C8(texSize, tex, state.tex);
    edge[0] = (texSize[0] - 1.0f) / texSize[0];
    edge[1] = 1.0f / texSize[1];
    sceVu0ScaleVector(size, state.size, scale * 0.5f);
    {
        s32 depth = 0;
        f32 st[4][4] = {
            { edge[0], edge[1], edge[1], edge[0] },
            { edge[1], edge[1], edge[0], edge[0] },
            { edge[0], edge[0], edge[1], edge[1] },
            { edge[1], edge[0], edge[0], edge[1] },
        };
        f32 shift[4][2] = {
            { size[0], -size[1] },
            { -size[0], -size[1] },
            { size[0], size[1] },
            { -size[0], size[1] },
        };

        if (!keys.hasClut) {
            for (i = 0; i < 4; i++) {
                Pic_DrawRectAt((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3],
                               state.pos[0], state.pos[1], state.pos[2], shift[i][0], shift[i][1], size[0], size[1],
                               st[i][0], st[i][1], st[i][2], st[i][3], state.angle * PI / 180.0f, 0,
                               state.scale << PIC_SCALE_SHIFT, 0, state.blend, isFront, i, &depth, &tex[state.tex]);
            }
        } else {
            for (i = 0; i < 4; i++) {
                Pic_DrawRectClut((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3],
                                 state.pos[0], state.pos[1], state.pos[2], shift[i][0], shift[i][1], size[0], size[1],
                                 st[i][0], st[i][1], st[i][2], st[i][3], state.angle * PI / 180.0f, 0,
                                 state.scale << PIC_SCALE_SHIFT, 0, state.blend, keys.clut, isFront, &tex[state.tex]);
            }
        }
    }
}

void PicState_DrawNear4(PicState state, PicKeys keys, TexEntry *tex, f32 scale, f32 dist, u8 isFront) {
    VuVec texSize;
    VuVec size;
    VuVec edge;
    s32 i;

    func_001E65C8(texSize, tex, state.tex);
    edge[0] = (texSize[0] - 1.0f) / texSize[0];
    edge[1] = 1.0f / texSize[1];
    sceVu0ScaleVector(size, state.size, scale);
    sceVu0ScaleVector(size, size, 0.5f);
    {
        f32 st[4][4] = {
            { edge[0], edge[1], edge[1], edge[0] },
            { edge[1], edge[1], edge[0], edge[0] },
            { edge[0], edge[0], edge[1], edge[1] },
            { edge[1], edge[0], edge[0], edge[1] },
        };
        f32 shift[4][2] = {
            { size[0], -size[1] },
            { -size[0], -size[1] },
            { size[0], size[1] },
            { -size[0], size[1] },
        };

        for (i = 0; i < 4; i++) {
            func_001F23B8((u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3],
                          state.pos[0], state.pos[1], state.pos[2], shift[i][0], shift[i][1], size[0], size[1], dist, 0,
                          state.scale << PIC_SCALE_SHIFT, st[i][0], st[i][1], st[i][2], st[i][3],
                          (i * 90.0f + state.angle) * PI / 180.0f, 0, state.blend, isFront, &tex[state.tex]);
        }
    }
}

/* Flat in the scene, across the direction `dir`. */
void PicState_DrawDir(PicState state, PicKeys keys, f32 *pos, f32 *size, f32 *dir, f32 *stA, f32 *stB, u8 isFront,
                      f32 scale, TexEntry *tex) {
    VuVec up;
    VuVec side;
    VuVec front;
    VuVec quad[4];
    IVec4 screen[4];
    f32 q[4]; /* set, not used */
    VuVec sideStep;
    VuVec upStep;
    VuVec right;
    VuVec left;
    VuMtx mtx;
    VuMtx toScreen;
    VuVec point;
    u64 tex0;
    s32 depth;
    s32 i;
    s32 j;
    s32 k;

    COPY_VEC(front, dir)
    SET_ST(up, 0.0f, -1.0f, 0.0f, 1.0f)
    sceVu0OuterProduct(side, front, up);
    sceVu0OuterProduct(up, side, front);
    sceVu0Normalize(side, side);
    sceVu0Normalize(up, up);
    sceVu0ScaleVector(sideStep, side, size[0] * state.scale * PIC_SIZE_UNIT * 0.5f);
    sceVu0ScaleVector(upStep, up, size[1] * state.scale * PIC_SIZE_UNIT * 0.5f);
    sceVu0AddVector(right, pos, sideStep);
    sceVu0SubVector(left, pos, sideStep);
    sceVu0AddVector(quad[0], right, upStep);
    sceVu0AddVector(quad[1], left, upStep);
    sceVu0SubVector(quad[2], right, upStep);
    sceVu0SubVector(quad[3], left, upStep);
    for (i = 0; i < 4; i++) {
        Pic_Rotate(quad[i], front, state.angle * PIC_DEGREE);
    }
    func_0029C8A8();
    func_0029D5B0(mtx);
    func_00312698(mtx, mtx, state.pos);
    for (j = 0; j < 4; j++) {
        sceVu0ApplyMatrix(quad[j], mtx, quad[j]);
    }
    func_0029D920(toScreen);
    func_00312EC0(screen, toScreen, quad, 4, 1);
    if (isFront) {
        for (k = 3; k >= 0; k--) {
            screen[k][2] = PIC_FRONT_Z;
        }
    }
    for (k = 0; k < 4; k++) {
        sceVu0ApplyMatrix(point, toScreen, quad[k]);
        q[k] = 1.0f / point[3];
    }
    if (!keys.hasClut) {
        TexEntry *entry = &tex[state.tex];

        tex0 = entry->tex0;
    } else {
        TexEntry *entry = &tex[keys.tex + keys.clut];

        tex0 = entry->tex0;
    }
    quad[0][3] = 1.0f;
    quad[1][3] = 1.0f;
    quad[2][3] = 1.0f;
    quad[3][3] = 1.0f;
    depth = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
    func_001E6400(quad, stA, stB, (u32)state.color[0], (u32)state.color[1], (u32)state.color[2], (u32)state.color[3],
                  state.blend, -1, tex0, depth, isFront);
}

/* Around an axis, in radians. */
void Pic_Rotate(f32 *vec, f32 *axis, f32 angle) {
    VuMtx mtx;
    VuVec n;

    sceVu0Normalize(n, axis);
    mtx[0][0] = cosf(angle) + n[0] * n[0] * (1.0f - cosf(angle));
    mtx[0][1] = n[0] * n[1] * (1.0f - cosf(angle)) - n[2] * sinf(angle);
    mtx[0][2] = n[0] * n[2] * (1.0f - cosf(angle)) + n[1] * sinf(angle);
    mtx[0][3] = 0.0f;
    mtx[1][0] = n[0] * n[1] * (1.0f - cosf(angle)) + n[2] * sinf(angle);
    mtx[1][1] = cosf(angle) + n[1] * n[1] * (1.0f - cosf(angle));
    mtx[1][2] = n[1] * n[2] * (1.0f - cosf(angle)) - n[0] * sinf(angle);
    mtx[1][3] = 0.0f;
    mtx[2][0] = n[0] * n[2] * (1.0f - cosf(angle)) - n[1] * sinf(angle);
    mtx[2][1] = n[1] * n[2] * (1.0f - cosf(angle)) + n[0] * sinf(angle);
    mtx[2][2] = cosf(angle) + n[2] * n[2] * (1.0f - cosf(angle));
    mtx[2][3] = 0.0f;
    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = 0.0f;
    mtx[3][3] = 1.0f;
    sceVu0ApplyMatrix(vec, mtx, vec);
}

/* The unit of `scale` is 1 / 4096, that of the sizes 1 / 16. */
#define RECT_SCALE(scale) ((scale) * (1.0f / 4096.0f) * (1.0f / 16.0f))

/* Towards the camera, with its middle moved in the picture's plane. */
void Pic_DrawRectAt(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 shiftX, s32 shiftY, u32 width, u32 height, f32 left,
                    f32 top, f32 right, f32 bottom, f32 angle, s32 unused, u32 scale, s32 unused2, s32 blend, u8 isFront,
                    s32 hasDepth, s32 *depth, TexEntry *tex) {
    IVec4 screen[4];
    VuVec quad[4];
    VuVec pos;
    VuMtx turn;
    VuMtx view;
    VuVec stA;
    VuVec stB;
    f32 unit;
    f32 minusWidth;
    f32 minusHeight;
    s32 i;

    sceVu0UnitMatrix(turn);
    sceVu0RotMatrixZ(turn, turn, Mathf_WrapAngle(angle));
    sceVu0InversMatrix(view, (f32(*)[4])D_00387A34);
    view[3][0] = 0.0f;
    view[3][1] = 0.0f;
    view[3][2] = 0.0f;
    unit = RECT_SCALE(scale);
    quad[0][0] = shiftX + (minusWidth = -(f32)width);
    quad[0][1] = shiftY + (minusHeight = -(f32)height);
    quad[0][2] = 0.0f;
    quad[0][3] = 1.0f;
    quad[1][0] = shiftX + (minusWidth = -(f32)width);
    quad[1][1] = shiftY + height;
    quad[1][2] = 0.0f;
    quad[1][3] = 1.0f;
    quad[2][0] = shiftX + width;
    quad[2][1] = shiftY + (minusHeight = -(f32)height);
    quad[2][2] = 0.0f;
    quad[2][3] = 1.0f;
    SET_ST(quad[3], shiftX + width, shiftY + height, 0.0f, 1.0f)
    for (i = 0; i < 4; i++) {
        sceVu0ScaleVectorXYZ(quad[i], quad[i], unit);
    }
    sceVu0MulMatrix(turn, view, turn);
    sceVu0ApplyMatrix(quad[0], turn, quad[0]);
    sceVu0ApplyMatrix(quad[1], turn, quad[1]);
    sceVu0ApplyMatrix(quad[2], turn, quad[2]);
    sceVu0ApplyMatrix(quad[3], turn, quad[3]);
    SET_ST(pos, x, y, z, 0.0f)
    sceVu0AddVector(quad[0], quad[0], pos);
    sceVu0AddVector(quad[1], quad[1], pos);
    sceVu0AddVector(quad[2], quad[2], pos);
    sceVu0AddVector(quad[3], quad[3], pos);
    quad[0][3] = 1.0f;
    quad[1][3] = 1.0f;
    quad[2][3] = 1.0f;
    quad[3][3] = 1.0f;
    Vu0Cur_ProjectPoint(screen[0], quad[0], 1);
    SET_ST(stA, left, top, left, bottom)
    SET_ST(stB, right, top, right, bottom)
    if (!hasDepth) {
        *depth = screen[0][2] >> 8;
    }
    func_001E6400(quad, stA, stB, r, g, b, a, blend, 0, tex->tex0, *depth, isFront);
}

/* Draws nothing. */
void Pic_DrawRectClut(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 shiftX, s32 shiftY, u32 width, u32 height,
                      f32 left, f32 top, f32 right, f32 bottom, f32 angle, s32 unused, u32 scale, s32 unused2, s32 blend,
                      s32 clut, u8 isFront, TexEntry *tex) {
    IVec4 screen[4];
    VuVec quad[4];
    VuVec pos;
    VuMtx turn;
    VuMtx view;
    VuVec stA;
    VuVec stB;
    VuVec unusedA;
    VuVec unusedB;
}

/* Towards the camera. */
void Pic_DrawRect(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, f32 left, f32 top, f32 right,
                  f32 bottom, f32 angle, s32 unused, u32 scale, s32 unused2, s32 blend, u8 isFront, TexEntry *tex) {
    IVec4 screen[4];
    VuVec quad[4];
    VuVec pos;
    VuMtx turn;
    VuMtx view;
    VuVec stA;
    VuVec stB;
    f32 unit;

    sceVu0UnitMatrix(turn);
    sceVu0RotMatrixZ(turn, turn, Mathf_WrapAngle(angle));
    sceVu0InversMatrix(view, (f32(*)[4])D_00387A34);
    view[3][0] = 0.0f;
    view[3][1] = 0.0f;
    view[3][2] = 0.0f;
    unit = RECT_SCALE(scale);
    SET_ST(quad[0], -(width * unit), -(height * unit), 0.0f, 1.0f)
    SET_ST(quad[1], -(width * unit), height * unit, 0.0f, 1.0f)
    SET_ST(quad[2], width * unit, -(height * unit), 0.0f, 1.0f)
    SET_ST(quad[3], width * unit, height * unit, 0.0f, 1.0f)
    sceVu0MulMatrix(turn, view, turn);
    sceVu0ApplyMatrix(quad[0], turn, quad[0]);
    sceVu0ApplyMatrix(quad[1], turn, quad[1]);
    sceVu0ApplyMatrix(quad[2], turn, quad[2]);
    sceVu0ApplyMatrix(quad[3], turn, quad[3]);
    SET_ST(pos, x, y, z, 0.0f)
    sceVu0AddVector(quad[0], quad[0], pos);
    sceVu0AddVector(quad[1], quad[1], pos);
    sceVu0AddVector(quad[2], quad[2], pos);
    sceVu0AddVector(quad[3], quad[3], pos);
    quad[0][3] = 1.0f;
    quad[1][3] = 1.0f;
    quad[2][3] = 1.0f;
    quad[3][3] = 1.0f;
    Vu0Cur_ProjectPoint(screen[0], quad[0], 1);
    SET_ST(stA, left, top, left, bottom)
    SET_ST(stB, right, top, right, bottom)
    func_001E6400(quad, stA, stB, r, g, b, a, blend, 0, tex->tex0, screen[0][2] >> 8, isFront);
}
