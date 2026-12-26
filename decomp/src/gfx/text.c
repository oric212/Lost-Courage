#include "common.h"
#include "battle/battle_work.h"
#include "gfx/tex_file.h"
#include "gfx/text.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* Texts in the game's own fonts. */

#define FONT_MAX 8
#define TEXT_POS_MAX 5 /* the depth of the two stacks */
#define TEXT_STYLE_MAX 5
#define FONT_BLOCK 0x2A00  /* where the fonts lie in the graphics chip's memory */
#define FONT_BLOCKS 0x208  /* the size of one there */
#define TEXT_BLOCK 0x3A40  /* behind them */

#define CHAR_SPACE 0x20
#define CHAR_NBSP 0xA0 /* a space, if the font does not have it */

#define ARCHIVE_PART(archive, idx) ((archive) + ((archive)[idx] >> 2))

/* One character in the font's picture. */
typedef struct {
    u16 code;
    u16 u; /* bits 0-9: place, 10-14: width, 15: the lower bit of the palette's number */
    u16 v; /* the same for the height and the upper bit */
} Glyph; /* 6 */

#define GLYPH_POS(x) ((x) & 0x3FF)
#define GLYPH_SIZE(x) (((x) >> 10) & 0x1F)
#define GLYPH_PAGE(x) ((x) >> 15)

typedef struct {
    char magic[4]; /* "Fnt4" */
    s32 unk4;
    TexFileEntry *image;
    s32 unkC;
    Glyph *glyph; /* sorted by code */
    s32 glyphNum;
    s32 unk18;
    s32 height;
} FontFile;

typedef struct {
    FontFile *file;
    u32 block;
    s32 clutBlock;
    s32 unkC;
    s32 height;
} Font; /* 0x14 */

typedef struct TextEntry {
    s32 kind;
    s32 value; /* or the address of the text */
    s16 x;
    s16 y;
    s16 lineX; /* where the next line begins */
    s16 digits;
    f32 scaleX;
    f32 scaleY;
    u16 spaceX;
    u16 spaceY;
    u32 color;
    u32 edge;
    u32 edgeColor;
    u16 edgeX;
    u16 edgeY;
    u16 left;
    u16 top;
    u16 right;
    u16 bottom;
    s32 flags;
    u32 align;
    s32 mode;
    TextBeginFunc begin;
    TextStepFunc step;
    s32 block; /* what `begin` was given */
} TextEntry; /* 0x4C */

#ifdef BT2_PC
/* In TextEntry.flags, above the game's own three: an entry of another size would move all of the game's memory. */
#define FRACTION_SHIFT_X 16
#define FRACTION_SHIFT_Y 24

static s32 sTextFraction;

void Text_SetFraction(s32 x, s32 y) {
    sTextFraction = (x & 0xFF) << FRACTION_SHIFT_X | (y & 0xFF) << FRACTION_SHIFT_Y;
}

s32 TextEntry_GetFractionX(struct TextEntry *entry) {
    return (s8)(entry->flags >> FRACTION_SHIFT_X);
}

s32 TextEntry_GetFractionY(struct TextEntry *entry) {
    return (s8)(entry->flags >> FRACTION_SHIFT_Y);
}
#endif

u8 gTextIsReady = 0;
u8 gTextIsShown = 0;

extern s32 gFontSpace; /* always 0 */
extern s32 gFontHeight;
extern Font *gFont;
extern TextPos *gTextPosStack;
extern TextStyle *gTextStyleStack;
extern TextEntry *gTextEntry;
extern s32 gTextPosNum;
extern s32 gTextStyleNum;
extern s32 gTextNum;
extern s32 gTextMax;

extern TextPos gTextPos __attribute__((aligned(16)));
extern TextStyle gTextStyle __attribute__((aligned(16)));

s32 memcmp(const void *a, const void *b, u32 num);

void Text_AddHere(s32 value, s32 digits, s32 kind);
void Text_AddAt(s32 x, s32 y, s32 value, s32 digits, s32 kind);
void TextEntry_Draw(u64 **pkt, TextEntry *entry);
#ifdef BT2_PC
static void Text_Place(u64 *from, u64 *to);
#endif
s32 TextEntry_DrawChar(u64 **pkt, TextEntry *entry, s32 *x, s32 *y, u16 ch, u32 color, void *text);
s32 TextEntry_AlignX(TextEntry *entry, s32 x, void *text);
s32 TextEntry_GetWidth(TextEntry *entry, void *text);
s32 TextEntry_AddWidth(TextEntry *entry, s32 *width, u16 ch);
void TextEntry_MoveCur(TextEntry *entry);
s32 TextEntry_MoveChar(TextEntry *entry, s32 *x, s32 *y, u16 ch);
s32 TextChar_GetSize(s32 kind);
u16 TextChar_Read(s32 kind, void *text);
s32 TextChar_IsLineEnd(u16 ch);
s32 Text_CountDigits(s32 value);
s32 Text_GetPow10(s32 num);
Glyph *Font_FindGlyph(u16 ch, Font **out);
Glyph *Font_FindGlyphIn(Font *font, u16 ch);
TextEntry *Text_Alloc(void);
void Text_SetNum(s32 num);
TextEntry *Text_Add(s32 value, s32 digits, s32 x, s32 y, s32 lineX, s32 kind);
void Font_Set(s32 idx, FontFile *file);
s32 Glyph_Draw(u64 **pkt, TextEntry *entry, s32 x, s32 y, u16 ch, u32 color);
s32 Text_FitY(s32 y);
f32 Text_FitScaleY(f32 scale);

