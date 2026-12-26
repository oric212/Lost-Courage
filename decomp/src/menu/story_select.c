#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "gfx/text.h"
#include "menu/guide.h"
#include "menu/menu_files.h"
#include "screen/screen_line.h"
#include "screen/screen_list.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/vif_list.h"

/* The choice of a story, one of its chapters and the difficulty, with a guide who speaks to the player. */

#define STORIES 25
#define STORY_NO_CHAPTERS 23 /* never in the list */
#define ROWS 5
#define CHAPTERS 200
#define ROW_HEIGHT 48
#define LEVELS 3
#define FACES 4
#define IDLE_MAX 600 /* frames until the guide says something */

typedef struct {
    void *file;
    u32 *archive;
    void *mapFile;
    u32 *mapTex;
    u32 *lines; /* 0x10: what the guide says */
    u32 *voices;
    u32 *names;
    Movie movie[2];         /* 0x1C: behind, in front */
    PictureTex *back;        /* 0x6C */
    ScreenTex *face[FACES]; /* 0x70 */
    MoviePic *picture[43];  /* 0x80 */
    MoviePic *backPicture[2]; /* 0x12C */
    s32 flags;                /* 0x134 */
    s32 unk138;
    s32 line; /* 0x13C */
    s32 mapStep;
    f32 mapAlpha;            /* 0x144 */
    s32 story[STORIES];      /* 0x148: those in the list */
    s32 cursor;              /* 0x1AC */
    s32 num;
    s32 prev; /* 0x1B4: the entry before the cursor */
    s32 chapter[STORIES];    /* 0x1B8: by story */
    s32 chapterNum[STORIES]; /* 0x21C */
    s32 chapterTop[STORIES]; /* 0x280 */
    s32 nameFirst;           /* 0x2E4 */
    s32 level;
    s32 rate; /* 0x2EC: how many of the chapters are won, in percent */
    s32 mode; /* 0x2F0 */
    s32 idle;
    s32 wait;
    s32 isBegun;
    s32 talk; /* 0x300: a step of StorySelect_Talk; 0: silent, the player chooses */
    s32 eye[FACES];
    s32 mouth[FACES];
    s32 faceIdx; /* 0x324 */
    MovieRect *font;
} StorySelect; /* 0x32C */

typedef struct {
    s32 x;
    s32 y;
} StoryPos;

/* StorySelect.flags */
#define SELECT_FLAG_1 1
#define SELECT_LEAVE 2
#define SELECT_RELOAD 4
#define SELECT_MAP_READY 8
#define SELECT_CHAPTER 0x10 /* a chapter is chosen */
#define SELECT_NO_BUTTON 0x20
#define SELECT_ALL_DONE 0x40 /* every chapter is won, for the first time */

/* StorySelect.mode */
#define MODE_STORY 0
#define MODE_CHAPTER 1
#define MODE_LEVEL 2

/* gSaveData->unk8 */
#define SAVE_ALL_DONE 2
#define SAVE_FLAG_4 4

#define GAME_FLAG_100 0x100

#define VOICE_IS_OVER 5
#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

StorySelect *gStorySelect = NULL;

#define CUR_STORY (gStorySelect->story[gStorySelect->cursor])
#define PLAY_LINE() ScreenVoice_Play(gStorySelect->voices, 0x33FA, 0x3813, 0, gStorySelect->line)

s32 StoryList_GetChapterNum(u32 idx); /* number of the story's chapters, plus 1 */
s32 StoryList_GetFirstChapter(u32 idx); /* where they begin in gSaveData->cleared */
s64 func_00339410(void);
s32 sprintf(char *buf, const char *format, ...);
void Sound_Update(void);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e);
s32 Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);

