#include "common.h"
#include "menu/ultimate.h"
#include "screen/screen_line.h"

/*
 * Ultimate Battle: what the player has reached at the end of a course. The score and the time, then one after the other
 * a new record, the courses that are open now and the item.
 */

#define RESULT_TEXTURES 16
#define RESULT_MOVIES 2
#define TIME_MAX 95959 /* 9:59.59 */
#define TEXT_GOAL 0x52
#define BGM_VOLUME (-80)

typedef struct {
    void *file;
    u32 *archive;
    u32 *lines; /* 8: what the guide says */
    u32 *voices;
    u32 *texts; /* 0x10 */
    u32 *itemNames;
    Item *item;
    Movie movie[RESULT_MOVIES]; /* 0x1C: behind, in front */
    ScreenTex *tex[RESULT_TEXTURES]; /* 0x6C */
    MoviePic *picture[22]; /* 0xAC */
    MoviePic *backPicture[4]; /* 0x104 */
    s32 flags; /* 0x114 */
    s32 line;
    f32 scroll; /* 0x11C: of the clouds */
    s32 mouth;
    s32 step; /* 0x124 */
    s32 nextStep; /* after one of the messages */
    MovieRect *font; /* 0x12C */
    s32 opened; /* bits: the courses that are open now for the first time */
    s32 openedIdx;
    s32 time; /* 0x138 */
    UltimateCourse *course;
} UltimateResult; /* 0x140 */

/* UltimateResult.flags */
#define RESULT_LEAVE 1

/* UltimateResult.step: the first one of each part. */
#define STEP_BEGIN 0
#define STEP_GAME_OVER 1
#define STEP_CLEAR 21
#define STEP_RECORD 41
#define STEP_ITEM 61
#define STEP_COURSE 81
#define STEP_ALL_CLEAR 101
#define STEP_LEAVE 121

UltimateResult *gUltimateResult = NULL;

void SaveData_AddItem(s32 id, s32 max, s32 num);

/* Whether a course is done, this one included. */
#define IS_DONE(idx) (ULTIMATE_SAVE.goal[idx] > 0 || (ULTIMATE_SAVE.goal[idx] == 0 && ULTIMATE.course == (idx)))

/* The courses whose goal is reached with this one. */
s32 UltimateResult_GetOpened(void) {
    s32 bits = 0;
    s32 i;

    if (ULTIMATE_SAVE.goal[ULTIMATE.course] != 0) {
        return 0;
    }
    for (i = 0; i < ULTIMATE_COURSES; i++) {
        switch (gUltimateResult->course[i].goal) {
            case 0:
                break;
            case 1:
                if (ULTIMATE.course == 0 && IS_DONE(0)) {
                    bits |= 6;
                }
                break;
            case 2:
                if ((ULTIMATE.course == 1 || ULTIMATE.course == 2) && IS_DONE(1) && IS_DONE(2)) {
                    bits |= 0x38;
                }
                break;
            case 3:
                if (ULTIMATE.course == 3 && IS_DONE(3)) {
                    bits |= 0x40;
                }
                break;
            case 4:
                if ((ULTIMATE.course == 4 || ULTIMATE.course == 5) && IS_DONE(4) && IS_DONE(5)) {
                    bits |= 0x180;
                }
                break;
            case 5:
                if ((ULTIMATE.course == 7 || ULTIMATE.course == 8) && IS_DONE(7) && IS_DONE(8)) {
                    bits |= 0x600;
                }
                break;
            case 6:
                if ((ULTIMATE.course == 9 || ULTIMATE.course == 10) && IS_DONE(9) && IS_DONE(10)) {
                    bits |= 0x800;
                }
                break;
            case 7:
                if (ULTIMATE.course == 11) {
                    bits |= 0x1000;
                }
                break;
            case 8:
                if (ULTIMATE.course == 12) {
                    bits |= 0x2000;
                }
                break;
            case 9:
                if (ULTIMATE.course == 13) {
                    bits |= 0x4000;
                }
                break;
        }
    }
    return bits;
}

