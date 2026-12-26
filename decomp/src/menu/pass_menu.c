#include "common.h"
#include "menu/pass_screen.h"
#include "screen/screen_line.h"

/*
 * The menu for passwords: enter one, look at the characters from passwords, or get a present for a save of the game's
 * first part (Budokai Tenkaichi) on the memory card.
 */

#define MENU_MOVIES 3
#define MENU_TEXTURES 14
#define MENU_LINES 3
#define MENU_LINE_BONUS 2

#define BONUS_ZENI 100000

/* Bits of the save data, at 0xE08. */
#define SAVE_BONUS_FLAGS (*(s32 *)&gSaveData->unk820[0x5E8])
#define SAVE_HAS_BONUS 1
#define ITEM_GUIDE_2 208 /* who has it can choose the person who speaks (guess) */

/* PassMenu.text; the lines of the menu have 1 to 3. */
#define TEXT_WELCOME 0
#define TEXT_IDLE 4
#define TEXT_BONUS 13
#define TEXT_BONUS_2 14
#define TEXT_THANKS 16

#define IDLE_MAX 3600

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *voiceTexts;
    u32 *texts;
    u32 *saveTexts; /* 0x10 */
    u32 *windowTexts;
    Movie movie[MENU_MOVIES];      /* 0x18: background, 1, screen */
    ScreenTex *tex[MENU_TEXTURES]; /* 0x90 */
    MoviePic *picture[19];         /* 0xC8 */
    MoviePic *picture1[1];         /* 0x114 */
    MoviePic *backPicture[3];      /* 0x118 */
    s32 flags;                     /* 0x124 */
    s32 cursor;
    s32 text; /* what the guide says */
    s32 message; /* 0x130 */
    s32 guide; /* 0, 1: the person who speaks */
    s32 time;
    s32 start; /* of the welcome: 0: not yet, 1: now, 2: it is spoken */
    s32 eye; /* 0x140: frames of the faces */
    s32 mouth;
    s32 eye2;
    s32 mouth2;
    s32 unk150;
    s32 iconTime; /* 0x154 */
    s32 iconCell;
    f32 backX;
    s32 isBoth; /* 0x160: both persons are shown */
    McSave save[2]; /* 0x164: of this game and of the first part */
    s32 bonus; /* 0x9A4: BONUS_*, 0: the player has control */
    s32 answer;
    s32 wait;
    u32 *unk9B0;
    s32 idle; /* pictures without a button */
} PassMenu; /* 0x9B8 */

/* PassMenu.flags */
#define MENU_CHOSEN 1 /* leaves for another screen */
#define MENU_LEAVE 2
#define MENU_THANKS 4 /* the present was given */
#define MENU_EXPLAIN 8 /* the guide explains what will happen */

/* PassMenu.bonus */
enum {
    BONUS_OVER,
    BONUS_ASK,
    BONUS_INSERT,
    BONUS_CHECK,
    BONUS_FIND,
    BONUS_FAILED,
    BONUS_CLOSE = 10,
    BONUS_CLOSING,
    BONUS_ASK_AGAIN,
    BONUS_13
};

PassMenu *gPassMenu = NULL;

#define TEX(i, clut) TEX_PICTURE(gPassMenu->tex[i], clut)

void PassMenu_HideGuide(s32 guide) {
    if (guide == 0) {
        gPassMenu->picture[1] = NULL;
        gPassMenu->picture[2] = NULL;
        gPassMenu->picture[3] = NULL;
    } else {
        gPassMenu->picture[4] = NULL;
        gPassMenu->picture[5] = NULL;
        gPassMenu->picture[6] = NULL;
    }
}

void PassMenu_ShowGuide(s32 guide) {
    if (guide == 0) {
        gPassMenu->picture[1] = TEX(2, 0);
        gPassMenu->picture[2] = TEX(2, 0);
        gPassMenu->picture[3] = TEX(2, 0);
    } else {
        gPassMenu->picture[4] = TEX(3, 0);
        gPassMenu->picture[5] = TEX(3, 0);
        gPassMenu->picture[6] = TEX(3, 0);
    }
}