void func_002A0610(void) {
}

void Text_InitDefault(s32 a) {
    Text_Init(a, 120);
}

void Text_Init(s32 a, s32 max) {
    u32 *archive;

    gTextIsReady = 1;
    gTextIsShown = 1;
    gTextPos.x = 16;
    gTextPos.y = 16;
    gTextPos.curX = 16;
    gTextPos.curY = 16;
    gTextStyle.color = 0x80FFFFFF;
    gTextStyle.scale = 1.0f;
    gTextStyle.scaleX = 1.0f;
    gTextStyle.scaleY = 1.0f;
    gTextStyle.spaceX = 0;
    gTextStyle.spaceY = 0;
    gTextStyle.align = TEXT_LEFT;
    gTextStyle.mode = 0;
    gTextStyle.edge = TEXT_EDGE_SHADOW;
    gTextStyle.edgeColor = 0x80808080;
    gTextStyle.edgeX = 1;
    gTextStyle.edgeY = 2;
    gTextStyle.left = 0;
    gTextStyle.top = 0;
    gTextStyle.right = 511;
    gTextStyle.bottom = 447;
    gFont = Mem_Alloc(FONT_MAX * sizeof(Font));
    gTextPosStack = Mem_Alloc(TEXT_POS_MAX * sizeof(TextPos));
    gTextStyleStack = Mem_Alloc(TEXT_STYLE_MAX * sizeof(TextStyle));
    gTextEntry = Mem_Alloc(max * sizeof(TextEntry));
    gTextPosNum = 0;
    gTextStyleNum = 0;
    gTextNum = 0;
    gTextMax = max;
    memset(gFont, 0, FONT_MAX * sizeof(Font));
    archive = gBattle->files.unk0;
    Font_Set(0, (FontFile *)ARCHIVE_PART(archive, 1));
    Font_Set(1, (FontFile *)ARCHIVE_PART(archive, 2));
}

#define FREE(ptr)        \
    if ((ptr) != NULL) { \
        Mem_Free(ptr);   \
        (ptr) = NULL;    \
    }

void Text_Term(void) {
    FREE(gFont);
    FREE(gTextPosStack);
    FREE(gTextStyleStack);
    FREE(gTextEntry);
    gTextIsReady = 0;
    gTextIsShown = 0;
}

void Text_Draw(void) {
    Text_DrawFrom(0);
}

#define PUT_TO(pkt, a, b)  \
    (pkt)[0] = (a);        \
    (pkt)[1] = (b);        \
    (pkt) += 2

void Text_DrawFrom(s32 first) {
    u64 *pkt;
    u64 *head;
    Font *font;
    TextEntry *entry;
    s32 block = TEXT_BLOCK;
    s32 i;

#ifdef BT2_PC
    Text_SetFraction(0, 0);
#endif
    if (gTextIsReady && gTextIsShown && first < gTextNum) {
        font = gFont;
        for (i = 0; i < FONT_MAX; i++, font++) {
            if (font->file != NULL) {
                TexEntry_Send(font->file->image, font->block, font->clutBlock);
            }
        }
        entry = &gTextEntry[first];
        for (i = first; i < gTextNum; i++, entry++) {
            if (entry->begin != NULL) {
                entry->block = block;
                block += entry->begin(block);
            }
        }
        pkt = VifList_Begin();
        PUT_TO(pkt, 0x1000000000008008, 0xE);
        PUT_TO(pkt, 0, 0x8);
        PUT_TO(pkt, 1, 0x46);
        PUT_TO(pkt, 0x60, 0x14);
        PUT_TO(pkt, 0, 0x47);
        PUT_TO(pkt, 0x8000008080, 0x3B);
        PUT_TO(pkt, 0x44, 0x42);
        PUT_TO(pkt, 0x1310000E0, 0x4E);
        PUT_TO(pkt, 0x156, 0);
        entry = &gTextEntry[first];
        for (i = first; i < gTextNum; i++, entry++) {
            PUT_TO(pkt, 0x1000000000008001, 0xE);
            PUT_TO(pkt, (u64)entry->left | ((u64)entry->right << 16) | ((u64)entry->top << 32) | ((u64)entry->bottom << 48),
                0x40);
            head = pkt;
            PUT_TO(pkt, 0x6400000000008000, 0x535316);
            TextEntry_Draw(&pkt, entry);
#ifdef BT2_PC
            Text_Place(head + 2, pkt);
#endif
            *(u16 *)head = ((pkt - head) - 2) / 6;
        }
        PUT_TO(pkt, 0x1000000000008002, 0xE);
        PUT_TO(pkt, 0x310000E0, 0x4E);
        PUT_TO(pkt, 0x01BF000001FF0000, 0x40);
        VifList_End(pkt);
        Text_ResetCur();
        Text_SetNum(first);
    }
}

