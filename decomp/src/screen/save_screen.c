#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/mc.h"
#include "sys/pad.h"

/* The window that saves the game between two chapters of the story. */

#define SAVE_SIZE 0x4000
#define SAVE_ICON_SIZE 0xD74E
#define SAVE_CLUSTERS 75 /* what a new save needs */

typedef struct {
    void *file;
    u32 *archive;
    void *texts; /* 8 */
    s32 flags;
    s32 time; /* 0x10 */
    s32 state;
    s32 wait;
    s32 message; /* the text shown: SAVE_MSG_* */
    s32 answer; /* 0x20: what the player chose in the window: 1 yes, below 0 no */
    McSave save;
} SaveScreen; /* 0x444 */

/* SaveScreen.flags */
#define SAVE_DONE 1 /* guess */
#define SAVE_LEAVE 2

/* SaveScreen.state */
#define SAVE_OVER 0
#define SAVE_NO_CARD 1
#define SAVE_STATE_2 2
#define SAVE_NO_SPACE 3
#define SAVE_FIND 5
#define SAVE_CLOSE 6
#define SAVE_CLOSING 7
#define SAVE_START 8
#define SAVE_ASK 9
#define SAVE_CHECK 10
#define SAVE_ASK_OVERWRITE 11
#define SAVE_CREATE 12
#define SAVE_WRITE 13
#define SAVE_WRITTEN 14
#define SAVE_FAILED 15
#define SAVE_ASK_FORMAT 16
#define SAVE_FORMAT 17
#define SAVE_FORMATTED 18
#define SAVE_NOT_FORMATTED 19
#define SAVE_CHANGED 20 /* another card */
#define SAVE_ASK_LEAVE 21
#define SAVE_NEEDED 22
#define SAVE_ASK_REPAIR 23 /* guess */

#define SAVE_WAIT 120
#define SAVE_WAIT_ANSWER 12

#define CARD_PS2 2

/* "DBZ-BUDOKAI-TENKAICHI2" in the wide letters of Shift JIS. */
#define SAVE_TITLE                                                                           \
    "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h" \
    "\202b\202g\202h\202Q"

SaveScreen *gSaveScreen = NULL;

/* The window with a text and, if wanted, yes and no. */
void YesNo_Init(void *file, void *texts);
void YesNo_Term(void);
void YesNo_Draw(s32 isShown);
void YesNo_Move(s32 isClosing);
s32 YesNo_Control(s32 canGoBack); /* the answer; 0: none yet */
void YesNo_SetQuestion(s32 isQuestion);
void YesNo_SetSmall(s32 a);
void YesNo_SetMessage(s32 message);
void YesNo_SetTitle(s32 a);
void YesNo_SetChoice(s32 choice);
s32 YesNo_IsClosed(void); /* it is closed */

void VifList_Send(void);
void VifList_Reset(void);
void Pad_Update(void);
void Sound_Update(void);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void Text_Draw(void);
s32 StoryList_GetFirstChapter(s32 story); /* the number of chapters in front of a story */

char *strcpy(char *dst, const char *src);

extern SaveStory gStory; /* the story as it goes on (guess) */

#define SE_OK 1
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

