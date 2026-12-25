#include "common.h"
#include "battle/battle_main.h"
#include "battle/screen_fade.h"
#include "gfx/gfx_frame.h"
#include "gfx/picture.h"
#include "menu/tour.h"
#include "screen/film.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The table of a tournament's matches: shows how far the fighters are and sets up the next battle. */

#define ANIMS 8
#define ENTRY_PICS 0x17800
#define ENTRY_PICS_2 0x20560

typedef struct {
    void *file;
    u32 *archive;
    void *unk8;
    void *unkC;
    void *unk10;
    void *unk14;
    void *unk18;
    void *unk1C;
    void *unk20;
    u8 unk24[0xC];
    Movie movie[ANIMS]; /* 0x30 */
    PictureTex *back;   /* 0x170 */
    MoviePic *picture[82];
    s32 flags; /* 0x2BC */
    s32 unk2C0;
    s32 unk2C4;
    s32 winner; /* 0x2C8: 0 or 1 */
    s32 unk2CC;
    s32 srcNum; /* 0x2D0 */
    CharaEntry *src;
    CharaEntry *unk2D8;
    s32 num;                    /* 0x2DC */
    CharaEntry entry[LIST_MAX]; /* 0x2E0 */
    CharaEntry unk1AF0[LIST_MAX];
    s32 unk3300;
    void *unk3304;
    s32 time; /* 0x3308 */
    s32 isGreeted;
    s32 text; /* 0x3310 */
    s32 unk3314;
    s32 rounds;
    s32 entrantNum;
    s32 round; /* 0x3320 */
    s32 match;
    s32 scrollMin;
    s32 scrollStep;
    f32 scroll; /* 0x3330 */
    s32 unk3334;
    s32 unk3338;
    TourEntrants entrants; /* 0x333C */
    TourPairs pairs;       /* 0x353C */
    Item *item;            /* 0x362C */
    ItemParam *param;
    TourEnemy *enemy;
    SaveData *save[2];
} TourBracket; /* 0x3640 */

/* TourBracket.flags */
#define BRACKET_LEAVE 2
#define BRACKET_READY 4 /* takes the buttons */
#define BRACKET_10 0x10
#define BRACKET_RESULT 0x20
#define BRACKET_40 0x40
#define BRACKET_OVER 0x80
#define BRACKET_100 0x100
#define BRACKET_SCROLL 0x400
#define BRACKET_WON 0x800
#define BRACKET_SECOND 0x1000
#define BRACKET_LOST 0x2000
#define BRACKET_4000 0x4000
#define BRACKET_BOTH 0x8000 /* the next match: two players, a player on the left, on the right */
#define BRACKET_LEFT 0x10000
#define BRACKET_RIGHT 0x20000

#define SCROLL_MAX 0x200
#define SCROLL_SPEED 3.0f

#define SE_OK 1

TourBracket *gTourBracket = NULL;

#define PAIR(idx) gTourBracket->pairs.pair[idx]
#define ENTRANT(idx) gTourBracket->entrants.entrant[idx]
#define MATCH PAIR(gTourBracket->match)

s64 func_00339410(void);
void *memcpy(void *dst, const void *src, u32 size);
void Text_Draw(void);
s32 Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 func_0024AF50(u32 idx);
void TourTalk_Tenkaichi(TourBracket *work);
void TourTalk_Cell(TourBracket *work);
void TourTalk_DaiTenkaichi(TourBracket *work);
void TourTable_Draw(TourBracket *work);
void TourTable_Load(TourBracket *work);
void TourTable_SetPairs(TourBracket *work);
void TourTable_ChooseEntrants(TourBracket *work);
void TourTable_Shuffle(TourBracket *work);
void TourTable_SetPortraits(TourBracket *work);
void TourTable_DecideOthers(TourBracket *work);
void TourTable_Next(TourBracket *work);
void TourTable_DecideLast(TourBracket *work);
void TourTable_TakeResult(TourBracket *work);
void TourTable_ShowVs(TourBracket *work);
void TourTable_ShowWin(TourBracket *work);
void TourTable_StepLoad(TourBracket *work);
void TourTable_LoadPair(TourBracket *work);
s32 TourTable_IsFinal(TourBracket *work);
u64 Items_AddParamsById(Item *item, ItemParam *param, s32 *slot, s32 *value, s32 max);