/* ScreenText_DrawColor, but a text of one line stands ten lower. */
void StorySelect_DrawName(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, u32 color,
                          u32 shadow) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, ref);
    if (Text_CountLines(ARCHIVE_PART(archive, idx)) == 1) {
        y += 10;
    }
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetColorRgba(color >> 24, color >> 16, color >> 8, (s32)((color & 0xFF) * alpha));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor((shadow >> 24) | (((shadow >> 16) & 0xFF) << 8) | (((shadow >> 8) & 0xFF) << 16) |
                      ((s32)((shadow & 0xFF) * alpha) << 24));
    Text_PrintAt(x + dx + 6, y + dy, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

#define NAME_FIRST(story, first)          \
    case story:                           \
        gStorySelect->nameFirst = first;  \
        break

void StorySelect_SetNameFirst(s32 story) {
    switch (story) {
        NAME_FIRST(0, 0x1);
        NAME_FIRST(1, 0x12);
        NAME_FIRST(2, 0x15);
        NAME_FIRST(3, 0x18);
        NAME_FIRST(4, 0x1B);
        NAME_FIRST(5, 0x2F);
        NAME_FIRST(6, 0x32);
        NAME_FIRST(7, 0x37);
        NAME_FIRST(8, 0x3E);
        NAME_FIRST(9, 0x41);
        NAME_FIRST(10, 0x59);
        NAME_FIRST(11, 0x5E);
        NAME_FIRST(12, 0x65);
        NAME_FIRST(13, 0x68);
        NAME_FIRST(14, 0x70);
        NAME_FIRST(15, 0x85);
        NAME_FIRST(16, 0x8B);
        NAME_FIRST(17, 0x96);
        NAME_FIRST(18, 0x9D);
        NAME_FIRST(19, 0xA2);
        NAME_FIRST(20, 0xA8);
        NAME_FIRST(21, 0xAE);
        NAME_FIRST(22, 0xB7);
        NAME_FIRST(23, 0xC0);
        NAME_FIRST(24, 0xC7);
    }
}

void StorySelect_SetFace(s32 face) {
    s32 first = 0;
    s32 i;

    for (i = 0; i < 3; i++) {
        gStorySelect->picture[i + 1] = NULL;
        gStorySelect->picture[i + 5] = NULL;
        gStorySelect->picture[i + 8] = NULL;
        gStorySelect->picture[i + 11] = NULL;
    }
    switch (face) {
        case 0:
            first = 1;
            break;
        case 1:
            first = 5;
            break;
        case 2:
            first = 8;
            break;
        case 3:
            first = 11;
            break;
    }
    for (i = 0; i < 3; i++) {
        gStorySelect->picture[first + i] = TEX_PICTURE(gStorySelect->face[face], 0);
    }
}

void StorySelect_LoadMap(void) {
    ScreenTex *tex;

    switch (gStorySelect->mapStep) {
        case 5:
            gStorySelect->mapStep = 6;
            break;
        case 6:
            if (gStorySelect->flags & SELECT_RELOAD) {
                gStorySelect->flags ^= SELECT_RELOAD;
            }
            gStorySelect->mapStep = 1;
            break;
        case 1:
            File_QueueAdd(CUR_STORY + 0x671, gStorySelect->mapFile, 1);
            File_QueueStep(1);
            gStorySelect->mapStep = 2;
            break;
        case 2:
            if (File_QueueStep(0)) {
                gStorySelect->mapStep = 3;
            }
            break;
        case 3:
            func_002B24C8(gStorySelect->mapFile, gStorySelect->mapTex, 0);
            tex = (ScreenTex *)gStorySelect->mapTex;
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            gStorySelect->picture[31] = TEX_PICTURE(tex, 0);
            gStorySelect->flags |= SELECT_MAP_READY;
            gStorySelect->mapStep = 4;
            break;
        case 4:
            if (gStorySelect->flags & SELECT_RELOAD) {
                gStorySelect->mapStep = 6;
            }
            break;
    }
}

void StorySelect_ReloadMap(void) {
    if (gStorySelect->flags & SELECT_MAP_READY) {
        gStorySelect->flags ^= SELECT_MAP_READY;
    } else {
        gStorySelect->mapStep = 5;
    }
    gStorySelect->flags |= SELECT_RELOAD;
}

#define OPEN_TEX(part)                                               \
    tex = (ScreenTex *)ARCHIVE_PART(gStorySelect->archive, part);    \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void StorySelect_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;
    s32 j;
    s32 first;
    s32 end;
    s32 num;

    gStorySelect = Mem_Alloc(sizeof(StorySelect));
    memset(gStorySelect, 0, sizeof(StorySelect));
    gStorySelect->file = ARCHIVE_PART(gStoryFile, part);
    gStorySelect->archive = func_002B24C8(gStorySelect->file, NULL, 0);
    srand((s32)func_00339410());
    OPEN_TEX(5);
    gStorySelect->back = (PictureTex *)tex;
    OPEN_TEX(31);
    gStorySelect->picture[14] = TEX_PICTURE(tex, 0);
    OPEN_TEX(24);
    gStorySelect->picture[4] = TEX_PICTURE(tex, 0);
    gStorySelect->picture[0] = TEX_PICTURE(tex, 1);
    OPEN_TEX(25);
    ScreenLine_Init(ARCHIVE_PART(gStorySelect->archive, 32), TEX_PICTURE(tex, 0));
    gStorySelect->picture[19] = TEX_PICTURE(tex, 1);
    OPEN_TEX(12);
    gStorySelect->face[0] = tex;
    OPEN_TEX(13);
    gStorySelect->face[1] = tex;
    OPEN_TEX(14);
    gStorySelect->face[2] = tex;
    OPEN_TEX(15);
    gStorySelect->face[3] = tex;
    OPEN_TEX(22);
    gStorySelect->picture[15] = TEX_PICTURE(tex, 0);
    gStorySelect->picture[20] = TEX_PICTURE(tex, 1);
    gStorySelect->picture[21] = TEX_PICTURE(tex, 2);
    gStorySelect->picture[16] = TEX_PICTURE(tex, 3);
    OPEN_TEX(19);
    gStorySelect->picture[17] = TEX_PICTURE(tex, 0);
    OPEN_TEX(8);
    gStorySelect->picture[18] = TEX_PICTURE(tex, 0);
    gStorySelect->picture[24] = TEX_PICTURE(tex, 1);
    OPEN_TEX(20);
    gStorySelect->picture[22] = TEX_PICTURE(tex, 0);
    OPEN_TEX(21);
    gStorySelect->picture[23] = TEX_PICTURE(tex, 0);
    OPEN_TEX(4);
    gStorySelect->picture[25] = TEX_PICTURE(tex, 0);
    OPEN_TEX(2);
    gStorySelect->picture[26] = TEX_PICTURE(tex, 0);
    OPEN_TEX(11);
    gStorySelect->picture[27] = TEX_PICTURE(tex, 0);
    gStorySelect->picture[32] = TEX_PICTURE(tex, 1);
    OPEN_TEX(9);
    gStorySelect->picture[33] = TEX_PICTURE(tex, 0);
    OPEN_TEX(29);
    gStorySelect->picture[30] = TEX_PICTURE(tex, 0);
    OPEN_TEX(10);
    gStorySelect->picture[38] = TEX_PICTURE(tex, 0);
    OPEN_TEX(23);
    gStorySelect->picture[36] = TEX_PICTURE(tex, 0);
    OPEN_TEX(30);
    gStorySelect->picture[37] = TEX_PICTURE(tex, 0);
    OPEN_TEX(18);
    gStorySelect->picture[39] = TEX_PICTURE(tex, 0);
    OPEN_TEX(17);
    gStorySelect->picture[40] = TEX_PICTURE(tex, 0);
    OPEN_TEX(16);
    gStorySelect->picture[41] = TEX_PICTURE(tex, 0);
    gStorySelect->picture[42] = TEX_PICTURE(tex, 1);
    movie = &gStorySelect->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gStorySelect->archive, 1), gStorySelect->picture);
    Movie_SetRate(movie, 60);
    OPEN_TEX(6);
    gStorySelect->backPicture[1] = TEX_PICTURE(tex, 0);
    gStorySelect->backPicture[0] = TEX_PICTURE(tex, 1);
    movie = &gStorySelect->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gStorySelect->archive, 7), gStorySelect->backPicture);
    Movie_SetRate(movie, 60);
    gStorySelect->voices = ARCHIVE_PART(gStorySelect->archive, 27);
    gStorySelect->lines = ARCHIVE_PART(gStorySelect->archive, 26);
    gStorySelect->names = ARCHIVE_PART(gStorySelect->archive, 28);
    gStorySelect->font = (MovieRect *)ARCHIVE_PART(gStorySelect->archive, 3);
    gStorySelect->mapFile = Mem_Alloc(0xB800);
    gStorySelect->mapTex = Mem_Alloc(0x20560);
    for (i = 0; i < STORIES; i++) {
        if (i != STORY_NO_CHAPTERS && gSaveData->unk24C0[34 + i].unk2) {
            gStorySelect->story[gStorySelect->num++] = i;
        }
    }
    for (i = 0; i < gStorySelect->num; i++) {
        if (gStorySelect->story[i] == gGameWork->unk2C.story) {
            gStorySelect->cursor = i;
            break;
        }
    }
    gStorySelect->prev = gStorySelect->cursor - 1;
    if (gStorySelect->prev < 0) {
        gStorySelect->prev = gStorySelect->prev + gStorySelect->num;
    }
    first = 0;
    for (i = 0; i < STORIES; i++) {
        if (i != STORY_NO_CHAPTERS) {
            gStorySelect->chapterNum[i] = 1;
            for (j = 0; j < StoryList_GetChapterNum(i) - 1; j++) {
                if (gSaveData->cleared[first + j]) {
                    gStorySelect->chapterNum[i]++;
                }
            }
            first += StoryList_GetChapterNum(i);
        }
    }
    gStorySelect->chapter[CUR_STORY] = gGameWork->unk2C.chapter;
    if (gStorySelect->chapter[CUR_STORY] >= gStorySelect->chapterNum[CUR_STORY]) {
        gStorySelect->chapter[CUR_STORY] = 0;
        gStorySelect->chapterTop[CUR_STORY] = 0;
    } else {
        gStorySelect->chapterTop[CUR_STORY] = gStorySelect->chapter[CUR_STORY];
        end = gStorySelect->chapterTop[CUR_STORY] + ROWS;
        while (end > gStorySelect->chapterNum[CUR_STORY]) {
            gStorySelect->chapterTop[CUR_STORY]--;
            end--;
            if (gStorySelect->chapterTop[CUR_STORY] <= 0) {
                gStorySelect->chapterTop[CUR_STORY] = 0;
                break;
            }
        }
    }
    num = 0;
    for (i = 0; i < CHAPTERS; i++) {
        if (gSaveData->cleared[i]) {
            num++;
        }
    }
    gStorySelect->rate = (f32)num / CHAPTERS * 100.0f;
    if (num != 0 && gStorySelect->rate == 0) {
        gStorySelect->rate = 1;
    }
    if (gStorySelect->rate == 100 && !(gSaveData->unk8 & SAVE_ALL_DONE)) {
        gStorySelect->flags |= SELECT_ALL_DONE;
        gSaveData->unk8 |= SAVE_ALL_DONE;
    }
    gStorySelect->level = 1;
    gStorySelect->flags |= SELECT_NO_BUTTON;
}