void PassMenu_Init(s32 part) {
    s32 i;

    gPassMenu = Mem_Alloc(sizeof(PassMenu));
    memset(gPassMenu, 0, sizeof(PassMenu));
    if (PASS_FLAGS & PASS_GUIDE_2) {
        gPassMenu->guide = 1;
    }
    gPassMenu->file = ARCHIVE_PART(gDataFile, part);
    gPassMenu->archive = func_002B24C8(gPassMenu->file, NULL, 0);
    for (i = 0; i < MENU_TEXTURES; i++) {
        s32 parts[MENU_TEXTURES] = { 1, 3, 4, 5, 6, 7, 8, 9, 11, 14, 18, 25, 26, 24 };

        TexFile_Fix(&gPassMenu->tex[i], ARCHIVE_PART(gPassMenu->archive, parts[i]),
                    ARCHIVE_PART(gPassMenu->archive, parts[i]));
    }
    gPassMenu->picture[0] = TEX(8, 1);
    gPassMenu->picture[1] = TEX(2, 0);
    gPassMenu->picture[2] = TEX(2, 0);
    gPassMenu->picture[3] = TEX(2, 0);
    gPassMenu->picture[7] = TEX(5, 0);
    gPassMenu->picture[8] = TEX(4, 0);
    gPassMenu->picture[9] = TEX(8, 0);
    gPassMenu->picture[10] = TEX(1, 0);
    gPassMenu->picture[11] = TEX(6, 0);
    gPassMenu->picture[12] = TEX(6, 1);
    gPassMenu->picture[4] = TEX(3, 0);
    gPassMenu->picture[5] = TEX(3, 0);
    gPassMenu->picture[6] = TEX(3, 0);
    gPassMenu->picture[13] = TEX(10, 0);
    gPassMenu->picture[14] = TEX(13, 0);
    gPassMenu->picture[15] = TEX(12, 0);
    gPassMenu->picture[16] = TEX(11, 0);
    gPassMenu->picture[18] = TEX(13, 1);
    gPassMenu->picture1[0] = TEX(9, 0);
    gPassMenu->backPicture[2] = TEX(0, 1);
    gPassMenu->backPicture[1] = TEX(0, 0);
    gPassMenu->backPicture[0] = TEX(0, 2);
    ScreenLine_Init(ARCHIVE_PART(gPassMenu->archive, 22), TEX(7, 0));
    Movie_Open(&gPassMenu->movie[2], (u8 *)ARCHIVE_PART(gPassMenu->archive, 2), gPassMenu->picture);
    Movie_SetRate(&gPassMenu->movie[2], 60);
    Movie_Open(&gPassMenu->movie[1], (u8 *)ARCHIVE_PART(gPassMenu->archive, 15), gPassMenu->picture1);
    Movie_SetRate(&gPassMenu->movie[1], 60);
    Movie_Open(&gPassMenu->movie[0], (u8 *)ARCHIVE_PART(gPassMenu->archive, 16), gPassMenu->backPicture);
    Movie_SetRate(&gPassMenu->movie[0], 60);
    gPassMenu->voiceTexts = ARCHIVE_PART(gPassMenu->archive, 13);
    gPassMenu->texts = ARCHIVE_PART(gPassMenu->archive, 12);
    gPassMenu->saveTexts = ARCHIVE_PART(gPassMenu->archive, 20);
    gPassMenu->windowTexts = ARCHIVE_PART(gPassMenu->archive, 17);
    YesNo_Init(ARCHIVE_PART(gPassMenu->archive, 19), gPassMenu->saveTexts);
    if (PASS_FLAGS & PASS_GUIDE_2) {
        gPassMenu->guide = 1;
    } else {
        gPassMenu->guide = 0;
    }
    gPassMenu->save[0].icon[0] = ARCHIVE_PART(gPassMenu->archive, 23);
    gPassMenu->save[0].iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gPassMenu->save[0].title, SAVE_TITLE);
    gPassMenu->save[0].titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gPassMenu->save[0], "DBZT2", -1, -1, 1);
    /* "DBZ-BUDOKAI-TENKAICHI" */
    strcpy(gPassMenu->save[1].title,
           "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h"
           "\202b\202g\202h");
    gPassMenu->save[1].titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gPassMenu->save[1], "DBZT", -1, -1, 0);
    gPassMenu->unk9B0 = ARCHIVE_PART(gPassMenu->archive, 21) + 1;
    gPassMenu->cursor = PASS_CURSOR;
}

void PassMenu_Term(void) {
    s32 i;

    YesNo_Term();
    ScreenLine_Term();
    for (i = 0; i < MENU_MOVIES; i++) {
        Movie_Close(&gPassMenu->movie[i]);
    }
    Mem_Free(gPassMenu->archive);
    Mem_Free(gPassMenu);
}

