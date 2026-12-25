#include "common.h"
#include "menu/guide.h"

/* Seven pages of text to turn ("mc_page_title"); the guide speaks about each. */

#define PAGES 7
#define TEXT_LINES 10 /* on the screen */
#define TEXTURES 12
#define MOVIES 2
#define TEXT_FIRST 0x105
#define LINE_FIRST 5 /* what the guide says about the first page */

/* The moving pictures. */
enum { MOVIE_PAGE, MOVIE_GUIDE };

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *guideTexts;
    u32 *voiceTexts;
    u32 *texts;               /* 0x10 */
    Movie movie[MOVIES];      /* 0x14 */
    ScreenTex *tex[TEXTURES]; /* 0x64 */
    MoviePic *picture[12];    /* 0x94 */
    MoviePic *pictureGuide[6]; /* 0xC4 */
    s32 flags;                /* 0xDC */
    s32 line;                 /* 0xE0: what the guide says */
    s32 page;
    s32 lastPage;
    s32 time;
    s32 eye; /* 0xF0 */
    s32 mouth;
    s32 textLine;
    s32 scroll;     /* follows textLine */
    s32 lineHeight; /* 0x100 */
    s32 textLines;
} TextGuide; /* 0x108 */

/* TextGuide.flags */
#define GUIDE_LEAVE 2
#define GUIDE_SPEAKS 4
#define GUIDE_NEW_TEXT 8 /* shows the chosen page, else the last one */

TextGuide *gTextGuide = NULL;

#define SAY() ScreenVoice_Play(gTextGuide->voiceTexts, GUIDE_VOICE, GUIDE_VOICE_2, 0, gTextGuide->line)

/* Draws a text of which `lines` lines are seen, moved up by `scroll`: the same as CharaGuide_DrawText. */
void TextGuide_DrawText(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, s32 scroll,
                        s32 lines) {
    s32 pos[2];
    s32 space[2] = { 0, 2 };
    s32 clip[4];
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &pos[0], &pos[1]);
    alpha = Movie_GetClipAlpha(movie, ref);
    pos[0] += dx;
    pos[1] += dy;
    clip[0] = pos[0] - space[0];
    clip[1] = pos[1] - space[1];
    clip[2] = 512;
    clip[3] = Text_GetLineHeight() * lines + space[1] * (lines - 1) + pos[1];
    clip[1] += 2;
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetSpace(space[0], space[1]);
    Text_SetClip(clip[0], clip[1], clip[2], clip[3]);
    Text_SetColorRgba(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020);
    Text_PrintAt(pos[0], pos[1] - scroll, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

#define PART(n) ARCHIVE_PART(gTextGuide->archive, n)
#define TEX(i, clut) TEX_PICTURE(gTextGuide->tex[i], clut)

#define COUNT_TEXT_LINES()                                                                                   \
    gTextGuide->textLines = Text_CountLines(ARCHIVE_PART(gTextGuide->texts, gTextGuide->page + TEXT_FIRST)); \
    gTextGuide->textLine = 0;                                                                                \
    gTextGuide->scroll = 0

void TextGuide_Init(s32 part) {
    Movie *movie;
    s32 i;

    gTextGuide = Mem_Alloc(sizeof(TextGuide));
    memset(gTextGuide, 0, sizeof(TextGuide));
    gTextGuide->file = ARCHIVE_PART(gGuideFile, part);
    gTextGuide->archive = func_002B24C8(gTextGuide->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 3, 4, 5, 7, 8, 10, 11, 12, 13, 14, 2, 17 };
        u32 *tex = PART(parts[i]);

        TexFile_Fix(&gTextGuide->tex[i], tex, tex);
    }
    gTextGuide->picture[1] = TEX(1, 0);
    gTextGuide->picture[0] = TEX(1, 1);
    gTextGuide->picture[2] = TEX(11, 0);
    gTextGuide->picture[3] = TEX(2, 0);
    gTextGuide->picture[5] = TEX(4, 0);
    gTextGuide->picture[6] = TEX(3, 0);
    gTextGuide->picture[7] = TEX(3, 1);
    gTextGuide->picture[8] = TEX(5, 0);
    gTextGuide->picture[9] = TEX(6, 0);
    gTextGuide->picture[11] = TEX(0, 0);
    gTextGuide->picture[10] = TEX(0, 1);
    gTextGuide->pictureGuide[0] = TEX(10, 0);
    gTextGuide->pictureGuide[1] = TEX(9, 1);
    gTextGuide->pictureGuide[2] = TEX(9, 0);
    gTextGuide->pictureGuide[3] = TEX(8, 0);
    gTextGuide->pictureGuide[4] = TEX(8, 0);
    gTextGuide->pictureGuide[5] = TEX(8, 0);
    movie = &gTextGuide->movie[MOVIE_PAGE];
    Movie_Open(movie, (u8 *)PART(1), gTextGuide->picture);
    Movie_SetRate(movie, 60);
    Movie_Open(&gTextGuide->movie[MOVIE_GUIDE], (u8 *)PART(6), gTextGuide->pictureGuide);
    gTextGuide->voiceTexts = PART(16);
    gTextGuide->guideTexts = PART(15);
    gTextGuide->texts = PART(9);
    gTextGuide->lineHeight = Text_GetLineHeight() + 2;
    COUNT_TEXT_LINES();
}