void SaveScreen_Init(void) {
    s32 i;

    gSaveScreen = Mem_Alloc(sizeof(SaveScreen));
    memset(gSaveScreen, 0, sizeof(SaveScreen));
    if (gSaveScreen->file == NULL) {
        File_LoadStep(gGameWork->fileBase + 0x12, 0, 1);
        while ((gSaveScreen->file = (void *)File_LoadStep(0, 0, 0)) == NULL) {
        }
    }
    gSaveScreen->archive = func_002B24C8(gSaveScreen->file, NULL, 0);
    gSaveScreen->texts = ARCHIVE_PART(gSaveScreen->archive, 2);
    YesNo_Init(ARCHIVE_PART(gSaveScreen->archive, 1), gSaveScreen->texts);
    gSaveScreen->state = SAVE_START;
    gSaveScreen->message = -1;
    gSaveData->story.story = gStory.story;
    gSaveData->story.chapter = gStory.chapter;
    gSaveData->story.data = gStory.data;
    for (i = gGameWork->unk2C.chapter; i < gStory.chapter; i++) {
        if (gSaveData->cleared[StoryList_GetFirstChapter(gGameWork->unk2C.story) + i] < gGameWork->unk2C.unkC + 1) {
            gSaveData->cleared[StoryList_GetFirstChapter(gGameWork->unk2C.story) + i] = gGameWork->unk2C.unkC + 1;
        }
    }
    gGameWork->unk2C.chapter = gStory.chapter;
    gSaveScreen->save.icon[0] = ARCHIVE_PART(gSaveScreen->archive, 3);
    gSaveScreen->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gSaveScreen->save.title, SAVE_TITLE);
    gSaveScreen->save.titleBreak = 24;
    Mc_SetNames(&gSaveScreen->save, "DBZT2", -1, -1, 1);
    Mc_Checksum((u32 *)gSaveData, SAVE_SIZE, 1);
}

void SaveScreen_Term(void) {
    YesNo_Term();
    Mem_Free(gSaveScreen->archive);
    Mem_Free(gSaveScreen->file);
    Mem_Free(gSaveScreen);
}

#define SET_STATE_WAIT(next)       \
    gSaveScreen->state = (next);   \
    gSaveScreen->wait = SAVE_WAIT

/* Waits for the answer; after "no" the player is asked whether to leave without saving. */
#define ASK_REST()                                \
    if (gSaveScreen->answer < 0) {                \
        YesNo_SetChoice(1);                         \
        gSaveScreen->state = SAVE_ASK_LEAVE;      \
        gSaveScreen->answer = 0;                  \
    } else {                                      \
        gSaveScreen->answer = YesNo_Control(0);   \
        gSaveScreen->wait = SAVE_WAIT_ANSWER;     \
    }

#define WAIT_BUTTON()                                       \
    if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {        \
        PLAY_SE(SE_OK);                                     \
        YesNo_SetChoice(1);                                   \
        gSaveScreen->state = SAVE_ASK_LEAVE;                \
    }

