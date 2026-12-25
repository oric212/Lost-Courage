#include "common.h"
#include "menu/option_screens.h"
#include "screen/screen_line.h"
#include "sys/mc.h"

/* The menu of the options. Its first entry saves the game on the memory card and loads it, the others are screens. */

#define TEXTURES 11
#define ENTRIES 5
#define ICONS 4

/* OptionMenu.cursor */
#define ENTRY_SAVE_LOAD 0
#define ENTRY_BUTTON 1
#define ENTRY_SCREEN 2
#define ENTRY_SOUND 3

/* OptionMenu.choice */
#define CHOICE_SAVE 0
#define CHOICE_LOAD 1

/* Texts of the guide; behind the greeting one for each entry. */
#define TEXT_GREETING 0
#define TEXT_ENTRY 1
#define TEXT_CHOICE 6

#define SAVE_SIZE 0x4000
#define SAVE_ICON_SIZE 0xD74E
#define SAVE_CLUSTERS 75 /* what a new save needs */
#define CARD_PS2 2

/* "DBZ-BUDOKAI-TENKAICHI2" in the wide letters of Shift JIS. */
#define SAVE_TITLE                                                                           \
    "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h" \
    "\202b\202g\202h\202Q"

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *voiceTexts;
    u32 *texts;
    u32 *windowTexts;         /* 0x10 */
    Movie movie[2];           /* 0x14: the background, the menu */
    ScreenTex *tex[TEXTURES]; /* 0x64 */
    MoviePic *picture[15];    /* 0x90 */
    MoviePic *backPicture;    /* 0xCC */
    s32 flags;                /* 0xD0 */
    s32 cursor;
    s32 text;
    s32 choice;
    s32 iconTime; /* 0xE0 */
    s32 iconCell;
    s32 leaveTime; /* until the screen gets dark */
    s32 isGreeted;
    s32 eye; /* 0xF0 */
    s32 mouth;
    s32 unkF8[5];
    s32 message; /* 0x10C: the text in the window */
    s32 state;   /* 0x110: STATE_* */
    s32 answer;  /* what the player chose in the window: 1 yes, below 0 no */
    s32 wait;
    s32 isReady;        /* the menu takes buttons also while its movie does not */
    u8 data[SAVE_SIZE]; /* 0x120: read from the card */
    McSave save;        /* 0x4120 */
    s32 idle;           /* 0x4540: until a sound of the menu */
} OptionMenu; /* 0x4544 */

/* OptionMenu.flags */
#define MENU_CHOSEN 1
#define MENU_LEAVE 2 /* once the window is closed, or together with MENU_CHOSEN */
#define MENU_SAVE_LOAD 4
#define MENU_ASKS_SAVE 8 /* the player leaves, but an option is not saved */
#define MENU_FLAG_10 0x10

/* OptionMenu.state */
#define STATE_OVER 0
#define STATE_NO_CARD 2
#define STATE_NO_SAVE 3 /* the card has another game's data only (guess) */
#define STATE_NO_SPACE 4
#define STATE_LOAD_CHECK 5
#define STATE_LOAD_FIND 7
#define STATE_SAVE_FIND 8
#define STATE_LOAD 9
#define STATE_LOADED 0xA
#define STATE_LOAD_FAILED 0xB
#define STATE_BROKEN 0xC
#define STATE_ASK_LOAD 0xD
#define STATE_CLOSE 0xE
#define STATE_CLOSING 0xF
#define STATE_ASK_SAVE 0x10
#define STATE_SAVE_CHECK 0x11
#define STATE_ASK_OVERWRITE 0x12
#define STATE_CREATE 0x13
#define STATE_WRITE 0x14
#define STATE_WRITTEN 0x15
#define STATE_SAVE_FAILED 0x16
#define STATE_ASK_FORMAT 0x17
#define STATE_FORMAT 0x18
#define STATE_FORMATTED 0x19
#define STATE_NOT_FORMATTED 0x1A
#define STATE_CHANGED 0x1B /* another card */
#define STATE_ASK_UNSAVED 0x1C
#define STATE_ASK_LEAVE 0x1D      /* without saving */
#define STATE_ASK_LEAVE_LOAD 0x1E /* without loading */
#define STATE_NEEDED 0x1F
#define STATE_ASK_REPAIR 0x20 /* guess */
#define STATE_REPAIR 0x21     /* guess */

#define WAIT 120
#define WAIT_CARD 180
#define WAIT_ANSWER 12
#define WAIT_LEAVE 15

