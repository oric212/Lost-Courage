#include "common.h"
#include "gfx/movie.h"
#include "screen/screen_list.h"
#include "screen/screen_quad.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/pad.h"
#include "sys/sound.h"

#define CHOICES 2
#define CHOICE_YES 0
#define CHOICE_NO 1

typedef struct {
    u32 *archive;
    u32 *texts;
    Movie movie; /* 8 */
    MoviePic *picture[8]; /* 0x30 */
    ScreenQuad *dim;      /* 0x50: over the whole screen */
    s32 flags;
    s32 choice;
    s32 message;     /* its number in `texts`, or -1 */
    s32 firstChoice; /* 0x60 */
    s32 isSmall;
    s32 title;
    s32 unk6C;
    s32 isQuestion; /* 0x70 */
    s32 pad;
} YesNo; /* 0x78 */

/* YesNo.flags */
#define YES_NO_CHOSEN 1
#define YES_NO_CLOSED 2
#define YES_NO_SHOWN 4
#define YES_NO_CLOSING 8

#define DIM_MAX 0x60
#define DIM_STEP 4

YesNo *gYesNo = NULL;

void Text_Draw(void);
s32 Text_CountLines(u32 *text);                 /* its lines */
void Text_PrintAt(s32 x, s32 y, u32 *text);  /* draws a text */
void Text_PushStyle(void);                     /* keeps the settings (guess) */
void Text_PopStyle(void);                     /* and brings them back */
void Text_SetAlign(s32 align);
void Text_SetEdge(s32 a);
void Text_SetEdgeColor(u32 color);
void Text_SetEdgeSize(s32 x, s32 y);
void Text_SetColorRgba(u8 r, u8 g, u8 b, u8 a);

#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)
#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_OPEN 4
#define SE_CLOSE 5

#define LOAD_TEX(part)                                      \
    tex = (ScreenTex *)ARCHIVE_PART(gYesNo->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void YesNo_Init(void *file, u32 *texts) {
    ScreenTex *tex = NULL;

    gYesNo = Mem_Alloc(sizeof(YesNo));
    memset(gYesNo, 0, sizeof(YesNo));
    gYesNo->archive = func_002B24C8(file, NULL, 0);
    LOAD_TEX(2);
    gYesNo->picture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(4);
    gYesNo->picture[1] = TEX_PICTURE(tex, 0);
    gYesNo->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gYesNo->picture[7] = TEX_PICTURE(tex, 0);
    gYesNo->picture[3] = TEX_PICTURE(tex, 1);
    Movie_Open(&gYesNo->movie, (u8 *)ARCHIVE_PART(gYesNo->archive, 1), gYesNo->picture);
    gYesNo->dim = (ScreenQuad *)ARCHIVE_PART(gYesNo->archive, 5);
    gYesNo->dim->alpha = 0;
    gYesNo->texts = texts;
    gYesNo->message = -1;
    gYesNo->title = -1;
    gYesNo->pad = 0;
}

void YesNo_Term(void) {
    Movie_Close(&gYesNo->movie);
    Mem_Free(gYesNo->archive);
    Mem_Free(gYesNo);
}

#define DRAW_TEXT()                                      \
    Text_PushStyle();                                     \
    Text_SetAlign(1);                                    \
    Text_SetColorRgba(255, 255, 255, (s32)(alpha * 128.0f)); \
    Text_SetEdge(2);                                    \
    Text_SetEdgeSize(1, 2);                                 \
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020); \
    Text_PrintAt(x, y, text);                           \
    Text_PopStyle()