#define DIM 0.6f

void PassMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect = { 0, 0, 512, 256 };
    MovieRect button;
    Movie *movie;
    s32 i;

    movie = &gPassMenu->movie[0];
    Movie_FindClip(movie, "mc_bg", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gPassMenu->backX, NULL, -0.25f, 0.0f);
    movie = &gPassMenu->movie[2];
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gPassMenu->texts, gPassMenu->text, 1);
    if (gPassMenu->guide == 0) {
        Movie_FindClip(movie, "mc_guide_eye", &ref);
        ScreenEye_Update(movie, &ref, &gPassMenu->eye, 1);
        Movie_FindClip(movie, "mc_guide_mouth", &ref);
        ScreenMouth_Update(movie, &ref, &gPassMenu->mouth, 3);
    } else {
        Movie_FindClip(movie, "mc_guide_eye_v1", &ref);
        ScreenEye_Update(movie, &ref, &gPassMenu->eye2, 1);
        Movie_FindClip(movie, "mc_guide_mouth_v1", &ref);
        ScreenMouth_Update(movie, &ref, &gPassMenu->mouth2, 3);
    }
    if (Voice_GetStat() == 5) {
        Movie_FindClip(movie, "mc_guide_mouth", &ref);
        ScreenMouth_Reset(movie, &ref, 3);
        Movie_FindClip(movie, "mc_guide_mouth_v1", &ref);
        ScreenMouth_Reset(movie, &ref, 3);
    }
    button.left = 0;
    button.top = 32;
    button.right = 256;
    button.bottom = 64;
    Movie_FindClip(movie, "mc_button_icon2", &ref);
    Movie_SetClipRect(movie, &ref, &button);
    if ((gPassMenu->flags & (MENU_THANKS | MENU_EXPLAIN)) || gPassMenu->bonus > 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    button.left = 0;
    button.top = 64;
    button.right = 256;
    button.bottom = 96;
    Movie_FindClip(movie, "mc_button_icon3", &ref);
    Movie_SetClipRect(movie, &ref, &button);
    if (gSaveData->unk24C0[ITEM_GUIDE_2].unk2 > 0) {
        if (!(gPassMenu->flags & (MENU_THANKS | MENU_EXPLAIN)) && gPassMenu->bonus <= 0) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    {
        {
            char names[MENU_LINES][255] = { "mc_text_off_0", "mc_text_off_1", "mc_text_off_2" };
            MovieRect on;
            MovieRect line;
            f32 alpha;

            line.left = 0;
            line.top = gPassMenu->cursor * 32;
            line.right = 512;
            line.bottom = gPassMenu->cursor * 32 + 32;
            line.clut = 0;
            on = line;
            Movie_FindClip(movie, names[gPassMenu->cursor], &ref);
            alpha = Movie_GetClipAlpha(movie, &ref);
            Movie_FindClip(movie, "mc_text_on", &ref);
            Movie_SetClipPos(movie, &ref, 0, gPassMenu->cursor * 55);
            Movie_SetClipRect(movie, &ref, &on);
            Movie_SetClipAlpha(movie, &ref, alpha);
            if (gPassMenu->cursor == MENU_LINE_BONUS) {
                if (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS) {
                    Movie_SetClipBright(movie, &ref, DIM);
                }
            } else {
                Movie_SetClipBright(movie, &ref, 1.0f);
            }
        }
    }
    {
        MovieRect off;
        char names[MENU_LINES][255] = { "mc_text_off_0", "mc_text_off_1", "mc_text_off_2" };

        for (i = 0; i < MENU_LINES; i++) {
            off.left = 0;
            off.top = i * 32;
            off.right = 512;
            off.bottom = i * 32 + 32;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &off);
            if (i == gPassMenu->cursor) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
            if (i == MENU_LINE_BONUS && (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS)) {
                Movie_SetClipBright(movie, &ref, DIM);
            }
        }
    }
    {
        MovieRect icon;
        char names[MENU_LINES][255] = { "mc_icon_0", "mc_icon_1", "mc_icon_2" };

        for (i = 0; i < MENU_LINES; i++) {
            icon.left = 0;
            icon.top = i * 64;
            icon.right = 64;
            icon.bottom = i * 64 + 64;
            Movie_FindClip(movie, names[i], &ref);
            if (i == gPassMenu->cursor) {
                s32 columns[MENU_LINES] = { 3, 5, 6 };
                s32 waits[MENU_LINES] = { 12, 7, 6 };

                Movie_StepClipRect(movie, &ref, &gPassMenu->iconTime, &gPassMenu->iconCell, &icon, columns[i], 1,
                                   waits[i]);
            } else {
                Movie_SetClipRect(movie, &ref, &icon);
            }
            if (i == MENU_LINE_BONUS && (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS)) {
                Movie_SetClipBright(movie, &ref, DIM);
            }
        }
    }
    if (Movie_GetFlags(&gPassMenu->movie[2]) & MOVIE_SOUND) {
        gPassMenu->isBoth = !gPassMenu->isBoth;
    }
    if (gPassMenu->isBoth) {
        PassMenu_ShowGuide(1);
        PassMenu_ShowGuide(0);
    } else {
        PassMenu_ShowGuide(gPassMenu->guide);
        if (gPassMenu->guide == 0) {
            PassMenu_HideGuide(1);
        } else {
            PassMenu_HideGuide(0);
        }
    }
    Movie_FindClip(movie, "mc_result_bonus_text", &ref);
    ScreenText_Draw(movie, &ref, 0, 0, gPassMenu->windowTexts, 4, 0);
    for (i = 0; i < MENU_MOVIES; i++) {
        Movie_Draw(&gPassMenu->movie[i]);
    }
    ScreenLine_Step();
    Text_Draw();
}