static inline u16 HasFlag(u16 flags, s32 flag) {
    return flags & flag;
}

/* Adds up what a fighter's items change; the result says which abilities they give. */
u64 TourBracket_AddParams(Item *item, ItemParam *param, u16 *slot, s32 *value, s32 max) {
    u64 flags = 0;
    s32 i;
    s32 j;

    for (i = 0; i < 8; i++) {
        value[i] = 1;
    }
    for (i = 0; i < TOUR_SLOTS; i++) {
        if (slot[i] != 0 && item[slot[i] - 1].param >= 0) {
            ItemParam *cur = (ItemParam *)(item[slot[i] - 1].param * sizeof(ItemParam) + (u32)param);

            for (j = 0; j < 8; j++) {
                value[j] += cur->value[j];
                flags |= cur->flags[0];
                flags |= (u64)cur->flags[1] << 32;
            }
        }
    }
    for (j = 0; j < 8; j++) {
        if (value[j] > max) {
            value[j] = max;
        }
    }
    return flags;
}

void TourBracket_Init(void) {
    gTourBracket = Mem_Alloc(sizeof(TourBracket));
    memset(gTourBracket, 0, sizeof(TourBracket));
    srand((s32)func_00339410());
    if (gGameWork->save[0] != NULL && gGameWork->save[1] != NULL) {
        gTourBracket->save[0] = gGameWork->save[0];
        gTourBracket->save[1] = gGameWork->save[1];
    }
    gTourBracket->save[0] = gSaveData;
    gTourBracket->save[1] = gSaveData;
    TourTable_Load(gTourBracket);
    CharaList_Build(&gTourBracket->num, gTourBracket->entry, &gTourBracket->srcNum, &gTourBracket->src);
    gTourBracket->srcNum = gTourBracket->num;
    gTourBracket->src = gTourBracket->entry;
    gTourBracket->unk2D8 = gTourBracket->unk1AF0;
    gTourBracket->unk8 = Mem_Alloc(ENTRY_PICS);
    gTourBracket->unkC = Mem_Alloc(ENTRY_PICS);
    gTourBracket->unk10 = Mem_Alloc(ENTRY_PICS_2);
    gTourBracket->unk14 = Mem_Alloc(ENTRY_PICS_2);
    switch (TOUR_STATE.level) {
        case 0:
            gTourBracket->rounds = 3;
            gTourBracket->entrantNum = 8;
            gTourBracket->scrollMin = 0;
            break;
        case 1:
            gTourBracket->rounds = 4;
            gTourBracket->entrantNum = 16;
            gTourBracket->scrollMin = -0x200;
            break;
        case 2:
        case 3:
            gTourBracket->rounds = 5;
            gTourBracket->entrantNum = 13;
            gTourBracket->scrollMin = -0x100;
            break;
    }
    memcpy(&gTourBracket->entrants, &TOUR_STATE.entrants, gTourBracket->entrantNum * sizeof(TourEntrant));
    if (!(gGameWork->flags & GAME_FLAG_TOUR)) {
        memset(&TOUR_STATE.pairs, 0, sizeof(TourPairs));
        TourTable_ChooseEntrants(gTourBracket);
        TourTable_Shuffle(gTourBracket);
        TourTable_SetPairs(gTourBracket);
    }
    if (gGameWork->flags & GAME_FLAG_TOUR) {
        gTourBracket->round = TOUR_STATE.round;
        gTourBracket->match = TOUR_STATE.match;
        gTourBracket->pairs = TOUR_STATE.pairs;
        TourTable_LoadPair(gTourBracket);
        TourTable_TakeResult(gTourBracket);
        TourTable_DecideOthers(gTourBracket);
    }
    while (1) {
        if (HasFlag(ENTRANT(MATCH.entrant[0]).flags, ENTRANT_PLAYER) ||
            HasFlag(ENTRANT(MATCH.entrant[1]).flags, ENTRANT_PLAYER)) {
            break;
        }
        gTourBracket->match++;
    }
    if (gGameWork->flags & GAME_FLAG_TOUR) {
        TourTable_DecideLast(gTourBracket);
    }
    TourTable_SetPortraits(gTourBracket);
}