/* gGameWork->flags */
#define GAME_FLAG_4 4
#define GAME_FLAG_400 0x400 /* saved to the card that is in the slot (guess) */
#define GAME_FLAG_800 0x800 /* loaded (guess) */

#define IDLE_MIN 1800
#define IDLE_RANGE 3600

OptionMenu *gOptionMenu = NULL;

char *strcpy(char *dst, const char *src);
void GameWork_Reset(void);

#define SAY() ScreenVoice_Play(gOptionMenu->voiceTexts, OPTION_VOICE, OPTION_VOICE_2ND, 0, gOptionMenu->text)

#define SET_PICTURE(idx, texture, clut) gOptionMenu->picture[idx] = TEX_PICTURE(gOptionMenu->tex[texture], clut)

void OptionMenu_Init(s32 part) {
    s32 i;

    gOptionMenu = Mem_Alloc(sizeof(OptionMenu));
    memset(gOptionMenu, 0, sizeof(OptionMenu));
    gOptionMenu->file = ARCHIVE_PART(gOptionFile, part);
    gOptionMenu->archive = func_002B24C8(gOptionMenu->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 7, 2, 3, 6, 8, 9, 11, 12, 4, 18, 17 };

        TexFile_Fix(&gOptionMenu->tex[i], ARCHIVE_PART(gOptionMenu->archive, parts[i]),
                    ARCHIVE_PART(gOptionMenu->archive, parts[i]));
    }
    SET_PICTURE(0, 7, 1);
    SET_PICTURE(1, 1, 0);
    SET_PICTURE(2, 4, 0);
    SET_PICTURE(3, 2, 0);
    SET_PICTURE(4, 2, 0);
    SET_PICTURE(5, 2, 0);
    SET_PICTURE(6, 3, 0);
    SET_PICTURE(7, 7, 0);
    SET_PICTURE(8, 5, 0);
    SET_PICTURE(9, 4, 1);
    SET_PICTURE(10, 5, 1);
    SET_PICTURE(11, 10, 0);
    SET_PICTURE(12, 9, 0);
    SET_PICTURE(13, 10, 1);
    SET_PICTURE(14, 9, 1);
    ScreenLine_Init(ARCHIVE_PART(gOptionMenu->archive, 19), TEX_PICTURE(gOptionMenu->tex[6], 0));
    gOptionMenu->backPicture = TEX_PICTURE(gOptionMenu->tex[8], 0);
    Movie_Open(&gOptionMenu->movie[1], (u8 *)ARCHIVE_PART(gOptionMenu->archive, 1), gOptionMenu->picture);
    Movie_SetRate(&gOptionMenu->movie[1], 60);
    Movie_Open(&gOptionMenu->movie[0], (u8 *)ARCHIVE_PART(gOptionMenu->archive, 5), &gOptionMenu->backPicture);
    Movie_SetRate(&gOptionMenu->movie[0], 60);
    gOptionMenu->texts = ARCHIVE_PART(gOptionMenu->archive, 13);
    gOptionMenu->voiceTexts = ARCHIVE_PART(gOptionMenu->archive, 14);
    gOptionMenu->windowTexts = ARCHIVE_PART(gOptionMenu->archive, 16);
    YesNo_Init(ARCHIVE_PART(gOptionMenu->archive, 15), gOptionMenu->windowTexts);
    gOptionMenu->message = -1;
    gOptionMenu->save.icon[0] = ARCHIVE_PART(gOptionMenu->archive, 20);
    gOptionMenu->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gOptionMenu->save.title, SAVE_TITLE);
    gOptionMenu->save.titleBreak = 24;
    Mc_SetNames(&gOptionMenu->save, "DBZT2", -1, -1, 1);
    Mc_Checksum((u32 *)gSaveData, SAVE_SIZE, 1);
    gOptionMenu->cursor = gGameWork->unk4C0;
    YesNo_SetChoice(1);
}

void OptionMenu_Term(void) {
    s32 i;

    YesNo_Term();
    ScreenLine_Term();
    for (i = 0; i < 2; i++) {
        Movie_Close(&gOptionMenu->movie[i]);
    }
    Mem_Free(gOptionMenu->archive);
    Mem_Free(gOptionMenu);
}

void OptionMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gOptionMenu->tex[0], 0, 0x80);
    movie = &gOptionMenu->movie[1];
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gOptionMenu->texts, gOptionMenu->text, 0);
    Movie_FindClip(movie, "mc_Guide_eye_b", &ref);
    ScreenEye_Update(movie, &ref, &gOptionMenu->eye, 1);
    Movie_FindClip(movie, "mc_Guide_mouth_b", &ref);
    ScreenMouth_Update(movie, &ref, &gOptionMenu->mouth, 3);
    rect = (MovieRect){ 0, gOptionMenu->cursor * 32, 512, gOptionMenu->cursor * 32 + 32, 0 };
    {
        s32 x[ENTRIES] = { 0, -42, 0, 42, 64 };
        s32 y[ENTRIES] = { 0, 38, 76, 114, 210 };

        Movie_FindClip(movie, "mc_menu_text_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_menu_on", &ref);
        Movie_SetClipPos(movie, &ref, x[gOptionMenu->cursor], y[gOptionMenu->cursor]);
        if (gOptionMenu->flags & MENU_SAVE_LOAD) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
        }
    }
    {
        char names[ENTRIES][0xFF] = { "mc_text_1", "mc_text_2", "mc_text_3", "mc_text_4", "mc_text_5" };

        for (i = 0; i < ENTRIES; i++) {
            rect.left = 0;
            rect.top = i * 32;
            rect.right = 512;
            rect.bottom = rect.top + 32;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i == gOptionMenu->cursor) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                if (!(gOptionMenu->flags & MENU_SAVE_LOAD)) {
                    MovieRef on;

                    Movie_FindClip(movie, "mc_menu_text_on", &on);
                    Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref));
                }
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        MovieRect cell;
        char icons[ICONS][0xFF] = { "mc_icon_saveload", "mc_icon_controller", "mc_icon_screen", "mc_icon_sound" };

        for (i = 0; i < ICONS; i++) {
            cell.left = 0;
            cell.top = i * 64;
            cell.right = 64;
            cell.bottom = cell.top + 64;
            Movie_FindClip(movie, icons[i], &ref);
            if (!(gOptionMenu->flags & MENU_SAVE_LOAD) && gOptionMenu->cursor == i) {
                Movie_StepClipRect(movie, &ref, &gOptionMenu->iconTime, &gOptionMenu->iconCell, &cell, 4, 1, 6);
            } else {
                Movie_SetClipRect(movie, &ref, &cell);
            }
        }
    }
    {
        MovieRect off[2] = { { 0, 0, 256, 64 }, { 0, 64, 256, 128 } };
        char names[2][0xFF] = { "mc_saveload_off_text_save", "mc_saveload_off_text_load" };

        for (i = 0; i < 2; i++) {
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &off[i]);
            if (i == gOptionMenu->choice) {
                MovieRef on;

                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                Movie_FindClip(movie, "mc_saveload_on_text", &on);
                Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref));
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        MovieRect on[2] = { { 0, 0, 256, 64 }, { 0, 64, 256, 128 } };
        s32 x[2] = { 0, 182 };

        Movie_FindClip(movie, "mc_saveload_on_text", &ref);
        Movie_SetClipRect(movie, &ref, &on[gOptionMenu->choice]);
        Movie_FindClip(movie, "mc_saveload_on", &ref);
        Movie_SetClipPos(movie, &ref, x[gOptionMenu->choice], 0);
    }
    for (i = 0; i < 2; i++) {
        Movie_Draw(&gOptionMenu->movie[i]);
    }
    ScreenLine_Step();
    gOptionMenu->isReady = 1;
}

/* Shows and speaks the text of the entry, or of saving and loading. */
void OptionMenu_Say(void) {
    gOptionMenu->iconTime = 0;
    gOptionMenu->iconCell = 0;
    if (gOptionMenu->flags & MENU_SAVE_LOAD) {
        gOptionMenu->text = gOptionMenu->choice + TEXT_CHOICE;
    } else {
        gOptionMenu->text = gOptionMenu->cursor + TEXT_ENTRY;
    }
    SAY();
}

