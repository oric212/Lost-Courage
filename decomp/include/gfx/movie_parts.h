#ifndef GFX_MOVIE_PARTS_H
#define GFX_MOVIE_PARTS_H

#include "gfx/movie.h"
#include "sys/file.h"
#include "sys/lib.h"

/* What a movie (gfx/movie.h) is made of; only for src/gfx/movie*.c. */

/* A picture, or only another palette for the first one of the array (size 0). */
struct MoviePic {
    u8 unk0[8];
    s32 size;
    s32 clutSize;
    s32 blocks; /* 0x10 */
    u8 unk14[4];
    u32 format; /* 0x18 */
    u32 clutFormat;
    u8 unk20[0x10];
    u64 tex0; /* 0x30 */
    void *data;
    void *clut;
}; /* 0x40 */

/* x = x * m[0][0] + y * m[1][0] + m[0][2], y = x * m[0][1] + y * m[1][1] + m[1][2] */
typedef struct {
    f32 m[2][3];
} MovieMtx;

typedef struct {
    f32 mul[4];
    s16 add[4];
} MovieColor;

/* What a screen set for a clip. */
#define CLIP_CLUT 1
#define CLIP_POS 2
#define CLIP_RECT 4
#define CLIP_ALPHA 8
#define CLIP_SCALE 0x10
#define CLIP_BRIGHT 0x20
#define CLIP_FLIP_X 0x40
#define CLIP_FLIP_Y 0x80
#define CLIP_SCROLL 0x100
#define CLIP_FIXED 0x200
#define CLIP_ADD 0x400
#define CLIP_SUB 0x800
#ifdef BT2_PC
#define SCROLL_FRACTION(x, y) ((x) << 16 | (y) << 20) /* in MovieLook.flags and MovieQuad.flags */
#define SCROLL_FRACTION_X(flags) ((flags) >> 16 & 15)
#define SCROLL_FRACTION_Y(flags) ((flags) >> 20 & 15)
#endif

typedef struct {
    s32 flags;
    f32 x;
    f32 y;
    f32 alpha;
    f32 scaleX; /* 0x10 */
    f32 scaleY;
    f32 bright;
    MovieRect rect; /* 0x1C */
    MovieMtx mtx; /* 0x30 */
    MovieColor color; /* 0x48 */
} MovieLook; /* 0x60 */

typedef struct {
    s32 isUsed;
    u32 id;
    MovieMtx mtx; /* 0x8 */
    MovieColor color; /* 0x20 */
} MovieShape; /* 0x38 */

struct MovieShapeList {
    MovieShape *shape;
    u32 num;
};

typedef struct MovieClip MovieClip;

/* What stands at one depth: any of the three. */
typedef struct {
    MovieShape *shape;
    u8 *button;
    MovieClip *clip;
} MovieLayer; /* 0xC */

/* MovieSprite.flags */
#define SPRITE_STOPPED 1
#define SPRITE_PLAYING 2
#define SPRITE_NEXT 4 /* an action has moved the frame */
#define SPRITE_PREV 8
#define SPRITE_GOTO 0x10
#define SPRITE_SKIPPING 0x20
#define SPRITE_FROM 0x40

struct MovieSprite {
    Movie *movie;
    u8 *frames;
    s32 frame;
    s32 from; /* the first one to skip */
    u8 unk10;
    u8 flags; /* 0x11 */
    u16 layerNum; /* 0x12 */
    MovieLayer *layer;
}; /* 0x18 */

#define CLIP_USED 1
#define CLIP_VISIBLE 2

struct MovieClip {
    char name[0x40];
    u16 id; /* 0x40 */
    s32 flags;
    MovieLook look; /* 0x48 */
    MovieSprite sprite; /* 0xA8 */
}; /* 0xC0 */

struct MovieClipList {
    MovieClip *clip;
    u32 num;
};