/* Nobody calls it. */
s32 func_003F4280(void) {
    return UltimateResult_GetOpened();
}

/* The prize of a course; the second time it is another one. */
s32 UltimateResult_GetItem(s32 course) {
    if (ULTIMATE_SAVE.goal[ULTIMATE.course] == 0) {
        return gUltimateResult->course[course].item[ULTIMATE.level];
    }
    return gUltimateResult->course[course].itemAgain[ULTIMATE.level];
}

#define PICTURE(n, clut) TEX_PICTURE(gUltimateResult->tex[n], clut)

void UltimateResult_Init(s32 part) {
    s32 i;

    gUltimateResult = Mem_Alloc(sizeof(UltimateResult));
    memset(gUltimateResult, 0, sizeof(UltimateResult));
    gUltimateResult->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateResult->archive = func_002B24C8(gUltimateResult->file, NULL, 0);
    for (i = 0; i < RESULT_TEXTURES; i++) {
        s32 texPart[RESULT_TEXTURES] = { 11, 12, 15, 17, 14, 16, 2, 3, 26, 4, 5, 6, 8, 9, 10, 25 };
        u32 *tex = ARCHIVE_PART(gUltimateResult->archive, texPart[i]);

        TexFile_Fix(&gUltimateResult->tex[i], tex, tex);
    }
    gUltimateResult->backPicture[0] = PICTURE(2, 1);
    gUltimateResult->backPicture[1] = PICTURE(2, 0);
    gUltimateResult->backPicture[2] = PICTURE(3, 0);
    gUltimateResult->backPicture[3] = PICTURE(1, 0);
    gUltimateResult->picture[0] = PICTURE(4, 0);
    gUltimateResult->picture[1] = PICTURE(4, 0);
    gUltimateResult->picture[2] = PICTURE(5, 0);
    gUltimateResult->picture[3] = PICTURE(5, 1);
    gUltimateResult->picture[4] = PICTURE(14, 1);
    gUltimateResult->picture[5] = PICTURE(10, 0);
    gUltimateResult->picture[6] = PICTURE(8, 0);
    gUltimateResult->picture[7] = PICTURE(14, 0);
    gUltimateResult->picture[8] = PICTURE(9, 1);
    gUltimateResult->picture[9] = PICTURE(13, 0);
    gUltimateResult->picture[10] = PICTURE(6, 0);
    gUltimateResult->picture[11] = PICTURE(12, 1);
    gUltimateResult->picture[12] = PICTURE(12, 0);
    gUltimateResult->picture[14] = PICTURE(14, 5);
    gUltimateResult->picture[15] = PICTURE(11, 0);
    gUltimateResult->picture[16] = PICTURE(14, 2);
    gUltimateResult->picture[17] = PICTURE(9, 0);
    gUltimateResult->picture[19] = PICTURE(14, 3);
    gUltimateResult->picture[21] = PICTURE(14, 4);
    gUltimateResult->picture[13] = PICTURE(7, 0);
    Movie_Open(&gUltimateResult->movie[0], (u8 *)ARCHIVE_PART(gUltimateResult->archive, 13),
               gUltimateResult->backPicture);
    Movie_SetRate(&gUltimateResult->movie[0], 60);
    Movie_Open(&gUltimateResult->movie[1], (u8 *)ARCHIVE_PART(gUltimateResult->archive, 1), gUltimateResult->picture);
    Movie_SetRate(&gUltimateResult->movie[1], 60);
    gUltimateResult->lines = ARCHIVE_PART(gUltimateResult->archive, 18);
    gUltimateResult->voices = ARCHIVE_PART(gUltimateResult->archive, 20);
    gUltimateResult->texts = ARCHIVE_PART(gUltimateResult->archive, 19);
    gUltimateResult->itemNames = ARCHIVE_PART(gUltimateResult->archive, 22);
    gUltimateResult->item = (Item *)(ARCHIVE_PART(gUltimateResult->archive, 23) + 1);
    gUltimateResult->course = (UltimateCourse *)(ARCHIVE_PART(gUltimateResult->archive, 24) + 1);
    gUltimateResult->font = (MovieRect *)ARCHIVE_PART(gUltimateResult->archive, 7);
    ScreenLine_Init(ARCHIVE_PART(gUltimateResult->archive, 21), PICTURE(15, 0));
    gUltimateResult->line = -1;
    gUltimateResult->time = ULTIMATE.minutes * 10000 + ULTIMATE.seconds * 100 + ULTIMATE.hundredths;
    if (gUltimateResult->time > TIME_MAX) {
        gUltimateResult->time = TIME_MAX;
    }
}

