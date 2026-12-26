#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "menu/boot_card.h"
#include "screen/screen_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/mc.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The first screen after the start: looks for a save on the memory card and loads it. */

#define SAVE_CLUSTERS 75 /* what a new save needs */
#define CARD_PS2 2

/* What the file on the card holds: SaveData and nothing behind it. */
typedef struct {
    s32 word[0x1000];
} SaveFile; /* 0x4000 */

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts; /* 8 */
    s32 flags;
    s32 time; /* 0x10 */
    s32 isStarted;
    s32 problem; /* 0x18: 1: another card, 4: no space */
    s32 unk1C;
    s32 message; /* 0x20 */
    s32 state;
    s32 wait;
    s32 answer; /* 0x2C: 1 yes, below 0 no */
    McSave save;
    SaveFile data; /* 0x450 */
} BootCard; /* 0x4450 */

/* BootCard.flags */
#define CARD_DONE 1 /* guess */
#define CARD_LEAVE 2

/* BootCard.state */
#define CARD_OVER 0
#define CARD_NO_CARD 1
#define CARD_NO_SPACE 2
#define CARD_CHANGED 3
#define CARD_FIND 4
#define CARD_READ 5
#define CARD_LOADED 6
#define CARD_FAILED 7
#define CARD_NO_SAVE 8
#define CARD_CLOSE 9
#define CARD_CLOSING 11
#define CARD_CHECK 12
#define CARD_ASK_LEAVE 13

#define CARD_WAIT 120
#define CARD_WAIT_ANSWER 12

/* "DBZ-BUDOKAI-TENKAICHI2" in the wide letters of Shift JIS. */
#define SAVE_TITLE                                                                           \
    "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h" \
    "\202b\202g\202h\202Q"

BootCard *gBootCard = NULL;

void ScreenOption_Apply(void);
char *strcpy(char *dst, const char *src);

#define SE_OK 1
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