/* The message alone, in the middle of the window. */
void YesNo_DrawMessage(void) {
    MovieRef ref;
    s32 x;
    s32 y;
    f32 alpha;
    u32 *text;
    Movie *movie;

    if (gYesNo->texts == NULL) {
        return;
    }
    if (gYesNo->message < 0) {
        return;
    }
    movie = &gYesNo->movie;
    Movie_FindClip(movie, "mc_dammy_fonts", &ref);
    if (ref.idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, &ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, &ref);
    text = ARCHIVE_PART(gYesNo->texts, gYesNo->message);
    switch (Text_CountLines(text)) {
        case 1:
            y += 36;
            break;
        case 2:
            y += 28;
            break;
        case 3:
            y += 20;
            break;
        case 4:
            y += 12;
            break;
        case 5:
            y += 4;
            break;
        case 6:
            break;
    }
    DRAW_TEXT();
}

void YesNo_DrawTitle(void) {
    MovieRef ref;
    s32 x;
    s32 y;
    f32 alpha;
    u32 *text;
    Movie *movie;

    if (gYesNo->texts == NULL) {
        return;
    }
    if (gYesNo->title < 0) {
        return;
    }
    movie = &gYesNo->movie;
    Movie_FindClip(movie, "mc_dammy_fonts_2", &ref);
    if (ref.idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, &ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, &ref);
    text = ARCHIVE_PART(gYesNo->texts, gYesNo->title + 1);
    DRAW_TEXT();
}

/* The message below a title. */
void YesNo_DrawSmallMessage(void) {
    MovieRef ref;
    s32 x;
    s32 y;
    f32 alpha;
    u32 *text;
    Movie *movie;

    if (gYesNo->texts == NULL) {
        return;
    }
    if (gYesNo->message < 0) {
        return;
    }
    movie = &gYesNo->movie;
    Movie_FindClip(movie, "mc_dammy_fonts_3", &ref);
    if (ref.idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, &ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, &ref);
    text = ARCHIVE_PART(gYesNo->texts, gYesNo->message + 1);
    switch (Text_CountLines(text)) {
        case 1:
            y += 40;
            break;
        case 2:
            y += 32;
            break;
        case 3:
            y += 20;
            break;
        case 4:
            y += 10;
            break;
        case 5:
            y += 4;
            break;
    }
    DRAW_TEXT();
}

#define SHOW_CLIP(ref)                                     \
    if (gYesNo->isQuestion) {                              \
        Movie_ChangeClip(movie, ref, MOVIE_CLIP_SHOW);     \
    } else {                                               \
        Movie_ChangeClip(movie, ref, MOVIE_CLIP_HIDE);     \
    }

