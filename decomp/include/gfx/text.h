#ifndef GFX_TEXT_H
#define GFX_TEXT_H

#include "types.h"

/*
 * Texts in the game's own fonts. They are collected with Text_Print and the like, in the style that is set, and drawn
 * together by Text_DrawFrom.
 */

/* What an entry shows. */
#define TEXT_WIDE 0  /* characters of 16 bits */
#define TEXT_ASCII 1 /* characters of 8 bits */
#define TEXT_CHAR_WIDE 2
#define TEXT_CHAR_ASCII 3
#define TEXT_NUMBER 4

#define TEXT_LEFT 0
#define TEXT_CENTER 1
#define TEXT_RIGHT 2

#define TEXT_ONE_LINE 1 /* `mode`: ends at the first line break */

/* `edge`: what is drawn below the characters. */
#define TEXT_EDGE_SHADOW 1
#define TEXT_EDGE_ALL 2 /* eight copies around it */
#define TEXT_EDGE_BOX 3 /* four stretched copies */

typedef struct {
    s32 x; /* where a new line begins */
    s32 y;
    s32 curX; /* where the next text goes */
    s32 curY;
} TextPos; /* 0x10 */

struct TextEntry;
typedef s32 (*TextBeginFunc)(s32 block); /* returns how much of the graphics chip's memory it has taken (guess) */
typedef void (*TextStepFunc)(struct TextEntry *entry, u64 **pkt, s32 *x, s32 *y, u16 **text, s32 block);

typedef struct {
    f32 scaleX;
    f32 scaleY;
    f32 scale;
    u32 color;
    s32 spaceX; /* added to each character's width, each line's height */
    s32 spaceY;
    s32 align;
    s32 mode;
    s32 edge;
    u32 edgeColor;
    u16 edgeX;
    u16 edgeY;
    u16 left; /* the part of the screen that is drawn to */
    u16 top;
    u16 right;
    u16 bottom;
    s32 flags; /* 1, 2, 4: heights are not adapted to the screen; the functions for that change nothing in this version */
    TextBeginFunc begin;
    TextStepFunc step; /* before each character */
} TextStyle; /* 0x40 */

#ifdef BT2_PC
/* PC: sixteenths of a pixel added to the texts until Text_PopStyle, for texts on a moving part of a movie. */
void Text_SetFraction(s32 x, s32 y);
s32 TextEntry_GetFractionX(struct TextEntry *entry);
s32 TextEntry_GetFractionY(struct TextEntry *entry);
#endif

void func_002A0610(void);
void Text_InitDefault(s32 a);
void Text_Init(s32 a, s32 max);
void Text_Term(void);
void Text_Draw(void);
void Text_DrawFrom(s32 first); /* the entries from that one on, which are then gone */
s32 Text_GetNum(void);
void Text_SetShown(u8 isShown);
s32 Text_GetFontHeight(void);
s32 Text_GetLineHeight(void);
s32 Text_GetWidth(void *text);
s32 Text_GetWidthAscii(void *text);
s32 Text_GetHeight(void *text);
s32 Text_GetHeightAscii(void *text);
s32 Text_CountLines(void *text);
s32 Text_CountLinesAscii(void *text);

/* Without a place they go on behind the last text. */
void Text_Print(void *text);
void Text_PrintAt(s32 x, s32 y, void *text);
void Text_PrintChar(u16 ch);
void Text_PrintCharAt(s32 x, s32 y, u16 ch);
void Text_PrintAscii(void *text);
void Text_PrintAsciiAt(s32 x, s32 y, void *text);
void Text_PrintAsciiChar(s8 ch);
void Text_PrintAsciiCharAt(s32 x, s32 y, s8 ch);
void Text_PrintNumber(s32 value, s32 digits); /* 0 digits: as many as it needs */
void Text_PrintNumberAt(s32 x, s32 y, s32 value, s32 digits);

void Text_SetPosAll(TextPos *pos);
void Text_PushPos(void);
void Text_PopPos(void);
void Text_SetPos(s32 x, s32 y);
void Text_GetPos(s32 *x, s32 *y);
void Text_SetCur(s32 x, s32 y);
void Text_GetCur(s32 *x, s32 *y);
void Text_ResetCur(void);
void Text_NewLine(void);

void Text_SetStyle(TextStyle *style);
void Text_PushStyle(void);
void Text_PopStyle(void);
void Text_SetColor(u32 color);
u32 Text_GetColor(void);
void Text_SetScale(f32 scale);
f32 Text_GetScale(void);
void Text_SetScaleXY(f32 x, f32 y);
void Text_GetScaleXY(f32 *x, f32 *y);
void Text_SetSpace(s32 x, s32 y);
void Text_GetSpace(s32 *x, s32 *y);
void Text_SetClip(s32 left, s32 top, s32 right, s32 bottom);
void Text_GetClip(s32 *left, s32 *top, s32 *right, s32 *bottom);
void Text_SetAlign(s32 align);
s32 Text_GetAlign(void);
void Text_SetMode(s32 mode);
s32 Text_GetMode(void);
void Text_SetEdge(s32 edge);
s32 Text_GetEdge(void);
void Text_SetEdgeColor(u32 color);
u32 Text_GetEdgeColor(void);
void Text_SetEdgeSize(s32 x, s32 y);
void Text_GetEdgeSize(s32 *x, s32 *y);
void Text_SetColorRgba(u8 r, u8 g, u8 b, u8 a);
void Text_SetEdgeColorRgba(u8 r, u8 g, u8 b, u8 a);
void Text_SetBeginFunc(TextBeginFunc func);
void Text_SetStepFunc(TextStepFunc func);
void Text_SetFlags(s32 keep, s32 set);
s32 Text_GetFlags(void);
s32 func_002A2AD8(void);
void func_002A2AE0(void);
void func_002A2AE8(void);

#endif