s32 Text_GetNum(void) {
    return gTextNum;
}

void Text_SetShown(u8 isShown) {
    if (gTextIsReady) {
        gTextIsShown = isShown;
    }
}

u8 Text_IsShown(void) {
    return gTextIsShown;
}

s32 Text_GetFontHeight(void) {
    return gFontHeight;
}

s32 Text_GetLineHeight(void) {
    return gFontHeight;
}

s32 Text_MeasureWidth(void *text, s32 kind) {
    TextStyle *style = &gTextStyle;
    s32 max = 0;
    s32 width = 0;
    s32 space = gFontSpace + style->spaceX;
    u16 ch;
    Glyph *glyph;

    for (;;) {
        ch = TextChar_Read(kind, text);
        text = (u8 *)text + TextChar_GetSize(kind);
        if (ch == 0) {
            break;
        }
        if (TextChar_IsLineEnd(ch)) {
            if (style->mode & TEXT_ONE_LINE) {
                break;
            }
            width = 0;
        } else {
            glyph = Font_FindGlyph(ch, NULL);
            if (glyph != NULL) {
                width += (s32)(GLYPH_SIZE(glyph->u) * style->scaleX * style->scale) + space;
                if (max < width) {
                    max = width;
                }
            }
        }
    }
    return max - space;
}

s32 Text_GetWidth(void *text) {
    return Text_MeasureWidth(text, TEXT_WIDE);
}

s32 Text_GetWidthAscii(void *text) {
    return Text_MeasureWidth(text, TEXT_ASCII);
}

s32 Text_MeasureLines(void *text, s32 kind) {
    s32 num = 1;
    u16 ch;

    for (;;) {
        ch = TextChar_Read(kind, text);
        text = (u8 *)text + TextChar_GetSize(kind);
        if (ch == 0) {
            break;
        }
        if (TextChar_IsLineEnd(ch)) {
            num++;
        }
    }
    return num;
}

s32 Text_GetHeight(void *text) {
    TextStyle *style = &gTextStyle;
    s32 num = Text_MeasureLines(text, TEXT_WIDE);
    s32 height = (s32)(Text_GetLineHeight() * style->scaleY * style->scale) + style->spaceY;

    return num * height - style->spaceY;
}

s32 Text_GetHeightAscii(void *text) {
    s32 num = Text_MeasureLines(text, TEXT_ASCII);

    return num * Text_GetLineHeight();
}

s32 Text_CountLines(void *text) {
    return Text_MeasureLines(text, TEXT_WIDE);
}

s32 Text_CountLinesAscii(void *text) {
    return Text_MeasureLines(text, TEXT_ASCII);
}

void Text_AddHere(s32 value, s32 digits, s32 kind) {
    TextEntry_MoveCur(Text_Add(value, digits, gTextPos.curX, gTextPos.curY, gTextPos.x, kind));
}

void Text_AddAt(s32 x, s32 y, s32 value, s32 digits, s32 kind) {
    Text_Add(value, digits, x, y, x, kind);
}

void Text_Print(void *text) {
    Text_AddHere((s32)text, 0, TEXT_WIDE);
}

void Text_PrintAt(s32 x, s32 y, void *text) {
    Text_AddAt(x, y, (s32)text, 0, TEXT_WIDE);
}

void Text_PrintChar(u16 ch) {
    Text_AddHere(ch, 0, TEXT_CHAR_WIDE);
}

void Text_PrintCharAt(s32 x, s32 y, u16 ch) {
    Text_AddAt(x, y, ch, 0, TEXT_CHAR_WIDE);
}

void Text_PrintAscii(void *text) {
    Text_AddHere((s32)text, 0, TEXT_ASCII);
}

void Text_PrintAsciiAt(s32 x, s32 y, void *text) {
    Text_AddAt(x, y, (s32)text, 0, TEXT_ASCII);
}

void Text_PrintAsciiChar(s8 ch) {
    Text_AddHere(ch, 0, TEXT_CHAR_ASCII);
}

void Text_PrintAsciiCharAt(s32 x, s32 y, s8 ch) {
    Text_AddAt(x, y, ch, 0, TEXT_CHAR_ASCII);
}

