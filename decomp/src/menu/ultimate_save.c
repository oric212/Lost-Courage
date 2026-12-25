#include "common.h"
#include "menu/ultimate.h"
#include "screen/yes_no.h"
#include "sys/mc.h"

/* Ultimate Battle, behind a course: the window that saves the game. */

#define SAVE_TITLE                                                                               \
    "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h" \
    "\202b\202g\202h\202Q"
#define SAVE_MOVIES 1
#define SAVE_SIZE 0x4000
#define SAVE_ICON_SIZE 0xD74E
#define SAVE_CLUSTERS 75 /* what a new save needs */
#define CARD_PS2 2
#define WAIT 120
#define WAIT_ANSWER 12
#define LEAVE_WAIT 15

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts;            /* 8 */
    Movie movie[SAVE_MOVIES]; /* 0xC */
    PictureTex *back;      /* 0x34 */
    MoviePic *picture[4];  /* 0x38 */
    s32 flags;             /* 0x48 */
    s32 leaveWait;         /* until the screen gets dark */
    s32 state;             /* 0x50: STATE_* */
    s32 wait;
    s32 message;
    s32 answer;
    McSave save; /* 0x60 */
} UltimateSaveWork; /* 0x480 */

/* UltimateSaveWork.flags */
#define SAVE_DONE 1
#define SAVE_LEAVE 2

enum {
    STATE_OVER,
    STATE_NO_CARD,
    STATE_NO_SAVE, /* nothing sets it */
    STATE_NO_SPACE,
    STATE_4,
    STATE_FIND,
    STATE_CLOSE,
    STATE_CLOSING,
    STATE_OPEN,
    STATE_ASK_SAVE,
    STATE_CHECK,
    STATE_ASK_OVERWRITE,
    STATE_CREATE,
    STATE_WRITE,
    STATE_WRITTEN,
    STATE_FAILED,
    STATE_ASK_FORMAT,
    STATE_FORMAT,
    STATE_FORMATTED,
    STATE_NOT_FORMATTED,
    STATE_CHANGED, /* another card */
    STATE_ASK_LEAVE,
    STATE_NEEDED,
    STATE_ASK_REPAIR /* guess */
};

#define GAME_FLAG_4 4

UltimateSaveWork *gUltimateSave = NULL;

char *strcpy(char *to, const char *from);

#define LOAD_TEX(part)                                             \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateSave->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void UltimateSave_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gUltimateSave = Mem_Alloc(sizeof(UltimateSaveWork));
    memset(gUltimateSave, 0, sizeof(UltimateSaveWork));
    gUltimateSave->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateSave->archive = func_002B24C8(gUltimateSave->file, NULL, 0);
    LOAD_TEX(15);
    gUltimateSave->back = (PictureTex *)tex;
    LOAD_TEX(17);
    gUltimateSave->picture[1] = TEX_PICTURE(tex, 0);
    gUltimateSave->picture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    gUltimateSave->picture[2] = TEX_PICTURE(tex, 0);
    movie = &gUltimateSave->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateSave->archive, 16), gUltimateSave->picture);
    Movie_SetRate(movie, 60);
    gUltimateSave->texts = ARCHIVE_PART(gUltimateSave->archive, 30);
    YesNo_Init(ARCHIVE_PART(gUltimateSave->archive, 22), gUltimateSave->texts);
    gUltimateSave->state = STATE_OPEN;
    gUltimateSave->message = -1;
    gUltimateSave->save.icon[0] = ARCHIVE_PART(gUltimateSave->archive, 31);
    gUltimateSave->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gUltimateSave->save.title, SAVE_TITLE);
    gUltimateSave->save.titleBreak = 24;
    Mc_SetNames(&gUltimateSave->save, "DBZT2", -1, -1, 1);
    Mc_Checksum((u32 *)gSaveData, SAVE_SIZE, 1);
}

