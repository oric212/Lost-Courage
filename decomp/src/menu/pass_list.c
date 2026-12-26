#include "common.h"
#include "menu/pass_screen.h"
#include "screen/chara_edit.h"
#include "sys/adx.h"
#include "sys/spu_mem.h"

/* The list of the characters that came from passwords. They can be looked at and deleted, which is then saved. */

#define LIST_MOVIES 2
#define LIST_TEXTURES 12
#define LIST_REPEAT 6 /* pictures between two steps of the cursor */

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    u32 *names; /* 0x10 */
    u32 *forms;
    u32 *windowTexts;
    s32 message;
    s32 state; /* 0x20: SAVE_* or LIST_*, 0: the player has control */
    s32 wait;
    McSave save;
    Movie movie[LIST_MOVIES];      /* 0x448: background, screen */
    ScreenTex *tex[LIST_TEXTURES]; /* 0x498 */
    MoviePic *picture[19];         /* 0x4C8 */
    MoviePic *backPicture[3];      /* 0x514 */
    s32 cursor;                    /* 0x520 */
    s32 top;
    s32 answer; /* what the player chose in the window: 1 yes, below 0 no */
    s32 flags;
    s32 time; /* 0x530 */
    s32 text; /* what the guide says */
    f32 backX;
    s32 eye; /* 0x53C: frames of the faces */
    s32 mouth;
    s32 eye2;
    s32 mouth2;
    s32 repeat; /* 0x54C */
} PassList; /* 0x550 */

/* PassList.flags */
#define LIST_SAVED 1 /* guess */
#define LIST_LEAVE 2
#define LIST_GUIDE_2 4
#define LIST_HAS_SPOKEN 8
#define LIST_CHANGED 0x40 /* a character was deleted */
#define LIST_VIEW 0x80    /* the chosen character is shown */
#define LIST_VIEW_LOADS 0x100
#define LIST_VIEW_READY 0x200

/* Further values of PassList.state. */
#define LIST_ASK_DELETE 25
#define LIST_CLOSE 26
#define LIST_CLOSING 27

PassList *gPassList = NULL;

#define TEX(i, clut) TEX_PICTURE(gPassList->tex[i], clut)

void PassList_Init(s32 part) {
    s32 i;

    gPassList = Mem_Alloc(sizeof(PassList));
    memset(gPassList, 0, sizeof(PassList));
    if (PASS_FLAGS & PASS_GUIDE_2) {
        gPassList->flags |= LIST_GUIDE_2;
    }
    gPassList->file = ARCHIVE_PART(gDataFile, part);
    gPassList->archive = func_002B24C8(gPassList->file, NULL, 0);
    for (i = 0; i < LIST_TEXTURES; i++) {
        s32 parts[LIST_TEXTURES] = { 4, 10, 11, 12, 13, 15, 16, 2, 6, 7, 8, 14 };

        TexFile_Fix(&gPassList->tex[i], ARCHIVE_PART(gPassList->archive, parts[i]),
                    ARCHIVE_PART(gPassList->archive, parts[i]));
    }
    gPassList->picture[9] = TEX(7, 0);
    if (gPassList->flags & LIST_GUIDE_2) {
        gPassList->picture[0] = TEX(9, 0);
        gPassList->picture[1] = TEX(9, 0);
        gPassList->picture[2] = TEX(9, 0);
    } else {
        gPassList->picture[3] = TEX(8, 0);
        gPassList->picture[4] = TEX(8, 0);
        gPassList->picture[5] = TEX(8, 0);
    }
    gPassList->picture[7] = TEX(10, 1);
    gPassList->picture[8] = TEX(1, 0);
    gPassList->picture[6] = TEX(10, 0);
    gPassList->picture[10] = TEX(6, 0);
    gPassList->picture[16] = TEX(4, 0);
    gPassList->picture[17] = TEX(4, 1);
    gPassList->picture[15] = TEX(2, 0);
    gPassList->picture[18] = TEX(3, 0);
    gPassList->backPicture[2] = TEX(0, 1);
    gPassList->backPicture[1] = TEX(0, 0);
    gPassList->backPicture[0] = TEX(0, 2);
    Movie_Open(&gPassList->movie[0], (u8 *)ARCHIVE_PART(gPassList->archive, 5), gPassList->backPicture);
    Movie_SetRate(&gPassList->movie[0], 60);
    Movie_Open(&gPassList->movie[1], (u8 *)ARCHIVE_PART(gPassList->archive, 1), gPassList->picture);
    Movie_SetRate(&gPassList->movie[1], 60);
    gPassList->names = ARCHIVE_PART(gPassList->archive, 23);
    gPassList->forms = ARCHIVE_PART(gPassList->archive, 24);
    gPassList->texts = ARCHIVE_PART(gPassList->archive, 9);
    gPassList->voiceTexts = ARCHIVE_PART(gPassList->archive, 3);
    gPassList->windowTexts = ARCHIVE_PART(gPassList->archive, 17);
    YesNo_Init(ARCHIVE_PART(gPassList->archive, 18), gPassList->windowTexts);
    gPassList->save.icon[0] = ARCHIVE_PART(gPassList->archive, 25);
    gPassList->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gPassList->save.title, SAVE_TITLE);
    gPassList->save.titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gPassList->save, "DBZT2", -1, -1, 1);
    gPassList->text = -1;
}