void OptionMenu_Step(void) {
    MovieRef ref;
    s32 i;

    if (--gOptionMenu->idle < 0) {
        Sound_Play(2, 0, 0x40, 0x40, 1);
        gOptionMenu->idle = rand() % IDLE_RANGE + IDLE_MIN;
    }
    if (gOptionMenu->text == TEXT_GREETING && gOptionMenu->isGreeted && Voice_GetStat() == VOICE_IS_OVER) {
        gOptionMenu->text = gOptionMenu->cursor + TEXT_ENTRY;
        SAY();
    }
    if (gOptionMenu->flags & MENU_SAVE_LOAD) {
        Movie_FindClip(&gOptionMenu->movie[1], "mc_menu_text_on", &ref);
        Movie_ChangeClip(&gOptionMenu->movie[1], &ref, MOVIE_CLIP_STOP);
    } else {
        Movie_FindClip(&gOptionMenu->movie[1], "mc_menu_text_on", &ref);
        Movie_ChangeClip(&gOptionMenu->movie[1], &ref, MOVIE_CLIP_PLAY);
    }
    for (i = 0; i < 2; i++) {
        Movie_Step(&gOptionMenu->movie[i]);
    }
}

/* Opens the window with a question. */
#define OPEN_WINDOW()     \
    YesNo_SetSmall(1);    \
    YesNo_SetTitle(0);    \
    YesNo_SetQuestion(1); \
    YesNo_Move(0);        \
    YesNo_SetChoice(1);   \
    ScreenVoice_Stop()

void OptionMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gOptionMenu->movie[1]) && gOptionMenu->isReady) {
        return;
    }
    if (gOptionMenu->flags & MENU_SAVE_LOAD) {
        if (gPad[0].repeat & PAD_LEFT) {
            gOptionMenu->choice--;
            if (gOptionMenu->choice < 0) {
                gOptionMenu->choice = CHOICE_LOAD;
            }
            OptionMenu_Say();
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_RIGHT) {
            gOptionMenu->choice++;
            if (gOptionMenu->choice > CHOICE_LOAD) {
                gOptionMenu->choice = CHOICE_SAVE;
            }
            OptionMenu_Say();
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            if (gOptionMenu->choice == CHOICE_SAVE) {
                gOptionMenu->state = STATE_ASK_SAVE;
                OPEN_WINDOW();
            } else if (gOptionMenu->choice == CHOICE_LOAD) {
                gOptionMenu->state = STATE_ASK_LOAD;
                OPEN_WINDOW();
            }
            gOptionMenu->flags |= MENU_SAVE_LOAD;
            gOptionMenu->leaveTime = WAIT_LEAVE;
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionMenu->flags &= ~MENU_SAVE_LOAD;
            OptionMenu_Say();
            PLAY_SE(SE_BACK);
            Movie_GotoLabel(&gOptionMenu->movie[1], "fr_saveload_out");
        }
    } else if (gPad[0].repeat & PAD_UP) {
        gOptionMenu->cursor--;
        if (gOptionMenu->cursor < 0) {
            gOptionMenu->cursor = ENTRIES - 1;
        }
        OptionMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gOptionMenu->cursor++;
        if (gOptionMenu->cursor >= ENTRIES) {
            gOptionMenu->cursor = 0;
        }
        OptionMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        if (gOptionMenu->cursor == ENTRY_SAVE_LOAD) {
            gOptionMenu->flags |= MENU_SAVE_LOAD;
            OptionMenu_Say();
            PLAY_SE(SE_OK);
            Movie_GotoLabel(&gOptionMenu->movie[1], "fr_saveload_in");
        } else if (gOptionMenu->cursor == ENTRY_BUTTON) {
            gGameWork->unk1C = OPTION_KIND_BUTTON;
            gOptionMenu->flags |= MENU_CHOSEN;
            gOptionMenu->flags |= MENU_LEAVE;
            gOptionMenu->leaveTime = WAIT_LEAVE;
            PLAY_SE(SE_OK);
            Movie_GotoLabel(&gOptionMenu->movie[1], "fr_select");
        } else if (gOptionMenu->cursor == ENTRY_SCREEN) {
            gGameWork->unk1C = OPTION_KIND_SCREEN;
            gOptionMenu->flags |= MENU_CHOSEN;
            gOptionMenu->flags |= MENU_LEAVE;
            gOptionMenu->leaveTime = WAIT_LEAVE;
            PLAY_SE(SE_OK);
            Movie_GotoLabel(&gOptionMenu->movie[1], "fr_select");
        } else if (gOptionMenu->cursor == ENTRY_SOUND) {
            gGameWork->unk1C = OPTION_KIND_SOUND;
            gOptionMenu->flags |= MENU_CHOSEN;
            gOptionMenu->flags |= MENU_LEAVE;
            gOptionMenu->leaveTime = WAIT_LEAVE;
            PLAY_SE(SE_OK);
            Movie_GotoLabel(&gOptionMenu->movie[1], "fr_select");
        } else {
            if (gGameWork->flags & GAME_FLAG_UNSAVED) {
                gOptionMenu->state = STATE_ASK_UNSAVED;
                gOptionMenu->flags |= MENU_ASKS_SAVE;
                gOptionMenu->flags |= MENU_LEAVE;
                OPEN_WINDOW();
                *isOn = 0;
            } else {
                ScreenFade_Out(0, 0, 0);
                *isOn = 0;
            }
            PLAY_SE(SE_BACK);
        }
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        if (gGameWork->flags & GAME_FLAG_UNSAVED) {
            gOptionMenu->state = STATE_ASK_UNSAVED;
            gOptionMenu->flags |= MENU_ASKS_SAVE;
            gOptionMenu->flags |= MENU_LEAVE;
            gOptionMenu->flags |= MENU_FLAG_10;
            OPEN_WINDOW();
            *isOn = 0;
        } else {
            ScreenFade_Out(0, 0, 0);
            *isOn = 0;
        }
        PLAY_SE(SE_BACK);
    }
}

