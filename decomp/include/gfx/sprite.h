#ifndef GFX_SPRITE_H
#define GFX_SPRITE_H

#include "types.h"

typedef struct {
    f32 x;
    f32 y;
} Vec2;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} __attribute__((aligned(16))) Vec4;

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
} SpriteRect;

typedef struct {
    s16 u0;
    s16 v0;
    s16 u1;
    s16 v1;
    s16 tex; /* number of the picture in its archive */
} SpriteUv;

typedef struct {
    u8 r; /* 0x80: unchanged */
    u8 g;
    u8 b;
    u8 a;
} SpriteColor;

#define SPRITE_USED 1
#define SPRITE_END 2 /* behind the last one of a list */
#define SPRITE_PLAIN 4 /* no texture */
#define SPRITE_DECAL 8 /* guess */
#define SPRITE_FLIP_U 0x20
#define SPRITE_FLIP_V 0x40
#define SPRITE_CONTEXT2 0x80 /* drawn with the second set of settings of the graphics chip */
#define SPRITE_NO_FLIP 0x100 /* in the first of a list: ignores both flips */
#define SPRITE_CORNERS 0x80000000 /* `corner` is set, `rect` is not used */

typedef struct {
    s32 flags;
    SpriteRect rect;
    SpriteUv uv;
    SpriteColor color;
    s32 corner[4][4] __attribute__((aligned(16))); /* x, y, z, w of top left, top right, bottom left, bottom right */
} Sprite; /* 0x60 */

typedef struct {
    s32 unk0;
    s32 unk4;
    s32 size; /* of the pixels, then of the palette */
    s32 clutSize;
    s32 unk10[2];
    u32 unk18;
    u32 unk1C;
    s32 addr; /* in the memory of the graphics chip */
    s32 clutAddr;
    s32 isLoaded;
    s32 unk2C;
    u64 tex0;
    void *data;
    void *clut;
} SpriteTexEntry; /* 0x40 */

typedef struct {
    u32 num;
    s32 unk4[3];
    SpriteTexEntry *entry;
} SpriteTex;

s32 Sprite_LoadTextures(SpriteTex *tex, Sprite *sprite, s32 addr, s32 clutAddr);
void SpriteTex_Reset(SpriteTex *tex);
void SpriteTex_GetSize(SpriteTex *tex, s16 idx, s32 *width, s32 *height);
void Sprite_WriteCopy(Sprite *sprite, u8 isCentered);
u64 *Sprite_Write(u64 *packet, SpriteTex *tex, Sprite *sprite, u8 isCentered, s32 unused, s32 unused2, s32 addr,
                  s32 clutAddr);
void Sprite_Draw(SpriteTex *tex, Sprite *sprite, u8 isCentered, s32 addr, s32 clutAddr, s32 unused, s32 unused2);
void Sprite_GetLastRect(SpriteRect *rect);
#ifdef BT2_PC
extern s32 gHudIsFight; /* a fight's frames are being made: in widescreen its display keeps its shape */
extern s32 gHudIsAtMiddle; /* the pieces stand at the line between both halves of a split screen */
f32 Hud_GetNarrow(void);
s32 Hud_GetSide(s32 flags, s32 left, s32 right);
#endif
void SpriteMtx_Push(void);
void SpriteMtx_SetPos(Vec2 *pos, f32 unused);
void SpriteMtx_Translate(Vec2 *offset);
void SpriteMtx_RotateZ(f32 angle);
void SpriteMtx_Scale(f32 x, f32 y);
void Sprite_Transform(Sprite *sprite, s32 mode);
void Sprite_TransformAll(Sprite *sprite, s32 mode);
void Sprite_TransformNum(Sprite *sprite, s32 mode, s32 num);
void SpriteMtx_Get(void *mtx);
void SpriteRect_Set(SpriteRect *rect, s16 x0, s16 y0, s16 x1, s16 y1);
void SpriteUv_Set(SpriteUv *uv, s16 u0, s16 v0, s16 u1, s16 v1, s16 tex);
void SpriteUv_SetWhole(SpriteUv *uv, SpriteTex *tex, s16 idx);
void SpriteColor_Set(SpriteColor *color, u8 r, u8 g, u8 b, u8 a);
void Sprite_SetColorAll(Sprite *sprite, u8 r, u8 g, u8 b, u8 a);
void Sprite_SetColorNum(Sprite *sprite, u8 r, u8 g, u8 b, u8 a, s32 num);
void SpriteColor_Reset(SpriteColor *color);
void Sprite_ScrollUv(Sprite *sprite, Vec2 *amount);
void Sprite_Move(Sprite *sprite, s32 x, s32 y);
void Sprite_MoveAll(Sprite *sprite, u8 isStair, s32 x, s32 y);
void Sprite_Clear(Sprite *sprite, u8 isEnd);
void Sprite_ClearAll(Sprite *sprite, u8 isEnd);
void Sprite_InitTexture(Sprite *sprite, u8 isCentered, SpriteTex *tex, s16 idx);
void Sprite_FitUv(Sprite *sprite, u8 isCentered);
void Sprite_AddFlags(Sprite *sprite, u8 isSet, s32 flags);
void Sprite_AddFlagsAll(Sprite *sprite, u8 isSet, s32 flags);
void Sprite_SetCorners(Sprite *sprite, s16 x0, s16 y0, s16 x1, s16 y1);
void Sprite_SetCornersAll(Sprite *sprite, s16 x0, s16 y0, s16 x1, s16 y1);
void Sprite_Mirror(Sprite *sprite, u8 useCorners, u8 isX, u8 isY);
void Sprite_MirrorNum(Sprite *sprite, u8 useCorners, u8 isX, u8 isY, s32 num);
void Sprite_ClearAlpha(Sprite *sprite, u8 useCorners);
void Sprite_ClearScreenAlpha(void);
void Sprite_SetFlags(Sprite *sprite, s32 flags, u8 isAdded);
void Sprite_SetFlagsAll(Sprite *sprite, s32 flags, u8 isAdded);
void Sprite_SetFlagsNum(Sprite *sprite, s32 flags, u8 isAdded, s32 num);

#endif
