#include "common.h"
#include "battle/screen_fade.h"
#include "gfx/gfx_frame.h"
#include "menu/menu_files.h"
#include "menu/tour.h"
#include "screen/screen_line.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/mc.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* What the player gets for a tournament: money, sometimes an item. Then the game is saved. */

#define DIGITS 6

#define SAVE_SIZE 0x4000
#define SAVE_ICON_SIZE 0xD74E
#define SAVE_CLUSTERS 75 /* what a new save needs */

/* The moving pictures. */
enum { ANIM_BACK, ANIM_1, ANIM_TITLE, ANIM_GUIDE, ANIMS };

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *voiceTexts;
    u32 *texts;
    u32 *itemNames; /* 0x10 */
    Movie movie[ANIMS];
    MoviePic *pictureGuide[17]; /* 0xB4 */
    MoviePic *pictureBack[3];   /* 0xF8 */
    MoviePic *pictureTitle[2];  /* 0x104 */
    MoviePic *picture[3];       /* 0x10C */
    s32 flags;                  /* 0x118 */
    s32 text;
    s32 textFirst; /* 0x120: what the guide says about the result */
    s32 time;
    s32 isGreeted;
    f32 scroll;
    s32 item; /* 0x130: the one that the player gets */
    s32 zeni;
    s32 unk138;
    MovieRect *font;
    Item *items; /* 0x140 */
    s32 eye;
    s32 mouth;
    u32 *windowTexts;
    s32 state; /* 0x150: SAVE_* */
    s32 wait;
    s32 message;
    s32 answer; /* what the player chose in the window: 1 yes, below 0 no */
    McSave save; /* 0x160 */
} TourResult; /* 0x580 */

/* TourResult.flags */
#define RESULT_OVER 1 /* guess */
#define RESULT_LEAVE 2
#define RESULT_FIRST 4
#define RESULT_SECOND 8
#define RESULT_ITEM 0x10 /* there is an item to show */
#define RESULT_ITEM_BIG 0x20 /* guess: the guide has another text for it */
#define RESULT_BONUS 0x40 /* the item is shown */

#define TIMES_MAX 9999
#define ZENI_MAX 999999999

/* TourResult.state */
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

TourResult *gTourResult = NULL;

s32 sprintf(char *dst, const char *format, ...); /* sprintf */
char *strcpy(char *dst, const char *src);
void Text_Draw(void);
void Voice_FadeOut(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
void SaveData_AddItem(s32 id, s32 max, s32 num);
void SaveData_AddZeni(s32 zeni);

#define SE_OK 1
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

/* The money for the result. */
s32 TourResult_GetZeni(void) {
    s32 zeni = 0;

    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            if (gTourResult->flags & RESULT_FIRST) {
                switch (TOUR_STATE.level) {
                    case 0: zeni = 10000; break;
                    case 1: zeni = 30000; break;
                    case 2: zeni = 50000; break;
                    case 3: zeni = 70000; break;
                }
            } else if (gTourResult->flags & RESULT_SECOND) {
                switch (TOUR_STATE.level) {
                    case 0: break;
                    case 1: zeni = 5000; break;
                    case 2: zeni = 10000; break;
                    case 3: zeni = 15000; break;
                }
            }
            break;
        case TOUR_CELL:
            if (gTourResult->flags & RESULT_FIRST) {
                switch (TOUR_STATE.level) {
                    case 0: zeni = 15000; break;
                    case 1: zeni = 45000; break;
                    case 2: zeni = 70000; break;
                    case 3: zeni = 120000; break;
                }
            } else if (gTourResult->flags & RESULT_SECOND) {
                switch (TOUR_STATE.level) {
                    case 0: break;
                    case 1:
                    case 2:
                    case 3: zeni = 1000; break;
                }
            }
            break;
        case TOUR_DAI_TENKAICHI:
            if (gTourResult->flags & RESULT_FIRST) {
                switch (TOUR_STATE.level) {
                    case 0: zeni = 12000; break;
                    case 1: zeni = 36000; break;
                    case 2: zeni = 60000; break;
                    case 3: zeni = 80000; break;
                }
            } else if (gTourResult->flags & RESULT_SECOND) {
                switch (TOUR_STATE.level) {
                    case 0: break;
                    case 1: zeni = 6000; break;
                    case 2: zeni = 12000; break;
                    case 3: zeni = 18000; break;
                }
            }
            break;
    }
    return zeni;
}