#define SET_STATE_WAIT(next, time) \
    gOptionMenu->state = (next);   \
    gOptionMenu->wait = (time)

/* The next question; both orders occur. */
#define ASK_NEXT(next)           \
    YesNo_SetChoice(1);          \
    gOptionMenu->state = (next); \
    gOptionMenu->answer = 0

#define ASK_NEXT_2(next)     \
    gOptionMenu->answer = 0; \
    YesNo_SetChoice(1);      \
    gOptionMenu->state = (next)

#define WAIT_FOR_ANSWER()                   \
    gOptionMenu->answer = YesNo_Control(0); \
    gOptionMenu->wait = WAIT_ANSWER

#define IS_BUTTON() (gPad[0].pressed & (PAD_CROSS | PAD_START))

/* The window that saves and loads, like the one of save_screen.c. */
void OptionMenu_StepWindow(void) {
    if (gOptionMenu->state == STATE_OVER) {
        return;
    }
    gOptionMenu->message = -1;
    switch (gOptionMenu->state) {
        case STATE_ASK_UNSAVED:
#ifdef BT2_PC
            if (Mc_AutoSave()) {
                ScreenFade_Out(0, 0, 0);
                gOptionMenu->state = STATE_OVER;
                return;
            }
#endif
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            gOptionMenu->isReady = 0;
            gOptionMenu->message = 0x25;
            if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_SAVE_CHECK, WAIT);
                    gOptionMenu->answer = 0;
                    Mc_ResetStep();
                }
            } else if (gOptionMenu->answer < 0) {
                ASK_NEXT_2(STATE_ASK_LEAVE);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_ASK_SAVE:
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            gOptionMenu->isReady = 0;
            gOptionMenu->message = 0x1C;
#ifdef BT2_PC
            if (Mc_AutoSave()) {
                YesNo_SetQuestion(0);
                SET_STATE_WAIT(STATE_WRITTEN, WAIT_CARD);
                gOptionMenu->message = 0x1E;
                break;
            }
#endif
            if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_SAVE_CHECK, WAIT);
                    gOptionMenu->answer = 0;
                    Mc_ResetStep();
                }
            } else if (gOptionMenu->answer < 0) {
                ASK_NEXT(STATE_ASK_LEAVE);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_SAVE_CHECK:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0x22;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (gMcPort[0].type != CARD_PS2) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (gMcPort[0].result != 0) {
                        if (gGameWork->flags & GAME_FLAG_4) {
                            gGameWork->flags ^= GAME_FLAG_4;
                        } else {
                            Mc_CheckWait(0);
                            if (Mc_IsError(gMcPort[0].result)) {
                                SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                            } else {
                                gOptionMenu->state = STATE_CHANGED;
                                YesNo_SetChoice(1);
                                gGameWork->flags &= ~GAME_FLAG_400;
                            }
                        }
                    } else if (gMcPort[0].format == 0) {
                        gOptionMenu->state = STATE_ASK_FORMAT;
                        YesNo_SetChoice(1);
                    }
                }
            } else {
                gOptionMenu->message = 0x22;
                if (!Mc_CheckFiles(0, &gOptionMenu->save)) {
                    if (gMcPort[0].type != CARD_PS2) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (gMcPort[0].format == 0) {
                        gOptionMenu->state = STATE_ASK_FORMAT;
                        YesNo_SetChoice(1);
                    } else if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (gMcPort[0].result < 0) {
                        if (gMcPort[0].free < SAVE_CLUSTERS) {
                            SET_STATE_WAIT(STATE_NO_SPACE, WAIT_CARD);
                        } else {
                            gOptionMenu->state = STATE_SAVE_FIND;
                        }
                    }
                } else {
                    Mc_ResetStep();
                    gOptionMenu->state = STATE_NEEDED;
                }
            }
            break;
        case STATE_CHANGED:
            YesNo_SetQuestion(1);
            gOptionMenu->message = 0x18;
            if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_SAVE_CHECK, WAIT);
                    gOptionMenu->answer = 0;
                    Mc_CheckWait(0);
                }
            } else if (gOptionMenu->answer < -1) {
                ASK_NEXT_2(STATE_ASK_LEAVE);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_ASK_FORMAT:
            YesNo_SetQuestion(1);
            gOptionMenu->message = 0xD;
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                YesNo_SetQuestion(0);
                gOptionMenu->message = 5;
                SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                gOptionMenu->answer = 0;
            } else if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_FORMAT, WAIT);
                    gOptionMenu->answer = 0;
                }
            } else if (gOptionMenu->answer < 0) {
                ASK_NEXT_2(STATE_ASK_LEAVE);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_FORMAT:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0xC;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NOT_FORMATTED, WAIT_CARD);
                    }
                }
            } else {
                gOptionMenu->message = 0xC;
                if (!Mc_Format(0)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_NOT_FORMATTED, WAIT_CARD);
                    }
                } else {
                    SET_STATE_WAIT(STATE_FORMATTED, WAIT_CARD);
                }
            }
            break;
        case STATE_ASK_OVERWRITE:
            YesNo_SetQuestion(1);
            gOptionMenu->message = 0x15;
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                gOptionMenu->answer = 0;
            } else if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_WRITE, WAIT);
                    gOptionMenu->answer = 0;
                }
            } else if (gOptionMenu->answer < 0) {
                ASK_NEXT_2(STATE_ASK_LEAVE);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_CREATE:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0x12;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_SAVE_FAILED, WAIT_CARD);
                    }
                }
            } else {
                gOptionMenu->message = 0x12;
                if (!Mc_CreateSave(0, &gOptionMenu->save)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_SAVE_FAILED, WAIT_CARD);
                    }
                } else {
                    gOptionMenu->state = STATE_WRITE;
                }
            }
            break;
        case STATE_WRITE:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0x1D;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_SAVE_FAILED, WAIT_CARD);
                    }
                }
            } else {
                gOptionMenu->message = 0x1D;
                if (!Mc_Write(0, gSaveData, SAVE_SIZE, &gOptionMenu->save)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_SAVE_FAILED, WAIT_CARD);
                    }
                } else {
                    SET_STATE_WAIT(STATE_WRITTEN, WAIT_CARD);
                }
            }
            break;
        case STATE_ASK_LOAD:
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            gOptionMenu->message = 4;
            if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_LOAD_CHECK, WAIT);
                    gOptionMenu->answer = 0;
                    Mc_ResetStep();
                }
            } else if (gOptionMenu->answer < 0) {
                ASK_NEXT(STATE_ASK_LEAVE_LOAD);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_LOAD_CHECK:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0x22;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (gMcPort[0].type != CARD_PS2) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    }
                }
            } else {
                gOptionMenu->message = 0x22;
                if (!Mc_CheckFiles(0, &gOptionMenu->save)) {
                    if (gMcPort[0].type != CARD_PS2) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                    } else if (gMcPort[0].result < 0) {
                        gOptionMenu->state = STATE_LOAD_FIND;
                    }
                } else {
                    gOptionMenu->wait = WAIT;
                    gOptionMenu->state = STATE_LOAD;
                }
            }
            break;
        case STATE_LOAD_FIND:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0x22;
            if (!Mc_FindSave(0, 1)) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                }
            } else if (gMcPort[0].result == 1) {
                SET_STATE_WAIT(STATE_BROKEN, WAIT_CARD);
            } else {
                SET_STATE_WAIT(STATE_NO_SAVE, WAIT_CARD);
            }
            break;
        case STATE_SAVE_FIND:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0x22;
            if (!Mc_FindSave(0, 1)) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                }
            } else if (gMcPort[0].result == 1) {
                SET_STATE_WAIT(STATE_CREATE, WAIT);
            } else {
                SET_STATE_WAIT(STATE_CREATE, WAIT);
            }
            break;
        case STATE_LOAD:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 8;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_LOAD_FAILED, WAIT_CARD);
                    }
                }
            } else {
                gOptionMenu->message = 8;
                if (!Mc_Read(0, gOptionMenu->data, SAVE_SIZE, &gOptionMenu->save)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_LOAD_FAILED, WAIT_CARD);
                    }
                } else if (gMcPort[0].flags & MC_SIZE_WRONG) {
                    SET_STATE_WAIT(STATE_BROKEN, WAIT_CARD);
                } else if (Mc_Checksum((u32 *)gOptionMenu->data, SAVE_SIZE, 0)) {
                    SET_STATE_WAIT(STATE_BROKEN, WAIT_CARD);
                } else {
                    s32 kept;

                    memcpy(gSaveData, gOptionMenu->data, SAVE_SIZE);
                    ScreenOption_Apply();
                    kept = gGameWork->unk28;
                    GameWork_Reset();
                    gGameWork->unk28 = kept;
                    SET_STATE_WAIT(STATE_LOADED, WAIT_CARD);
                }
            }
            break;
        case STATE_LOADED:
            YesNo_SetQuestion(0);
            gGameWork->flags &= ~GAME_FLAG_UNSAVED;
            gGameWork->flags |= GAME_FLAG_800;