void Text_PrintNumber(s32 value, s32 digits) {
    Text_AddHere(value, digits != 0 ? digits : Text_CountDigits(value), TEXT_NUMBER);
}

void Text_PrintNumberAt(s32 x, s32 y, s32 value, s32 digits) {
    Text_AddAt(x, y, value, digits != 0 ? digits : Text_CountDigits(value), TEXT_NUMBER);
}

void Text_SetPosAll(TextPos *pos) {
    gTextPos = *pos;
}

void Text_PushPos(void) {
    gTextPosStack[gTextPosNum] = gTextPos;
    gTextPosNum++;
}

void Text_PopPos(void) {
    gTextPosNum--;
    gTextPos = gTextPosStack[gTextPosNum];
}

void Text_SetPos(s32 x, s32 y) {
    gTextPos.x = x;
    gTextPos.y = y;
    Text_ResetCur();
}

void Text_GetPos(s32 *x, s32 *y) {
    *x = gTextPos.x;
    *y = gTextPos.y;
}

void Text_SetCur(s32 x, s32 y) {
    gTextPos.curX = x;
    gTextPos.curY = y;
}

void Text_GetCur(s32 *x, s32 *y) {
    *x = gTextPos.curX;
    *y = gTextPos.curY;
}

void Text_ResetCur(void) {
    gTextPos.curX = gTextPos.x;
    gTextPos.curY = gTextPos.y;
}

void Text_NewLine(void) {
    gTextPos.curX = gTextPos.x;
    gTextPos.curY += (s32)((gFontHeight + gTextStyle.spaceY) * (gTextStyle.scaleY * gTextStyle.scale));
}

void Text_SetStyle(TextStyle *style) {
    gTextStyle = *style;
}

void Text_PushStyle(void) {
    gTextStyleStack[gTextStyleNum] = gTextStyle;
    gTextStyleNum++;
}

void Text_PopStyle(void) {
    gTextStyleNum--;
    gTextStyle = gTextStyleStack[gTextStyleNum];
#ifdef BT2_PC
    Text_SetFraction(0, 0);
#endif
}

void Text_SetColor(u32 color) {
    gTextStyle.color = color;
}

u32 Text_GetColor(void) {
    return gTextStyle.color;
}

void Text_SetScale(f32 scale) {
    gTextStyle.scale = scale;
}

f32 Text_GetScale(void) {
    return gTextStyle.scale;
}

void Text_SetScaleXY(f32 x, f32 y) {
    gTextStyle.scaleX = x;
    gTextStyle.scaleY = y;
}

void Text_GetScaleXY(f32 *x, f32 *y) {
    *x = gTextStyle.scaleX;
    *y = gTextStyle.scaleY;
}

void Text_SetSpace(s32 x, s32 y) {
    gTextStyle.spaceX = x;
    gTextStyle.spaceY = y;
}

void Text_GetSpace(s32 *x, s32 *y) {
    *x = gTextStyle.spaceX;
    *y = gTextStyle.spaceY;
}

void Text_SetClip(s32 left, s32 top, s32 right, s32 bottom) {
    gTextStyle.left = left;
    gTextStyle.top = top;
    gTextStyle.right = right;
    gTextStyle.bottom = bottom;
}

void Text_GetClip(s32 *left, s32 *top, s32 *right, s32 *bottom) {
    *left = gTextStyle.left;
    *top = gTextStyle.top;
    *right = gTextStyle.right;
    *bottom = gTextStyle.bottom;
}

void Text_SetAlign(s32 align) {
    gTextStyle.align = align;
}

s32 Text_GetAlign(void) {
    return gTextStyle.align;
}

void Text_SetMode(s32 mode) {
    gTextStyle.mode = mode;
}

s32 Text_GetMode(void) {
    return gTextStyle.mode;
}

void Text_SetEdge(s32 edge) {
    gTextStyle.edge = edge;
}

s32 Text_GetEdge(void) {
    return gTextStyle.edge;
}

void Text_SetEdgeColor(u32 color) {
    gTextStyle.edgeColor = color;
}

u32 Text_GetEdgeColor(void) {
    return gTextStyle.edgeColor;
}

void Text_SetEdgeSize(s32 x, s32 y) {
    gTextStyle.edgeX = x;
    gTextStyle.edgeY = y;
}

void Text_GetEdgeSize(s32 *x, s32 *y) {
    *x = gTextStyle.edgeX;
    *y = gTextStyle.edgeY;
}

void Text_SetColorRgba(u8 r, u8 g, u8 b, u8 a) {
    gTextStyle.color = r | (g << 8) | (b << 16) | (a << 24);
}

void Text_SetEdgeColorRgba(u8 r, u8 g, u8 b, u8 a) {
    gTextStyle.edgeColor = r | (g << 8) | (b << 16) | (a << 24);
}