void TourBracket_Term(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gTourBracket->movie[i]);
    }
    Mem_Free(gTourBracket->unk8);
    Mem_Free(gTourBracket->unkC);
    Mem_Free(gTourBracket->unk10);
    Mem_Free(gTourBracket->unk14);
    Mem_Free(gTourBracket->unk18);
    Mem_Free(gTourBracket->archive);
    Mem_Free(gTourBracket->file);
    Mem_Free(gTourBracket);
}

void TourBracket_Draw(void) {
    s32 i;

    Picture_Draw(gTourBracket->back, 0, 0x80);
    TourTable_Draw(gTourBracket);
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gTourBracket->movie[i]);
    }
}

void func_003D0318(void) {
}

void TourBracket_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gTourBracket->movie[i]);
    }
    if (gTourBracket->flags & BRACKET_OVER) {
        return;
    }
    if (Movie_GetFlags(&gTourBracket->movie[1]) & MOVIE_SOUND) {
        Sound_Play(2, 6, 0x40, 0x40, 1);
    }
    if (gTourBracket->flags & BRACKET_4000) {
        if (gTourBracket->flags & BRACKET_10) {
            return;
        }
        gTourBracket->flags |= BRACKET_OVER;
        if (TOUR_STATE.players == 1) {
            if (TourTable_IsFinal(gTourBracket) && TOUR_STATE.level != 0) {
                gTourBracket->flags |= BRACKET_SECOND;
            } else {
                gTourBracket->flags |= BRACKET_LOST;
            }
        }
        return;
    }
    if (!(gTourBracket->flags & (BRACKET_READY | BRACKET_RESULT)) &&
        (Movie_GetFlags(&gTourBracket->movie[0]) & MOVIE_ON) &&
        (Movie_GetFlags(&gTourBracket->movie[0]) & MOVIE_END)) {
        if (gGameWork->flags & GAME_FLAG_TOUR) {
            TourTable_ShowWin(gTourBracket);
        } else {
            gTourBracket->flags |= BRACKET_READY;
        }
    }
    if ((gTourBracket->flags & BRACKET_40) && (Movie_GetFlags(&gTourBracket->movie[1]) & MOVIE_ON) &&
        (Movie_GetFlags(&gTourBracket->movie[1]) & MOVIE_END)) {
        gTourBracket->flags ^= BRACKET_40;
        gTourBracket->text = 1;
        Movie_SetRate(&gTourBracket->movie[6], 60);
        if (TOUR->kind != TOUR_TENKAICHI) {
            Movie_SetRate(&gTourBracket->movie[3], 60);
            Movie_Reset(&gTourBracket->movie[3]);
        }
        Movie_GotoLabel(&gTourBracket->movie[5], "fr_frame_out");
        gTourBracket->flags |= BRACKET_SCROLL;
        gTourBracket->scrollStep = (SCROLL_MAX - (s32)gTourBracket->scroll) / 30;
    }
    if (gTourBracket->flags & BRACKET_SCROLL) {
        gTourBracket->scroll += gTourBracket->scrollStep;
        if ((s32)gTourBracket->scroll >= SCROLL_MAX) {
            gTourBracket->scroll = SCROLL_MAX;
            gTourBracket->flags ^= BRACKET_SCROLL;
        }
    }
    if ((gTourBracket->flags & BRACKET_RESULT) && (Movie_GetFlags(&gTourBracket->movie[2]) & MOVIE_END)) {
        gTourBracket->flags ^= BRACKET_RESULT;
        gTourBracket->flags |= BRACKET_READY;
        ENTRANT(MATCH.entrant[gTourBracket->winner ^ 1]).flags |= ENTRANT_OUT;
        ENTRANT(MATCH.entrant[0]).flags &= ~ENTRANT_8;
        ENTRANT(MATCH.entrant[1]).flags &= ~ENTRANT_8;
        Movie_SetVisible(&gTourBracket->movie[2], 0);
        ENTRANT(MATCH.entrant[gTourBracket->winner]).unk8 = MATCH.unk8;
        if (MATCH.flags & PAIR_FINAL) {
            if (ENTRANT(MATCH.entrant[gTourBracket->winner]).flags & ENTRANT_PLAYER) {
                if (TOUR_STATE.players == 1) {
                    gTourBracket->text = 0xFB;
                    gTourBracket->flags |= BRACKET_WON;
                } else {
                    gTourBracket->text = 0x12D;
                }
                gTourBracket->flags |= BRACKET_OVER;
                return;
            }
        } else if (MATCH.flags & PAIR_TO_FIRST) {
            PAIR(MATCH.next).entrant[0] = MATCH.entrant[gTourBracket->winner];
        } else if (MATCH.flags & PAIR_TO_SECOND) {
            PAIR(MATCH.next).entrant[1] = MATCH.entrant[gTourBracket->winner];
        }
        TourTable_Next(gTourBracket);
    }
}