void PassList_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < LIST_MOVIES; i++) {
        Movie_Close(&gPassList->movie[i]);
    }
    Mem_Free(gPassList->archive);
    Mem_Free(gPassList);
}

void PassList_StepMovies(void) {
    s32 i;

    if (gPassList->repeat > 0) {
        gPassList->repeat--;
    }
    for (i = 0; i < LIST_MOVIES; i++) {
        Movie_Step(&gPassList->movie[i]);
    }
}

void PassList_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char name[32];
    Movie *movie;
    s32 i;
    s32 y;

    movie = &gPassList->movie[0];
    rect.left = 0;
    rect.top = 0;
    rect.right = 512;
    rect.bottom = 256;
    Movie_FindClip(movie, "mc_bg", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gPassList->backX, NULL, -0.25f, 0.0f);
    movie = &gPassList->movie[1];
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gPassList->texts, gPassList->text, 1);
    if (gPassList->flags & LIST_GUIDE_2) {
        Movie_FindClip(movie, "mc_guide_eye_v1", &ref);
        ScreenEye_Update(movie, &ref, &gPassList->eye2, 1);
        Movie_FindClip(movie, "mc_guide_mouth_v1", &ref);
        ScreenMouth_Update(movie, &ref, &gPassList->mouth2, 3);
    } else {
        Movie_FindClip(movie, "mc_guide_eye", &ref);
        ScreenEye_Update(movie, &ref, &gPassList->eye, 1);
        Movie_FindClip(movie, "mc_guide_mouth", &ref);
        ScreenMouth_Update(movie, &ref, &gPassList->mouth, 3);
    }
    for (i = 0; i < PASS_LINES; i++) {
        sprintf(name, "mc_memory_name_%d", i);
        Movie_FindClip(movie, name, &ref);
        if (SaveChara_IsUsed(&PASS_CHARA(gPassList->top + i))) {
            ScreenText_DrawFit225(movie, &ref, 0, 0, gPassList->names, PASS_CHARA(gPassList->top + i).chara, 0);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
        sprintf(name, "mc_memory_form_%d", i);
        Movie_FindClip(movie, name, &ref);
        if (SaveChara_IsUsed(&PASS_CHARA(gPassList->top + i))) {
            ScreenText_DrawFit212(movie, &ref, 0, 0, gPassList->forms, PASS_CHARA(gPassList->top + i).chara, 0);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    }
    Movie_FindClip(movie, "mc_memory_csr_on", &ref);
    Movie_SetClipPos(movie, &ref, 0, (gPassList->cursor - gPassList->top) * 58);
    Movie_FindClip(movie, "mc_arrow_memory", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    Movie_FindClip(movie, "mc_yazirusi_t", &ref);
    if (gPassList->top <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    rect.left = 32;
    rect.top = 0;
    rect.right = 64;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_yazirusi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gPassList->top >= PASS_CHARAS - PASS_LINES) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    y = (u32)(gPassList->top * 187.52f / 10.0f);
    Movie_FindClip(movie, "mc_ber", &ref);
    Movie_SetClipScale(movie, &ref, 1.0f, 1.7579998f);
    Movie_SetClipPos(movie, &ref, 0, y);
    for (i = 0; i < LIST_MOVIES; i++) {
        Movie_Draw(&gPassList->movie[i]);
    }
    Text_Draw();
}

void PassList_Speak(void) {
    if (Movie_GetFlags(&gPassList->movie[1]) & MOVIE_SOUND) {
        ScreenVoice_Play(gPassList->voiceTexts, PASS_VOICE, PASS_VOICE_2, 0, gPassList->text);
    }
}

void PassList_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gPassList->movie[1])) {
        return;
    }
    if (gPassList->state > 0) {
        return;
    }
    if ((gPad[0].repeat & PAD_UP) && gPassList->repeat <= 0) {
        gPassList->cursor--;
        if (gPassList->cursor < 0) {
            gPassList->cursor = 0;
        } else {
            PLAY_SE(SE_MOVE);
        }
        if (gPassList->cursor < gPassList->top) {
            gPassList->top = gPassList->cursor;
        }
        gPassList->repeat = LIST_REPEAT;
    } else if ((gPad[0].repeat & PAD_DOWN) && gPassList->repeat <= 0) {
        gPassList->cursor++;
        if (gPassList->cursor >= PASS_CHARAS) {
            gPassList->cursor = PASS_CHARAS - 1;
        } else {
            PLAY_SE(SE_MOVE);
        }
        if (gPassList->top < gPassList->cursor - (PASS_LINES - 1)) {
            gPassList->top = gPassList->cursor - (PASS_LINES - 1);
        }
        gPassList->repeat = LIST_REPEAT;
    } else if (gPad[0].repeat & (PAD_L1 | PAD_LEFT)) {
        if (gPassList->top > 0) {
            gPassList->top -= PASS_LINES;
            gPassList->cursor -= PASS_LINES;
            while (gPassList->top < 0) {
                gPassList->top++;
                gPassList->cursor++;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPassList->cursor > 0) {
            gPassList->cursor = 0;
            PLAY_SE(SE_MOVE);
        }
    } else if (gPad[0].repeat & (PAD_R1 | PAD_RIGHT)) {
        if (gPassList->top < PASS_CHARAS - PASS_LINES) {
            gPassList->top += PASS_LINES;
            gPassList->cursor += PASS_LINES;
            while (gPassList->top > PASS_CHARAS - PASS_LINES) {
                gPassList->top--;
                gPassList->cursor--;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPassList->cursor < PASS_CHARAS - 1) {
            gPassList->cursor = PASS_CHARAS - 1;
            PLAY_SE(SE_MOVE);
        }
    } else if (gPad[0].repeat & PAD_L2) {
        if (gPassList->cursor > 0) {
            gPassList->cursor = 0;
            gPassList->top = 0;
            PLAY_SE(SE_MOVE);
        }
    } else if (gPad[0].repeat & PAD_R2) {
        if (gPassList->cursor < PASS_CHARAS - 1) {
            gPassList->cursor = PASS_CHARAS - 1;
            gPassList->top = PASS_CHARAS - PASS_LINES;
            PLAY_SE(SE_MOVE);
        }
    } else if (gPad[0].pressed & PAD_START) {
        if (SaveChara_IsUsed(&PASS_CHARA(gPassList->cursor))) {
            gPassList->state = LIST_ASK_DELETE;
            YesNo_Move(0);
            YesNo_SetChoice(1);
            YesNo_SetSmall(1);
            YesNo_SetTitle(0);
            ScreenVoice_Stop();
            PLAY_SE(SE_OK);
        } else {
            PLAY_SE(SE_NO);
        }
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        *isOn = 0;
        PLAY_SE(SE_BACK);
        if (gPassList->flags & LIST_CHANGED) {
            gPassList->state = SAVE_ASK;
            YesNo_Move(0);
            YesNo_SetChoice(1);
            YesNo_SetSmall(1);
            YesNo_SetTitle(0);
        } else {
            gPassList->flags |= LIST_LEAVE;
        }
    } else if (gPad[0].pressed & PAD_CROSS) {
        if (SaveChara_IsUsed(&PASS_CHARA(gPassList->cursor))) {
            gPassList->flags |= LIST_VIEW;
            PLAY_SE(SE_OK);
        } else {
            PLAY_SE(SE_NO);
        }
    }
}

#define SET_STATE_WAIT(next, time) \
    gPassList->state = (next);     \
    gPassList->wait = (time)

/* Waits for the answer; after "no" the player is asked whether to leave without saving. */
#define ASK_REST()                            \
    if (gPassList->answer < 0) {              \
        YesNo_SetChoice(1);                   \
        gPassList->state = SAVE_ASK_LEAVE;    \
        gPassList->answer = 0;                \
    } else {                                  \
        gPassList->answer = YesNo_Control(0); \
        gPassList->wait = SAVE_WAIT_ANSWER;   \
    }

#define WAIT_BUTTON()                                \
    if (gPad[0].pressed & (PAD_CROSS | PAD_START)) { \
        PLAY_SE(SE_OK);                              \
        YesNo_SetChoice(1);                          \
        gPassList->state = SAVE_ASK_LEAVE;           \
    }

/* The window that saves the game, one step for each picture. The same steps as SaveScreen_Step. */
void PassList_Save(void) {
    if (gPassList->state == SAVE_OVER) {
        return;
    }
    switch (gPassList->state) {
    case SAVE_ASK:
#ifdef BT2_PC
        if (Mc_AutoSave()) {
            gPassList->state = SAVE_OVER;
            gPassList->flags |= LIST_SAVED;
            gPassList->flags |= LIST_LEAVE;
            gPassList->time = MENU_LEAVE_TIME;
            return;
        }
#endif
        YesNo_SetQuestion(1);
        gPassList->message = 0x1C;
        if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK, SAVE_WAIT);
                gPassList->answer = 0;
                Mc_ResetStep();
            }
        } else ASK_REST();
        break;
    case SAVE_CHECK:
        YesNo_SetQuestion(0);
        if (--gPassList->wait >= 0) {
            gPassList->message = 0x22;
            if (Mc_GetInfo(0) && gPassList->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].result != 0) {
                    if (gGameWork->flags & 4) {
                        gGameWork->flags ^= 4;
                    } else {
                        Mc_CheckWait(0);
                        if (Mc_IsError(gMcPort[0].result)) {
                            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                        } else {
                            gPassList->state = SAVE_CHANGED;
                            YesNo_SetChoice(1);
                        }
                    }
                } else if (gMcPort[0].format == 0) {
                    gPassList->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                }
            }
        } else {
            gPassList->message = 0x22;
            if (!Mc_CheckFiles(0, &gPassList->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].format == 0) {
                    gPassList->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].result < 0) {
                    if (gMcPort[0].free < SAVE_CLUSTERS) {
                        SET_STATE_WAIT(SAVE_NO_SPACE, SAVE_WAIT_ERROR);
                    } else {
                        gPassList->state = SAVE_FIND;
                    }
                }
            } else {
                Mc_ResetStep();
                gPassList->state = SAVE_NEEDED;
            }
        }
        break;
    case SAVE_CHANGED:
        YesNo_SetQuestion(1);
        gPassList->message = 0x18;
        if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK, SAVE_WAIT);
                gPassList->answer = 0;
                Mc_CheckWait(0);
            }
        } else if (gPassList->answer < -1) {
            YesNo_SetChoice(1);
            gPassList->state = SAVE_ASK_LEAVE;
            gPassList->answer = 0;
        } else {
            gPassList->answer = YesNo_Control(0);
            gPassList->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_ASK_FORMAT:
        YesNo_SetQuestion(1);
        gPassList->message = 0xD;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            YesNo_SetQuestion(0);
            gPassList->message = 5;
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassList->answer = 0;
        } else if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                SET_STATE_WAIT(SAVE_FORMAT, SAVE_WAIT);
                gPassList->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_FORMAT:
        YesNo_SetQuestion(0);
        if (--gPassList->wait >= 0) {
            gPassList->message = 0xC;
            if (Mc_GetInfo(0) && gPassList->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED, SAVE_WAIT_ERROR);
                }
            }
        } else {
            gPassList->message = 0xC;
            if (!Mc_Format(0)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED, SAVE_WAIT_ERROR);
                }
            } else {
                SET_STATE_WAIT(SAVE_FORMATTED, SAVE_WAIT_ERROR);
            }
        }
        break;
    case SAVE_ASK_OVERWRITE:
        YesNo_SetQuestion(1);
        gPassList->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassList->answer = 0;
        } else if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                SET_STATE_WAIT(SAVE_WRITE, SAVE_WAIT);
                gPassList->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_CREATE:
        YesNo_SetQuestion(0);
        if (--gPassList->wait >= 0) {
            gPassList->message = 0x1D;
            if (Mc_GetInfo(0) && gPassList->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            }
        } else {
            gPassList->message = 0x1D;
            if (!Mc_CreateSave(0, &gPassList->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            } else {
                gPassList->state = SAVE_WRITE;
            }
        }
        break;
    case SAVE_WRITE:
        YesNo_SetQuestion(0);
        if (--gPassList->wait >= 0) {
            gPassList->message = 0x1D;
            if (Mc_GetInfo(0) && gPassList->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            }
        } else {
            gPassList->message = 0x1D;
            Mc_Checksum((u32 *)gSaveData, SAVE_SIZE, 1);
            if (!Mc_Write(0, gSaveData, SAVE_SIZE, &gPassList->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            } else {
                PLAY_SE(SE_SAVED);
                SET_STATE_WAIT(SAVE_WRITTEN, SAVE_WAIT_ERROR);
            }
        }
        break;
    case SAVE_FIND:
        YesNo_SetQuestion(0);
        gPassList->message = 0x22;
        if (!Mc_FindSave(0, 1)) {
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            }
        } else if (gMcPort[0].result == 1) {
            SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
        } else {
            SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
        }
        break;
    case SAVE_NO_SPACE:
        YesNo_SetQuestion(0);
        gPassList->message = 0x10;
        WAIT_BUTTON();
        break;
    case SAVE_WRITTEN:
        YesNo_SetQuestion(0);
        gGameWork->flags &= ~1;
        gPassList->message = 0x1E;
#ifdef BT2_PC
        gGameWork->flags |= GAME_FLAG_ON_CARD;
#endif
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            gPassList->state = SAVE_CLOSE;
        }
        break;
    case SAVE_FAILED:
        YesNo_SetQuestion(0);
        gPassList->message = 0x1F;
        WAIT_BUTTON();
        break;
    case SAVE_FORMATTED:
        YesNo_SetQuestion(0);
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassList->answer = 0;
        } else if (--gPassList->wait >= 0) {
            gPassList->message = 0xE;
        } else {
            SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
        }
        break;
    case SAVE_NOT_FORMATTED:
        YesNo_SetQuestion(0);
        gPassList->message = 0xF;
        WAIT_BUTTON();
        break;
    case SAVE_NO_CARD:
        YesNo_SetQuestion(0);
        gPassList->message = 5;
        WAIT_BUTTON();
        break;
    case SAVE_STATE_6:
        break;
    case SAVE_ASK_LEAVE:
        YesNo_SetQuestion(1);
        gPassList->message = 0x2F;
        if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                gPassList->state = SAVE_CLOSE;
                gPassList->answer = 0;
            }
        } else if (gPassList->answer < -1) {
            SET_STATE_WAIT(SAVE_ASK, SAVE_WAIT);
            gPassList->answer = 0;
            Mc_ResetStep();
        } else {
            gPassList->answer = YesNo_Control(0);
            gPassList->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gPassList->state = SAVE_CLOSING;
        break;
    case SAVE_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gPassList->state = SAVE_OVER;
            gPassList->flags |= LIST_SAVED;
            gPassList->flags |= LIST_LEAVE;
            gPassList->time = MENU_LEAVE_TIME;
        }
        break;
    case LIST_ASK_DELETE:
        YesNo_SetQuestion(1);
        gPassList->message = 0x26;
        if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                SaveChara_Clear(&PASS_CHARA(gPassList->cursor));
                gPassList->flags |= LIST_CHANGED;
                gPassList->state = LIST_CLOSE;
                gPassList->answer = 0;
            }
        } else if (gPassList->answer < 0) {
            gPassList->state = LIST_CLOSE;
            gPassList->answer = 0;
        } else {
            gPassList->answer = YesNo_Control(0);
            gPassList->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case LIST_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gPassList->state = LIST_CLOSING;
        break;
    case LIST_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gPassList->state = SAVE_OVER;
        }
        break;
    case SAVE_NEEDED:
        YesNo_SetQuestion(0);
        gPassList->message = 0x22;
        if (!Mc_GetNeeded(0, &gPassList->save)) {
            if (gMcPort[0].type != CARD_PS2) {
                SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            } else if (gMcPort[0].format == 0) {
                gPassList->state = SAVE_ASK_FORMAT;
                YesNo_SetChoice(1);
            } else if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            }
        } else if (gMcPort[0].size > 0) {
            if (gMcPort[0].free < gMcPort[0].size) {
                SET_STATE_WAIT(SAVE_NO_SPACE, SAVE_WAIT_ERROR);
            } else {
                SET_STATE_WAIT(SAVE_ASK_REPAIR, SAVE_WAIT);
                YesNo_SetChoice(1);
            }
        } else {
            SET_STATE_WAIT(SAVE_ASK_OVERWRITE, SAVE_WAIT);
            YesNo_SetChoice(1);
        }
        break;
    case SAVE_ASK_REPAIR:
        YesNo_SetQuestion(1);
        gPassList->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassList->answer = 0;
        } else if (gPassList->answer > 0) {
            if (--gPassList->wait < 0) {
                SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
                gPassList->answer = 0;
            }
        } else ASK_REST();
        break;
    }
    YesNo_SetMessage(gPassList->message);
    YesNo_Draw(1);
}

