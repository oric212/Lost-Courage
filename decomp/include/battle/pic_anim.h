#ifndef BATTLE_PIC_ANIM_H
#define BATTLE_PIC_ANIM_H

#include "gfx/tex_set.h"
#include "sys/vu0.h"

/* Animated pictures, see src/battle/pic_anim.c. */

#define PIC_PART_MAX 20
#define PIC_CLIP_MAX 8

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

#endif