#define GIVE_ITEM(id, bits)              \
    gTourResult->flags |= (bits);        \
    gTourResult->item = (id);            \
    SaveData_AddItem(gTourResult->item, 1, 1)

#define GIVE_LISTED_ITEM(id)             \
    gTourResult->flags |= RESULT_ITEM;   \
    gTourResult->item = (id);            \
    SaveData_AddItem(gTourResult->item, gTourResult->items[gTourResult->item].max, 1)

/* Points for a victory; enough of them bring an item. */
void TourResult_AddPoints(void) {
    s32 points = 0;

    switch (TOUR_STATE.level) {
        case 0: points = 1; break;
        case 1: points = 2; break;
        case 2: points = 3; break;
        case 3: points = 4; break;
    }
    SAVE_TOUR.points += points;
    switch (SAVE_TOUR.rank) {
        case 0:
            if (SAVE_TOUR.points >= 3) {
                SAVE_TOUR.rank++;
                GIVE_ITEM(0x22F, RESULT_ITEM | RESULT_ITEM_BIG);
            }
            break;
        case 1:
            if (SAVE_TOUR.points >= 6) {
                SAVE_TOUR.rank++;
                GIVE_ITEM(0x230, RESULT_ITEM | RESULT_ITEM_BIG);
            }
            break;
        case 2:
            if (SAVE_TOUR.points >= 9) {
                SAVE_TOUR.rank++;
                GIVE_ITEM(0x231, RESULT_ITEM);
            }
            break;
        case 3:
            if (SAVE_TOUR.points >= 12) {
                SAVE_TOUR.rank++;
                GIVE_LISTED_ITEM(0xFC);
            }
            break;
        case 4:
            if (SAVE_TOUR.points >= 18) {
                SAVE_TOUR.rank++;
                GIVE_ITEM(0x232, RESULT_ITEM);
            }
            break;
        case 5:
            if (SAVE_TOUR.points >= 30) {
                SAVE_TOUR.rank++;
                SAVE_TOUR.points -= 30;
                GIVE_LISTED_ITEM(0xDE);
            }
            break;
        default:
            if (SAVE_TOUR.points >= 10) {
                SAVE_TOUR.points -= 10;
                GIVE_LISTED_ITEM(0xE5);
            }
            break;
    }
}

#define SET_TEX(part) tex = (ScreenTex *)ARCHIVE_PART(gTourResult->archive, part)
#define LOAD_TEX(part) \
    SET_TEX(part);     \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define COUNT(field)                          \
    SAVE_TOUR.field[TOUR->kind]++;           \
    if (SAVE_TOUR.field[TOUR->kind] > TIMES_MAX) { \
        SAVE_TOUR.field[TOUR->kind] = TIMES_MAX;   \
    }

#define ADD_ZENI()                                         \
    SAVE_TOUR.zeni[TOUR->kind] += gTourResult->zeni;      \
    if (SAVE_TOUR.zeni[TOUR->kind] > ZENI_MAX) {          \
        SAVE_TOUR.zeni[TOUR->kind] = ZENI_MAX;            \
    }                                                      \
    SaveData_AddZeni(gTourResult->zeni)