void TextGuide_Term(void) {
    s32 i;

    for (i = 0; i < MOVIES; i++) {
        Movie_Close(&gTextGuide->movie[i]);
    }
    Mem_Free(gTextGuide->archive);
    Mem_Free(gTextGuide);
}

void TextGuide_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;

    Picture_Draw((PictureTex *)gTextGuide->tex[7], 0, 0x80);
    movie = &gTextGuide->movie[MOVIE_PAGE];
    Movie_FindClip(movie, "mc_yazirusi_t_z", &ref);
    if (gTextGuide->textLine <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    rect.left = 32;
    rect.top = 0;
    rect.right = 64;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_yazirusi_l_z", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gTextGuide->textLine >= gTextGuide->textLines - TEXT_LINES) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    Movie_FindClip(movie, "mc_page_title", &ref);
    if (Movie_GetClipAlpha(movie, &ref) < 0.01f) {
        gTextGuide->flags |= GUIDE_NEW_TEXT;
        COUNT_TEXT_LINES();
    }
    if (gTextGuide->flags & GUIDE_NEW_TEXT) {
        rect.left = gTextGuide->page % 2 * 256;
        rect.top = gTextGuide->page / 2 * 32;
    } else {
        rect.left = gTextGuide->lastPage % 2 * 256;
        rect.top = gTextGuide->lastPage / 2 * 32;
    }
    rect.right = rect.left + 256;
    rect.bottom = rect.top + 32;
    Movie_SetClipRect(movie, &ref, &rect);
    if (gTextGuide->flags & GUIDE_NEW_TEXT) {
        rect.left = gTextGuide->page % 4 * 32;
        rect.top = gTextGuide->page / 4 * 32;
    } else {
        rect.left = gTextGuide->lastPage % 4 * 32;
        rect.top = gTextGuide->lastPage / 4 * 32;
    }
    rect.right = rect.left + 32;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_page_namber", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_main_dummy", &ref);
    if (gTextGuide->flags & GUIDE_NEW_TEXT) {
        TextGuide_DrawText(movie, &ref, 0, -2, gTextGuide->texts, gTextGuide->page + TEXT_FIRST, 0,
                           gTextGuide->scroll, TEXT_LINES);
    } else {
        TextGuide_DrawText(movie, &ref, 0, -2, gTextGuide->texts, gTextGuide->lastPage + TEXT_FIRST, 0,
                           gTextGuide->scroll, TEXT_LINES);
    }
    Movie_Draw(movie);
    Text_Draw();
    movie = &gTextGuide->movie[MOVIE_GUIDE];
    Movie_FindClip(movie, "mcGuideEye", &ref);
    ScreenEye_Update(movie, &ref, &gTextGuide->eye, 1);
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gTextGuide->mouth, 3);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gTextGuide->guideTexts, gTextGuide->line, 1);
    Movie_Draw(movie);
    Text_Draw();
}

void TextGuide_Say(void) {
    SAY();
}