/* The actions of the buttons on the screen. */
struct MovieKeys {
    Movie *movie;
    u8 *up;
    u8 *down;
    u8 *left;
    u8 *right; /* 0x10 */
    u8 unk14[0x18];
    u8 *yes; /* 0x2C */
    u8 *no; /* 0x30 */
    u8 *other1;
    u8 *other2;
    u8 unk3C[8];
}; /* 0x44 */

/* One picture to draw. */
#define DRAW_FLIP_X 1
#define DRAW_FLIP_Y 2
#define DRAW_REPEAT 4
#define DRAW_ADD 8
#define DRAW_SUB 0x10

typedef struct {
    f32 x;
    f32 y;
} MoviePoint;

typedef struct {
    s32 flags;
    MoviePoint corner[4];
    MovieRect rect; /* 0x24 */
    s32 color[4]; /* 0x38 */
} MovieQuad; /* 0x48 */

/* The kinds of parts of a movie's file. */
#define MOVIE_DATA_CLIP_IDS 0
#define MOVIE_DATA_PICTURES 1
#define MOVIE_DATA_SHAPES 2
#define MOVIE_DATA_BUTTONS 3
#define MOVIE_DATA_CLIPS 4
#define MOVIE_DATA_ROOT 5

s32 func_00325B74(const char *a, const char *b); /* strcmp */

/* The next byte; for a memcpy the compiler would take another load. */
#define MOVIE_READ_BYTE(value, data, pos) \
    *(u8 *)&(value) = *((data) + (pos)); \
    (pos) += 1

/* Copies `size` bytes out of the file, where values are not aligned. */
#define MOVIE_READ(value, data, pos, size) \
    memcpy(&(value), (data) + (pos), size); \
    (pos) += (size)

void *memcpy(void *dst, const void *src, u32 size);

#define MOVIE_CLAMP_BYTE(value) ((value) < 0 ? 0 : ((value) > 0xFF ? 0xFF : (value)))

/* movie_keys.c */
void MovieKeys_Init(MovieKeys *keys, Movie *movie);
void MovieKeys_Clear(MovieKeys *keys);
void MovieKeys_Step(MovieKeys *keys);
void MovieKeys_Reset(MovieKeys *keys);
void MovieKeys_Add(MovieKeys *keys, u8 *button);
void MovieKeys_Remove(MovieKeys *keys, u8 *button);

/* movie_layer.c */
void MovieLayer_SetShape(MovieLayer *layer, s32 id, MovieMtx *mtx, MovieColor *color, Movie *movie);
void MovieLayer_SetButton(MovieLayer *layer, s32 id, Movie *movie);
void MovieLayer_SetClip(MovieLayer *layer, s32 id, char *name, MovieMtx *mtx, MovieColor *color, Movie *movie);
void MovieLayer_Clear(MovieLayer *layer, Movie *movie);
void MovieLayer_Move(MovieLayer *layer, MovieMtx *mtx, MovieColor *color);
void MovieLayer_Step(MovieLayer *layer, s32 num);
void MovieLayer_Draw(MovieLayer *layer, MovieLook *parent, Movie *movie);

/* movie_data.c */
u8 MovieData_GetNum(u8 *data, s32 kind);
u8 *MovieData_GetPart(u8 *data, s32 kind);
u8 *MovieData_GetPicture(u8 *data, u32 idx);
u8 *MovieData_GetShape(u8 *data, u32 idx);
u8 *MovieData_GetButton(u8 *data, u32 idx);
u8 *MovieData_GetClip(u8 *data, u32 idx);
u8 *MovieData_GetFrame(u8 *frames, u32 idx, u8 withLabel);
s32 MovieData_FindLabel(u8 *frames, char *label);
void MovieData_ReadString(char *out, u8 *data, s32 *pos);
s32 MovieData_GetPictureWidth(u8 *data, u32 idx);
s32 MovieData_GetPictureHeight(u8 *data, u32 idx);
void MovieData_ReadMtx(MovieMtx *mtx, u8 *data, s32 *pos);
void MovieData_ReadColor(MovieColor *color, u8 *data, s32 *pos);