void UltimateSave_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < SAVE_MOVIES; i++) {
        Movie_Close(&gUltimateSave->movie[i]);
    }
    Mem_Free(gUltimateSave->archive);
    Mem_Free(gUltimateSave);
}

void UltimateSave_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;

    Picture_Draw(gUltimateSave->back, 0, 0x80);
    movie = &gUltimateSave->movie[0];
    Movie_FindClip(movie, "mc_halo", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    for (i = 0; i < SAVE_MOVIES; i++) {
        Movie_Draw(&gUltimateSave->movie[i]);
    }
}

void UltimateSave_Step(void) {
    s32 i;

    for (i = 0; i < SAVE_MOVIES; i++) {
        Movie_Step(&gUltimateSave->movie[i]);
    }
}

#define SET_STATE_WAIT(next, time)   \
    gUltimateSave->state = (next); \
    gUltimateSave->wait = (time)

#define ASK_LEAVE()                         \
    YesNo_SetChoice(1);                     \
    gUltimateSave->state = STATE_ASK_LEAVE; \
    gUltimateSave->answer = 0

#define WAIT_FOR_ANSWER()                     \
    gUltimateSave->answer = YesNo_Control(0); \
    gUltimateSave->wait = WAIT_ANSWER

#define IS_BUTTON() (gPad[0].pressed & (PAD_CROSS | PAD_START))