/* Shows the chosen character on the screen of chara_edit.c, once its file is loaded. */
void PassList_View(void) {
    s32 isOn = 1;
    s32 kind;

    if (!(gPassList->flags & LIST_VIEW_LOADS)) {
        gPassList->flags |= LIST_VIEW_LOADS;
        File_LoadStep(gGameWork->fileBase + 0xE, NULL, 1);
        ScreenFade_Out(0, 0, 0);
        return;
    }
    if (!(gPassList->flags & LIST_VIEW_READY)) {
        s32 *file = &gFileLoadStep;

        if ((*file = File_LoadStep(0, NULL, 0)) != 0) {
            gPassList->flags |= LIST_VIEW_READY;
            gGameWork->edit.idx = gPassList->cursor + PASS_CHARA_FIRST;
            kind = gGameWork->unk1C;
            gGameWork->unk1C = SCREEN_KIND_29;
            while (isOn) {
                switch (gGameWork->unk1C) {
                case SCREEN_KIND_29:
                    CharaEdit_Run(1);
                    isOn = 0;
                    break;
                }
            }
            gGameWork->unk1C = kind;
            gPassList->flags &= ~LIST_VIEW;
            gPassList->flags &= ~LIST_VIEW_LOADS;
            gPassList->flags &= ~LIST_VIEW_READY;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)gFileLoadStep);
            gFileLoadStep = 0;
        }
    }
}