#define SAY() ScreenVoice_Play(gPassMenu->voiceTexts, PASS_VOICE, PASS_VOICE_2, 0, gPassMenu->text)

/* The guide explains the menu's line. */
void PassMenu_SayLine(void) {
    gPassMenu->iconTime = 0;
    gPassMenu->iconCell = 0;
    gPassMenu->text = gPassMenu->cursor + 1;
    SAY();
}

void PassMenu_StepMovies(void) {
    s32 i;

    if (gPassMenu->text == TEXT_WELCOME && gPassMenu->start != 0) {
        if (gPassMenu->start == 1) {
            ScreenVoice_Play(gPassMenu->voiceTexts, PASS_VOICE, PASS_VOICE_2, 0, TEXT_WELCOME);
            gPassMenu->start++;
        } else if (Voice_GetStat() == 5) {
            gPassMenu->text = gPassMenu->cursor + 1;
            SAY();
        }
    }
    for (i = 0; i < MENU_MOVIES; i++) {
        Movie_Step(&gPassMenu->movie[i]);
    }
}

void PassMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gPassMenu->movie[2])) {
        return;
    }
    if (gPassMenu->bonus > 0) {
        gPassMenu->idle = 0;
    } else if (gPassMenu->flags & MENU_THANKS) {
        if (gPad[0].pressed & PAD_CROSS) {
            gPassMenu->idle = 0;
            gPassMenu->flags &= ~MENU_THANKS;
            ScreenVoice_Stop();
            PassMenu_SayLine();
            Movie_GotoLabel(&gPassMenu->movie[2], "fr_bonus_out");
            ScreenLine_Open();
            PLAY_SE(SE_OK);
        }
    } else if (gPassMenu->flags & MENU_EXPLAIN) {
        if (Voice_GetStat() == 5 || (gPad[0].pressed & PAD_CROSS)) {
            gPassMenu->idle = 0;
            if (gPassMenu->text == TEXT_BONUS) {
                gPassMenu->text = TEXT_BONUS_2;
                SAY();
            } else if (gPassMenu->text == TEXT_BONUS_2) {
                gPassMenu->flags &= ~MENU_EXPLAIN;
                gPassMenu->bonus = BONUS_INSERT;
                gPassMenu->wait = 60;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetTitle(0);
                YesNo_SetSmall(0);
                ScreenVoice_Stop();
            }
            if (gPad[0].pressed & PAD_CROSS) {
                PLAY_SE(SE_OK);
            }
        }
    } else if (gPad[0].repeat & PAD_UP) {
        gPassMenu->idle = 0;
        gPassMenu->cursor--;
        if (gPassMenu->cursor < 0) {
            if (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS) {
                gPassMenu->cursor = 1;
            } else {
                gPassMenu->cursor = 2;
            }
        }
        PassMenu_SayLine();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gPassMenu->idle = 0;
        gPassMenu->cursor++;
        if (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS) {
            if (gPassMenu->cursor >= 2) {
                gPassMenu->cursor = 0;
            }
        } else {
            if (gPassMenu->cursor >= 3) {
                gPassMenu->cursor = 0;
            }
        }
        PassMenu_SayLine();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        gPassMenu->idle = 0;
        if (gPassMenu->cursor == MENU_LINE_BONUS) {
            PASS_CURSOR = gPassMenu->cursor;
            if (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS) {
                PLAY_SE(SE_NO);
            } else {
                Movie_GotoLabel(&gPassMenu->movie[2], "fr_sparking");
                ScreenLine_Close();
                PLAY_SE(SE_OK);
                gPassMenu->bonus = BONUS_ASK;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetTitle(0);
                YesNo_SetSmall(0);
                ScreenVoice_Stop();
            }
        } else {
            switch (gPassMenu->cursor) {
            case 0:
                gGameWork->unk1C = PASS_KIND_INPUT;
                break;
            case 1:
                gGameWork->unk1C = PASS_KIND_LIST;
                break;
            }
            gPassMenu->flags |= MENU_CHOSEN;
            gPassMenu->flags |= MENU_LEAVE;
            gPassMenu->time = MENU_LEAVE_TIME;
            PLAY_SE(SE_OK);
        }
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        gPassMenu->idle = 0;
        gPassMenu->flags |= MENU_LEAVE;
        *isOn = 0;
        PLAY_SE(SE_BACK);
    } else if (gPad[0].pressed & PAD_CIRCLE) {
        gPassMenu->idle = 0;
        if (gSaveData->unk24C0[ITEM_GUIDE_2].unk2 > 0) {
            if (gPassMenu->guide == 1) {
                gPassMenu->guide = 0;
                Movie_GotoLabel(&gPassMenu->movie[2], "fr_chara_in");
            } else {
                gPassMenu->guide = 1;
                Movie_GotoLabel(&gPassMenu->movie[2], "fr_chara_out");
            }
            PLAY_SE(SE_OK);
        }
    }
    if (++gPassMenu->idle >= IDLE_MAX) {
        gPassMenu->text = TEXT_IDLE;
        SAY();
        gPassMenu->idle = 0;
    }
}