void Text_SetBeginFunc(TextBeginFunc func) {
    gTextStyle.begin = func;
}

void Text_SetStepFunc(TextStepFunc func) {
    gTextStyle.step = func;
}

void Text_SetFlags(s32 keep, s32 set) {
    gTextStyle.flags = (gTextStyle.flags & keep) | set;
}

s32 Text_GetFlags(void) {
    return gTextStyle.flags;
}

#ifdef BT2_PC
#include "gfx/sprite.h"

#define TEXT_LEFT (1792 * 16) /* the left edge of the screen, in 1/16 pixels */
#define TEXT_WIDTH (512 * 16)

/* A text over a fight in widescreen (the name of an attack) keeps its shape as the display does, all by its own place. */
static void Text_Place(u64 *from, u64 *to) {
    f32 narrow = Hud_GetNarrow();
    s32 num = to - from;
    s32 left = 0x7FFFFFFF;
    s32 right = -0x7FFFFFFF;
    f32 anchor;
    s32 i;

    if (narrow >= 1.0f || num <= 0 || num % 6 != 0) {
        return; /* six numbers for each letter; its corners are the fourth and the sixth */
    }
    for (i = 3; i < num; i += 2) {
        s32 x = *(u16 *)&from[i] - TEXT_LEFT;

        left = x < left ? x : left;
        right = x > right ? x : right;
        i += i % 6 == 5 ? 2 : 0;
    }
    if (right - left >= 512 * 9 / 10 * 16) {
        return;
    }
    anchor = Hud_GetSide(0, left / 16, (right + 15) / 16) * (TEXT_WIDTH / 2);
    for (i = 3; i < num; i += 2) {
        f32 placed = anchor + (*(u16 *)&from[i] - TEXT_LEFT - anchor) * narrow;

        *(u16 *)&from[i] = (placed < 0.0f ? (s32)(placed - 0.5f) : (s32)(placed + 0.5f)) + TEXT_LEFT;
        i += i % 6 == 5 ? 2 : 0;
    }
}
#endif

void TextEntry_Draw(u64 **pkt, TextEntry *entry) {
    s32 x = entry->x;
    s32 y = entry->y;
    u16 *text;
    s32 kind = entry->kind;
    u32 color = entry->color;
    u16 ch;
    s32 unit;
    s32 i;

    switch (kind) {
    case TEXT_WIDE:
    case TEXT_ASCII:
        text = (u16 *)entry->value;
        x = TextEntry_AlignX(entry, x, text);
        do {
            if (kind == TEXT_WIDE && entry->step != NULL) {
                entry->step(entry, pkt, &x, &y, &text, entry->block);
            }
            ch = TextChar_Read(kind, text);
            text = (u16 *)((u8 *)text + TextChar_GetSize(kind));
        } while (!TextEntry_DrawChar(pkt, entry, &x, &y, ch, color, text));
        break;
    case TEXT_CHAR_WIDE:
    case TEXT_CHAR_ASCII:
        ch = entry->value;
        x = TextEntry_AlignX(entry, x, NULL);
        TextEntry_DrawChar(pkt, entry, &x, &y, ch, color, NULL);
        break;
    case TEXT_NUMBER:
        x = TextEntry_AlignX(entry, x, NULL);
        unit = Text_GetPow10(entry->digits);
        for (i = 0; i < entry->digits; i++) {
            TextEntry_DrawChar(pkt, entry, &x, &y, entry->value / unit % 10 + '0', color, NULL);
            unit /= 10;
        }
        break;
    }
}

/* Draws a character and moves the place on. Returns 1 at the end of the text. */
s32 TextEntry_DrawChar(u64 **pkt, TextEntry *entry, s32 *x, s32 *y, u16 ch, u32 color, void *text) {
    s32 isOver = 0;

    if (ch == 0) {
        isOver = 1;
    } else if (TextChar_IsLineEnd(ch)) {
        *x = TextEntry_AlignX(entry, entry->lineX, text);
        *y += (s32)((gFontHeight + entry->spaceY) * entry->scaleY);
        if (entry->mode & TEXT_ONE_LINE) {
            isOver = 1;
        }
    } else {
        *x += Glyph_Draw(pkt, entry, *x, *y, ch, color);
    }
    return isOver;
}

s32 TextEntry_AlignX(TextEntry *entry, s32 x, void *text) {
    switch (entry->align) {
    case TEXT_LEFT:
        break;
    case TEXT_CENTER:
        x -= TextEntry_GetWidth(entry, text) / 2;
        break;
    case TEXT_RIGHT:
        x -= TextEntry_GetWidth(entry, text);
        break;
    }
    return x;
}