void BootCard_Init(void) {
    gBootCard = Mem_Alloc(sizeof(BootCard));
    memset(gBootCard, 0, sizeof(BootCard));
    if (gBootCard->file == NULL) {
        File_LoadStep(gGameWork->fileBase + 0x14, NULL, 1);
        while ((gBootCard->file = (void *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    gBootCard->archive = func_002B24C8(gBootCard->file, NULL, 0);
    gBootCard->texts = ARCHIVE_PART(gBootCard->archive, 2);
    YesNo_Init(ARCHIVE_PART(gBootCard->archive, 1), gBootCard->texts);
    gBootCard->message = -1;
    strcpy(gBootCard->save.title, SAVE_TITLE);
    gBootCard->save.titleBreak = 24;
    Mc_SetNames(&gBootCard->save, "DBZT2", -1, -1, 1);
}

void BootCard_Term(void) {
    YesNo_Term();
    Mem_Free(gBootCard->archive);
    Mem_Free(gBootCard->file);
    Mem_Free(gBootCard);
}

#define SET_STATE_WAIT(next)     \
    gBootCard->state = (next);   \
    gBootCard->wait = CARD_WAIT

#define SET_WAIT_STATE(next)     \
    gBootCard->wait = CARD_WAIT; \
    gBootCard->state = (next)

#define GET_ANSWER()                          \
    if (gBootCard->answer < 0) {              \
        gBootCard->answer = 0;                \
    } else {                                  \
        gBootCard->answer = YesNo_Control(0); \
        gBootCard->wait = CARD_WAIT_ANSWER;   \
    }

/* While a message about the card is shown another one can be put in. */
#define CHECK_NEW_CARD()                        \
    if (gMcPort[0].type == CARD_PS2) {          \
        if (gMcPort[0].format == 0) {           \
            gBootCard->state = CARD_CLOSE;      \
        } else if (gMcPort[0].result == -1) {   \
            SET_WAIT_STATE(CARD_CHANGED);       \
        }                                       \
    } else {                                    \
        gBootCard->problem = 1;                 \
        gMcPort[0].type = 0;                    \
        gMcPort[0].free = 0;                    \
    }

void BootCard_Step(void) {
    if (gBootCard->state == CARD_OVER) {
        return;
    }
    switch (gBootCard->state) {
    case CARD_CHECK:
        YesNo_SetQuestion(0);
        gBootCard->message = 0x22;
        YesNo_Control(0);
        if (--gBootCard->wait >= 0) {
            if (Mc_GetInfo(0) && gBootCard->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    gBootCard->state = CARD_NO_CARD;
                } else if (Mc_IsError(gMcPort[0].result)) {
                    gBootCard->state = CARD_NO_CARD;
                }
            }
        } else if (gMcPort[0].format == 0) {
            gBootCard->state = CARD_CLOSE;
        } else if (!Mc_CheckFiles(0, &gBootCard->save)) {
            if (Mc_IsError(gMcPort[0].result)) {
                gBootCard->state = CARD_NO_CARD;
            } else if (gMcPort[0].result < 0) {
                gBootCard->state = CARD_FIND;
            }
        } else {
            SET_WAIT_STATE(CARD_READ);
        }
        break;
    case CARD_NO_CARD:
        YesNo_SetQuestion(1);
        gBootCard->message = 6;
        if (gBootCard->answer > 0) {
            if (--gBootCard->wait < 0) {
                gBootCard->state = CARD_CLOSE;
                gGameWork->flags |= 4;
            }
        } else {
            GET_ANSWER()
            if (Mc_GetInfo(0)) {
                Mc_ResetStep();
                CHECK_NEW_CARD()
            }
        }
        break;
    case CARD_NO_SPACE:
        YesNo_SetQuestion(1);
        gBootCard->message = 0x11;
        if (gBootCard->answer > 0) {
            if (--gBootCard->wait < 0) {
                gBootCard->state = CARD_CLOSE;
            }
        } else {
            GET_ANSWER()
            if (Mc_GetInfo(0)) {
                Mc_ResetStep();
                if (gBootCard->problem == 1) {
                    gBootCard->state = CARD_NO_CARD;
                } else CHECK_NEW_CARD()
            }
        }
        break;
    case CARD_CHANGED:
        YesNo_SetQuestion(0);
        gBootCard->message = 0x22;
        if (--gBootCard->wait >= 0) {
            if (Mc_GetInfo(0)) {
                if (Mc_IsError(gMcPort[0].result)) {
                    gBootCard->state = CARD_NO_CARD;
                }
            }
        } else if (!Mc_CheckFiles(0, &gBootCard->save)) {
            if (Mc_IsError(gMcPort[0].result)) {
                gBootCard->state = CARD_NO_CARD;
            } else if (gMcPort[0].result < 0) {
                gBootCard->state = CARD_FIND;
            }
        } else {
            SET_WAIT_STATE(CARD_READ);
        }
        break;
    case CARD_FIND:
        YesNo_SetQuestion(0);
        gBootCard->message = 0x22;
        if (!Mc_FindSave(0, 1)) {
            if (Mc_IsError(gMcPort[0].result)) {
                gBootCard->state = CARD_NO_CARD;
            }
        } else if (gMcPort[0].result == 1) {
            SET_STATE_WAIT(CARD_NO_SAVE);
            if (gMcPort[0].free < SAVE_CLUSTERS) {
                gBootCard->problem = 4;
                gBootCard->state = CARD_NO_SPACE;
            }
        } else {
            gBootCard->state = CARD_NO_CARD;
            if (gMcPort[0].free >= SAVE_CLUSTERS) {
                gBootCard->state = CARD_CLOSE;
            } else {
                gBootCard->problem = 4;
                gBootCard->state = CARD_NO_SPACE;
            }
        }
        break;
    case CARD_READ:
        YesNo_SetQuestion(0);
        gBootCard->message = 8;
        if (--gBootCard->wait >= 0) {
            if (Mc_GetInfo(0)) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(CARD_FAILED);
                }
            }
        } else if (!Mc_Read(0, &gBootCard->data, sizeof(SaveFile), &gBootCard->save)) {
            if (gMcPort[0].result < 0) {
                SET_STATE_WAIT(CARD_FAILED);
            }
        } else if ((gMcPort[0].flags & MC_SIZE_WRONG) || Mc_Checksum((u32 *)&gBootCard->data, sizeof(SaveFile), 0)) {
            SET_STATE_WAIT(CARD_NO_SAVE);
        } else {
            *(SaveFile *)gSaveData = gBootCard->data;
            ScreenOption_Apply();
            SET_STATE_WAIT(CARD_LOADED);
        }
        break;
    case CARD_LOADED:
        YesNo_SetQuestion(0);
        gGameWork->flags |= 0x400;
#ifdef BT2_PC
        Mc_SetOnCard();
#endif
        gGameWork->flags |= 0x800;
        gBootCard->message = 0xA;
        if (--gBootCard->wait < 0) {
            gBootCard->state = CARD_CLOSE;
        }
        break;
    case CARD_FAILED:
        YesNo_SetQuestion(0);
        gBootCard->message = 9;
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            SET_WAIT_STATE(CARD_CHECK);
        }
        break;
    case CARD_NO_SAVE:
        YesNo_SetQuestion(0);
        gBootCard->message = 0x19;
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            gBootCard->state = CARD_ASK_LEAVE;
        }
        break;
    case CARD_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gBootCard->state = CARD_CLOSING;
        break;
    case CARD_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gBootCard->flags |= CARD_DONE;
            gBootCard->flags |= CARD_LEAVE;
            gBootCard->time = MENU_LEAVE_TIME;
            gBootCard->state = CARD_OVER;
            Mc_ResetStep();
        }
        break;
    case CARD_ASK_LEAVE:
        YesNo_SetQuestion(1);
        gBootCard->message = 0x30;
        if (gBootCard->answer > 0) {
            gBootCard->state = CARD_CLOSE;
            gBootCard->answer = 0;
        } else if (gBootCard->answer < 0) {
            if (--gBootCard->wait < 0) {
                SET_STATE_WAIT(CARD_CHECK);
                gBootCard->answer = 0;
                Mc_ResetStep();
            }
        } else {
            gBootCard->answer = YesNo_Control(0);
            gBootCard->wait = CARD_WAIT_ANSWER;
        }
        break;
    }
    YesNo_SetMessage(gBootCard->message);
    YesNo_Draw(1);
}

s32 BootCard_Run(void) {
    BootCard_Init();
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        BootCard_Step();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gBootCard->isStarted) {
            gBootCard->isStarted = 1;
            gBootCard->state = CARD_CHECK;
            YesNo_Move(0);
            YesNo_SetChoice(1);
            YesNo_SetSmall(1);
            YesNo_SetTitle(0);
            Mc_ResetStep();
            gBootCard->wait = CARD_WAIT;
        }
        if (ScreenFade_IsOutOver()) {
            break;
        }
        if (gBootCard->flags & CARD_LEAVE) {
            if (gBootCard->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        }
    }
    BootCard_Term();
    VifList_Reset();
    return 1;
}