/* The window that saves, like the one of save_screen.c. */
void UltimateSave_StepWindow(void) {
    if (gUltimateSave->state == STATE_OVER) {
        return;
    }
    switch (gUltimateSave->state) {
        case STATE_OPEN:
            YesNo_Move(0);
            YesNo_SetChoice(1);
            YesNo_SetSmall(1);
            YesNo_SetTitle(0);
            gUltimateSave->answer = 0;
            gUltimateSave->state = STATE_ASK_SAVE;
            break;
        case STATE_ASK_SAVE:
            YesNo_SetQuestion(1);
            gUltimateSave->message = 0x1C;
            if (gUltimateSave->answer > 0) {
                if (--gUltimateSave->wait < 0) {
                    SET_STATE_WAIT(STATE_CHECK, WAIT);
                    gUltimateSave->answer = 0;
                    Mc_ResetStep();
                }
            } else if (gUltimateSave->answer < 0) {
                ASK_LEAVE();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_CHECK:
            YesNo_SetQuestion(0);
            if (--gUltimateSave->wait >= 0) {
                gUltimateSave->message = 0x22;
                if (Mc_GetInfo(0) && gUltimateSave->wait <= 0) {
                    if (gMcPort[0].type != CARD_PS2) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                    } else if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                    } else if (gMcPort[0].result != 0) {
                        if (gGameWork->flags & GAME_FLAG_4) {
                            gGameWork->flags ^= GAME_FLAG_4;
                        } else {
                            Mc_CheckWait(0);
                            if (Mc_IsError(gMcPort[0].result)) {
                                SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                            } else {
                                gUltimateSave->state = STATE_CHANGED;
                                YesNo_SetChoice(1);
                            }
                        }
                    } else if (gMcPort[0].format == 0) {
                        gUltimateSave->state = STATE_ASK_FORMAT;
                        YesNo_SetChoice(1);
                    }
                }
            } else {
                gUltimateSave->message = 0x22;
                if (!Mc_CheckFiles(0, &gUltimateSave->save)) {
                    if (gMcPort[0].type != CARD_PS2) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                    } else if (gMcPort[0].format == 0) {
                        gUltimateSave->state = STATE_ASK_FORMAT;
                        YesNo_SetChoice(1);
                    } else if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                    } else if (gMcPort[0].result < 0) {
                        if (gMcPort[0].free < SAVE_CLUSTERS) {
                            SET_STATE_WAIT(STATE_NO_SPACE, WAIT);
                        } else {
                            gUltimateSave->state = STATE_FIND;
                        }
                    }
                } else {
                    Mc_ResetStep();
                    gUltimateSave->state = STATE_NEEDED;
                }
            }
            break;
        case STATE_CHANGED:
            YesNo_SetQuestion(1);
            gUltimateSave->message = 0x18;
            if (gUltimateSave->answer > 0) {
                if (--gUltimateSave->wait < 0) {
                    SET_STATE_WAIT(STATE_CHECK, WAIT);
                    gUltimateSave->answer = 0;
                    Mc_CheckWait(0);
                }
            } else if (gUltimateSave->answer < -1) {
                ASK_LEAVE();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_ASK_FORMAT:
            YesNo_SetQuestion(1);
            gUltimateSave->message = 0xD;
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                YesNo_SetQuestion(0);
                gUltimateSave->message = 5;
                SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                gUltimateSave->answer = 0;
            } else if (gUltimateSave->answer > 0) {
                if (--gUltimateSave->wait < 0) {
                    SET_STATE_WAIT(STATE_FORMAT, WAIT);
                    gUltimateSave->answer = 0;
                }
            } else if (gUltimateSave->answer < 0) {
                ASK_LEAVE();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_FORMAT:
            YesNo_SetQuestion(0);
            if (--gUltimateSave->wait >= 0) {
                gUltimateSave->message = 0xC;
                if (Mc_GetInfo(0) && gUltimateSave->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_NOT_FORMATTED, WAIT);
                    }
                }
            } else {
                gUltimateSave->message = 0xC;
                if (!Mc_Format(0)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_NOT_FORMATTED, WAIT);
                    }
                } else {
                    SET_STATE_WAIT(STATE_FORMATTED, WAIT);
                }
            }
            break;
        case STATE_ASK_OVERWRITE:
            YesNo_SetQuestion(1);
            gUltimateSave->message = 0x15;
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                gUltimateSave->answer = 0;
            } else if (gUltimateSave->answer > 0) {
                if (--gUltimateSave->wait < 0) {
                    SET_STATE_WAIT(STATE_WRITE, WAIT);
                    gUltimateSave->answer = 0;
                }
            } else if (gUltimateSave->answer < 0) {
                ASK_LEAVE();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_CREATE:
            YesNo_SetQuestion(0);
            if (--gUltimateSave->wait >= 0) {
                gUltimateSave->message = 0x1D;
                if (Mc_GetInfo(0) && gUltimateSave->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_FAILED, WAIT);
                    }
                }
            } else {
                gUltimateSave->message = 0x1D;
                if (!Mc_CreateSave(0, &gUltimateSave->save)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_FAILED, WAIT);
                    }
                } else {
                    gUltimateSave->state = STATE_WRITE;
                }
            }
            break;
        case STATE_WRITE:
            YesNo_SetQuestion(0);
            if (--gUltimateSave->wait >= 0) {
                gUltimateSave->message = 0x1D;
                if (Mc_GetInfo(0) && gUltimateSave->wait <= 0) {
                    if (Mc_IsError(gMcPort[0].result)) {
                        SET_STATE_WAIT(STATE_FAILED, WAIT);
                    }
                }
            } else {
                gUltimateSave->message = 0x1D;
                if (!Mc_Write(0, gSaveData, SAVE_SIZE, &gUltimateSave->save)) {
                    if (gMcPort[0].result < 0) {
                        SET_STATE_WAIT(STATE_FAILED, WAIT);
                    }
                } else {
                    SET_STATE_WAIT(STATE_WRITTEN, WAIT);
                }
            }
            break;
        case STATE_FIND:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 0x22;
            if (!Mc_FindSave(0, 1)) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                }
            } else if (gMcPort[0].result == 1) {
                SET_STATE_WAIT(STATE_CREATE, WAIT);
            } else {
                SET_STATE_WAIT(STATE_CREATE, WAIT);
            }
            break;
        case STATE_NO_SPACE:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 0x10;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gUltimateSave->state = STATE_ASK_LEAVE;
            }
            break;
        case STATE_WRITTEN:
            YesNo_SetQuestion(0);
            if (--gUltimateSave->wait >= 0) {
                gUltimateSave->message = 0x1E;
#ifdef BT2_PC
                Mc_SetOnCard();
#endif
            } else {
                gUltimateSave->state = STATE_CLOSE;
            }
            break;
        case STATE_FAILED:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 0x1F;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gUltimateSave->state = STATE_ASK_LEAVE;
            }
            break;
        case STATE_FORMATTED:
            YesNo_SetQuestion(0);
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                gUltimateSave->answer = 0;
            } else if (--gUltimateSave->wait >= 0) {
                gUltimateSave->message = 0xE;
            } else {
                SET_STATE_WAIT(STATE_CREATE, WAIT);
            }
            break;
        case STATE_NOT_FORMATTED:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 0xF;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gUltimateSave->state = STATE_ASK_LEAVE;
            }
            break;
        case STATE_NO_CARD:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 5;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                ASK_LEAVE();
            }
            break;
        case STATE_NO_SAVE:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 7;
            if (IS_BUTTON()) {
                PLAY_SE(SE_OK);
                YesNo_SetChoice(1);
                gUltimateSave->state = STATE_ASK_LEAVE;
            }
            break;
        case STATE_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            gUltimateSave->state = STATE_CLOSING;
            break;
        case STATE_CLOSING:
            YesNo_SetQuestion(0);
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gUltimateSave->state = STATE_OVER;
                gUltimateSave->flags |= SAVE_DONE;
                gUltimateSave->flags |= SAVE_LEAVE;
                gUltimateSave->leaveWait = LEAVE_WAIT;
            }
            break;
        case STATE_ASK_LEAVE:
            YesNo_SetQuestion(1);
            gUltimateSave->message = 0x2F;
            if (gUltimateSave->answer > 0) {
                gUltimateSave->state = STATE_CLOSE;
                gUltimateSave->answer = 0;
            } else if (gUltimateSave->answer < 0) {
                if (--gUltimateSave->wait < 0) {
                    YesNo_SetChoice(1);
                    SET_STATE_WAIT(STATE_ASK_SAVE, WAIT);
                    gUltimateSave->answer = 0;
                    Mc_ResetStep();
                }
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
        case STATE_NEEDED:
            YesNo_SetQuestion(0);
            gUltimateSave->message = 0x22;
            if (!Mc_GetNeeded(0, &gUltimateSave->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                } else if (gMcPort[0].format == 0) {
                    gUltimateSave->state = STATE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                }
            } else if (gMcPort[0].size > 0) {
                if (gMcPort[0].free < gMcPort[0].size) {
                    SET_STATE_WAIT(STATE_NO_SPACE, WAIT);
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
            gUltimateSave->message = 0x15;
            Mc_CheckWait(0);
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(STATE_NO_CARD, WAIT);
                gUltimateSave->answer = 0;
            } else if (gUltimateSave->answer > 0) {
                if (--gUltimateSave->wait < 0) {
                    SET_STATE_WAIT(STATE_CREATE, WAIT);
                    gUltimateSave->answer = 0;
                }
            } else if (gUltimateSave->answer < 0) {
                ASK_LEAVE();
            } else {
                WAIT_FOR_ANSWER();
            }
            break;
    }
    YesNo_SetMessage(gUltimateSave->message);
    YesNo_Draw(1);
}

s32 UltimateSave_Run(s32 part) {
    UltimateSave_Init(part);
#ifdef BT2_PC
    if (Mc_AutoSave()) {
        UltimateSave_Term();
        return 1;
    }
#endif
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateSave_Step();
        UltimateSave_Draw();
        Text_Draw();
        UltimateSave_StepWindow();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gUltimateSave->flags & SAVE_LEAVE) {
            if (gUltimateSave->leaveWait-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        }
    }
    UltimateSave_Term();
    VifList_Reset();
    return 1;
}