#ifdef BT2_PC
            Mc_SetOnCard();
#endif
            gOptionMenu->message = 0xA;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                gOptionMenu->state = STATE_CLOSE;
            } else if (--gOptionMenu->wait < 0) {
                gOptionMenu->state = STATE_CLOSE;
            }
            break;
        case STATE_LOAD_FAILED:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 9;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gOptionMenu->state = STATE_ASK_LEAVE_LOAD;
            }
            break;
        case STATE_NO_SPACE:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0x10;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                ASK_NEXT_2(STATE_ASK_LEAVE);
            }
            break;
        case STATE_BROKEN:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0x19;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gOptionMenu->state = STATE_ASK_LEAVE_LOAD;
            }
            break;
        case STATE_WRITTEN:
            YesNo_SetQuestion(0);
            gGameWork->flags |= GAME_FLAG_400;
            gGameWork->flags &= ~GAME_FLAG_UNSAVED;
            gOptionMenu->message = 0x1E;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                gOptionMenu->state = STATE_CLOSE;
            } else if (--gOptionMenu->wait < 0) {
                gOptionMenu->state = STATE_CLOSE;
            }
            break;
        case STATE_SAVE_FAILED:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0x1F;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                ASK_NEXT_2(STATE_ASK_LEAVE);
            }
            break;
        case STATE_FORMATTED:
            YesNo_SetQuestion(0);
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                gOptionMenu->answer = 0;
            } else if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0xE;
            } else {
                SET_STATE_WAIT(STATE_CREATE, WAIT);
            }
            break;
        case STATE_NOT_FORMATTED:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0xF;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                gOptionMenu->state = STATE_ASK_LEAVE;
                gOptionMenu->answer = 0;
                YesNo_SetChoice(1);
            }
            break;
        case STATE_NO_CARD:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 5;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                if (gOptionMenu->flags & MENU_ASKS_SAVE) {
                    gOptionMenu->state = STATE_ASK_LEAVE;
                    gOptionMenu->answer = 0;
                    YesNo_SetChoice(1);
                } else {
                    YesNo_SetChoice(1);
                    if (gOptionMenu->choice == CHOICE_SAVE) {
                        gOptionMenu->state = STATE_ASK_LEAVE;
                    } else {
                        gOptionMenu->state = STATE_ASK_LEAVE_LOAD;
                    }
                }
            }
            break;
        case STATE_NO_SAVE:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 7;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gOptionMenu->state = STATE_ASK_LEAVE_LOAD;
            }
            gGameWork->flags &= ~GAME_FLAG_400;
            break;
        case STATE_ASK_LEAVE:
            YesNo_SetQuestion(1);
            gOptionMenu->message = 0x2F;
            if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    gOptionMenu->state = STATE_CLOSE;
                    gOptionMenu->answer = 0;
                }
            } else if (gOptionMenu->answer < -1) {
                if (gOptionMenu->flags & MENU_SAVE_LOAD) {
                    gOptionMenu->state = STATE_ASK_SAVE;
                } else {
                    gOptionMenu->state = STATE_ASK_UNSAVED;
                }
                gOptionMenu->wait = WAIT;
                gOptionMenu->answer = 0;
                Mc_ResetStep();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_ASK_LEAVE_LOAD:
            YesNo_SetQuestion(1);
            gOptionMenu->message = 0x30;
            if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    gOptionMenu->state = STATE_CLOSE;
                    gOptionMenu->answer = 0;
                }
            } else if (gOptionMenu->answer < -1) {
                SET_STATE_WAIT(STATE_ASK_LOAD, WAIT);
                gOptionMenu->answer = 0;
                Mc_ResetStep();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            YesNo_Control(0);
            gOptionMenu->state = STATE_CLOSING;
            break;
        case STATE_CLOSING:
            YesNo_Control(0);
            if (gOptionMenu->flags & MENU_SAVE_LOAD) {
                gOptionMenu->flags ^= MENU_SAVE_LOAD;
            }
            if (YesNo_IsClosed()) {
                if (gOptionMenu->flags & MENU_LEAVE) {
                    ScreenFade_Out(0, 0, 0);
                    gOptionMenu->state = STATE_OVER;
                } else {
                    gOptionMenu->isReady = 1;
                    gOptionMenu->state = STATE_OVER;
                    Movie_GotoLabel(&gOptionMenu->movie[1], "fr_saveload_out");
                    OptionMenu_Say();
                }
            }
            break;
        case STATE_NEEDED:
            YesNo_SetQuestion(0);
            gOptionMenu->message = 0x22;
            if (!Mc_GetNeeded(0, &gOptionMenu->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                } else if (gMcPort[0].format == 0) {
                    gOptionMenu->state = STATE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                }
            } else if (gMcPort[0].size > 0) {
                if (gMcPort[0].free < gMcPort[0].size) {
                    SET_STATE_WAIT(STATE_NO_SPACE, WAIT_CARD);
                } else {
                    SET_STATE_WAIT(STATE_ASK_REPAIR, WAIT);
                    YesNo_SetChoice(1);
                }
            } else {
                SET_STATE_WAIT(STATE_ASK_OVERWRITE, WAIT);
                YesNo_SetChoice(1);
            }
            break;
        case STATE_ASK_REPAIR:
            YesNo_SetQuestion(1);
            gOptionMenu->message = 0x15;
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(STATE_NO_CARD, WAIT_CARD);
                gOptionMenu->answer = 0;
            } else if (gOptionMenu->answer > 0) {
                if (--gOptionMenu->wait < 0) {
                    SET_STATE_WAIT(STATE_REPAIR, WAIT);
                    gOptionMenu->answer = 0;
                }
            } else if (gOptionMenu->answer < 0) {
                ASK_NEXT(STATE_ASK_LEAVE);
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_REPAIR:
            YesNo_SetQuestion(0);
            if (--gOptionMenu->wait >= 0) {
                gOptionMenu->message = 0x1D;
                if (Mc_GetInfo(0) && gOptionMenu->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_SAVE_FAILED, WAIT_CARD);
                    }
                }
            } else {
                gOptionMenu->message = 0x1D;
                if (!Mc_CreateSave(0, &gOptionMenu->save)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_SAVE_FAILED, WAIT_CARD);
                    }
                } else {
                    gOptionMenu->state = STATE_WRITE;
                }
            }
            break;
    }
    YesNo_SetMessage(gOptionMenu->message);
    YesNo_Draw(1);
}

s32 OptionMenu_Run(s32 part) {
    s32 isOn = 1;

    OptionMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        OptionMenu_Step();
        OptionMenu_Draw();
        Text_Draw();
        if (gOptionMenu->state != STATE_OVER) {
            OptionMenu_StepWindow();
        }
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && gOptionMenu->text == TEXT_GREETING && !gOptionMenu->isGreeted &&
            Movie_TakesPad(&gOptionMenu->movie[1])) {
            gOptionMenu->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            if (!isOn) {
                gGameWork->flags &= ~GAME_FLAG_UNSAVED;
            }
            break;
        } else if ((gOptionMenu->flags & (MENU_CHOSEN | MENU_LEAVE)) == (MENU_CHOSEN | MENU_LEAVE)) {
            if (gOptionMenu->leaveTime-- == 0) {
                ScreenFade_Out(0, 0, 0);
                gGameWork->unk4C0 = gOptionMenu->cursor;
            }
        } else if (gOptionMenu->state == STATE_OVER) {
            OptionMenu_Control(&isOn);
        }
    }
    OptionMenu_Term();
    VifList_Reset();
    return isOn;
}
