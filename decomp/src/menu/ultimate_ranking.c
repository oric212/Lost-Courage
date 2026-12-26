#include "common.h"
#include "menu/ultimate.h"

/* Ultimate Battle: the best scores. One list for each level, with the characters that they were reached with. */

#define RANKING_TEXTURES 11
#define RANKING_MOVIES 2
#define ROWS 5
#define TEXT_COURSE 0x52 /* the name of the first course */

typedef struct {
    void *file;
    u32 *archive;
    u32 *names; /* 8 */
    u32 *voices;
    u32 *faces;                  /* 0x10 */
    Movie movie[RANKING_MOVIES]; /* 0x14: behind, in front */
    ScreenTex *tex[RANKING_TEXTURES]; /* 0x64 */
    MoviePic *picture[28]; /* 0x90: from [5] on two faces for each row, from [15] on one; the last row first */
    MoviePic *backPicture[4];  /* 0x100 */
    s32 level;                 /* 0x110 */
    s32 top[ULTIMATE_LEVELS];  /* the first course that is shown */
    s32 mouth;                 /* 0x120 */
    s32 flags;
    f32 scroll; /* of the clouds */
    s32 greeting; /* GREETING_* */
    UltimateCourse *course; /* 0x130 */
} UltimateRanking; /* 0x134 */

/* UltimateRanking.flags */
#define RANKING_LEAVE 1

/* UltimateRanking.greeting */
#define GREETING_START 0
#define GREETING_SAID 1
#define GREETING_SECOND 2 /* nothing sets it */

UltimateRanking *gUltimateRanking = NULL;

void ScreenText_DrawNumber(Movie *movie, MovieRef *ref, s32 dx, s32 dy, s32 value, s32 align);

#define LEVEL gUltimateRanking->level
#define TOP gUltimateRanking->top[LEVEL]
#define RECORD(row) ULTIMATE_SAVE.record[LEVEL][TOP + (row)]
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gUltimateRanking->faces, (id) + 1))

void UltimateRanking_SetFaces(void) {
    s32 i;

    for (i = 0; i < ROWS; i++) {
        if (RECORD(i).chara[0] < ULTIMATE_FACES) {
            if (gUltimateRanking->course[TOP + i].kind == COURSE_PAIR) {
                gUltimateRanking->picture[19 - i] = NULL;
                if (RECORD(i).score) {
                    gUltimateRanking->picture[14 - i * 2] = TEX_PICTURE(FACE_TEX(RECORD(i).chara[0]), 0);
                    gUltimateRanking->picture[13 - i * 2] = TEX_PICTURE(FACE_TEX(RECORD(i).chara[1]), 0);
                } else {
                    gUltimateRanking->picture[14 - i * 2] = NULL;
                    gUltimateRanking->picture[13 - i * 2] = NULL;
                }
            } else {
                if (RECORD(i).score) {
                    gUltimateRanking->picture[19 - i] = TEX_PICTURE(FACE_TEX(RECORD(i).chara[0]), 0);
                } else {
                    gUltimateRanking->picture[19 - i] = NULL;
                }
                gUltimateRanking->picture[14 - i * 2] = NULL;
                gUltimateRanking->picture[13 - i * 2] = NULL;
            }
        }
    }
}

#define PICTURE(n, clut) TEX_PICTURE(gUltimateRanking->tex[n], clut)