void UltimateResult_Term(void) {
    s32 i;

    ScreenBgm_Stop();
    ScreenLine_Term();
    for (i = 0; i < RESULT_MOVIES; i++) {
        Movie_Close(&gUltimateResult->movie[i]);
    }
    Mem_Free(gUltimateResult->archive);
    Mem_Free(gUltimateResult);
}

void UltimateResult_StepMovies(void) {
    s32 i;

    for (i = 0; i < RESULT_MOVIES; i++) {
        Movie_Step(&gUltimateResult->movie[i]);
    }
}

#define RECORD ULTIMATE_SAVE.record[ULTIMATE.level][ULTIMATE.course]
#define SAY(n)                                                 \
    gUltimateResult->line = n;                                 \
    PLAY_LINE(gUltimateResult->voices, gUltimateResult->line)

/* Each message has the same steps: it comes in, waits for the button and goes out. */
void UltimateResult_Step(s32 *isOn) {
    switch (gUltimateResult->step) {
        case STEP_BEGIN:
            if (gGameWork->unk1C == ULTIMATE_MODE_RESULT) {
                gUltimateResult->step = STEP_CLEAR;
            } else if (gGameWork->unk1C == ULTIMATE_MODE_GAME_OVER) {
                gUltimateResult->step = STEP_GAME_OVER;
            } else if (gGameWork->unk1C == ULTIMATE_MODE_ALL_CLEAR) {
                gUltimateResult->step = STEP_ALL_CLEAR;
            }
            break;
        case STEP_GAME_OVER:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_gameover");
            gUltimateResult->step++;
            ScreenBgm_Play(7, BGM_VOLUME);
            break;
        case STEP_GAME_OVER + 1:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
                SAY(0x2A);
            }
            break;
        case STEP_GAME_OVER + 3:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_gameover_out");
            gUltimateResult->step++;
            break;
        case STEP_GAME_OVER + 4:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
            }
            break;
        case STEP_GAME_OVER + 5:
            gUltimateResult->step = STEP_LEAVE;
            break;
        case STEP_CLEAR:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_clear");
            gUltimateResult->step++;
            ScreenBgm_Play(9, BGM_VOLUME);
            break;
        case STEP_CLEAR + 3:
            if (RECORD.score < ULTIMATE.score) {
                gUltimateResult->nextStep = gUltimateResult->step + 1;
                gUltimateResult->step = STEP_RECORD;
            } else {
                gUltimateResult->step++;
            }
            break;
        case STEP_CLEAR + 4:
            gUltimateResult->opened = UltimateResult_GetOpened();
            if (gUltimateResult->opened) {
                gUltimateResult->openedIdx = 0;
                gUltimateResult->nextStep = gUltimateResult->step + 1;
                gUltimateResult->step = STEP_COURSE;
            } else {
                gUltimateResult->step++;
            }
            break;
        case STEP_CLEAR + 5:
            gUltimateResult->nextStep = gUltimateResult->step + 1;
            gUltimateResult->step = STEP_ITEM;
            break;
        case STEP_CLEAR + 6:
            SAY(0x31);
            gUltimateResult->step++;
            break;
        case STEP_CLEAR + 7:
            if (Voice_GetStat() == VOICE_IS_OVER || (gPad[0].pressed & PAD_CROSS)) {
                ScreenVoice_Stop();
                if (gPad[0].pressed & PAD_CROSS) {
                    PLAY_SE(SE_OK);
                }
                gUltimateResult->step++;
            }
            break;
        case STEP_CLEAR + 8:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_clear_out");
            gUltimateResult->step++;
            break;
        case STEP_CLEAR + 9:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
            }
            break;
        case STEP_CLEAR + 10:
            gUltimateResult->step = STEP_LEAVE;
            if (RECORD.score < ULTIMATE.score) {
                RECORD.score = ULTIMATE.score;
                if (ULTIMATE_SAVE.goal[ULTIMATE.course] < ULTIMATE.level + 1) {
                    ULTIMATE_SAVE.goal[ULTIMATE.course] = ULTIMATE.level + 1;
                }
                if (gUltimateResult->course[ULTIMATE.course].kind == COURSE_PAIR) {
                    RECORD.chara[0] = ULTIMATE.chara[0];
                    RECORD.chara[1] = ULTIMATE.chara[1];
                } else {
                    RECORD.chara[0] = ULTIMATE.chara[0];
                    RECORD.chara[1] = -1;
                }
            }
            if (ULTIMATE.course == ULTIMATE_COURSES - 1) {
                gGameWork->unk1C = ULTIMATE_MODE_ALL_CLEAR;
            } else {
                gGameWork->unk1C = ULTIMATE_MODE_12;
            }
            break;
        case STEP_RECORD:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_new_record");
            gUltimateResult->step++;
            break;
        case STEP_RECORD + 1:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
            }
            break;
        case STEP_RECORD + 3:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_new_record_out");
            gUltimateResult->step++;
            break;
        case STEP_RECORD + 4:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
            }
            break;
        case STEP_RECORD + 5:
            gUltimateResult->step = gUltimateResult->nextStep;
            break;
        case STEP_COURSE:
            while (gUltimateResult->openedIdx < ULTIMATE_COURSES) {
                s32 bit = 1 << gUltimateResult->openedIdx;

                if (gUltimateResult->opened & bit) {
                    Movie_GotoLabel(&gUltimateResult->movie[1], "fr_course_get");
                    gUltimateResult->step++;
                    return;
                }
                gUltimateResult->openedIdx++;
            }
            gUltimateResult->step = gUltimateResult->nextStep;
            break;
        case STEP_COURSE + 1:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                Sound_Play(2, 4, 0x40, 0x40, 1);
                gUltimateResult->step++;
            }
            break;
        case STEP_COURSE + 3:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_course_get_out");
            gUltimateResult->step++;
            break;
        case STEP_COURSE + 4:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
            }
            break;
        case STEP_COURSE + 5:
            gUltimateResult->step = STEP_COURSE;
            gUltimateResult->openedIdx++;
            break;
        case STEP_ITEM:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_item_get");
            gUltimateResult->step++;
            break;
        case STEP_ITEM + 1:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                Sound_Play(2, 8, 0x40, 0x40, 1);
                gUltimateResult->step++;
                SAY(0x2D);
            }
            break;
        case STEP_ITEM + 3:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_item_get_out");
            gUltimateResult->step++;
            break;
        case STEP_ITEM + 4:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
            }
            break;
        case STEP_ITEM + 5:
            SaveData_AddItem(UltimateResult_GetItem(ULTIMATE.course),
                             gUltimateResult->item[UltimateResult_GetItem(ULTIMATE.course)].max, 1);
            gUltimateResult->step = gUltimateResult->nextStep;
            break;
        case STEP_ALL_CLEAR:
            Movie_GotoLabel(&gUltimateResult->movie[1], "fr_all_clear");
            gUltimateResult->step++;
            ScreenBgm_Play(10, BGM_VOLUME);
            break;
        case STEP_CLEAR + 1:
        case STEP_ALL_CLEAR + 1:
            if (Movie_GetFlags(&gUltimateResult->movie[1]) & MOVIE_END) {
                gUltimateResult->step++;
                SAY(0x2B);
            }
            break;
        case STEP_GAME_OVER + 2:
        case STEP_CLEAR + 2:
        case STEP_RECORD + 2:
        case STEP_ITEM + 2:
        case STEP_COURSE + 2:
        case STEP_ALL_CLEAR + 2:
            if (gPad[0].pressed & PAD_CROSS) {
                gUltimateResult->step++;
                PLAY_SE(SE_OK);
            }
            break;
        case STEP_ALL_CLEAR + 3:
            gUltimateResult->step = STEP_LEAVE;
            break;
        case STEP_LEAVE:
            gUltimateResult->flags |= RESULT_LEAVE;
            ScreenFade_Out(0, 0, 0);
            *isOn = 0;
            gUltimateResult->step++;
            break;
        case STEP_LEAVE + 1:
            break;
    }
}

