#include "common.h"
#include "battle/battle_work.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "screen/film.h"
#include "screen/screen_list.h"
#include "screen/team_select.h"
#include "sys/file.h"
#include "sys/pad.h"

/* What the player's team gets after a battle: experience, money and items. */

#define TEAM_MAX 5
#define REWARD_ITEMS 3
#define EDIT_VALUES 8
#define FACES 134

typedef struct {
    void *file;
    u32 *archive;
    u32 *faces; /* 8 */
    u32 *names;
    u32 *forms; /* 0x10 */
    u32 *texts;
    Movie movie;           /* 0x18 */
    ScreenTex *tex;        /* 0x40 */
    MoviePic *picture[24]; /* 0x44 */
    s32 flags;             /* 0xA4 */
    s32 unkA8;
    s32 time; /* 0xAC */
    s32 unkB0;
    s32 itemNum;
    s32 charaNum; /* 0xB8 */
    s32 expShown; /* counts up to `exp` */
    s32 exp;      /* 0xC0 */
    s32 zeniShown;
    s32 zeni; /* 0xC8 */
    s32 item[REWARD_ITEMS];
    s32 level[TEAM_MAX][2]; /* 0xD8: before and after */
    s32 listNum;                 /* 0x100 */
    CharaEntry *list;
    Item *items; /* 0x108 */
    ItemParam *param;
    ExpTable *expTable; /* 0x110 */
    MovieRect *font;
    TeamOwn *own; /* 0x118 */
} Reward; /* 0x11C */

/* Reward.flags */
#define REWARD_START 1 /* guess */
#define REWARD_LEAVE 2
#define REWARD_LEVEL_UP(i) (4 << (i)) /* one for each of the team */
#define REWARD_LEVEL_UP_ANY 0x7C
#define REWARD_COUNT_EXP 0x80
#define REWARD_COUNT_ZENI 0x100
#define REWARD_LEVELS 0x200 /* the second page */
#define REWARD_WON 0x400
#define REWARD_HAS_ITEM 0x800
#define REWARD_NOTHING 0x1000

#define ITEM_FIRST_186 0x186 /* 25 items that set a bit of the save data when they are new */
#define ITEM_NUM_186 25

Reward *gReward = NULL;

void Bgm_Play(s32 id);
s32 Bgm_FadeOut(void);
void Adx_StopAll(void);
void Picture_Draw(ScreenTex *tex, s32 a, s32 b);
void VifList_Send(void);
void VifList_Reset(void);
void Pad_Update(void);
void Sound_Update(void);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void SaveData_AddItem(s32 id, s32 max, s32 num);                  /* gives the player an item */
void SaveData_AddZeni(s32 zeni);                                  /* and money */
void Text_Draw(void);
s32 func_00325830(char *dst, const char *format, ...);

#define SE_OK 1
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

void Reward_SetFaces(void) {
    s32 place[TEAM_MAX] = { 17, 20, 21, 22, 23 };
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < TEAM_MAX; i++) {
        if (i < gReward->charaNum) {
            tex = (ScreenTex *)ARCHIVE_PART(gReward->faces, gReward->own[i].id + 1);
            gReward->picture[place[i]] = TEX_PICTURE(tex, 0);
        }
    }
}