void TourBracket_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gTourBracket->movie[5]) || !(gTourBracket->flags & BRACKET_READY)) {
        return;
    }
    if (gPad[0].now & PAD_LEFT) {
        if (gTourBracket->scroll < 0.0f) {
            gTourBracket->scroll += SCROLL_SPEED;
            if (gTourBracket->scroll > 0.0f) {
                gTourBracket->scroll = 0.0f;
            }
        }
    } else if (gPad[0].now & PAD_RIGHT) {
        if (gTourBracket->scroll > gTourBracket->scrollMin) {
            gTourBracket->scroll -= SCROLL_SPEED;
            if (gTourBracket->scroll < gTourBracket->scrollMin) {
                gTourBracket->scroll = gTourBracket->scrollMin;
            }
        }
    } else if (gPad[0].pressed & PAD_CROSS) {
        if (gTourBracket->flags & BRACKET_100) {
            return;
        }
        if (gTourBracket->flags & BRACKET_OVER) {
            if (gTourBracket->text == 0) {
                gTourBracket->flags |= BRACKET_LEAVE;
                gTourBracket->time = 15;
                *isOn = 0;
            }
        } else {
            TourTable_ShowVs(gTourBracket);
            gTourBracket->flags ^= BRACKET_READY;
        }
        Sound_Play(0, SE_OK, 0x40, 0x40, 1);
    }
}

