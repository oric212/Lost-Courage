#ifndef SCREEN_ANIM_H
#define SCREEN_ANIM_H

#include "types.h"

/* The player of the screens' animations (0x26BB48 to 0x270FF0), as its callers use it. */

/* The part of an archive with a number. */
#define ARCHIVE_PART(archive, idx) ((archive) + ((archive)[idx] >> 2))

typedef struct {
    u8 unk0[0x28];
} Anim;

/* A labelled part of an animation, looked up by name. */
typedef struct {
    s32 id; /* negative: not there now */
    s32 unk4;
} AnimPart;

/* A picture of a font or list. */
typedef struct {
    s32 unk0[5];
} AnimUv; /* 0x14 */

typedef struct {
    u8 unk0[0x10];
    u8 *data;
} AnimTex;

#define ANIM_SHOW 4
#define ANIM_HIDE 8

void func_0026E7F0(Anim *anim, u32 *data, u8 **picture);
void func_0026E908(Anim *anim);
void func_0026E9E8(Anim *anim);
void func_0026EA58(Anim *anim);
void func_0026EA88(Anim *anim);
void func_0026EAE0(Anim *anim, u32 rate);
void func_0026EB78(Anim *anim, const char *label);
void func_0026EBC0(Anim *anim, const char *name, AnimPart *part);
void func_0026EC18(Anim *anim, AnimPart *part, s32 frame);
void func_0026EC48(Anim *anim, AnimPart *part, AnimUv *uv);
void func_0026EEC8(Anim *anim, AnimPart *part, s32 x, s32 y);
void func_0026EFC8(Anim *anim, AnimPart *part, s32 flags);
void func_0026F118(Anim *anim, AnimPart *part, s32 *x, s32 *y);
f32 func_0026F148(Anim *anim, AnimPart *part);

void func_00286568(AnimTex **tex, u32 *data, u32 *base);
u32 *func_002B24C8(void *file, s32 a, s32 b); /* unpacks a file */

#endif