/* The width of one line. */
s32 TextEntry_GetWidth(TextEntry *entry, void *text) {
    s32 width = 0;
    s32 kind = entry->kind;
    u16 ch;
    s32 unit;
    s32 i;

    switch (kind) {
    case TEXT_WIDE:
    case TEXT_ASCII:
        do {
            ch = TextChar_Read(kind, text);
            text = (u8 *)text + TextChar_GetSize(kind);
        } while (!TextEntry_AddWidth(entry, &width, ch));
        break;
    case TEXT_CHAR_WIDE:
    case TEXT_CHAR_ASCII:
        TextEntry_AddWidth(entry, &width, entry->value);
        break;
    case TEXT_NUMBER:
        unit = Text_GetPow10(entry->digits);
        for (i = 0; i < entry->digits; i++) {
            TextEntry_AddWidth(entry, &width, entry->value / unit % 10 + '0');
            unit /= 10;
        }
        break;
    }
    return width;
}

s32 TextEntry_AddWidth(TextEntry *entry, s32 *width, u16 ch) {
    s32 isOver = 0;
    Glyph *glyph;

    if (ch == 0) {
        isOver = 1;
    } else if (TextChar_IsLineEnd(ch)) {
        isOver = 1;
    } else {
        glyph = Font_FindGlyph(ch, NULL);
        if (glyph != NULL) {
            *width += (s32)(GLYPH_SIZE(glyph->u) * entry->scaleX) + (entry->spaceX + gFontSpace);
        }
    }
    return isOver;
}

/* Sets the place for the next text behind this one. */
void TextEntry_MoveCur(TextEntry *entry) {
    s32 x = gTextPos.curX;
    s32 y = gTextPos.curY;
    s32 kind = entry->kind;
    u8 *text;
    u16 ch;
    s32 unit;
    s32 i;

    switch (kind) {
    case TEXT_WIDE:
    case TEXT_ASCII:
        text = (u8 *)entry->value;
        do {
            ch = TextChar_Read(kind, text);
            text += TextChar_GetSize(kind);
        } while (!TextEntry_MoveChar(entry, &x, &y, ch));
        break;
    case TEXT_CHAR_WIDE:
    case TEXT_CHAR_ASCII:
        TextEntry_MoveChar(entry, &x, &y, entry->value);
        break;
    case TEXT_NUMBER:
        unit = Text_GetPow10(entry->digits);
        for (i = 0; i < entry->digits; i++) {
            TextEntry_MoveChar(entry, &x, &y, entry->value / unit % 10 + '0');
            unit /= 10;
        }
        break;
    }
    gTextPos.curX = x;
    gTextPos.curY = y;
}

s32 TextEntry_MoveChar(TextEntry *entry, s32 *x, s32 *y, u16 ch) {
    s32 isOver = 0;
    Glyph *glyph;

    if (ch == 0) {
        isOver = 1;
    } else if (TextChar_IsLineEnd(ch)) {
        *x = gTextPos.x;
        *y += (s32)((gFontHeight + entry->spaceY) * entry->scaleY);
        if (entry->mode & TEXT_ONE_LINE) {
            isOver = 1;
        }
    } else {
        glyph = Font_FindGlyph(ch, NULL);
        if (glyph != NULL) {
            *x += (s32)(GLYPH_SIZE(glyph->u) * entry->scaleX) + (entry->spaceX + gFontSpace);
        }
    }
    return isOver;
}

s32 TextChar_GetSize(s32 kind) {
    s32 size;

    switch (kind) {
    case TEXT_WIDE:
        size = 2;
        break;
    case TEXT_ASCII:
        size = 1;
        break;
    default:
        size = 2;
        break;
    }
    return size;
}

u16 TextChar_Read(s32 kind, void *text) {
    switch (kind) {
    case TEXT_WIDE:
        return *(u16 *)text;
    case TEXT_ASCII:
        return *(s8 *)text;
    }
    return *(u16 *)text;
}

s32 TextChar_IsLineEnd(u16 ch) {
    s32 isEnd = 0;

    if (ch == '\n' || ch == '\r') {
        isEnd = 1;
    }
    return isEnd;
}

s32 Text_CountDigits(s32 value) {
    s32 limit = 10;
    s32 num;

    for (num = 1; num < 10 && value >= limit; num++) {
        limit *= 10;
    }
    return num;
}

s32 Text_GetPow10(s32 num) {
    s32 value = 1;
    s32 i;

    for (i = 1; i < num; i++) {
        value *= 10;
    }
    return value;
}

Glyph *Font_FindGlyph(u16 ch, Font **out) {
    Glyph *glyph = NULL;
    Font *font = gFont;
    s32 i;

    for (i = 0; i < FONT_MAX; i++, font++) {
        if (font->file != NULL) {
            glyph = Font_FindGlyphIn(font, ch);
            if (glyph != NULL) {
                if (out != NULL) {
                    *out = font;
                }
                break;
            }
        }
    }
    if (glyph == NULL && ch == CHAR_NBSP) {
        glyph = Font_FindGlyph(CHAR_SPACE, out);
    }
    return glyph;
}