void TourResult_Init(s32 part) {
    ScreenTex *tex = NULL;
    u32 *data;

    gTourResult = Mem_Alloc(sizeof(TourResult));
    memset(gTourResult, 0, sizeof(TourResult));
    gTourResult->file = ARCHIVE_PART(gTourFile, part);
    gTourResult->archive = func_002B24C8(gTourResult->file, NULL, 0);
    if (TOUR->flags & TOUR_WON) {
        gTourResult->flags |= RESULT_FIRST;
    } else if (TOUR->flags & TOUR_SECOND) {
        gTourResult->flags |= RESULT_SECOND;
    }
    LOAD_TEX(2);
    gTourResult->pictureBack[1] = TEX_PICTURE(tex, 0);
    gTourResult->pictureBack[2] = TEX_PICTURE(tex, 1);
    gTourResult->pictureBack[0] = TEX_PICTURE(tex, 2);
    {
        Movie *movie;

        movie = &gTourResult->movie[ANIM_BACK];
        Movie_Open(movie, (u8 *)ARCHIVE_PART(gTourResult->archive, 3), gTourResult->pictureBack);
        Movie_SetRate(movie, 60);
    }
    if (gTourResult->flags & RESULT_FIRST) {
        LOAD_TEX(28);
        gTourResult->pictureTitle[0] = TEX_PICTURE(tex, 0);
    } else {
        LOAD_TEX(13);
        gTourResult->pictureTitle[0] = TEX_PICTURE(tex, 0);
        gTourResult->pictureTitle[1] = TEX_PICTURE(tex, 1);
    }
    if (gTourResult->flags & RESULT_FIRST) {
        data = ARCHIVE_PART(gTourResult->archive, 29);
    } else {
        data = ARCHIVE_PART(gTourResult->archive, 14);
    }
    {
        Movie *movie;

        movie = &gTourResult->movie[ANIM_TITLE];
        Movie_Open(movie, (u8 *)data, gTourResult->pictureTitle);
        Movie_SetRate(movie, 60);
    }
    LOAD_TEX(31);
    gTourResult->picture[0] = TEX_PICTURE(tex, 0);
    gTourResult->picture[1] = TEX_PICTURE(tex, 2);
    gTourResult->picture[2] = TEX_PICTURE(tex, 1);
    Movie_Open(&gTourResult->movie[ANIM_1], (u8 *)ARCHIVE_PART(gTourResult->archive, 32), gTourResult->picture);
    Movie_SetRate(&gTourResult->movie[ANIM_1], 60);
    if (gTourResult->flags & RESULT_FIRST) {
        SET_TEX(34);
    } else {
        SET_TEX(7);
    }
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    gTourResult->pictureGuide[0] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[1] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gTourResult->pictureGuide[3] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[4] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    ScreenLine_Init(ARCHIVE_PART(gTourResult->archive, 38), TEX_PICTURE(tex, 0));
    LOAD_TEX(37);
    gTourResult->pictureGuide[14] = TEX_PICTURE(tex, 0);
    LOAD_TEX(27);
    gTourResult->pictureGuide[5] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[9] = TEX_PICTURE(tex, 1);
    gTourResult->pictureGuide[11] = TEX_PICTURE(tex, 2);
    gTourResult->pictureGuide[12] = TEX_PICTURE(tex, 3);
    LOAD_TEX(24);
    gTourResult->pictureGuide[6] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[10] = TEX_PICTURE(tex, 1);
    LOAD_TEX(26);
    gTourResult->pictureGuide[7] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[8] = TEX_PICTURE(tex, 1);
    LOAD_TEX(25);
    gTourResult->pictureGuide[16] = TEX_PICTURE(tex, 0);
    gTourResult->pictureGuide[13] = TEX_PICTURE(tex, 1);
    gTourResult->pictureGuide[15] = NULL;
    {
        Movie *movie;

        movie = &gTourResult->movie[ANIM_GUIDE];
        Movie_Open(movie, (u8 *)ARCHIVE_PART(gTourResult->archive, 23), gTourResult->pictureGuide);
        Movie_SetRate(movie, 60);
    }
    gTourResult->voiceTexts = ARCHIVE_PART(gTourResult->archive, 19);
    gTourResult->texts = ARCHIVE_PART(gTourResult->archive, 33);
    gTourResult->itemNames = ARCHIVE_PART(gTourResult->archive, 35);
    gTourResult->items = (Item *)(ARCHIVE_PART(gTourResult->archive, 36) + 1);
    gTourResult->font = (MovieRect *)ARCHIVE_PART(gTourResult->archive, 30);
    if (gTourResult->flags & RESULT_FIRST) {
        gTourResult->zeni = TourResult_GetZeni();
        TourResult_AddPoints();
        COUNT(firsts);
        ADD_ZENI();
        SAVE_TOUR.won |= 1 << (TOUR->kind * 4 + TOUR_STATE.level);
        if (SAVE_TOUR.rank >= 4) {
            gTourResult->textFirst = 10;
        } else {
            gTourResult->textFirst = 9;
        }
    } else if (gTourResult->flags & RESULT_SECOND) {
        gTourResult->zeni = TourResult_GetZeni();
        COUNT(seconds);
        ADD_ZENI();
        gTourResult->textFirst = 8;
        Movie_GotoLabel(&gTourResult->movie[ANIM_GUIDE], "fr_second_place");
    } else {
        gTourResult->textFirst = 7;
        Movie_GotoLabel(&gTourResult->movie[ANIM_GUIDE], "fr_defeat");
    }
    gTourResult->text = -1;
    gTourResult->windowTexts = ARCHIVE_PART(gTourResult->archive, 41);
    YesNo_Init(ARCHIVE_PART(gTourResult->archive, 40), gTourResult->windowTexts);
    gTourResult->state = SAVE_OVER;
    gTourResult->message = -1;
    gTourResult->save.icon[0] = ARCHIVE_PART(gTourResult->archive, 42);
    gTourResult->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gTourResult->save.title, SAVE_TITLE);
    gTourResult->save.titleBreak = 24;
    Mc_SetNames(&gTourResult->save, "DBZT2", -1, -1, 1);
    Mc_Checksum((u32 *)gSaveData, SAVE_SIZE, 1);
}