/* movie_sprite.c */
s32 MovieSprite_Init(Movie *movie, MovieSprite *sprite, u8 *data);
void MovieSprite_Term(MovieSprite *sprite);
void MovieSprite_Reset(MovieSprite *sprite);
void MovieSprite_Step(MovieSprite *sprite, s32 num, u8 isClip);
void MovieSprite_Draw(MovieSprite *sprite, MovieLook *parent);
void MovieSprite_GotoLabel(MovieSprite *sprite, char *label);
void MovieSprite_SkipToLabel(MovieSprite *sprite, char *label);
void MovieSprite_StepBy(MovieSprite *sprite, s32 num);

/* movie_draw.c */
void MovieQuad_Draw(MoviePic *pic, MovieQuad *quad);

/* movie_shape.c */
s32 MovieShapeList_Init(MovieShapeList *list, Movie *movie);
void MovieShapeList_Term(MovieShapeList *list);
void MovieShapeList_Reset(MovieShapeList *list);
MovieShape *MovieShapeList_Add(MovieShapeList *list, u32 id, MovieMtx *mtx, MovieColor *color);
void MovieShape_Free(MovieShape *shape);
void MovieShape_Move(MovieShape *shape, MovieMtx *mtx, MovieColor *color);
void MovieShape_Draw(MovieShape *shape, MovieLook *parent, Movie *movie);

/* movie_clip.c */
void MovieMtx_Init(MovieMtx *mtx);
void MovieColor_Init(MovieColor *color);
s32 MovieClipList_Init(MovieClipList *list, Movie *movie);
void MovieClipList_Term(MovieClipList *list);
void MovieClipList_Step(MovieClipList *list, s32 num);
void MovieClipList_Reset(MovieClipList *list);
s32 MovieClipList_CountLayers(MovieClipList *list);
MovieClip *MovieClipList_Add(MovieClipList *list, u32 id, char *name, MovieMtx *mtx, MovieColor *color);
void MovieClip_Move(MovieClip *clip, MovieMtx *mtx, MovieColor *color);
void MovieClip_Free(MovieClip *clip);
MovieClip *MovieClipList_FindName(MovieClipList *list, char *name);
void MovieClipList_Find(MovieClipList *list, char *name, MovieRef *ref);
void MovieClipList_SetClut(MovieClipList *list, MovieRef *ref, s32 clut);
void MovieClipList_SetRect(MovieClipList *list, MovieRef *ref, MovieRect *rect);
void MovieClipList_SetPos(MovieClipList *list, MovieRef *ref, s32 x, s32 y);
void MovieClipList_SetAlpha(MovieClipList *list, MovieRef *ref, f32 alpha);
void MovieClipList_SetScale(MovieClipList *list, MovieRef *ref, f32 x, f32 y);
void MovieClipList_SetBright(MovieClipList *list, MovieRef *ref, f32 bright);
void MovieClipList_ChangeFlags(MovieClipList *list, MovieRef *ref, s32 flags, u8 isOn);
#ifdef BT2_PC
void MovieClipList_SetScroll(MovieClipList *list, MovieRef *ref, s32 x, s32 y);
#endif
void MovieClipList_AddLookFlags(MovieClipList *list, MovieRef *ref, s32 flags);
void MovieClipList_Play(MovieClipList *list, MovieRef *ref);
void MovieClipList_Stop(MovieClipList *list, MovieRef *ref);
void MovieClipList_GotoLabel(MovieClipList *list, MovieRef *ref, char *label);
void MovieClipList_GetPos(MovieClipList *list, MovieRef *ref, s32 *x, s32 *y);
f32 MovieClipList_GetAlpha(MovieClipList *list, MovieRef *ref);

#endif