/* The values of a fighter from the table, with the items if it is one of the player's own. */
#define SET_PLAYER(n)                                                                                           \
    if (ENTRANT(MATCH.entrant[n]).flags & ENTRANT_ITEMS) {                                                      \
        flags = TourBracket_AddParams(gTourBracket->item, gTourBracket->param,                                  \
                                      ENTRANT(MATCH.entrant[n]).item, value, 20);                               \
        healthMax = info[ENTRANT(MATCH.entrant[n]).chara].unk0 + func_0024B7F0(value[0]);                       \
        unk4 = info[ENTRANT(MATCH.entrant[n]).chara].unk4;                                                      \
    } else {                                                                                                    \
        flags = 0;                                                                                              \
        for (j = 0; j < 8; j++) {                                                                               \
            value[j] = 1;                                                                                       \
        }                                                                                                       \
        healthMax = info[ENTRANT(MATCH.entrant[n]).chara].unk0;                                                 \
        unk4 = info[ENTRANT(MATCH.entrant[n]).chara].unk4;                                                      \
    }                                                                                                           \
    if (gTourBracket->round != 0) {                                                                             \
        switch (TOUR->kind) {                                                                                   \
            case TOUR_CELL:                                                                                     \
            case TOUR_DAI_TENKAICHI:                                                                            \
                health = healthMax * (ENTRANT(MATCH.entrant[n]).health * 0.01f);                               \
                health += (s32)(healthMax * 0.2f);                                                             \
                if (healthMax < health) {                                                                       \
                    health = healthMax;                                                                         \
                }                                                                                               \
                break;                                                                                          \
            default:                                                                                           \
                health = healthMax;                                                                            \
                break;                                                                                          \
        }                                                                                                       \
    } else {                                                                                                    \
        health = healthMax;                                                                                     \
    }

#define SET_ENEMY(n)                                                                                            \
    flags = Items_AddParamsById(gTourBracket->item, gTourBracket->param,                                        \
                                gTourBracket->enemy[TOUR_STATE.level].item[gTourBracket->round], value, 125);        \
    healthMax = info[ENTRANT(MATCH.entrant[n]).chara].unk0 + func_0024B7F0(value[0]);                           \
    unk4 = info[ENTRANT(MATCH.entrant[n]).chara].unk4;                                                          \
    if (gTourBracket->round != 0) {                                                                             \
        health = healthMax;                                                                                     \
        if (TOUR->kind == TOUR_CELL && !(ENTRANT(MATCH.entrant[n]).flags & ENTRANT_4)) {                        \
            srand((s32)func_00339410());                                                                        \
            health = healthMax - healthMax * (rand() % 50 * 0.01f);                                             \
        }                                                                                                       \
    } else {                                                                                                    \
        health = healthMax;                                                                                     \
    }

#define CHARA_OF(n) (ENTRANT(MATCH.entrant[n]).chara * 9 + ENTRANT(MATCH.entrant[n]).color)