void TourResult_Term(void) {
    s32 i;

    YesNo_Term();
    ScreenLine_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gTourResult->movie[i]);
    }
    Mem_Free(gTourResult->archive);
    Mem_Free(gTourResult);
}

void TourResult_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;

    movie = &gTourResult->movie[ANIM_GUIDE];
    Movie_FindClip(movie, "mc_Guide_Eye", &ref);
    ScreenEye_Update(movie, &ref, &gTourResult->eye, 1);
    Movie_FindClip(movie, "mc_Guide_Mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gTourResult->mouth, 3);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gTourResult->texts, gTourResult->text, 1);
    if (gTourResult->flags & RESULT_BONUS) {
        MovieRect rect;

        Movie_FindClip(movie, "mc_result_bonus_text", &ref);
        ScreenText_DrawFit(movie, &ref, 4, 0, gTourResult->itemNames, gTourResult->item + 1, 0, 0x132);
        rect.top = gTourResult->items[gTourResult->item].icon / 4 * 64;
        rect.bottom = rect.top + 64;
        rect.left = gTourResult->items[gTourResult->item].icon % 4 * 64;
        rect.right = rect.left + 64;
        Movie_FindClip(movie, "mc_potara", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    if (gTourResult->flags & (RESULT_FIRST | RESULT_SECOND)) {
        char name[0x20];
        MovieRef refs[DIGITS];
        u8 digit[16];

        for (i = 0; i < DIGITS; i++) {
            sprintf(name, "mc_amount_%d", DIGITS - i);
            Movie_FindClip(movie, name, &refs[i]);
        }
        Digits_Set(digit, gTourResult->zeni, DIGITS);
        Digits_Draw(movie, refs, 0, 0, gTourResult->font, digit);
    }
    movie = &gTourResult->movie[ANIM_BACK];
    {
        MovieRect rect = { 0, 0, 512, 256, 0 };

        Movie_FindClip(movie, "mc_bg", &ref);
        Movie_ScrollClipRect(movie, &ref, &rect, &gTourResult->scroll, NULL, -0.25f, 0.0f);
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gTourResult->movie[i]);
    }
    ScreenLine_Step();
}

void func_003CED40(void) {
}

void TourResult_Step(void) {
    s32 i;

    if (Movie_GetFlags(&gTourResult->movie[ANIM_GUIDE]) & MOVIE_SOUND) {
        Sound_Play(2, 8, 0x40, 0x40, 1);
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gTourResult->movie[i]);
    }
}

#define SAY() ScreenVoice_Play(gTourResult->voiceTexts, 0x342E, 0x3847, 0, gTourResult->text)

void TourResult_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gTourResult->movie[ANIM_GUIDE])) {
        return;
    }
    if (gPad[0].pressed & PAD_CROSS) {
        if (gTourResult->flags & RESULT_ITEM) {
            gTourResult->flags ^= RESULT_ITEM;
            gTourResult->flags |= RESULT_BONUS;
            if (gTourResult->flags & RESULT_ITEM_BIG) {
                gTourResult->text = 13;
            } else if (SAVE_TOUR.rank >= 4) {
                gTourResult->text = 12;
            } else {
                gTourResult->text = 11;
            }
            Movie_GotoLabel(&gTourResult->movie[ANIM_GUIDE], "fr_bonus");
            SAY();
        } else if (gTourResult->flags & (RESULT_FIRST | RESULT_SECOND)) {
            gTourResult->state = SAVE_START;
        } else {
            gTourResult->flags |= RESULT_OVER;
            gTourResult->flags |= RESULT_LEAVE;
            gTourResult->time = MENU_LEAVE_TIME;
        }
        PLAY_SE(SE_OK);
    }
}

#define SET_STATE_WAIT(next)       \
    gTourResult->state = (next);   \
    gTourResult->wait = SAVE_WAIT

/* Waits for the answer; after "no" the player is asked whether to leave without saving. */
#define ASK_REST()                                \
    if (gTourResult->answer < 0) {                \
        YesNo_SetChoice(1);                         \
        gTourResult->state = SAVE_ASK_LEAVE;      \
        gTourResult->answer = 0;                  \
    } else {                                      \
        gTourResult->answer = YesNo_Control(0);   \
        gTourResult->wait = SAVE_WAIT_ANSWER;     \
    }