void StorySelect_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < 2; i++) {
        Movie_Close(&gStorySelect->movie[i]);
    }
    Mem_Free(gStorySelect->mapFile);
    Mem_Free(gStorySelect->mapTex);
    Mem_Free(gStorySelect->archive);
    Mem_Free(gStorySelect);
}

#ifdef BT2_PC
#define ARROW_UP_CLIP (gStorySelect->cursor != 0 ? MOVIE_CLIP_SHOW : MOVIE_CLIP_HIDE)
#define ARROW_DOWN_CLIP (gStorySelect->cursor != gStorySelect->num - 1 ? MOVIE_CLIP_SHOW : MOVIE_CLIP_HIDE)
#else
#define ARROW_UP_CLIP MOVIE_CLIP_SHOW
#define ARROW_DOWN_CLIP MOVIE_CLIP_SHOW
#endif

void StorySelect_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char eyeName[32];
    char digitName[32];
    MovieRef digitRef[3];
    u8 digit[4];
    Movie *movie;
    s32 i;

    Picture_Draw(gStorySelect->back, 0, 0x80);
    movie = &gStorySelect->movie[1];
    StorySelect_SetFace(gStorySelect->faceIdx);
    for (i = 0; i < FACES; i++) {
        if (i == gStorySelect->faceIdx) {
            sprintf(eyeName, "mc_guide_eye_v%d", i);
            Movie_FindClip(movie, eyeName, &ref);
            ScreenEye_Update(movie, &ref, &gStorySelect->eye[i], 1);
            sprintf(eyeName, "mc_guide_mouth_v%d", i);
            Movie_FindClip(movie, eyeName, &ref);
            ScreenMouth_Update(movie, &ref, &gStorySelect->mouth[i], 3);
        }
    }
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gStorySelect->lines, gStorySelect->line, 0);
    Movie_FindClip(movie, "mc_da_4_textwindow", &ref);
    ScreenText_Draw(movie, &ref, 0x10, 0x24, gStorySelect->names, CUR_STORY + 0x16A, 0);
    Movie_FindClip(movie, "mc_button_icon2", &ref);
    if (gStorySelect->flags & SELECT_NO_BUTTON) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        rect.left = 0;
        rect.top = 0x20;
        rect.bottom = 0x40;
        rect.right = 0x100;
        Movie_SetClipRect(movie, &ref, &rect);
    }
    if (gStorySelect->flags & SELECT_MAP_READY) {
        gStorySelect->mapAlpha += 0.075f;
        if (gStorySelect->mapAlpha >= 1.0f) {
            gStorySelect->mapAlpha = 1.0f;
        }
    } else {
        gStorySelect->mapAlpha = 0.0f;
    }
    Movie_FindClip(movie, "mc_guide_fullbody_right", &ref);
    Movie_SetClipAlpha(movie, &ref, gStorySelect->mapAlpha);
    for (i = 0; i < 3; i++) {
        sprintf(digitName, "mc_achievementrate_number_%d", 2 - i);
        Movie_FindClip(movie, digitName, &digitRef[i]);
    }
    Digits_SetZeros(digit, gStorySelect->rate, 3, 1);
    Digits_Draw(movie, digitRef, 0, 0, gStorySelect->font, digit);
    rect.top = 0x20;
    rect.right = 0x20;
    rect.left = 0;
    rect.bottom = 0x40;
    Movie_FindClip(movie, "mc_da2_yazirusi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gStorySelect->flags & SELECT_CHAPTER) {
        Movie_FindClip(movie, "mc_da2_yazirusi_t", &ref);
        Movie_ChangeClip(movie, &ref, gStorySelect->chapter[CUR_STORY] != 0 ? MOVIE_CLIP_SHOW : MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_da2_yazirusi_l", &ref);
        Movie_ChangeClip(movie, &ref,
                         gStorySelect->chapter[CUR_STORY] != gStorySelect->chapterNum[CUR_STORY] - 1 ? MOVIE_CLIP_SHOW
                                                                                                     : MOVIE_CLIP_HIDE);
    } else {
        Movie_FindClip(movie, "mc_da2_yazirusi_t", &ref);
        Movie_ChangeClip(movie, &ref, ARROW_UP_CLIP);
        Movie_FindClip(movie, "mc_da2_yazirusi_l", &ref);
        Movie_ChangeClip(movie, &ref, ARROW_DOWN_CLIP);
    }
    {
        char storyName[3][32] = { "mc_da_2_text_off_t", "mc_da_2_text_on", "mc_da_2_text_off_l" };
        char name[32];
        StoryPos pos;
        StoryPos levelPos;

        for (i = 0; i < 3; i++) {
            Movie_FindClip(movie, storyName[i], &ref);
            if (gStorySelect->num == 1 && (i == 0 || i == 2)) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
#ifdef BT2_PC
            } else if ((i == 0 && gStorySelect->cursor == 0) ||
                       (i == 2 && gStorySelect->cursor == gStorySelect->num - 1)) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE); /* the list has ends */
#endif
            } else {
                s32 story = gStorySelect->story[(gStorySelect->prev + i) % gStorySelect->num];

                rect.top = story / 2 % 4 * 64;
                rect.left = story % 2 * 256;
                rect.right = rect.left + 256;
                rect.bottom = rect.top + 64;
#ifdef BT2_PC
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
#endif
                Movie_SetClipClut(movie, &ref, story / 2 / 4);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
    for (i = 0; i < ROWS; i++) {
        if (gStorySelect->chapterTop[CUR_STORY] + i < gStorySelect->chapterNum[CUR_STORY]) {
            s32 mark;

            sprintf(name, "mc_da4_cleamark_%d", i);
            Movie_FindClip(movie, name, &ref);
            mark = gSaveData->cleared[StoryList_GetFirstChapter(CUR_STORY) + gStorySelect->chapterTop[CUR_STORY] + i];
            if (mark) {
                rect.top = (mark - 1) / 2 * 32;
                rect.left = (mark - 1) % 2 * 32;
                rect.right = rect.left + 32;
                rect.bottom = rect.top + 32;
                Movie_SetClipRect(movie, &ref, &rect);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
            if (gStorySelect->flags & SELECT_CHAPTER) {
                if (gStorySelect->chapterTop[CUR_STORY] + i == gStorySelect->chapter[CUR_STORY]) {
                    Movie_FindClip(movie, "mc_da3_on_plate", &ref);
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    Movie_SetClipPos(movie, &ref, 0, i * ROW_HEIGHT);
                    Movie_GetClipPos(movie, &ref, &pos.x, &pos.y);
                    Movie_FindClip(movie, "mc_send", &ref);
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    Movie_SetClipPos(movie, &ref, 0, i * ROW_HEIGHT);
                    Movie_FindClip(movie, "mc_dummy_number_on", &ref);
                    ScreenText_DrawColor(movie, &ref, pos.x, pos.y, gStorySelect->names,
                                         gStorySelect->chapter[CUR_STORY] + 0xD0, 0, 0xF0FFFF80, 0x40);
                    Movie_FindClip(movie, "mc_da4_dummy_text_on", &ref);
                    StorySelect_DrawName(movie, &ref, pos.x + 6, pos.y, gStorySelect->names,
                                         gStorySelect->nameFirst + gStorySelect->chapter[CUR_STORY], 0, 0xFEE33280,
                                         0x40);
                    continue;
                }
            } else {
                Movie_FindClip(movie, "mc_da3_on_plate", &ref);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                Movie_FindClip(movie, "mc_send", &ref);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
            sprintf(name, "mc_da3_dummy_number_%d", i);
            Movie_FindClip(movie, name, &ref);
            ScreenText_DrawColor(movie, &ref, 0, 0, gStorySelect->names,
                                 gStorySelect->chapterTop[CUR_STORY] + i + 0xD0, 0, 0x04C3C580, 0x02396440);
            sprintf(name, "mc_da3_dummytext_%d", i);
            Movie_FindClip(movie, name, &ref);
            StorySelect_DrawName(movie, &ref, 6, 0, gStorySelect->names,
                                 gStorySelect->nameFirst + gStorySelect->chapterTop[CUR_STORY] + i, 0, 0xC8EAFD80,
                                 0x40);
        } else {
            sprintf(name, "mc_da4_cleamark_%d", i);
            Movie_FindClip(movie, name, &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    {
    s32 mark;

    Movie_FindClip(movie, "mc_da_5_lv_csr", &ref);
    Movie_SetClipPos(movie, &ref, gStorySelect->level * 56, 0);
    rect.bottom = 64;
    rect.top = 0;
    rect.left = gStorySelect->level * 64;
    rect.right = rect.left + 64;
    Movie_FindClip(movie, "mc_da_5_lv_number", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_da5_csenario_plate", &ref);
        Movie_GetClipPos(movie, &ref, &levelPos.x, &levelPos.y);
        Movie_FindClip(movie, "mc_da5_dummy_number_on", &ref);
        ScreenText_DrawColor(movie, &ref, levelPos.x, levelPos.y, gStorySelect->names, gStorySelect->chapter[CUR_STORY] + 0xD0, 0,
                             0xF0FFFF80, 0x40);
        Movie_FindClip(movie, "mc_da_5_dummy", &ref);
        StorySelect_DrawName(movie, &ref, levelPos.x + 6, levelPos.y, gStorySelect->names,
                             gStorySelect->nameFirst + gStorySelect->chapter[CUR_STORY], 0, 0xFEE33280, 0x40);
        mark = gSaveData->cleared[StoryList_GetFirstChapter(CUR_STORY) + gStorySelect->chapter[CUR_STORY]];
        Movie_FindClip(movie, "mc_da5_cleamark", &ref);
        if (mark) {
            rect.top = (mark - 1) / 2 * 32;
            rect.left = (mark - 1) % 2 * 32;
            rect.right = rect.left + 32;
            rect.bottom = rect.top + 32;
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    }
    for (i = 0; i < 2; i++) {
        Movie_Draw(&gStorySelect->movie[i]);
    }
    ScreenLine_Step();
}

void StorySelect_SetPrev(void) {
    gStorySelect->prev = gStorySelect->cursor - 1;
    if (gStorySelect->prev < 0) {
        gStorySelect->prev = gStorySelect->prev + gStorySelect->num;
    }
}

/* What the guide says: from 1 at the start, 51 before the chapters, 101 before the difficulty, 151 at the end. */
void StorySelect_Talk(void) {
    if (gStorySelect->talk == 0) {
        return;
    }
    switch (gStorySelect->talk) {
        case 1:
            gStorySelect->flags |= SELECT_NO_BUTTON;
            gStorySelect->line = 0;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 0;
            PLAY_LINE();
            break;
        case 2:
        case 4:
        case 6:
        case 8:
        case 10:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gStorySelect->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->talk++;
                PLAY_SE(SE_OK);
            }
            break;
        case 3:
            gStorySelect->line++;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 0;
            PLAY_LINE();
            break;
        case 5:
        case 7:
            gStorySelect->line++;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 1;
            PLAY_LINE();
            break;
        case 9:
            gStorySelect->line++;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 2;
            PLAY_LINE();
            break;
        case 11:
            gStorySelect->talk++;
            Movie_GotoLabel(&gStorySelect->movie[1], "fr_da_2");
            ScreenLine_Close();
            break;
        case 12:
            if (Movie_GetFlags(&gStorySelect->movie[1]) & MOVIE_END) {
                gStorySelect->talk = 0;
                if (gStorySelect->flags & SELECT_ALL_DONE) {
                    gStorySelect->talk = 201;
                } else if (gSaveData->unk8 & SAVE_FLAG_4) {
                    gStorySelect->flags &= ~SELECT_NO_BUTTON;
                    gStorySelect->line = 33;
                    gStorySelect->faceIdx = 1;
                    PLAY_LINE();
                    gSaveData->unk8 &= ~SAVE_FLAG_4;
                } else {
                    gStorySelect->flags &= ~SELECT_NO_BUTTON;
                    gStorySelect->line = 10;
                    gStorySelect->faceIdx = 2;
                    PLAY_LINE();
                }
            }
            break;
        case 51:
            gStorySelect->line = 15;
            gStorySelect->faceIdx = 2;
            PLAY_LINE();
            gStorySelect->talk++;
            gStorySelect->flags |= SELECT_NO_BUTTON;
        case 52:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                if (gGameWork->flags & GAME_FLAG_100) {
                    gStorySelect->talk = 67;
                } else {
                    gGameWork->flags |= GAME_FLAG_100;
                    gStorySelect->talk++;
                }
            } else if (gPad[0].pressed & PAD_CROSS) {
                if (gGameWork->flags & GAME_FLAG_100) {
                    gStorySelect->talk = 67;
                } else {
                    gGameWork->flags |= GAME_FLAG_100;
                    gStorySelect->talk++;
                }
                PLAY_SE(SE_OK);
            }
            break;
        case 53:
            gStorySelect->line = 16;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 1;
            PLAY_LINE();
            break;
        case 54:
        case 56:
        case 58:
        case 60:
        case 62:
        case 64:
        case 66:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gStorySelect->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->talk++;
                PLAY_SE(SE_OK);
            }
            break;
        case 68:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gStorySelect->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->talk++;
                PLAY_SE(SE_OK);
                gStorySelect->line = -1;
                ScreenVoice_Stop();
            }
            break;
        case 55:
        case 57:
        case 59:
        case 61:
            gStorySelect->line++;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 1;
            PLAY_LINE();
            break;
        case 63:
            gStorySelect->line++;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 2;
            PLAY_LINE();
            break;
        case 65:
            gStorySelect->line++;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 3;
            PLAY_LINE();
            break;
        case 67:
            gStorySelect->line = 23;
            gStorySelect->talk++;
            gStorySelect->faceIdx = 1;
            PLAY_LINE();
            break;
        case 69:
            Movie_GotoLabel(&gStorySelect->movie[1], "fr_da_4");
            gStorySelect->talk++;
            break;
        case 70:
            if (Movie_GetFlags(&gStorySelect->movie[1]) & MOVIE_END) {
                gStorySelect->talk = 0;
                gStorySelect->flags |= SELECT_CHAPTER;
                gStorySelect->flags &= ~SELECT_NO_BUTTON;
            }
            break;
        case 101:
            gStorySelect->line = 28;
            gStorySelect->faceIdx = 1;
            PLAY_LINE();
            gStorySelect->talk++;
            gStorySelect->flags |= SELECT_NO_BUTTON;
        case 102:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gStorySelect->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->talk++;
                PLAY_SE(SE_OK);
            }
            break;
        case 103:
            gStorySelect->line = 29;
            gStorySelect->faceIdx = 1;
            PLAY_LINE();
            gStorySelect->talk = 0;
            gStorySelect->flags &= ~SELECT_NO_BUTTON;
            break;
        case 151:
            gStorySelect->talk++;
            gStorySelect->flags |= SELECT_NO_BUTTON;
        case 152:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gStorySelect->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->talk++;
                PLAY_SE(SE_OK);
            }
            break;
        case 153:
            gStorySelect->flags |= SELECT_FLAG_1;
            gStorySelect->flags |= SELECT_LEAVE;
            gStorySelect->wait = 15;
            gStorySelect->talk = 0;
            break;
        case 201:
            gStorySelect->line = 34;
            gStorySelect->faceIdx = 2;
            PLAY_LINE();
            gStorySelect->talk++;
            break;
        case 202:
        case 204:
        case 206:
        case 208:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gStorySelect->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->talk++;
                PLAY_SE(SE_OK);
            }
            break;
        case 203:
        case 207:
            gStorySelect->line++;
            PLAY_LINE();
            gStorySelect->talk++;
            break;
        case 205:
            gStorySelect->line++;
            gStorySelect->faceIdx = 3;
            PLAY_LINE();
            gStorySelect->talk++;
            break;
        case 209:
            gStorySelect->talk = 0;
            gStorySelect->flags &= ~SELECT_NO_BUTTON;
            gStorySelect->line = 10;
            gStorySelect->faceIdx = 2;
            PLAY_LINE();
            break;
    }
}