void TextGuide_Step(void) {
    s32 i;

    if (gTextGuide->textLine * gTextGuide->lineHeight < gTextGuide->scroll) {
        gTextGuide->scroll -= (s32)((f32)gTextGuide->lineHeight * 0.2f);
        if (gTextGuide->scroll < gTextGuide->textLine * gTextGuide->lineHeight) {
            gTextGuide->scroll = gTextGuide->textLine * gTextGuide->lineHeight;
        }
    } else if (gTextGuide->scroll < gTextGuide->textLine * gTextGuide->lineHeight) {
        gTextGuide->scroll += (s32)((f32)gTextGuide->lineHeight * 0.2f);
        if (gTextGuide->textLine * gTextGuide->lineHeight < gTextGuide->scroll) {
            gTextGuide->scroll = gTextGuide->textLine * gTextGuide->lineHeight;
        }
    }
    for (i = 0; i < MOVIES; i++) {
        Movie_Step(&gTextGuide->movie[i]);
    }
}

void TextGuide_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gTextGuide->movie[MOVIE_PAGE])) {
        return;
    }
    if (gTextGuide->flags & GUIDE_SPEAKS) {
        if ((gPad[0].pressed & (PAD_TRIANGLE | PAD_CROSS | PAD_SQUARE)) || Voice_GetStat() == VOICE_IS_OVER) {
            Movie_GotoLabel(&gTextGuide->movie[MOVIE_GUIDE], "fr_out");
            ScreenVoice_Stop();
            PLAY_SE(SE_BACK);
            gTextGuide->flags &= ~GUIDE_SPEAKS;
        }
    } else if (gPad[0].repeat & (PAD_L1 | PAD_R1)) {
        if (gPad[0].repeat & PAD_L1) {
            gTextGuide->lastPage = gTextGuide->page;
            if (--gTextGuide->page < 0) {
                gTextGuide->page = PAGES - 1;
            }
            Movie_GotoLabel(&gTextGuide->movie[MOVIE_PAGE], "fr_page_down");
            gTextGuide->flags &= ~GUIDE_NEW_TEXT;
        } else if (gPad[0].repeat & PAD_R1) {
            gTextGuide->lastPage = gTextGuide->page;
            if (++gTextGuide->page >= PAGES) {
                gTextGuide->page = 0;
            }
            Movie_GotoLabel(&gTextGuide->movie[MOVIE_PAGE], "fr_page_up");
            gTextGuide->flags &= ~GUIDE_NEW_TEXT;
        }
        Sound_Play(2, 0, 0x40, 0x40, 1);
    } else if (gPad[0].now & (PAD_UP | PAD_DOWN)) {
        if (gTextGuide->textLines <= TEXT_LINES) {
            return;
        }
        if (((f32)gTextGuide->textLine - 0.5f) * (f32)gTextGuide->lineHeight <= (f32)gTextGuide->scroll &&
            (f32)gTextGuide->scroll <= ((f32)gTextGuide->textLine + 0.5f) * (f32)gTextGuide->lineHeight) {
            if (gPad[0].now & PAD_UP) {
                gTextGuide->textLine--;
                if (gTextGuide->textLine < 0) {
                    gTextGuide->textLine = 0;
                } else {
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].now & PAD_DOWN) {
                gTextGuide->textLine++;
                if (gTextGuide->textLine > gTextGuide->textLines - TEXT_LINES) {
                    gTextGuide->textLine = gTextGuide->textLines - TEXT_LINES;
                } else {
                    PLAY_SE(SE_MOVE);
                }
            }
        }
    } else if (gPad[0].pressed & PAD_SQUARE) {
        gTextGuide->line = gTextGuide->page + LINE_FIRST;
        TextGuide_Say();
        Movie_Reset(&gTextGuide->movie[MOVIE_GUIDE]);
        Movie_SetRate(&gTextGuide->movie[MOVIE_GUIDE], 60);
        gTextGuide->flags |= GUIDE_SPEAKS;
        Sound_Play(2, 1, 0x40, 0x40, 1);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        gTextGuide->flags |= GUIDE_LEAVE;
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

s32 TextGuide_Run(s32 part) {
    s32 isOn = 1;

    TextGuide_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        TextGuide_Step();
        TextGuide_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gTextGuide->flags & GUIDE_LEAVE) {
            if (gTextGuide->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            TextGuide_Control(&isOn);
        }
    }
    TextGuide_Term();
    VifList_Reset();
    return isOn;
}