s32 PassList_Run(s32 part) {
    s32 isOn = 1;

    PassList_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        PassList_StepMovies();
        PassList_Draw();
        PassList_Save();
        PassList_Speak();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver()) {
            if (!(gPassList->flags & LIST_HAS_SPOKEN)) {
                gPassList->flags |= LIST_HAS_SPOKEN;
                gPassList->text = 11;
                ScreenVoice_Play(gPassList->voiceTexts, PASS_VOICE, PASS_VOICE_2, 0, gPassList->text);
            }
        }
        if (gPassList->flags & LIST_VIEW) {
            PassList_View();
            continue;
        }
        if (ScreenFade_IsOut() && (gPassList->flags & LIST_LEAVE)) {
            Voice_FadeOut();
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            if (gPassList->flags & LIST_LEAVE) {
                break;
            }
            ScreenFade_In(0, 0, 0);
        }
        if (gPassList->flags & LIST_LEAVE) {
            if (gPassList->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            PassList_Control(&isOn);
        }
    }
    PassList_Term();
    VifList_Reset();
    return isOn;
}

/* The mode for passwords; returns 0 when the player leaves it. */
s32 PassMode_Run(void) {
    s32 isDone = 0;
    s32 ret = 1;

    if (gDataFile == NULL) {
        File_LoadStep(gGameWork->fileBase + 0xB, NULL, 1);
        while ((gDataFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    func_00298158(0);
    Bgm_Play(PASS_BGM);
    SpuMem_Push();
    Sound_LoadBank(0x33E7, NULL);
    do {
        switch (gGameWork->unk1C) {
        case PASS_KIND_MENU:
            if (!PassMenu_Run(1)) {
                ret = 0;
                isDone = 1;
                gGameWork->unk1C = MENU_MODE_MAIN;
            }
            break;
        case PASS_KIND_INPUT:
            PassInput_Run(2);
            gGameWork->unk1C = PASS_KIND_MENU;
            break;
        case PASS_KIND_LIST:
            PassList_Run(3);
            gGameWork->unk1C = PASS_KIND_MENU;
            break;
        }
    } while (!isDone);
    Adx_StopAll();
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gDataFile);
    gDataFile = NULL;
    return ret;
}