void StorySelect_Step(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        Movie_Step(&gStorySelect->movie[i]);
    }
}

#ifdef BT2_PC
/*
 * PC: a held direction moves on by itself, faster the longer it is held, and stops at the ends of the lists. Asked once
 * for each picture; the button with its first press, or because it is held.
 */
#define HOLD_FIRST 14 /* pictures until a held button repeats */

static s32 sHeldButton;
static s32 sHeldTime;
static s32 sHeldNum; /* repeats so far */

static s32 StorySelect_GetMove(void) {
    s32 button = gPad[0].now & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);

    if (button == 0 || button != sHeldButton) {
        sHeldButton = button;
        sHeldTime = HOLD_FIRST;
        sHeldNum = 0;
        return gPad[0].pressed & button;
    }
    if (--sHeldTime > 0) {
        return 0;
    }
    sHeldNum++;
    sHeldTime = sHeldNum < 4 ? 7 : sHeldNum < 10 ? 4 : 2;
    return button;
}

#define MOVES(button) (move & (button))
#define IS_FIRST_STORY() (gStorySelect->cursor == 0)
#define IS_LAST_STORY() (gStorySelect->cursor == gStorySelect->num - 1)
#define LEVEL_BEFORE_FIRST 0
#define LEVEL_AFTER_LAST (LEVELS - 1)
#else
#define MOVES(button) (gPad[0].repeat & (button))
#define IS_FIRST_STORY() 0
#define IS_LAST_STORY() 0
#define LEVEL_BEFORE_FIRST (LEVELS - 1)
#define LEVEL_AFTER_LAST 0
#endif

