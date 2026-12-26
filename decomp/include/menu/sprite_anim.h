#ifndef MENU_SPRITE_ANIM_H
#define MENU_SPRITE_ANIM_H

#include "gfx/picture.h"

/* Movements of the sprites of a menu: a list of sprites, and time tables that start the movements. */

#define ANIM_MOVES 1
#define ANIM_SCALES 2
#define ANIM_FADES 4
#define ANIM_SHOWS 8 /* is faded in or out */
#define ANIM_SWINGS 0x10

typedef struct {
    u16 flags;
    f32 time;
    f32 total;
    f32 curve; /* 0xC: how far it leaves the straight way, in percent */
    f32 pos[2]; /* 0x10 */
    s32 from[2];
    s32 to[2]; /* 0x20 */
} AnimMove; /* 0x28 */

/* What stays in place while the size changes. */
#define ANIM_SCALE_LEFT 1
#define ANIM_SCALE_MIDDLE_X 2
#define ANIM_SCALE_RIGHT 4
#define ANIM_SCALE_TOP 8
#define ANIM_SCALE_MIDDLE_Y 0x10
#define ANIM_SCALE_BOTTOM 0x20

typedef struct {
    u16 flags; /* 1: over; the others of above, twice as large */
    f32 time;
    f32 total;
    f32 pos[2]; /* 0xC */
    f32 size[2];
    f32 cur[2]; /* 0x1C */
    f32 from[2];
    f32 to[2];
} AnimScale; /* 0x34 */

typedef struct {
    u16 flags; /* 1: towards `to`, 2: back, 4: stops */
    f32 time;
    f32 total;
    f32 cur; /* 0xC */
    f32 from;
    f32 to;
} AnimFade; /* 0x18 */

typedef struct {
    u16 flags; /* 1: in, 2: out */
    f32 time;
    f32 total;
    f32 cur; /* 0xC */
    f32 step;
    f32 alpha; /* the sprite's own */
} AnimShow; /* 0x18 */

typedef struct {
    f32 pos[2];
    f32 shift[2];
    f32 size[2]; /* 0x10 */
    f32 angle[2];
    f32 speed[2]; /* 0x20 */
} AnimSwing; /* 0x28 */

typedef struct {
    u16 flags; /* ANIM_... */
    PicSprite *sprite;
    AnimMove move;   /* 0x8 */
    AnimScale scale; /* 0x30 */
    AnimFade fade;   /* 0x64 */
    AnimShow show;   /* 0x7C */
    AnimSwing swing; /* 0x94 */
} SpriteAnim; /* 0xBC */

typedef struct {
    SpriteAnim *anim;
    s32 num;
} SpriteAnimList;

/* AnimEntry.kind, and what `arg` holds */
enum {
    ANIM_CMD_MOVE,  /* x, y, time, curve */
    ANIM_CMD_SWING, /* angle x, y, speed x, y, size x, y */
    ANIM_CMD_SCALE, /* what stays in place, x, y, time */
    ANIM_CMD_FADE,  /* from, to, time */
    ANIM_CMD_STOP_FADE,
    ANIM_CMD_SHOW, /* 1: in, 0: out; time; number of sprites, 0: one */
    ANIM_CMD_NONE
};

typedef struct {
    s32 sprite; /* -1: the end */
    s32 kind;
    f32 arg[6];
    s32 start; /* 0x20 */
} AnimEntry; /* 0x24 */

#define ANIM_ENTRY_MAX 65

typedef struct {
    u64 done;  /* a bit for each entry that was started */
    u16 flags; /* 1: runs */
    f32 time;
    AnimEntry *table; /* 0x10 */
    SpriteAnimList *list;
} AnimTable; /* 0x18 */

typedef struct {
    s32 sprite; /* -1: the end */
    s32 x;
    s32 y;
    s32 width;
    s32 height;
    s32 alpha;
} SpritePlace; /* 0x18 */

void SpriteAnim_InitOne(SpriteAnim *anim);
void SpriteAnim_StepOne(SpriteAnim *anim);
void SpriteAnim_Open(SpriteAnimList *list, PicSprite *sprite, s32 num);
void SpriteAnim_Close(SpriteAnimList *list);
void SpriteAnim_Step(SpriteAnimList *list);
u16 SpriteAnim_GetFlags(SpriteAnimList *list, s32 idx);
void SpriteAnim_Move(SpriteAnimList *list, s32 idx, s32 x, s32 y, s32 time);
void SpriteAnim_MoveCurved(SpriteAnimList *list, s32 idx, s32 x, s32 y, s32 time, f32 curve);
void SpriteAnim_Swing(SpriteAnimList *list, s32 idx, f32 angleX, f32 angleY, f32 speedX, f32 speedY, f32 sizeX,
                      f32 sizeY);
void SpriteAnim_Scale(SpriteAnimList *list, s32 idx, s32 fixed, f32 x, f32 y, s32 time);
void SpriteAnim_Fade(SpriteAnimList *list, s32 idx, s32 from, s32 to, s32 time);
void SpriteAnim_StopFade(SpriteAnimList *list, s32 idx);
void SpriteAnim_Show(SpriteAnimList *list, s32 idx, u8 isIn, s32 time);
void SpriteAnim_ShowRange(SpriteAnimList *list, s32 first, u8 isIn, s32 time, s32 num);
void AnimTable_Init(AnimTable *table, SpriteAnimList *list);
void AnimTable_Clear(AnimTable *table);
void AnimTable_Step(AnimTable *table);
void AnimTable_Start(AnimTable *table, AnimEntry *entry);
s32 AnimTable_IsRunning(AnimTable *table);
void SpritePlace_Copy(SpritePlace *place, PicSprite *sprite, s32 num);

#endif