#define LOAD_TEX(part)                                       \
    tex = (ScreenTex *)ARCHIVE_PART(gReward->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void Reward_Init(s32 *isWon, s32 kind) {
    s32 value[EDIT_VALUES];
    ScreenTex *tex = NULL;
    BattleResult *result;
    TeamRule *rule;
    Movie *movie;
    f32 exp;
    s32 i;

    gReward = Mem_Alloc(sizeof(Reward));
    memset(gReward, 0, sizeof(Reward));
    if (gReward->file == NULL) {
        File_LoadStep(gGameWork->fileBase + 0x10, 0, 1);
        while ((gReward->file = (void *)File_LoadStep(0, 0, 0)) == NULL) {
        }
    }
    gReward->archive = func_002B24C8(gReward->file, NULL, 0);
    gReward->expTable = (ExpTable *)ARCHIVE_PART(gReward->archive, 22);
    gReward->items = (Item *)(ARCHIVE_PART(gReward->archive, 16) + 1);
    gReward->param = (ItemParam *)(ARCHIVE_PART(gReward->archive, 17) + 1);
    result = &gBattle->result;
    rule = StoryTeam_GetRule();
    if (result->flags & 1) {
        if (kind) {
            ScreenBgm_Play(10, -80);
        } else {
            ScreenBgm_Play(0, -80);
        }
        gReward->flags |= REWARD_WON;
        if ((gBattle->setup.flags & 2) && !(result->flags2 & 0x10000)) {
            gReward->flags |= REWARD_NOTHING;
        }
        if (result->flags2 & 0x10000) {
            gReward->flags |= REWARD_HAS_ITEM;
            for (i = 0; i < 2; i++) {
                if (rule->item[i] >= 0) {
                    if (gReward->items[rule->item[i]].max != 1 || gSaveData->unk1F30[rule->item[i]].unk2 == 0) {
                        gReward->item[gReward->itemNum++] = rule->item[i];
                        if (rule->item[i] >= ITEM_FIRST_186 && rule->item[i] < ITEM_FIRST_186 + ITEM_NUM_186) {
                            if (gSaveData->unk1F30[rule->item[i]].unk2 == 0) {
                                gSaveData->unk8 |= 4;
                            }
                        }
                    }
                }
            }
        }
        if (result->unk48[0]) {
            gReward->flags |= REWARD_HAS_ITEM;
            gReward->item[gReward->itemNum++] = result->unk48[0] + 0x163;
        }
        if (gReward->flags & REWARD_NOTHING) {
            gReward->exp = 0;
            gReward->zeni = 0;
        } else {
            gReward->zeni = rule->zeni;
            exp = gGameWork->unk2C.unk10;
            if (result->flags2 & 1) {
                exp *= gReward->expTable->end[2];
            } else if (result->flags2 & 8) {
                exp *= gReward->expTable->end[1];
            } else if (result->flags2 & 4) {
                exp *= gReward->expTable->end[0];
            }
            exp *= gReward->expTable->level[gGameWork->unk2C.unkC];
            gReward->exp = exp;
        }
    } else {
        ScreenBgm_Play(1, -80);
        *isWon = 0;
        gReward->exp = 0;
        gReward->zeni = 0;
    }
    LOAD_TEX(3);
    gReward->tex = tex;
    LOAD_TEX(5);
    if (gReward->flags & REWARD_WON) {
        gReward->picture[0] = TEX_PICTURE(tex, 0);
    } else {
        gReward->picture[0] = TEX_PICTURE(tex, 1);
    }
    LOAD_TEX(6);
    gReward->picture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(14);
    gReward->picture[2] = TEX_PICTURE(tex, 0);
    gReward->picture[3] = TEX_PICTURE(tex, 1);
    LOAD_TEX(13);
    gReward->picture[14] = TEX_PICTURE(tex, 0);
    gReward->picture[5] = TEX_PICTURE(tex, 1);
    gReward->picture[6] = TEX_PICTURE(tex, 2);
    LOAD_TEX(7);
    gReward->picture[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gReward->picture[7] = TEX_PICTURE(tex, 0);
    gReward->picture[8] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gReward->picture[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(10);
    gReward->picture[10] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gReward->picture[15] = TEX_PICTURE(tex, 0);
    LOAD_TEX(2);
    gReward->picture[12] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gReward->picture[19] = TEX_PICTURE(tex, 0);
    gReward->picture[13] = TEX_PICTURE(tex, 1);
    movie = &gReward->movie;
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gReward->archive, 1), gReward->picture);
    Movie_SetRate(movie, 60);
    gReward->list = (CharaEntry *)(ARCHIVE_PART(gReward->archive, 21) + 1);
    gReward->listNum = *ARCHIVE_PART(gReward->archive, 21);
    gReward->faces = func_002B24C8(ARCHIVE_PART(gReward->archive, 15), NULL, 0);
    for (i = 0; i < FACES; i++) {
        tex = (ScreenTex *)ARCHIVE_PART(gReward->faces, i + 1);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gReward->names = ARCHIVE_PART(gReward->archive, 18);
    gReward->forms = ARCHIVE_PART(gReward->archive, 19);
    gReward->texts = ARCHIVE_PART(gReward->archive, 20);
    gReward->font = (MovieRect *)ARCHIVE_PART(gReward->archive, 11);
    gReward->own = StoryTeam_GetOwn();
    gReward->charaNum = StoryTeam_CountOwn();
    Reward_SetFaces();
    for (i = 0; i < gReward->charaNum; i++) {
        s32 save = CharaList_FindChara(gReward->own[i].id, gReward->listNum, gReward->list, 1);

        Items_AddParams(gReward->items, gReward->param, gSaveData->chara[save].item, value, 20);
        gReward->level[i][0] = Items_SumParams(value);
        Items_AddExp(gReward->items, gSaveData->chara[save].item, gReward->expTable, gReward->exp);
        Items_AddParams(gReward->items, gReward->param, gSaveData->chara[save].item, value, 20);
        gReward->level[i][1] = Items_SumParams(value);
        if (gReward->level[i][0] < gReward->level[i][1]) {
            gReward->flags |= REWARD_LEVEL_UP(i);
        }
    }
    for (i = 0; i < REWARD_ITEMS; i++) {
        if (i < gReward->itemNum) {
            SaveData_AddItem(gReward->item[i], gReward->items[gReward->item[i]].max, 1);
        }
    }
    SaveData_AddZeni(gReward->zeni);
    Bgm_Play(0x3E21);
}

void Reward_Term(void) {
    ScreenBgm_Stop();
    Movie_Close(&gReward->movie);
    Mem_Free(gReward->faces);
    Mem_Free(gReward->archive);
    Mem_Free(gReward->file);
    Mem_Free(gReward);
}

#define EXP_DIGITS 5
#define ZENI_DIGITS 7
#define LEVEL_DIGITS 3

void Reward_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char itemName[32];
    char icon[32];
    char exp[32];
    MovieRef expRef[EXP_DIGITS];
    u8 expDigit[16];
    char zeni[32];
    MovieRef zeniRef[ZENI_DIGITS];
    u8 zeniDigit[16];
    char chara[32];
    char level[32];
    MovieRef number[LEVEL_DIGITS];
    u8 digit[16];
    Movie *movie;
    s32 i;
    s32 j;
    s32 x = 0;
    s32 y = 0;

    Picture_Draw(gReward->tex, 0, 0x80);
    movie = &gReward->movie;
    if (gReward->flags & REWARD_HAS_ITEM) {
        for (i = 0; i < REWARD_ITEMS; i++) {
            func_00325830(itemName, "mc_item_name_%d", i);
            Movie_FindClip(movie, itemName, &ref);
            if (i < gReward->itemNum) {
                ScreenText_Draw(movie, &ref, 8, 0, gReward->texts, gReward->item[i] + 1, 0);
            }
        }
    }
    for (i = 0; i < REWARD_ITEMS + 1; i++) {
        func_00325830(icon, "mc_pay_icon_%d", i);
        Movie_FindClip(movie, icon, &ref);
        if (i != 0) {
            if (i < gReward->itemNum + 1 && (gReward->flags & REWARD_HAS_ITEM)) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                rect.top = gReward->items[gReward->item[i - 1]].icon / 4 * 64;
                rect.bottom = rect.top + 64;
                rect.left = gReward->items[gReward->item[i - 1]].icon % 4 * 64;
                rect.right = rect.left + 64;
                Movie_SetClipRect(movie, &ref, &rect);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        } else {
            rect.top = 64;
            rect.bottom = 128;
            rect.left = 64;
            rect.right = 128;
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    for (i = 0; i < EXP_DIGITS; i++) {
        func_00325830(exp, "mc_exp_namber_%d", EXP_DIGITS - 1 - i);
        Movie_FindClip(movie, exp, &expRef[i]);
    }
    Digits_Set(expDigit, gReward->expShown, EXP_DIGITS);
    Digits_Draw(movie, expRef, x, y, gReward->font, expDigit);
    for (i = 0; i < ZENI_DIGITS; i++) {
        func_00325830(zeni, "mc_pay_zenny_point_%d", ZENI_DIGITS - 1 - i);
        Movie_FindClip(movie, zeni, &zeniRef[i]);
    }
    Digits_Set(zeniDigit, gReward->zeniShown, ZENI_DIGITS);
    Digits_Draw(movie, zeniRef, x, y, gReward->font, zeniDigit);
    for (i = 0; i < TEAM_MAX; i++) {
        if (i < gReward->charaNum) {
            s32 id = gReward->own[i].id;

            func_00325830(chara, "mc_name_%d", i);
            Movie_FindClip(movie, chara, &ref);
            ScreenText_DrawFit225(movie, &ref, 0, 0, gReward->names, id, 0);
            func_00325830(chara, "mc_fome_%d", i);
            Movie_FindClip(movie, chara, &ref);
            ScreenText_DrawFit212(movie, &ref, 0, 0, gReward->forms, id, 0);
        }
    }
    if (!(gReward->flags & REWARD_LEVEL_UP_ANY)) {
        Movie_FindClip(movie, "mc_lv_up_text", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < TEAM_MAX; i++) {
        if (!(gReward->flags & REWARD_LEVEL_UP(i))) {
            func_00325830(level, "mc_lv_up_icon_%d", i);
            Movie_FindClip(movie, level, &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    for (i = 0; i < TEAM_MAX; i++) {
        func_00325830(level, "mc_lv_icon_%d", i);
        Movie_FindClip(movie, level, &ref);
        if (gReward->flags & REWARD_LEVEL_UP(i)) {
            Movie_SetClipClut(movie, &ref, 1);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    for (i = 0; i < TEAM_MAX; i++) {
        for (j = 0; j < LEVEL_DIGITS; j++) {
            func_00325830(level, "mc_lv_%d_%d_a", i, LEVEL_DIGITS - 1 - j);
            Movie_FindClip(movie, level, &number[j]);
        }
        if (i < gReward->charaNum) {
            Digits_SetZeros(digit, gReward->level[i][0], LEVEL_DIGITS, 1);
            Digits_Draw(movie, number, x, y, gReward->font, digit);
        } else {
            digit[0] = DIGIT_BLANK;
            digit[1] = DIGIT_BLANK;
            digit[2] = DIGIT_BLANK;
            digit[3] = DIGIT_END;
            Digits_Draw(movie, number, x, y, gReward->font, digit);
        }
    }
    for (i = 0; i < TEAM_MAX; i++) {
        for (j = 0; j < LEVEL_DIGITS; j++) {
            func_00325830(level, "mc_lv_%d_%d_b", i, LEVEL_DIGITS - 1 - j);
            Movie_FindClip(movie, level, &number[j]);
            Movie_SetClipClut(movie, &number[j], 1);
        }
        if (!(gReward->flags & REWARD_LEVEL_UP(i))) {
            digit[0] = DIGIT_BLANK;
            digit[1] = DIGIT_BLANK;
            digit[2] = DIGIT_BLANK;
            digit[3] = DIGIT_END;
            Digits_Draw(movie, number, x, y, gReward->font, digit);
        } else if (i < gReward->charaNum) {
            Digits_SetZeros(digit, gReward->level[i][1], LEVEL_DIGITS, 1);
            Digits_Draw(movie, number, x, y, gReward->font, digit);
        } else {
            digit[0] = DIGIT_BLANK;
            digit[1] = DIGIT_BLANK;
            digit[2] = DIGIT_BLANK;
            digit[3] = DIGIT_END;
            Digits_Draw(movie, number, x, y, gReward->font, digit);
        }
    }
    Movie_Draw(&gReward->movie);
}

void Reward_Step(void) {
    Movie_Step(&gReward->movie);
    if (gReward->flags & REWARD_WON) {
        if (Movie_GetFlags(&gReward->movie) & MOVIE_END) {
            if (gReward->flags & REWARD_COUNT_EXP) {
                gReward->flags |= REWARD_COUNT_ZENI;
            } else {
                gReward->flags |= REWARD_COUNT_EXP;
            }
        }
    }
    if ((gReward->flags & REWARD_COUNT_EXP) && gReward->expShown < gReward->exp) {
        gReward->expShown += 3;
        if (gReward->expShown >= gReward->exp) {
            gReward->expShown = gReward->exp;
            gReward->flags ^= REWARD_COUNT_EXP;
        }
    }
    if ((gReward->flags & REWARD_COUNT_ZENI) && gReward->zeniShown < gReward->zeni) {
        gReward->zeniShown += 9;
        if (gReward->zeniShown >= gReward->zeni) {
            gReward->zeniShown = gReward->zeni;
            gReward->flags ^= REWARD_COUNT_ZENI;
        }
    }
}

void Reward_Control(s32 *isWon) {
    if (!Movie_TakesPad(&gReward->movie)) {
        return;
    }
    if (gPad[0].pressed & PAD_CROSS) {
        if (gReward->flags & (REWARD_COUNT_EXP | REWARD_COUNT_ZENI)) {
            gReward->expShown = gReward->exp;
            gReward->zeniShown = gReward->zeni;
            gReward->flags &= ~(REWARD_COUNT_EXP | REWARD_COUNT_ZENI);
        } else if (gReward->flags & REWARD_LEVELS) {
            gReward->flags |= REWARD_START;
            gReward->flags |= REWARD_LEAVE;
            gReward->time = 15;
        } else {
            gReward->flags |= REWARD_LEVELS;
            Movie_GotoLabel(&gReward->movie, "fr_lv_up_chara");
            if (gReward->flags & REWARD_LEVEL_UP_ANY) {
                ScreenBgm_Play(8, -80);
            }
        }
        PLAY_SE(SE_OK);
    }
}

s32 Reward_Run(s32 kind) {
    s32 isWon = 1;

    Reward_Init(&isWon, kind);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        Reward_Step();
        Reward_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gReward->flags & REWARD_LEAVE) {
            if (gReward->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            Reward_Control(&isWon);
        }
    }
    Reward_Term();
    VifList_Reset();
    Adx_StopAll();
    return isWon;
}