void StorySelect_Control(s32 *isOn) {
#ifdef BT2_PC
    s32 move = StorySelect_GetMove();
#endif

    if (!Movie_TakesPad(&gStorySelect->movie[1])) {
        return;
    }
#ifdef BT2_PC
    if (move == 0) { /* a kept press (Pad_Keep) */
        move = gPad[0].pressed & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
    }
#endif
    switch (gStorySelect->mode) {
        case MODE_STORY:
            if (MOVES(PAD_UP)) {
                gStorySelect->idle = 0;
                if (gStorySelect->num != 1 && !IS_FIRST_STORY()) {
                    gStorySelect->cursor--;
                    if (gStorySelect->cursor < 0) {
                        gStorySelect->cursor = gStorySelect->num - 1;
                    }
                    StorySelect_SetPrev();
                    PLAY_SE(SE_MOVE);
                }
            } else if (MOVES(PAD_DOWN)) {
                gStorySelect->idle = 0;
                if (gStorySelect->num != 1 && !IS_LAST_STORY()) {
                    gStorySelect->cursor++;
                    if (gStorySelect->cursor > gStorySelect->num - 1) {
                        gStorySelect->cursor = 0;
                    }
                    StorySelect_SetPrev();
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->idle = 0;
                gStorySelect->mode = MODE_CHAPTER;
                Movie_GotoLabel(&gStorySelect->movie[1], "fr_da_3");
                gStorySelect->talk = 51;
                StorySelect_ReloadMap();
                StorySelect_SetNameFirst(CUR_STORY);
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gStorySelect->idle = 0;
                ScreenFade_Out(0, 0, 0);
                *isOn = 0;
                PLAY_SE(SE_BACK);
            } else {
                gStorySelect->idle++;
                if (gStorySelect->idle == IDLE_MAX) {
                    gStorySelect->line = rand() % 4 + 11;
                    switch (gStorySelect->line) {
                        case 11:
                        case 13:
                            gStorySelect->faceIdx = 2;
                            break;
                        case 12:
                            gStorySelect->faceIdx = 1;
                            break;
                        case 14:
                            gStorySelect->faceIdx = 3;
                            break;
                    }
                    PLAY_LINE();
                    gStorySelect->idle = 0;
                }
            }
            break;
        case MODE_CHAPTER:
            if (MOVES(PAD_UP)) {
                gStorySelect->idle = 0;
                if (gStorySelect->chapter[CUR_STORY] > 0) {
                    gStorySelect->chapter[CUR_STORY]--;
                    if (gStorySelect->chapter[CUR_STORY] < gStorySelect->chapterTop[CUR_STORY]) {
                        gStorySelect->chapterTop[CUR_STORY]--;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (MOVES(PAD_DOWN)) {
                gStorySelect->idle = 0;
                if (gStorySelect->chapter[CUR_STORY] < gStorySelect->chapterNum[CUR_STORY] - 1) {
                    gStorySelect->chapter[CUR_STORY]++;
                    if (gStorySelect->chapter[CUR_STORY] > gStorySelect->chapterTop[CUR_STORY] + ROWS - 1) {
                        gStorySelect->chapterTop[CUR_STORY]++;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->idle = 0;
                gStorySelect->mode = MODE_LEVEL;
                Movie_GotoLabel(&gStorySelect->movie[1], "fr_da_5");
                gStorySelect->talk = 101;
                gStorySelect->flags &= ~SELECT_CHAPTER;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gStorySelect->idle = 0;
                gStorySelect->mode = MODE_STORY;
                gStorySelect->flags &= ~SELECT_CHAPTER;
                Movie_GotoLabel(&gStorySelect->movie[1], "fr_da_4_out");
                PLAY_SE(SE_BACK);
                gStorySelect->line = -1;
                ScreenVoice_Stop();
            } else {
                gStorySelect->idle++;
                if (gStorySelect->idle == IDLE_MAX) {
                    gStorySelect->line = rand() % 2 + 25;
                    gStorySelect->faceIdx = 1;
                    PLAY_LINE();
                    gStorySelect->idle = 0;
                }
            }
            break;
        case MODE_LEVEL:
            if (MOVES(PAD_LEFT)) {
                gStorySelect->idle = 0;
                gStorySelect->level--;
                if (gStorySelect->level < 0) {
                    gStorySelect->level = LEVEL_BEFORE_FIRST;
                }
                PLAY_SE(SE_MOVE);
            } else if (MOVES(PAD_RIGHT)) {
                gStorySelect->idle = 0;
                gStorySelect->level++;
                if (gStorySelect->level >= LEVELS) {
                    gStorySelect->level = LEVEL_AFTER_LAST;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].pressed & PAD_CROSS) {
                gStorySelect->idle = 0;
                gStorySelect->line = 32;
                gStorySelect->faceIdx = 2;
                PLAY_LINE();
                gStorySelect->talk = 151;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gStorySelect->idle = 0;
                gStorySelect->mode = MODE_CHAPTER;
                Movie_GotoLabel(&gStorySelect->movie[1], "fr_da_5_out");
                gStorySelect->talk = 70;
                PLAY_SE(SE_BACK);
            } else {
                gStorySelect->idle++;
                if (gStorySelect->idle == IDLE_MAX) {
                    gStorySelect->line = rand() % 2 + 30;
                    gStorySelect->faceIdx = 1;
                    PLAY_LINE();
                    gStorySelect->idle = 0;
                }
            }
            break;
    }
}

s32 StorySelect_Run(s32 part) {
    s32 isOn = 1;

    StorySelect_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        StorySelect_LoadMap();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        StorySelect_Talk();
        StorySelect_Step();
        StorySelect_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gStorySelect->isBegun && Movie_TakesPad(&gStorySelect->movie[1])) {
            gStorySelect->isBegun = 1;
            gStorySelect->talk = 1;
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gStorySelect->flags & SELECT_LEAVE) {
            if (gStorySelect->wait-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else if (gStorySelect->talk == 0) {
            StorySelect_Control(&isOn);
        }
    }
    if (isOn) {
        s32 bit;

        gGameWork->unk2C.story = CUR_STORY;
        gGameWork->unk2C.chapter = gStorySelect->chapter[CUR_STORY];
        gGameWork->unk2C.unkC = gStorySelect->level;
        bit = 1 << CUR_STORY;
        if (gGameWork->unk2C.unk0 & bit) {
            gGameWork->flags |= GAME_FLAG_200;
        } else {
            gGameWork->unk2C.unk0 |= bit;
        }
    }
    StorySelect_Term();
    VifList_Reset();
    return isOn;
}