#define WAIT_BUTTON()                                       \
    if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {        \
        PLAY_SE(SE_OK);                                     \
        YesNo_SetChoice(1);                                   \
        gTourResult->state = SAVE_ASK_LEAVE;                \
    }

void TourResult_Save(void) {
    if (gTourResult->state == SAVE_OVER) {
        return;
    }
    switch (gTourResult->state) {
    case SAVE_START:
#ifdef BT2_PC
        if (Mc_AutoSave()) {
            gTourResult->state = SAVE_OVER;
            gTourResult->flags |= RESULT_OVER;
            gTourResult->flags |= RESULT_LEAVE;
            gTourResult->time = MENU_LEAVE_TIME;
            return;
        }
#endif
        YesNo_Move(0);
        YesNo_SetChoice(1);
        YesNo_SetSmall(1);
        YesNo_SetTitle(0);
        gTourResult->answer = 0;
        gTourResult->state = SAVE_ASK;
        break;
    case SAVE_ASK:
        YesNo_SetQuestion(1);
        gTourResult->message = 0x1C;
        if (gTourResult->answer > 0) {
            if (--gTourResult->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK);
                gTourResult->answer = 0;
                Mc_ResetStep();
            }
        } else ASK_REST();
        break;
    case SAVE_CHECK:
        YesNo_SetQuestion(0);
        if (--gTourResult->wait >= 0) {
            gTourResult->message = 0x22;
            if (Mc_GetInfo(0) && gTourResult->wait <= 0) {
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
                            gTourResult->state = SAVE_CHANGED;
                            YesNo_SetChoice(1);
                        }
                    }
                } else if (gMcPort[0].format == 0) {
                    gTourResult->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                }
            }
        } else {
            gTourResult->message = 0x22;
            if (!Mc_CheckFiles(0, &gTourResult->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD);
                } else if (gMcPort[0].format == 0) {
                    gTourResult->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD);
                } else if (gMcPort[0].result < 0) {
                    if (gMcPort[0].free < SAVE_CLUSTERS) {
                        SET_STATE_WAIT(SAVE_NO_SPACE);
                    } else {
                        gTourResult->state = SAVE_FIND;
                    }
                }
            } else {
                Mc_ResetStep();
                gTourResult->state = SAVE_NEEDED;
            }
        }
        break;
    case SAVE_CHANGED:
        YesNo_SetQuestion(1);
        gTourResult->message = 0x18;
        if (gTourResult->answer > 0) {
            if (--gTourResult->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK);
                gTourResult->answer = 0;
                Mc_CheckWait(0);
            }
        } else if (gTourResult->answer < -1) {
            YesNo_SetChoice(1);
            gTourResult->state = SAVE_ASK_LEAVE;
            gTourResult->answer = 0;
        } else {
            gTourResult->answer = YesNo_Control(0);
            gTourResult->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_ASK_FORMAT:
        YesNo_SetQuestion(1);
        gTourResult->message = 0xD;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            YesNo_SetQuestion(0);
            gTourResult->message = 5;
            SET_STATE_WAIT(SAVE_NO_CARD);
            gTourResult->answer = 0;
        } else if (gTourResult->answer > 0) {
            if (--gTourResult->wait < 0) {
                SET_STATE_WAIT(SAVE_FORMAT);
                gTourResult->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_FORMAT:
        YesNo_SetQuestion(0);
        if (--gTourResult->wait >= 0) {
            gTourResult->message = 0xC;
            if (Mc_GetInfo(0) && gTourResult->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED);
                }
            }
        } else {
            gTourResult->message = 0xC;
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
        gTourResult->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD);
            gTourResult->answer = 0;
        } else if (gTourResult->answer > 0) {
            if (--gTourResult->wait < 0) {
                SET_STATE_WAIT(SAVE_WRITE);
                gTourResult->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_CREATE:
        YesNo_SetQuestion(0);
        if (--gTourResult->wait >= 0) {
            gTourResult->message = 0x1D;
            if (Mc_GetInfo(0) && gTourResult->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            }
        } else {
            gTourResult->message = 0x1D;
            if (!Mc_CreateSave(0, &gTourResult->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            } else {
                gTourResult->state = SAVE_WRITE;
            }
        }
        break;
    case SAVE_WRITE:
        YesNo_SetQuestion(0);
        if (--gTourResult->wait >= 0) {
            gTourResult->message = 0x1D;
            if (Mc_GetInfo(0) && gTourResult->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED);
                }
            }
        } else {
            gTourResult->message = 0x1D;
            if (!Mc_Write(0, gSaveData, SAVE_SIZE, &gTourResult->save)) {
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
        gTourResult->message = 0x22;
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
        gTourResult->message = 0x10;
        WAIT_BUTTON();
        break;
    case SAVE_WRITTEN:
        YesNo_SetQuestion(0);
        if (--gTourResult->wait >= 0) {
            gTourResult->message = 0x1E;
#ifdef BT2_PC
            gGameWork->flags |= GAME_FLAG_ON_CARD;
#endif
        } else {
            gTourResult->state = SAVE_CLOSE;
        }
        break;
    case SAVE_FAILED:
        YesNo_SetQuestion(0);
        gTourResult->message = 0x1F;
        WAIT_BUTTON();
        break;
    case SAVE_FORMATTED:
        YesNo_SetQuestion(0);
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD);
            gTourResult->answer = 0;
        } else if (--gTourResult->wait >= 0) {
            gTourResult->message = 0xE;
        } else {
            SET_STATE_WAIT(SAVE_CREATE);
        }
        break;
    case SAVE_NOT_FORMATTED:
        YesNo_SetQuestion(0);
        gTourResult->message = 0xF;
        WAIT_BUTTON();
        break;
    case SAVE_NO_CARD:
        YesNo_SetQuestion(0);
        gTourResult->message = 5;
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            YesNo_SetChoice(1);
            gTourResult->state = SAVE_ASK_LEAVE;
            gTourResult->answer = 0;
        }
        break;
    case SAVE_STATE_2:
        YesNo_SetQuestion(0);
        gTourResult->message = 7;
        WAIT_BUTTON();
        break;
    case SAVE_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gTourResult->state = SAVE_CLOSING;
        break;
    case SAVE_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gTourResult->state = SAVE_OVER;
            gTourResult->flags |= RESULT_OVER;
            gTourResult->flags |= RESULT_LEAVE;
            gTourResult->time = MENU_LEAVE_TIME;
        }
        break;
    case SAVE_ASK_LEAVE:
        YesNo_SetQuestion(1);
        gTourResult->message = 0x2F;
        if (gTourResult->answer > 0) {
            gTourResult->state = SAVE_CLOSE;
            gTourResult->answer = 0;
        } else if (gTourResult->answer < 0) {
            if (--gTourResult->wait < 0) {
                YesNo_SetChoice(1);
                SET_STATE_WAIT(SAVE_ASK);
                gTourResult->answer = 0;
                Mc_ResetStep();
            }
        } else {
            gTourResult->answer = YesNo_Control(0);
            gTourResult->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_NEEDED:
        YesNo_SetQuestion(0);
        gTourResult->message = 0x22;
        if (!Mc_GetNeeded(0, &gTourResult->save)) {
            if (gMcPort[0].type != CARD_PS2) {
                SET_STATE_WAIT(SAVE_NO_CARD);
            } else if (gMcPort[0].format == 0) {
                gTourResult->state = SAVE_ASK_FORMAT;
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
        gTourResult->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD);
            gTourResult->answer = 0;
        } else if (gTourResult->answer > 0) {
            if (--gTourResult->wait < 0) {
                SET_STATE_WAIT(SAVE_CREATE);
                gTourResult->answer = 0;
            }
        } else ASK_REST();
        break;
    }
    YesNo_SetMessage(gTourResult->message);
    YesNo_Draw(1);
}

s32 TourResult_Run(s32 part) {
    s32 isOn = 1;

    TourResult_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        TourResult_Step();
        TourResult_Draw();
        Text_Draw();
        TourResult_Save();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gTourResult->isGreeted && Movie_TakesPad(&gTourResult->movie[ANIM_GUIDE])) {
            gTourResult->isGreeted = 1;
            gTourResult->text = gTourResult->textFirst;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gTourResult->flags & RESULT_LEAVE) {
            if (gTourResult->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                gGameWork->flags &= ~GAME_FLAG_TOUR;
                gGameWork->flags &= ~GAME_FLAG_TOUR_20;
                TOUR->flags = 0;
            }
        } else if (gTourResult->state == SAVE_OVER) {
            TourResult_Control(&isOn);
        }
    }
    TourResult_Term();
    VifList_Reset();
    return isOn;
}