void UltimateRanking_Init(s32 part) {
    s32 i;

    gUltimateRanking = Mem_Alloc(sizeof(UltimateRanking));
    memset(gUltimateRanking, 0, sizeof(UltimateRanking));
    gUltimateRanking->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateRanking->archive = func_002B24C8(gUltimateRanking->file, NULL, 0);
    for (i = 0; i < RANKING_TEXTURES; i++) {
        s32 texPart[RANKING_TEXTURES] = { 8, 9, 12, 13, 7, 1, 2, 3, 4, 5, 11 };
        u32 *tex = ARCHIVE_PART(gUltimateRanking->archive, texPart[i]);

        TexFile_Fix(&gUltimateRanking->tex[i], tex, tex);
    }
    gUltimateRanking->picture[0] = PICTURE(8, 0);
    gUltimateRanking->picture[1] = PICTURE(9, 1);
    gUltimateRanking->picture[2] = PICTURE(9, 0);
    gUltimateRanking->picture[3] = PICTURE(7, 0);
    gUltimateRanking->picture[4] = PICTURE(6, 0);
    gUltimateRanking->picture[20] = PICTURE(5, 0);
    gUltimateRanking->picture[21] = PICTURE(10, 0);
    gUltimateRanking->picture[22] = PICTURE(10, 0);
    gUltimateRanking->picture[27] = PICTURE(4, 0);
    for (i = 0; i < ROWS; i++) {
        gUltimateRanking->picture[13 - i] = NULL;
        gUltimateRanking->picture[14 - i] = NULL;
        gUltimateRanking->picture[19 - i] = NULL;
    }
    gUltimateRanking->backPicture[0] = PICTURE(2, 1);
    gUltimateRanking->backPicture[1] = PICTURE(2, 0);
    gUltimateRanking->backPicture[2] = PICTURE(3, 0);
    gUltimateRanking->backPicture[3] = PICTURE(1, 0);
    Movie_Open(&gUltimateRanking->movie[0], (u8 *)ARCHIVE_PART(gUltimateRanking->archive, 10),
               gUltimateRanking->backPicture);
    Movie_SetRate(&gUltimateRanking->movie[0], 60);
    Movie_Open(&gUltimateRanking->movie[1], (u8 *)ARCHIVE_PART(gUltimateRanking->archive, 6),
               gUltimateRanking->picture);
    Movie_SetRate(&gUltimateRanking->movie[1], 60);
    gUltimateRanking->names = ARCHIVE_PART(gUltimateRanking->archive, 14);
    gUltimateRanking->voices = ARCHIVE_PART(gUltimateRanking->archive, 15);
    gUltimateRanking->course = (UltimateCourse *)(ARCHIVE_PART(gUltimateRanking->archive, 18) + 1);
    gUltimateRanking->faces = func_002B24C8(ARCHIVE_PART(gUltimateRanking->archive, 17), NULL, 0);
    for (i = 0; i < ULTIMATE_FACES; i++) {
        ScreenTex *tex = FACE_TEX(i);

        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
}

void UltimateRanking_Term(void) {
    s32 i;

    for (i = 0; i < RANKING_MOVIES; i++) {
        Movie_Close(&gUltimateRanking->movie[i]);
    }
    Mem_Free(gUltimateRanking->faces);
    Mem_Free(gUltimateRanking->archive);
    Mem_Free(gUltimateRanking);
}

void UltimateRanking_Step(void) {
    s32 i;

    for (i = 0; i < RANKING_MOVIES; i++) {
        Movie_Step(&gUltimateRanking->movie[i]);
    }
}

void UltimateRanking_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;
    s32 sum;

    Picture_Draw((PictureTex *)gUltimateRanking->tex[0], 0, 0x80);
    movie = &gUltimateRanking->movie[0];
    Movie_FindClip(movie, "mc_halo", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    rect.top = 0;
    rect.bottom = 0x80;
    rect.left = 0;
    rect.right = 0x200;
    Movie_FindClip(movie, "mc_kumoanime", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateRanking->scroll, NULL, 1.0f, 0.0f);
    movie = &gUltimateRanking->movie[1];
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gUltimateRanking->mouth, 1);
    rect.left = 0;
    rect.top = LEVEL * 32;
    rect.right = 0x200;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_level_sel", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = 0;
    rect.top = 0x20;
    rect.right = 0x20;
    rect.bottom = 0x40;
    Movie_FindClip(movie, "mc_scroll_yaji2", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (TOP + ROWS >= ULTIMATE_COURSES) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    Movie_FindClip(movie, "mc_scroll_yaji1", &ref);
    if (TOP <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    sum = 0;
    for (i = 0; i < ROWS; i++) {
        char name[128];

        sprintf(name, "mc_chr_base%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        rect.left = 0;
        rect.top = gUltimateRanking->course[TOP + i].kind == COURSE_PAIR ? 0 : 64;
        rect.right = 0x80;
        rect.bottom = rect.top + 64;
        Movie_SetClipRect(movie, &ref, &rect);
        if (RECORD(i).score) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
        sprintf(name, "dummy_text_no%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        ScreenText_DrawNumber(movie, &ref, 0, 0, TOP + i + 1, 0);
        sprintf(name, "mc_dummy_name%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        ScreenText_Draw(movie, &ref, 0, 0, gUltimateRanking->names, TOP + i + TEXT_COURSE, 0);
        sprintf(name, "mc_dummy_text_sen%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        ScreenText_DrawNumber(movie, &ref, 0, 0, RECORD(i).score * 100, 2);
    }
    UltimateRanking_SetFaces();
    for (i = 0; i < ULTIMATE_COURSES; i++) {
        sum += ULTIMATE_SAVE.record[LEVEL][i].score;
    }
    Movie_FindClip(movie, "mc_dummy_text_totalsen", &ref);
    ScreenText_DrawNumber(movie, &ref, 0, 0, sum * 100, 2);
    for (i = 0; i < RANKING_MOVIES; i++) {
        Movie_Draw(&gUltimateRanking->movie[i]);
    }
}

void UltimateRanking_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateRanking->movie[1])) {
        return;
    }
    if (gPad[0].repeat & PAD_UP) {
        if (TOP <= 0) {
            TOP = 0;
        } else {
            TOP--;
            PLAY_SE(SE_MOVE);
        }
    } else if (gPad[0].repeat & PAD_DOWN) {
        if (TOP + ROWS >= ULTIMATE_COURSES) {
            TOP = ULTIMATE_COURSES - ROWS;
        } else {
            TOP++;
            PLAY_SE(SE_MOVE);
        }
    } else if (gPad[0].repeat & PAD_RIGHT) {
        LEVEL++;
        if (LEVEL >= ULTIMATE_LEVELS) {
            LEVEL = 0;
        }
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_LEFT) {
        LEVEL--;
        if (LEVEL < 0) {
            LEVEL = ULTIMATE_LEVELS - 1;
        }
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        gUltimateRanking->flags |= RANKING_LEAVE;
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

s32 UltimateRanking_Run(s32 part) {
    s32 isOn = 1;

    UltimateRanking_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        if (ScreenFade_IsInOver()) {
            if (gUltimateRanking->greeting == GREETING_START) {
                gUltimateRanking->greeting = GREETING_SAID;
                PLAY_LINE(gUltimateRanking->voices, 4);
            } else if (gUltimateRanking->greeting == GREETING_SECOND) {
                PLAY_LINE(gUltimateRanking->voices, 0x2C);
                gUltimateRanking->greeting++;
            }
        }
        UltimateRanking_Step();
        UltimateRanking_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut() && (gUltimateRanking->flags & RANKING_LEAVE)) {
            Voice_FadeOut();
            continue;
        }
        if (ScreenFade_IsOutOver() && (gUltimateRanking->flags & RANKING_LEAVE)) {
            break;
        }
        if (gUltimateRanking->flags & RANKING_LEAVE) {
            ScreenFade_Out(0, 0, 0);
        } else {
            UltimateRanking_Control(&isOn);
        }
    }
    UltimateRanking_Term();
    VifList_Reset();
    return isOn;
}