s32 TourBracket_Run(s32 part) {
    s32 isOn = 1;

    TourBracket_Init();
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                TourTalk_Tenkaichi(gTourBracket);
                break;
            case TOUR_CELL:
                TourTalk_Cell(gTourBracket);
                break;
            case TOUR_DAI_TENKAICHI:
                TourTalk_DaiTenkaichi(gTourBracket);
                break;
        }
        TourTable_StepLoad(gTourBracket);
        TourBracket_Step();
        TourBracket_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver()) {
            if (!(gGameWork->flags & GAME_FLAG_TOUR)) {
                if (!gTourBracket->isGreeted) {
                    gTourBracket->isGreeted = 1;
                    gTourBracket->text = 0x33;
                }
            } else {
                if (!gTourBracket->isGreeted) {
                    gTourBracket->isGreeted = 1;
                    gTourBracket->text = 0x97;
                }
            }
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gTourBracket->flags & BRACKET_LEAVE) {
            if (gTourBracket->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else if (gTourBracket->flags & BRACKET_4000) {
            if (gTourBracket->flags & BRACKET_OVER) {
                gTourBracket->flags |= BRACKET_LEAVE;
                gTourBracket->time = 15;
                isOn = 0;
            }
        } else {
            TourBracket_Control(&isOn);
        }
    }
    if (isOn) {
        CharaInfo *info;
        s32 chara[2];
        s32 value[8];
        s32 stage;
        s32 rule;
        s32 bgm;
        s32 i;
        s32 j;

        gGameWork->flags |= GAME_FLAG_TOUR;
        TOUR_STATE.round = gTourBracket->round;
        TOUR_STATE.match = gTourBracket->match;
        TOUR_STATE.entrants = gTourBracket->entrants;
        TOUR_STATE.pairs = gTourBracket->pairs;
        info = gBattle->files.unk4;
        stage = 0;
        rule = 0;
        bgm = 0x12;
        Battle_ClearSetup();
        gBattle->flags = 0;
        if (HasFlag(ENTRANT(MATCH.entrant[0]).flags, ENTRANT_PLAYER)) {
            if (HasFlag(ENTRANT(MATCH.entrant[1]).flags, ENTRANT_PLAYER)) {
                gBattle->flags |= BATTLE_FLAG_SPLIT;
                chara[0] = CHARA_OF(0);
                chara[1] = CHARA_OF(1);
                Battle_SetSide(0, 1, 0, 0);
                Battle_SetSide(1, 1, 0, 0);
                gTourBracket->flags |= BRACKET_BOTH;
            } else {
                chara[0] = CHARA_OF(0);
                chara[1] = CHARA_OF(1);
                Battle_SetSide(0, 1, 0, 0);
                Battle_SetSide(1, 1, 1, 0);
                gTourBracket->flags |= BRACKET_LEFT;
            }
        } else {
            chara[0] = CHARA_OF(1);
            chara[1] = CHARA_OF(0);
            Battle_SetSide(0, 1, 0, 0);
            Battle_SetSide(1, 1, 1, 0);
            gTourBracket->flags |= BRACKET_RIGHT;
        }
        for (i = 0; i < 2; i++) {
            u64 flags;
            s32 health;
            s32 healthMax;
            s32 unk4;

            if (gTourBracket->flags & BRACKET_BOTH) {
                SET_PLAYER(i);
            } else if (gTourBracket->flags & BRACKET_LEFT) {
                if (i == 0) {
                    SET_PLAYER(0);
                } else {
                    SET_ENEMY(1);
                }
            } else {
                if (i == 0) {
                    SET_PLAYER(1);
                } else {
                    SET_ENEMY(0);
                }
            }
            Battle_SetMember(&Battle_GetSide(i)->member[0], chara[i], 0,
                             gTourBracket->enemy[TOUR_STATE.level].cpu[gTourBracket->round], 0, 1, value[0], value[1],
                             value[2], value[3], value[4], value[5], value[6], value[7], flags, health, healthMax,
                             unk4);
        }
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                rule = 3;
                stage = func_0024AF50(7);
                bgm = 0x11;
                break;
            case TOUR_CELL:
                rule = 4;
                stage = func_0024AF50(8);
                bgm = rand() % 7 + 0x15;
                break;
            case TOUR_DAI_TENKAICHI:
                srand((s32)func_00339410());
                switch (rand() % 6) {
                    case 0:
                        stage = func_0024AF50(0);
                        break;
                    case 1:
                        stage = func_0024AF50(1);
                        break;
                    case 2:
                        stage = func_0024AF50(2);
                        break;
                    case 3:
                        stage = func_0024AF50(3);
                        break;
                    case 4:
                        stage = func_0024AF50(4);
                        break;
                    case 5:
                        stage = func_0024AF50(6);
                        break;
                }
                rule = 5;
                bgm = rand() % 12 + 0x11;
                break;
        }
        Battle_SetSetup(3, bgm, 0, rule, 0, stage);
    } else {
        if (gTourBracket->flags & BRACKET_WON) {
            TOUR->flags |= TOUR_WON;
        } else if (gTourBracket->flags & BRACKET_SECOND) {
            TOUR->flags |= TOUR_SECOND;
        }
        if (gTourBracket->flags & (BRACKET_WON | BRACKET_SECOND | BRACKET_LOST)) {
            gGameWork->unk1C = TOUR_MODE_RESULT;
        } else {
            gGameWork->unk1C = TOUR_MODE_MENU;
        }
        gGameWork->flags &= ~GAME_FLAG_TOUR;
        gGameWork->flags &= ~GAME_FLAG_TOUR_20;
    }
    TourBracket_Term();
    VifList_Reset();
    return isOn;
}