void YesNo_Draw(s32 isDim) {
    MovieRef ref;
    MovieRect rect;
    MovieRef onRef;
    Movie *movie;
    s32 i;

    Movie_Step(&gYesNo->movie);
    if (gYesNo->flags & YES_NO_CLOSING) {
        if (Movie_GetFlags(&gYesNo->movie) & MOVIE_END) {
            gYesNo->flags |= YES_NO_CLOSED;
        }
    }
    if (isDim) {
        if (gYesNo->flags & YES_NO_SHOWN) {
            gYesNo->dim->alpha += DIM_STEP;
            if (gYesNo->dim->alpha > DIM_MAX) {
                gYesNo->dim->alpha = DIM_MAX;
            }
        } else if (gYesNo->flags & YES_NO_CLOSING) {
            gYesNo->dim->alpha -= DIM_STEP;
            if (gYesNo->dim->alpha < 0) {
                gYesNo->dim->alpha = 0;
            }
        }
        PicSprite_Draw(0, 0, gYesNo->dim);
    }
    movie = &gYesNo->movie;
    for (i = 0; i < CHOICES; i++) {
        rect.top = i * 32;
        rect.bottom = i * 32 + 32;
        rect.left = 0;
        rect.right = 128;
        Movie_FindClip(movie, i ? "mc_text_off_n" : "mc_text_off_y", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        if (i == gYesNo->choice) {
            Movie_FindClip(movie, "mc_general_plate_text_on", &onRef);
            Movie_SetClipAlpha(movie, &onRef, Movie_GetClipAlpha(movie, &ref));
        }
        SHOW_CLIP(&ref)
        Movie_FindClip(movie, i ? "mc_general_plate_no_off" : "mc_general_plate_yes_off", &ref);
        SHOW_CLIP(&ref)
    }
    rect.top = gYesNo->choice * 32;
    rect.bottom = rect.top + 32;
    rect.left = 0;
    rect.right = 128;
    Movie_FindClip(movie, "mc_text_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_general_plate_text_on", &ref);
    Movie_SetClipPos(movie, &ref, gYesNo->choice * 150, 0);
    Movie_SetClipClut(movie, &ref, 1);
    SHOW_CLIP(&ref)
    if (gYesNo->isSmall == 1) {
        YesNo_DrawTitle();
        YesNo_DrawSmallMessage();
    } else {
        YesNo_DrawMessage();
    }
    Movie_Draw(&gYesNo->movie);
    Text_Draw();
}

void YesNo_Move(s32 isClosing) {
    if (isClosing) {
        if (!(gYesNo->flags & YES_NO_CLOSING)) {
            gYesNo->flags |= YES_NO_CLOSING;
            gYesNo->flags &= ~YES_NO_SHOWN;
            Movie_GotoLabel(&gYesNo->movie, "fr_out");
            PLAY_SE(SE_CLOSE);
        }
    } else {
        if (!(gYesNo->flags & YES_NO_SHOWN)) {
            gYesNo->dim->alpha = 0;
            gYesNo->flags = YES_NO_SHOWN;
            gYesNo->choice = gYesNo->firstChoice;
            Movie_SetRate(&gYesNo->movie, 60);
            Movie_Reset(&gYesNo->movie);
            PLAY_SE(SE_OPEN);
        }
    }
}

/* Empty in this version. */
void func_0029C638(void) {
}

s32 YesNo_Control(s32 canGoBack) {
    s32 answer = YES_NO_OPEN;

    if (!Movie_TakesPad(&gYesNo->movie)) {
        return 0;
    }
    if (!gYesNo->isQuestion) {
        return 0;
    }
    if (gPad[gYesNo->pad].repeat & PAD_LEFT) {
        gYesNo->choice--;
        if (gYesNo->choice < 0) {
            gYesNo->choice = CHOICES - 1;
        }
        func_0029C638();
        PLAY_SE(SE_MOVE);
    } else if (gPad[gYesNo->pad].repeat & PAD_RIGHT) {
        gYesNo->choice++;
        if (gYesNo->choice > CHOICES - 1) {
            gYesNo->choice = 0;
        }
        func_0029C638();
        PLAY_SE(SE_MOVE);
    } else if (gPad[gYesNo->pad].pressed & PAD_CROSS) {
        switch (gYesNo->choice) {
            case CHOICE_YES:
                answer = YES_NO_YES;
                gYesNo->flags |= YES_NO_CHOSEN;
                break;
            case CHOICE_NO:
                answer = YES_NO_NO;
                gYesNo->flags |= YES_NO_CHOSEN;
                break;
        }
        PLAY_SE(SE_OK);
    } else if (gPad[gYesNo->pad].pressed & PAD_TRIANGLE) {
        if (canGoBack) {
            PLAY_SE(SE_BACK);
            answer = YES_NO_BACK;
        }
    }
    return answer;
}

void YesNo_SetQuestion(s32 isQuestion) {
    gYesNo->isQuestion = isQuestion;
}

void YesNo_SetPad(s32 pad) {
    gYesNo->pad = pad;
}

void YesNo_SetSmall(s32 isSmall) {
    gYesNo->isSmall = isSmall;
}

void YesNo_SetTexts(u32 *texts) {
    gYesNo->texts = texts;
}

void YesNo_SetMessage(s32 message) {
    gYesNo->message = message;
}

void YesNo_SetTitle(s32 title) {
    gYesNo->title = title;
}

void YesNo_SetChoice(s32 choice) {
    gYesNo->choice = gYesNo->firstChoice = choice;
}

s32 YesNo_IsClosed(void) {
    return (gYesNo->flags & YES_NO_CLOSED) != 0;
}