Glyph *Font_FindGlyphIn(Font *font, u16 ch) {
    s32 low = 0;
    s32 high = font->file->glyphNum - 1;
    Glyph *list = font->file->glyph;
    Glyph *glyph;
    s32 mid;

    while (low <= high) {
        mid = low + (high - low) / 2;
        glyph = (Glyph *)(mid * sizeof(Glyph) + (u32)list);
        if (glyph->code < ch) {
            low = mid + 1;
        } else if (glyph->code > ch) {
            high = mid - 1;
        } else if (glyph->code == ch) {
            return glyph;
        }
    }
    return NULL;
}

TextEntry *Text_Alloc(void) {
    s32 *num = &gTextNum;

    return &gTextEntry[(*num)++];
}

void Text_SetNum(s32 num) {
    gTextNum = num;
}

TextEntry *Text_Add(s32 value, s32 digits, s32 x, s32 y, s32 lineX, s32 kind) {
    TextEntry *entry = Text_Alloc();
    TextStyle *style = &gTextStyle;

    entry->value = value;
    entry->x = x;
    entry->y = y;
    entry->digits = digits;
    entry->lineX = lineX;
    entry->kind = kind;
    entry->scaleX = style->scaleX * style->scale;
    entry->scaleY = style->scaleY * style->scale;
    entry->spaceX = style->spaceX;
    entry->spaceY = style->spaceY;
    entry->color = style->color;
    entry->align = style->align;
    entry->mode = style->mode;
    entry->left = style->left;
    entry->top = style->top;
    entry->right = style->right;
    entry->bottom = style->bottom;
    entry->flags = style->flags;
    entry->edge = style->edge;
    entry->edgeColor = style->edgeColor;
    entry->edgeX = style->edgeX;
    entry->edgeY = style->edgeY;
    entry->begin = style->begin;
    entry->step = style->step;
    entry->block = -1;
#ifdef BT2_PC
    entry->flags |= sTextFraction;
#endif
    if (!(entry->flags & 1)) {
        entry->y = Text_FitY(entry->y);
        entry->top = Text_FitY(entry->top);
        entry->bottom = Text_FitY(entry->bottom);
    }
    if (!(entry->flags & 4)) {
        entry->spaceY = Text_FitY(entry->spaceY);
        entry->edgeY = Text_FitY(entry->edgeY);
    }
    if (!(entry->flags & 2)) {
        entry->scaleY = Text_FitScaleY(entry->scaleY);
    }
    return entry;
}

void Font_Set(s32 idx, FontFile *file) {
    TexFileEntry *image;
    Font *font;

    memcmp(file, "Fnt4", 4);
    if ((s32)file->image < (s32)file) {
        file->image = (TexFileEntry *)((s32)file->image + (s32)file);
        image = file->image;
        file->glyph = (Glyph *)((s32)file->glyph + (s32)file);
        image->image = (u32 *)(image->imageOffset + (s32)file); /* here in bytes */
        image->clut = (u32 *)(image->clutOffset + (s32)file);
    }
    font = &gFont[idx];
    font->file = file;
    font->clutBlock = FONT_BLOCK + idx * FONT_BLOCKS;
    font->block = FONT_BLOCK + 8 + idx * FONT_BLOCKS;
    font->unkC = file->unk18;
    font->height = file->height;
    gFontSpace = 0;
    gFontHeight = file->height;
}

#define PUT_PTR(a, b)      \
    (*pkt)[0] = (a);       \
    (*pkt)[1] = (b);       \
    *pkt += 2

#define PUT_GLYPH(color, x0, y0, x1, y1)                                          \
    PUT_PTR(tex0, (u64)(color) | 0x3F80000000000000);                             \
    PUT_PTR((u64)u0 | ((u64)v0 << 16), (u64)(x0) | ((u64)(y0) << 16) | 0xFFFFFF00000000); \
    PUT_PTR((u64)u1 | ((u64)v1 << 16), (u64)(x1) | ((u64)(y1) << 16) | 0xFFFFFF00000000)

