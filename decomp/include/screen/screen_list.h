#ifndef SCREEN_SCREEN_LIST_H
#define SCREEN_SCREEN_LIST_H

#include "game/save_data.h"
#include "gfx/movie.h"

/* What the menu screens share: lists of characters, texts, numbers, items. */

/* The part of an archive with a number. */
#define ARCHIVE_PART(archive, idx) ((archive) + ((archive)[idx] >> 2))

/* Values of game's unk1C: which menu this is. */
#define SCREEN_KIND_29 0x29
#define SCREEN_KIND_37 0x37
#define SCREEN_KIND_38 0x38

#define LIST_COLUMNS 7
#define LIST_MAX 140
#define CHARA_NONE 0x83
#define CHARA_84 0x84
#define CHARA_LOCKED 0x85

typedef struct {
    s32 id;
    s32 num; /* of its shapes; 0: only the one */
    s32 list[9];
} CharaEntry; /* 0x2C */

#define ITEM_GROWS 0x10 /* gets points of experience */
#define ITEM_SLOTS 0x80 /* gives further places for items */

typedef struct {
    s32 flags;
    u8 unk4[4];
    s32 icon;
    u8 unkC[4];
    s32 max; /* how many the player can have */
    s32 unk14;
    u8 unk18[8];
    s32 text2; /* 0x20: its texts in the window of item_text.c */
    s32 text3;
    s32 param; /* number of its values, negative: none */
    s32 expMax;
} Item; /* 0x30 */

/* What an item changes in the character's values. */
typedef struct {
    u32 flags[2];
    s32 value[8];
    s32 slots; /* further places for items */
} ItemParam; /* 0x2C */

/* What makes the experience of a battle more or less. */
typedef struct {
    f32 unk0;
    f32 end[3];   /* by the way the battle ended: bits 4, 8 and 1 of BattleResult.flags2 */
    f32 level[3]; /* 0x10: by gGameWork->unk2C.unkC */
    f32 share[8]; /* 0x1C: by the number of items */
} ExpTable;

/* File 0x3C2C, one for each character. */
typedef struct {
    s32 unk0;
    s32 unk4;
    u8 slots; /* places for items */
    u8 unk9;
    u16 items;     /* bits: which it can carry */
    u8 partner[4]; /* 0xFF: none */
} CharaInfo; /* 0x10 */

#define DIGIT_BLANK 10
#define DIGIT_DASH 11 /* guess */
#define DIGIT_TIMES 12 /* the sign in front of a number */
#define DIGIT_END 0xFF

typedef struct {
    u8 unk0[0x10];
    u8 *data;
} ScreenTex;

#define TEX_PICTURE(tex, clut) ((MoviePic *)((tex)->data + (clut) * 0x40))

void ScreenBgm_Play(s32 id, s32 volume);
void ScreenBgm_Stop(void);
void CharaList_Build(s32 *num, CharaEntry *out, s32 *srcNum, CharaEntry **src);
s32 CharaList_FindChara(s32 id, s32 num, CharaEntry *entry, s32 isSpecial);
s32 CharaList_IsChara(CharaEntry *entry, s32 idx);
s32 CharaList_MoveRight(CharaEntry *entry, s32 *column, s32 row);
s32 CharaList_MoveLeft(CharaEntry *entry, s32 *column, s32 row);
void CharaList_MoveDown(CharaEntry *entry, s32 *column, s32 *row, s32 rows);
void CharaList_MoveUp(CharaEntry *entry, s32 *column, s32 *row, s32 rows);
void ScreenText_DrawFit225(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align);
void ScreenText_DrawFit212(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align);
void ScreenText_DrawFit(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, s32 max);
void ScreenText_DrawFitColor(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, s32 max,
                             u32 color, u32 shadow);
void ScreenText_Draw(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align);
void ScreenText_DrawColor(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, u32 color,
                          u32 shadow);
void Digits_Set(u8 *digit, s32 value, s32 num);
void Digits_SetZeros(u8 *digit, s32 value, s32 num, s32 isZeros);
void Digits_Draw(Movie *movie, MovieRef *ref, s32 x, s32 y, MovieRect *font, u8 *digit);
u64 Items_AddParams(Item *item, ItemParam *param, SaveSlot *slot, s32 *value, s32 max);
void Items_AddExp(Item *item, SaveSlot *slot, ExpTable *table, s32 exp);
s32 Items_CanCarry(s32 id, s32 chara, Item *item);
s32 Items_SumParams(s32 *value);

void func_00286568(ScreenTex **tex, u32 *data, u32 *base); /* makes a texture ready */
u32 *func_002B24C8(void *file, void *dst, s32 a);          /* unpacks a file */

#endif