#define BONUS_FAIL(num, time)                \
    gPassMenu->bonus = BONUS_FAILED;         \
    YesNo_SetTexts(gPassMenu->saveTexts);    \
    gPassMenu->message = (num);              \
    gPassMenu->wait = (time)

/* The window of the present, one step for each picture. */
void PassMenu_StepBonus(void) {
    if (gPassMenu->bonus < BONUS_ASK || gPassMenu->bonus > BONUS_13) {
        return;
    }
    switch (gPassMenu->bonus) {
    case BONUS_ASK:
        YesNo_SetQuestion(1);
        YesNo_SetTexts(gPassMenu->windowTexts);
        gPassMenu->message = 1;
        if (gPassMenu->answer > 0) {
            if (--gPassMenu->wait < 0) {
                gPassMenu->flags |= MENU_EXPLAIN;
                gPassMenu->bonus = BONUS_CLOSE;
                gPassMenu->wait = SAVE_WAIT;
                gPassMenu->answer = 0;
            }
        } else if (gPassMenu->answer < 0) {
            gPassMenu->bonus = BONUS_CLOSE;
            gPassMenu->answer = 0;
        } else {
            gPassMenu->answer = YesNo_Control(0);
            gPassMenu->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case BONUS_INSERT:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        YesNo_SetSmall(0);
        YesNo_SetTexts(gPassMenu->windowTexts);
        gPassMenu->message = 2;
        if (gPassMenu->wait <= 0) {
            if (gPad[0].pressed & PAD_CROSS) {
                PLAY_SE(SE_OK);
                Mc_ResetStep();
                gPassMenu->wait = SAVE_WAIT;
                gPassMenu->bonus = BONUS_CHECK;
            }
        } else {
            gPassMenu->wait--;
        }
        break;
    case BONUS_CHECK:
        YesNo_SetSmall(1);
        YesNo_SetQuestion(0);
        if (--gPassMenu->wait >= 0) {
            YesNo_SetTexts(gPassMenu->saveTexts);
            gPassMenu->message = 0x2E;
            if (Mc_GetInfo(0) && gPassMenu->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    BONUS_FAIL(5, SAVE_WAIT_ERROR);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    BONUS_FAIL(5, SAVE_WAIT_ERROR);
                }
            }
        } else {
            YesNo_SetTexts(gPassMenu->saveTexts);
            gPassMenu->message = 0x2E;
            if (!Mc_CheckFiles(0, &gPassMenu->save[1])) {
                if (gMcPort[0].type != CARD_PS2) {
                    BONUS_FAIL(5, SAVE_WAIT_ERROR);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    BONUS_FAIL(5, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].result < 0) {
                    gPassMenu->bonus = BONUS_FIND;
                }
            } else {
                gPassMenu->flags |= MENU_THANKS;
                SAVE_BONUS_FLAGS |= SAVE_HAS_BONUS;
                gPassMenu->bonus = BONUS_CLOSE;
                SaveData_AddZeni(BONUS_ZENI);
                gPassMenu->bonus = BONUS_CLOSE;
                gPassMenu->wait = SAVE_WAIT;
            }
        }
        break;
    case BONUS_FIND:
        YesNo_SetQuestion(0);
        YesNo_SetTexts(gPassMenu->saveTexts);
        gPassMenu->message = 0x2E;
        if (!Mc_FindSave(0, 0)) {
            if (Mc_IsError(gMcPort[0].result)) {
                BONUS_FAIL(5, SAVE_WAIT_ERROR);
            }
        } else if (gMcPort[0].result == 1) {
            BONUS_FAIL(0x2D, SAVE_WAIT);
        } else {
            BONUS_FAIL(0x2C, SAVE_WAIT);
        }
        break;
    case BONUS_FAILED:
        YesNo_SetQuestion(0);
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            YesNo_SetChoice(1);
            gPassMenu->bonus = BONUS_ASK_AGAIN;
        }
        break;
    case BONUS_ASK_AGAIN:
        YesNo_SetQuestion(1);
        gPassMenu->message = 0x30;
        if (gPassMenu->answer > 0) {
            if (--gPassMenu->wait < 0) {
                gPassMenu->bonus = BONUS_CLOSE;
                gPassMenu->answer = 0;
            }
        } else if (gPassMenu->answer < -1) {
            gPassMenu->bonus = BONUS_INSERT;
            gPassMenu->answer = 0;
            Mc_ResetStep();
        } else {
            gPassMenu->answer = YesNo_Control(0);
            gPassMenu->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case BONUS_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gPassMenu->bonus = BONUS_CLOSING;
        break;
    case BONUS_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gPassMenu->bonus = BONUS_OVER;
            if (SAVE_BONUS_FLAGS & SAVE_HAS_BONUS) {
                gPassMenu->cursor = 0;
                PASS_CURSOR = gPassMenu->cursor;
                Movie_GotoLabel(&gPassMenu->movie[2], "fr_bonus");
                Sound_Play(2, 5, 0x40, 0x40, 1);
            }
            if (gPassMenu->flags & MENU_THANKS) {
                gPassMenu->text = TEXT_THANKS;
                SAY();
            } else if (gPassMenu->flags & MENU_EXPLAIN) {
                gPassMenu->text = TEXT_BONUS;
                SAY();
            } else {
                PassMenu_SayLine();
                Movie_GotoLabel(&gPassMenu->movie[2], "fr_sparking_out");
                ScreenLine_Open();
            }
        }
        break;
    }
    YesNo_SetMessage(gPassMenu->message);
    YesNo_Draw(1);
}

s32 PassMenu_Run(s32 part) {
    s32 isOn = 1;

    PassMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        PassMenu_StepMovies();
        PassMenu_Draw();
        PassMenu_StepBonus();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver()) {
            if (gPassMenu->text == TEXT_WELCOME && gPassMenu->start == 0 && Movie_TakesPad(&gPassMenu->movie[2])) {
                gPassMenu->start = 1;
            }
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            break;
        }
        if (gPassMenu->flags & MENU_LEAVE) {
            if (gPassMenu->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                PASS_CURSOR = gPassMenu->cursor;
                if (gPassMenu->flags & MENU_CHOSEN) {
                    if (gPassMenu->guide == 1) {
                        PASS_FLAGS |= PASS_GUIDE_2;
                    } else {
                        PASS_FLAGS &= ~PASS_GUIDE_2;
                    }
                } else {
                    PASS_FLAGS &= ~PASS_GUIDE_2;
                }
            }
        } else {
            PassMenu_Control(&isOn);
        }
    }
    PassMenu_Term();
    VifList_Reset();
    return isOn;
}