/* Returns the width. */
s32 Glyph_Draw(u64 **pkt, TextEntry *entry, s32 x, s32 y, u16 ch, u32 color) {
    Font *font;
    Glyph *glyph = Font_FindGlyph(ch, &font);
    s32 gu, gv, width, height, page;
    s32 x0, y0, x1, y1;
    s32 u0, v0, u1, v1;
    s32 edgeX, edgeY;
    s32 ex0, ey0, ex1, ey1;
    u64 tex0;
    s32 i;
    u64 tex;

    if (glyph == NULL) {
        return 0;
    }
    gv = GLYPH_POS(glyph->v);
    gu = GLYPH_POS(glyph->u);
    height = GLYPH_SIZE(glyph->v);
    width = GLYPH_SIZE(glyph->u);
    page = GLYPH_PAGE(glyph->v) * 2 + GLYPH_PAGE(glyph->u);
    tex = font->file->image->tex0;
    tex |= (u64)(font->clutBlock + page) << 37;
    tex |= font->block;
    tex0 = tex | 0x400000000;
    x0 = (x + 0x700) << 4;
    y0 = (y + 0x720) << 4;
#ifdef BT2_PC
    x0 += TextEntry_GetFractionX(entry);
    y0 += TextEntry_GetFractionY(entry);
#endif
    x1 = x0 + (s32)(width * entry->scaleX * 16.0f);
    y1 = y0 + (s32)(height * entry->scaleY * 16.0f);
    u0 = (gu << 4) + 8;
    v0 = (gv << 4) + 8;
    u1 = u0 + (width << 4);
    v1 = v0 + (height << 4);
    edgeX = entry->edgeX << 4;
    edgeY = entry->edgeY << 4;
    ey1 = ex1 = ey0 = ex0 = 0;
    switch (entry->edge) {
    case TEXT_EDGE_SHADOW:
        ex0 = x0 + edgeX;
        ey0 = y0 + edgeY;
        ex1 = x1 + edgeX;
        ey1 = y1 + edgeY;
        if (ex0 > 0 && ex1 <= 0xFFFF && ey0 > 0 && ey1 <= 0xFFFF) {
            PUT_GLYPH(entry->edgeColor, ex0, ey0, ex1, ey1);
        }
        break;
    case TEXT_EDGE_ALL:
        for (i = 0; i < 8; i++) {
            switch (i) {
            case 0:
                ex0 = x0 + edgeX;
                ey0 = y0 + edgeY;
                ex1 = x1 + edgeX;
                ey1 = y1 + edgeY;
                break;
            case 1:
                ex0 = x0 - edgeX;
                ey0 = y0 + edgeY;
                ex1 = x1 - edgeX;
                ey1 = y1 + edgeY;
                break;
            case 2:
                ex0 = x0 + edgeX;
                ey0 = y0 - edgeY;
                ex1 = x1 + edgeX;
                ey1 = y1 - edgeY;
                break;
            case 3:
                ex0 = x0 - edgeX;
                ey0 = y0 - edgeY;
                ex1 = x1 - edgeX;
                ey1 = y1 - edgeY;
                break;
            case 4:
                ex0 = x0 + edgeX;
                ey0 = y0;
                ex1 = x1 + edgeX;
                ey1 = y1;
                break;
            case 5:
                ex0 = x0 - edgeX;
                ey0 = y0;
                ex1 = x1 - edgeX;
                ey1 = y1;
                break;
            case 6:
                ex0 = x0;
                ey0 = y0 + edgeY;
                ex1 = x1;
                ey1 = y1 + edgeY;
                break;
            case 7:
                ex0 = x0;
                ey0 = y0 - edgeY;
                ex1 = x1;
                ey1 = y1 - edgeY;
                break;
            }
            if (ex0 > 0 && ex1 <= 0xFFFF && ey0 > 0 && ey1 <= 0xFFFF) {
                PUT_GLYPH(entry->edgeColor, ex0, ey0, ex1, ey1);
            }
        }
        break;
    case TEXT_EDGE_BOX:
        for (i = 0; i < 4; i++) {
            switch (i) {
            case 0:
                ex0 = x0 - edgeX;
                ey0 = y0 - edgeY;
                ex1 = x1 - edgeX;
                ey1 = y1 + edgeY;
                break;
            case 1:
                ex0 = x0 + edgeX;
                ey0 = y0 - edgeY;
                ex1 = x1 + edgeX;
                ey1 = y1 + edgeY;
                break;
            case 2:
                ex0 = x0 - edgeX;
                ey0 = y0 - edgeY;
                ex1 = x1 + edgeX;
                ey1 = y1 - edgeY;
                break;
            case 3:
                ex0 = x0 - edgeX;
                ey0 = y0 + edgeY;
                ex1 = x1 + edgeX;
                ey1 = y1 + edgeY;
                break;
            }
            if (ex0 > 0 && ex1 <= 0xFFFF && ey0 > 0 && ey1 <= 0xFFFF) {
                PUT_GLYPH(entry->edgeColor, ex0, ey0, ex1, ey1);
            }
        }
        break;
    }
    if (x0 > 0 && x0 <= 0xFFFF && y0 > 0 && y0 <= 0xFFFF) {
        PUT_GLYPH(color, x0, y0, x1, y1);
    }
    return (s32)(GLYPH_SIZE(glyph->u) * entry->scaleX) + gFontSpace + entry->spaceX;
}

s32 Text_FitY(s32 y) {
    return y;
}

f32 Text_FitScaleY(f32 scale) {
    return scale;
}

s32 func_002A2AD8(void) {
    return 1;
}

void func_002A2AE0(void) {
}

void func_002A2AE8(void) {
}