void UltimateResult_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gUltimateResult->tex[0], 0, 0x80);
    movie = &gUltimateResult->movie[0];
    Movie_FindClip(movie, "mc_halo", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    rect.top = 0;
    rect.bottom = 0x80;
    rect.left = 0;
    rect.right = 0x200;
    Movie_FindClip(movie, "mc_kumoanime", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateResult->scroll, NULL, 1.0f, 0.0f);
    movie = &gUltimateResult->movie[1];
    Movie_FindClip(movie, "mc_Guide_Mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gUltimateResult->mouth, 1);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gUltimateResult->lines, gUltimateResult->line, 2);
    rect.left = 0;
    rect.top = 0x20;
    rect.right = 0x100;
    rect.bottom = 0x40;
    Movie_FindClip(movie, "mc_point_text_1", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = ULTIMATE.course / 4 % 2 * 256;
    rect.top = ULTIMATE.course % 4 * 64;
    rect.right = rect.left + 256;
    rect.bottom = rect.top + 64;
    Movie_FindClip(movie, "mc_couse_name", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, ULTIMATE.course / 8);
    {
        u8 digit[8];
        char name[32];
        MovieRef number[7];

        for (i = 0; i < 7; i++) {
            sprintf(name, "mc_b_point_%d", 6 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        Digits_Set(digit, ULTIMATE.score * 100, 7);
        digit[7] = DIGIT_END;
        Digits_Draw(movie, number, 0, 0, gUltimateResult->font, digit);
    }
    {
        u8 digit[6] = { 0 };
        char name[64];
        MovieRef number[5];

        for (i = 0; i < 5; i++) {
            sprintf(name, "mc_time_%d", 4 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        Digits_SetZeros(digit, gUltimateResult->time, 5, 1);
        digit[5] = DIGIT_END;
        Digits_Draw(movie, number, 0, 0, gUltimateResult->font, digit);
    }
    Movie_FindClip(movie, "mc_dummy_text", &ref);
    ScreenText_Draw(movie, &ref, 0, 0, gUltimateResult->texts, gUltimateResult->openedIdx + TEXT_GOAL, 1);
    Movie_FindClip(movie, "mc_item_name", &ref);
    ScreenText_Draw(movie, &ref, 0, 0, gUltimateResult->itemNames, UltimateResult_GetItem(ULTIMATE.course) + 1, 1);
    for (i = 0; i < RESULT_MOVIES; i++) {
        Movie_Draw(&gUltimateResult->movie[i]);
    }
    ScreenLine_Step();
}

/* The buttons are read in UltimateResult_Step. */
void UltimateResult_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateResult->movie[1])) {
        return;
    }
}

s32 UltimateResult_Run(s32 part) {
    s32 isOn = 1;

    UltimateResult_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateResult_Step(&isOn);
        UltimateResult_StepMovies();
        UltimateResult_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut() && (gUltimateResult->flags & RESULT_LEAVE)) {
            Voice_FadeOut();
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            if (gUltimateResult->flags & RESULT_LEAVE) {
                break;
            }
            ScreenFade_In(0, 0, 0);
        }
        if (gUltimateResult->flags & RESULT_LEAVE) {
            ScreenFade_Out(0, 0, 0);
        } else {
            UltimateResult_Control(&isOn);
        }
    }
    UltimateResult_Term();
    VifList_Reset();
    return isOn;
}