void SaveScreen_Step(void) {
    if (gSaveScreen->state == SAVE_OVER) {
        return;
    }
    switch (gSaveScreen->state) {
    case SAVE_START:
        YesNo_Move(0);
        YesNo_SetChoice(1);
        YesNo_SetSmall(1);
        YesNo_SetTitle(0);
        gSaveScreen->answer = 0;
        gSaveScreen->state = SAVE_ASK;
        break;
    case SAVE_ASK:
        YesNo_SetQuestion(1);
        gSaveScreen->message = 0x1C;
        if (gSaveScreen->answer > 0) {
            if (--gSaveScreen->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK);
                gSaveScreen->answer = 0;
                Mc_ResetStep();
            }
        } else ASK_REST();
        break;
    case SAVE_CHECK:
        YesNo_SetQuestion(0);
        if (--gSaveScreen->wait >= 0) {
            gSaveScreen->message = 0x22;
            if (Mc_GetInfo(0) && gSaveScreen->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD);
                } else if (gMcPort[0].result != 0) {
                    if (gGameWork->flags & 4) {
                        gGameWork->flags ^= 4;
                    } else {
                        Mc_CheckWait(0);
                        if (Mc_IsError(gMcPort[0].result)) {
                            SET_STATE_WAIT(SAVE_NO_CARD);
                        } else {
                            gSaveScreen->state = SAVE_CHANGED;
                            YesNo_SetChoice(1);
                        }
                    }
                } else if (gMcPort[0].format == 0) {
                    gSaveScreen->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                }
            }
        } else {
            gSaveScreen->message = 0x22;
            if (!Mc_CheckFiles(0, &gSaveScreen->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD);
                } else if (gMcPort[0].format == 0) {
                    gSaveScreen->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD);
                } else if (gMcPort[0].result < 0) {
                    if (gMcPort[0].free < SAVE_CLUSTERS) {
                        SET_STATE_WAIT(SAVE_NO_SPACE);
                    } else {
                        gSaveScreen->state = SAVE_FIND;
                    }
                }
            } else {
                Mc_ResetStep();
                gSaveScreen->state = SAVE_NEEDED;
            }
        }
        break;
    case SAVE_CHANGED:
        YesNo_SetQuestion(1);
        gSaveScreen->message = 0x18;
        if (gSaveScreen->answer > 0) {
            if (--gSaveScreen->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK);
                gSaveScreen->answer = 0;
                Mc_CheckWait(0);
            }
        } else if (gSaveScreen->answer < -1) {
            YesNo_SetChoice(1);
            gSaveScreen->state = SAVE_ASK_LEAVE;
            gSaveScreen->answer = 0;
        } else {
            gSaveScreen->answer = YesNo_Control(0);
            gSaveScreen->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_ASK_FORMAT:
        YesNo_SetQuestion(1);
        gSaveScreen->message = 0xD;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            YesNo_SetQuestion(0);
            gSaveScreen->message = 5;
            SET_STATE_WAIT(SAVE_NO_CARD);
            gSaveScreen->answer = 0;
        } else if (gSaveScreen->answer > 0) {
            if (--gSaveScreen->wait < 0) {
                SET_STATE_WAIT(SAVE_FORMAT);
                gSaveScreen->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_FORMAT:
        YesNo_SetQuestion(0);
        if (--gSaveScreen->wait >= 0) {
            gSaveScreen->message = 0xC;
            if (Mc_GetInfo(0) && gSaveScreen->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED);
                }
            }
        } else {
            gSaveScreen->message = 0xC;
            if (!Mc_Format(0)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED);
                }
            } else {
                SET_STATE_WAIT(SAVE_FORMATTED);
            }
        }
        break;
    case SAVE_ASK_OVERWRITE:
        YesNo_SetQuestion(1);
        gSaveScreen->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD);
            gSaveScreen->answer = 0;
        } else if (gSaveScreen->answer > 0) {
            if (--gSaveScreen->wait < 0) {
                SET_STATE_WAIT(SAVE_WRITE);
                gSaveScreen->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_CREATE:
        YesNo_SetQuestion(0);
        if (--gSaveScreen->wait >= 0) {
            gSaveScreen->message = 0x1D;
            if (Mc_GetInfo(0) && gSaveScreen->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            }
        } else {
            gSaveScreen->message = 0x1D;
            if (!Mc_CreateSave(0, &gSaveScreen->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            } else {
                gSaveScreen->state = SAVE_WRITE;
            }
        }
        break;
    case SAVE_WRITE:
        YesNo_SetQuestion(0);
        if (--gSaveScreen->wait >= 0) {
            gSaveScreen->message = 0x1D;
            if (Mc_GetInfo(0) && gSaveScreen->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            }
        } else {
            gSaveScreen->message = 0x1D;
            if (!Mc_Write(0, gSaveData, SAVE_SIZE, &gSaveScreen->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            } else {
                SET_STATE_WAIT(SAVE_WRITTEN);
            }
        }
        break;
    case SAVE_FIND:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 0x22;
        if (!Mc_FindSave(0, 1)) {
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(SAVE_NO_CARD);
            }
        } else if (gMcPort[0].result == 1) {
            SET_STATE_WAIT(SAVE_CREATE);
        } else {
            SET_STATE_WAIT(SAVE_CREATE);
        }
        break;
    case SAVE_NO_SPACE:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 0x10;
        WAIT_BUTTON();
        break;
    case SAVE_WRITTEN:
        YesNo_SetQuestion(0);
        if (--gSaveScreen->wait >= 0) {
            gSaveScreen->message = 0x1E;
#ifdef BT2_PC
            Mc_SetOnCard();
#endif
        } else {
            gSaveScreen->state = SAVE_CLOSE;
        }
        break;
    case SAVE_FAILED:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 0x1F;
        WAIT_BUTTON();
        break;
    case SAVE_FORMATTED:
        YesNo_SetQuestion(0);
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD);
            gSaveScreen->answer = 0;
        } else if (--gSaveScreen->wait >= 0) {
            gSaveScreen->message = 0xE;
        } else {
            SET_STATE_WAIT(SAVE_CREATE);
        }
        break;
    case SAVE_NOT_FORMATTED:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 0xF;
        WAIT_BUTTON();
        break;
    case SAVE_NO_CARD:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 5;
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            gSaveScreen->state = SAVE_ASK_LEAVE;
            YesNo_SetChoice(1);
            gSaveScreen->answer = 0;
        }
        break;
    case SAVE_STATE_2:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 7;
        WAIT_BUTTON();
        break;
    case SAVE_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gSaveScreen->state = SAVE_CLOSING;
        break;
    case SAVE_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gSaveScreen->state = SAVE_OVER;
            gSaveScreen->flags |= SAVE_DONE;
            gSaveScreen->flags |= SAVE_LEAVE;
            gSaveScreen->time = 15;
        }
        break;
    case SAVE_ASK_LEAVE:
        YesNo_SetQuestion(1);
        gSaveScreen->message = 0x2F;
        if (gSaveScreen->answer > 0) {
            gSaveScreen->state = SAVE_CLOSE;
            gSaveScreen->answer = 0;
        } else if (gSaveScreen->answer < 0) {
            if (--gSaveScreen->wait < 0) {
                YesNo_SetChoice(1);
                SET_STATE_WAIT(SAVE_ASK);
                gSaveScreen->answer = 0;
                Mc_ResetStep();
            }
        } else {
            gSaveScreen->answer = YesNo_Control(0);
            gSaveScreen->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_NEEDED:
        YesNo_SetQuestion(0);
        gSaveScreen->message = 0x22;
        if (!Mc_GetNeeded(0, &gSaveScreen->save)) {
            if (gMcPort[0].type != CARD_PS2) {
                SET_STATE_WAIT(SAVE_NO_CARD);
            } else if (gMcPort[0].format == 0) {
                gSaveScreen->state = SAVE_ASK_FORMAT;
                YesNo_SetChoice(1);
            } else if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(SAVE_NO_CARD);
            }
        } else if (gMcPort[0].size > 0) {
            if (gMcPort[0].free < gMcPort[0].size) {
                SET_STATE_WAIT(SAVE_NO_SPACE);
            } else {
                SET_STATE_WAIT(SAVE_ASK_REPAIR);
                YesNo_SetChoice(1);
            }
        } else {
            SET_STATE_WAIT(SAVE_ASK_OVERWRITE);
            YesNo_SetChoice(1);
        }
        break;
    case SAVE_ASK_REPAIR:
        YesNo_SetQuestion(1);
        gSaveScreen->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD);
            gSaveScreen->answer = 0;
        } else if (gSaveScreen->answer > 0) {
            if (--gSaveScreen->wait < 0) {
                SET_STATE_WAIT(SAVE_CREATE);
                gSaveScreen->answer = 0;
            }
        } else ASK_REST();
        break;
    }
    YesNo_SetMessage(gSaveScreen->message);
    YesNo_Draw(1);
}

s32 SaveScreen_Run(void) {
    SaveScreen_Init();
#ifdef BT2_PC
    if (Mc_AutoSave()) {
        SaveScreen_Term();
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
        Text_Draw();
        SaveScreen_Step();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            break;
        }
        if (gSaveScreen->flags & SAVE_LEAVE) {
            if (gSaveScreen->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        }
    }
    SaveScreen_Term();
    VifList_Reset();
    return 1;
}
