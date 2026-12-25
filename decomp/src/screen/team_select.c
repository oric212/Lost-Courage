#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_work.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "screen/chara_edit.h"
#include "screen/film.h"
#include "screen/item_list.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/pad.h"

/*
 * A screen where the player puts together a team from up to five characters, against a given team. Each member can go
 * to the character edit screen.
 */

#define TEAM_MAX 5
#define TEAM_FACES 7
#define TEAM_MOVIES 2
#define EDIT_SLOTS 7
#define EDIT_VALUES 8
#define FACES 134
#define FILE_CHARA 0x56B

/* What the caller offers and asks for. */
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 id;
    s32 color; /* guess */
} TeamOwn; /* 0x10 */

typedef struct {
    s32 unk0;
    s32 unk4;
    u8 unk8;
    s32 id; /* 0xC */
    s32 color;
    s32 unk14[3]; /* by gGameWork->unk2C.unkC */
    s32 item[3][EDIT_SLOTS];
    s32 unk74;
} TeamEnemy; /* 0x78 */

typedef struct {
    s32 unk0;
    s32 bgm;
    s32 unk8;
    s32 rule; /* 0xC */
    s32 num;
} TeamRule;

typedef struct {
    s32 id;
    s32 face; /* CHARA_LOCKED once it is in the team */
} TeamChoice;

typedef struct {
    s32 id; /* negative: nobody */
    s32 level;
    s32 save; /* its place in the save data */
    s32 color;
    s32 choice;
} TeamMember; /* 0x14 */

typedef struct {
    void *file;
    u32 *archive;
    void *packed[2]; /* 8 */
    u32 *portrait[2];
    u32 *faces; /* 0x18 */
    u32 *names;
    u32 *forms; /* 0x20 */
    u32 *texts;
    Movie movie[TEAM_MOVIES]; /* 0x28 */
    ScreenTex *tex; /* 0x78 */
    MoviePic *picture0[36]; /* 0x7C: 14 to 18: the player's team, 22 to 26: the other one */
    MoviePic *picture1[20]; /* 0x10C: from the fourth: the characters to choose from */
    s32 flags; /* 0x15C */
    s32 column; /* 0x160 */
    s32 confirm;
    s32 cursor; /* 0x168 */
    s32 mode;
    s32 time; /* 0x170 */
    TeamChoice choice[TEAM_MAX];
    s32 choiceNum; /* 0x19C */
    TeamMember team[BATTLE_SIDES][TEAM_MAX]; /* 0x1A0 */
    s32 num[BATTLE_SIDES]; /* 0x268 */
    s32 chosen; /* 0x270 */
    s32 enemy; /* whose picture is shown */
    s32 level[BATTLE_SIDES]; /* 0x278 */
    s32 charaNum; /* 0x280 */
    CharaEntry *charas;
    Item *item; /* 0x288 */
    ItemParam *param;
    MovieRect *font; /* 0x290 */
    s32 loadState;
    s32 loadSide;
    f32 alpha[BATTLE_SIDES]; /* 0x29C */
    TeamOwn *own; /* 0x2A4 */
    TeamEnemy *enemies;
} TeamSelect; /* 0x2AC */

/* TeamSelect.flags; those with a side stand once for each side. */
#define TEAM_START 1 /* guess */
#define TEAM_LEAVE 2
#define TEAM_CHANGED(side) (4 << (side))
#define TEAM_PICTURE(side) (0x10 << (side))
#define TEAM_EDIT 0x40
#define TEAM_EDIT_LOAD 0x80
#define TEAM_EDIT_OPEN 0x100
#define TEAM_HIDE(side) (0x200 << (side))

/* TeamSelect.mode */
enum { TEAM_MEMBER, TEAM_CHARA, TEAM_CONFIRM, TEAM_RULE };

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_AGAIN, LOAD_NEXT };

TeamSelect *gTeamSelect = NULL;

extern s32 D_003876AC;

s32 CharaList_FindChara(s32 id, s32 num, CharaEntry *entry, s32 isSpecial);
void Bgm_Play(s32 id);
s32 Bgm_FadeOut(void);
void Adx_StopAll(void);
void func_00277E70(ScreenTex *tex, s32 a, s32 b);
void func_0028B090(void);
void func_0028B218(void);
void func_0028BDA0(void);
void func_00297978(void);
void func_00297FE0(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void func_002A0800(void);
s32 func_00325830(char *dst, const char *format, ...);
TeamOwn *func_002AD4E0(void);
s32 func_002AD540(void);
TeamEnemy *func_002AD588(void);
s32 func_002AD5E8(void);
TeamRule *func_002AD630(void);

#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gTeamSelect->faces, (id) + 1))

/* The items of an enemy as the slots of a character. */
static inline void TeamSelect_GetSlots(SaveSlot *slot, s32 idx) {
    s32 i;

    for (i = 0; i < EDIT_SLOTS; i++) {
        if (gTeamSelect->enemies[idx].item[gGameWork->unk2C.unkC][i] < 0) {
            slot[i].id = 0;
        } else {
            slot[i].id = gTeamSelect->enemies[idx].item[gGameWork->unk2C.unkC][i] + 1;
        }
    }
}

void TeamSelect_SetFaces(void) {
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < TEAM_FACES; i++) {
        if (i < gTeamSelect->choiceNum) {
            tex = FACE_TEX(gTeamSelect->choice[i].face);
            gTeamSelect->picture1[3 + i] = TEX_PICTURE(tex, 0);
        } else {
            tex = FACE_TEX(CHARA_NONE);
            gTeamSelect->picture1[3 + i] = TEX_PICTURE(tex, 0);
        }
    }
}

void TeamSelect_SetEnemies(void) {
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < TEAM_MAX; i++) {
        if (i < gTeamSelect->num[1]) {
            gTeamSelect->team[1][i].id = gTeamSelect->enemies[i].id;
            gTeamSelect->team[1][i].color = gTeamSelect->enemies[i].color;
        } else {
            gTeamSelect->team[1][i].id = -1;
            gTeamSelect->team[1][i].color = 0;
        }
    }
    gTeamSelect->level[1] = 0;
    for (i = 0; i < TEAM_MAX; i++) {
        if (gTeamSelect->team[1][i].id >= 0) {
            s32 value[EDIT_VALUES];
            SaveSlot slot[EDIT_SLOTS];

            tex = FACE_TEX(gTeamSelect->team[1][i].id);
            gTeamSelect->picture0[26 - i] = TEX_PICTURE(tex, 0);
            TeamSelect_GetSlots(slot, i);
            Items_AddParams(gTeamSelect->item, gTeamSelect->param, slot, value, 125);
            gTeamSelect->team[1][i].level = Items_SumParams(value);
            gTeamSelect->level[1] += gTeamSelect->team[1][i].level;
        }
    }
}

void TeamSelect_ClearMember(s32 idx) {
    memset(&gTeamSelect->team[0][idx], 0, sizeof(TeamMember));
    gTeamSelect->team[0][idx].id = -1;
    gTeamSelect->picture0[18 - idx] = NULL;
}

void TeamSelect_Load(void) {
    ScreenTex *tex;
    s32 id;

    switch (gTeamSelect->loadState) {
    case LOAD_AGAIN:
        if (gTeamSelect->flags & TEAM_CHANGED(gTeamSelect->loadSide ^ 1)) {
            gTeamSelect->loadSide ^= 1;
        }
        gTeamSelect->loadState = LOAD_NEXT;
        break;
    case LOAD_NEXT:
        if (gTeamSelect->flags & TEAM_CHANGED(gTeamSelect->loadSide)) {
            gTeamSelect->flags ^= TEAM_CHANGED(gTeamSelect->loadSide);
        }
        gTeamSelect->loadState = LOAD_START;
        break;
    case LOAD_START:
        if (gTeamSelect->loadSide == 0) {
            if (gTeamSelect->mode == TEAM_MEMBER || gTeamSelect->mode == TEAM_CONFIRM) {
                id = gTeamSelect->team[0][gTeamSelect->cursor].id;
                if (id < 0) {
                    id = 0;
                }
            } else {
                id = gTeamSelect->choice[gTeamSelect->column].id;
            }
        } else {
            id = gTeamSelect->team[1][gTeamSelect->enemy].id;
        }
        File_QueueAdd(id + FILE_CHARA, gTeamSelect->packed[gTeamSelect->loadSide], 1);
        File_QueueStep(1);
        gTeamSelect->loadState = LOAD_WAIT;
        break;
    case LOAD_WAIT:
        if (File_QueueStep(0)) {
            gTeamSelect->loadState = LOAD_UNPACK;
        }
        break;
    case LOAD_UNPACK:
        func_002B24C8(gTeamSelect->packed[gTeamSelect->loadSide], gTeamSelect->portrait[gTeamSelect->loadSide], 0);
        tex = (ScreenTex *)gTeamSelect->portrait[gTeamSelect->loadSide];
        func_00286568(&tex, (u32 *)tex, (u32 *)tex);
        if (gTeamSelect->loadSide == 0) {
            gTeamSelect->picture0[6] = TEX_PICTURE(tex, 0);
        } else {
            gTeamSelect->picture0[7] = TEX_PICTURE(tex, 0);
        }
        gTeamSelect->flags |= TEAM_PICTURE(gTeamSelect->loadSide);
        if (gTeamSelect->flags & TEAM_CHANGED(gTeamSelect->loadSide ^ 1)) {
            gTeamSelect->loadSide ^= 1;
            gTeamSelect->loadState = LOAD_NEXT;
        } else {
            gTeamSelect->loadState = LOAD_DONE;
        }
        break;
    case LOAD_DONE:
        if (gTeamSelect->flags & TEAM_CHANGED(0)) {
            gTeamSelect->loadSide = 0;
            gTeamSelect->loadState = LOAD_NEXT;
        } else if (gTeamSelect->flags & TEAM_CHANGED(1)) {
            gTeamSelect->loadSide = 1;
            gTeamSelect->loadState = LOAD_NEXT;
        }
        break;
    }
}

void TeamSelect_ChangeChara(s32 side) {
    if (gTeamSelect->flags & TEAM_PICTURE(side)) {
        gTeamSelect->flags ^= TEAM_PICTURE(side);
    } else if (gTeamSelect->loadSide == side) {
        gTeamSelect->loadState = LOAD_AGAIN;
    }
    if (gTeamSelect->flags & TEAM_HIDE(side)) {
        gTeamSelect->flags ^= TEAM_HIDE(side);
    }
    gTeamSelect->flags |= TEAM_CHANGED(side);
}

void TeamSelect_SetMember(void) {
    s32 value[EDIT_VALUES];
    s32 id = gTeamSelect->choice[gTeamSelect->column].id;

    gTeamSelect->team[0][gTeamSelect->cursor].id = id;
    gTeamSelect->team[0][gTeamSelect->cursor].color = gTeamSelect->own[gTeamSelect->column].color;
    gTeamSelect->picture0[18 - gTeamSelect->cursor] = gTeamSelect->picture1[3 + gTeamSelect->column];
    gTeamSelect->team[0][gTeamSelect->cursor].save =
        CharaList_FindChara(id, gTeamSelect->charaNum, gTeamSelect->charas, 1);
    Items_AddParams(gTeamSelect->item, gTeamSelect->param,
                    gSaveData->chara[gTeamSelect->team[0][gTeamSelect->cursor].save].item, value, 20);
    gTeamSelect->team[0][gTeamSelect->cursor].level = Items_SumParams(value);
}

#define LOAD_TEX(part)                                           \
    tex = (ScreenTex *)ARCHIVE_PART(gTeamSelect->archive, part); \
    func_00286568(&tex, (u32 *)tex, (u32 *)tex)

void TeamSelect_Init(void) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gTeamSelect = Mem_Alloc(sizeof(TeamSelect));
    memset(gTeamSelect, 0, sizeof(TeamSelect));
    if (gTeamSelect->file == NULL) {
        File_LoadStep(gGameWork->fileBase + 0x11, 0, 1);
        while ((gTeamSelect->file = (void *)File_LoadStep(0, 0, 0)) == NULL) {
        }
    }
    gTeamSelect->archive = func_002B24C8(gTeamSelect->file, NULL, 0);
    LOAD_TEX(12);
    gTeamSelect->tex = tex;
    LOAD_TEX(17);
    gTeamSelect->picture0[1] = TEX_PICTURE(tex, 0);
    gTeamSelect->picture0[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(16);
    gTeamSelect->picture0[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    gTeamSelect->picture0[19] = TEX_PICTURE(tex, 0);
    LOAD_TEX(4);
    gTeamSelect->picture0[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(10);
    gTeamSelect->picture0[4] = TEX_PICTURE(tex, 0);
    gTeamSelect->picture0[5] = TEX_PICTURE(tex, 1);
    LOAD_TEX(9);
    gTeamSelect->picture0[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gTeamSelect->picture0[13] = TEX_PICTURE(tex, 0);
    gTeamSelect->picture0[21] = TEX_PICTURE(tex, 1);
    LOAD_TEX(2);
    gTeamSelect->picture0[20] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gTeamSelect->picture0[27] = TEX_PICTURE(tex, 0);
    LOAD_TEX(5);
    gTeamSelect->picture0[28] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gTeamSelect->picture0[29] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gTeamSelect->picture0[31] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gTeamSelect->picture0[30] = TEX_PICTURE(tex, 0);
    gTeamSelect->picture0[32] = TEX_PICTURE(tex, 0);
    LOAD_TEX(27);
    gTeamSelect->picture0[33] = TEX_PICTURE(tex, 0);
    movie = &gTeamSelect->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTeamSelect->archive, 1), gTeamSelect->picture0);
    Movie_SetRate(movie, 60);
    LOAD_TEX(24);
    gTeamSelect->picture1[2] = TEX_PICTURE(tex, 0);
    gTeamSelect->picture1[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(22);
    gTeamSelect->picture1[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(21);
    gTeamSelect->picture1[11] = TEX_PICTURE(tex, 0);
    Movie_Open(&gTeamSelect->movie[1], (u8 *)ARCHIVE_PART(gTeamSelect->archive, 23), gTeamSelect->picture1);
    gTeamSelect->charas = (CharaEntry *)(ARCHIVE_PART(gTeamSelect->archive, 18) + 1);
    gTeamSelect->charaNum = *ARCHIVE_PART(gTeamSelect->archive, 18);
    gTeamSelect->faces = func_002B24C8(ARCHIVE_PART(gTeamSelect->archive, 15), NULL, 0);
    for (i = 0; i < FACES; i++) {
        tex = (ScreenTex *)ARCHIVE_PART(gTeamSelect->faces, i + 1);
        func_00286568(&tex, (u32 *)tex, (u32 *)tex);
    }
    gTeamSelect->names = ARCHIVE_PART(gTeamSelect->archive, 19);
    gTeamSelect->forms = ARCHIVE_PART(gTeamSelect->archive, 20);
    gTeamSelect->texts = ARCHIVE_PART(gTeamSelect->archive, 28);
    gTeamSelect->item = (Item *)(ARCHIVE_PART(gTeamSelect->archive, 25) + 1);
    gTeamSelect->param = (ItemParam *)(ARCHIVE_PART(gTeamSelect->archive, 26) + 1);
    gTeamSelect->font = (MovieRect *)ARCHIVE_PART(gTeamSelect->archive, 14);
    gTeamSelect->packed[0] = Mem_Alloc(0x17800);
    gTeamSelect->packed[1] = Mem_Alloc(0x17800);
    gTeamSelect->portrait[0] = Mem_Alloc(0x20560);
    gTeamSelect->portrait[1] = Mem_Alloc(0x20560);
    gTeamSelect->loadState = LOAD_DONE;
    gTeamSelect->flags |= TEAM_CHANGED(1);
    gTeamSelect->own = func_002AD4E0();
    gTeamSelect->enemies = func_002AD588();
    gTeamSelect->choiceNum = func_002AD540();
    gTeamSelect->num[0] = func_002AD630()->num;
    gTeamSelect->num[1] = func_002AD5E8();
    for (i = 0; i < TEAM_MAX; i++) {
        TeamSelect_ClearMember(i);
    }
    gTeamSelect->enemy = 0;
    for (i = 0; i < gTeamSelect->choiceNum; i++) {
        gTeamSelect->choice[i].id = gTeamSelect->own[i].id;
        gTeamSelect->choice[i].face = gTeamSelect->own[i].id;
    }
    TeamSelect_SetFaces();
    TeamSelect_SetEnemies();
    if (gTeamSelect->choiceNum == 1) {
        TeamSelect_SetMember();
        TeamSelect_ChangeChara(0);
        gTeamSelect->chosen++;
    }
    Bgm_Play(0x3E25);
}

void TeamSelect_Term(void) {
    s32 i;

    for (i = 0; i < TEAM_MOVIES; i++) {
        Movie_Close(&gTeamSelect->movie[i]);
    }
    Mem_Free(gTeamSelect->packed[0]);
    Mem_Free(gTeamSelect->packed[1]);
    Mem_Free(gTeamSelect->portrait[0]);
    Mem_Free(gTeamSelect->portrait[1]);
    Mem_Free(gTeamSelect->faces);
    Mem_Free(gTeamSelect->archive);
    Mem_Free(gTeamSelect->file);
    Mem_Free(gTeamSelect);
}

void TeamSelect_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char plate[32];
    char cursor[32];
    char name[32];
    MovieRef number[4];
    u8 digit[16];
    MovieRef count[4];
    u8 digit2[16];
    Movie *movie;
    s32 i;
    s32 j;
    s32 rule;

    func_00277E70(gTeamSelect->tex, 0, 0x80);
    movie = &gTeamSelect->movie[0];
    for (i = 0; i < BATTLE_SIDES; i++) {
        if ((gTeamSelect->flags & TEAM_PICTURE(i)) && !(gTeamSelect->flags & TEAM_HIDE(i))) {
            gTeamSelect->alpha[i] += 0.075f;
            if (gTeamSelect->alpha[i] >= 1.0f) {
                gTeamSelect->alpha[i] = 1.0f;
            }
        } else {
            gTeamSelect->alpha[i] = 0.0f;
        }
        Movie_FindClip(movie, i == 0 ? "mc_single_chara_l" : "mc_single_chara_r", &ref);
        Movie_SetClipAlpha(movie, &ref, gTeamSelect->alpha[i]);
    }
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    for (i = 0; i < BATTLE_SIDES; i++) {
        s32 id;

        if (i) {
            id = gTeamSelect->team[1][gTeamSelect->enemy].id;
        } else if (gTeamSelect->mode == TEAM_CHARA) {
            id = gTeamSelect->choice[gTeamSelect->column].id;
        } else {
            id = gTeamSelect->team[0][gTeamSelect->cursor].id;
        }
        if (id < 0) {
            continue;
        }
        Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_r", &ref);
        ScreenText_DrawFit225(movie, &ref, 0, 2, gTeamSelect->names, id, i ? 0 : 2);
        Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_r", &ref);
        ScreenText_DrawFit212(movie, &ref, 0, -2, gTeamSelect->forms, id, i ? 0 : 2);
    }
    for (i = 0; i < TEAM_MAX; i++) {
        for (j = 0; j < BATTLE_SIDES; j++) {
            func_00325830(plate, j ? "mc_chara_plate_%d_e" : "mc_chara_plate_%d_p", i);
            Movie_FindClip(movie, plate, &ref);
            if (i < gTeamSelect->num[j]) {
                rect.top = i / 4 * 128;
                rect.bottom = rect.top + 128;
                rect.left = i % 4 * 128;
                rect.right = rect.left + 128;
                Movie_SetClipRect(movie, &ref, &rect);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
    }
    for (i = 0; i < TEAM_MAX; i++) {
        func_00325830(cursor, "mc_csr_%d", i);
        Movie_FindClip(movie, cursor, &ref);
        if (i == gTeamSelect->cursor) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    for (i = 0; i < BATTLE_SIDES; i++) {
        for (j = 0; j < 4; j++) {
            func_00325830(name, i ? "mc_t_lv_e_%d" : "mc_t_lv_p_%d", 3 - j);
            Movie_FindClip(movie, name, &number[j]);
        }
        Digits_SetZeros(digit, gTeamSelect->level[i], 4, 1);
        Digits_Draw(movie, number, 0, 0, gTeamSelect->font, digit);
    }
    for (i = 0; i < TEAM_MAX; i++) {
        for (j = 0; j < 3; j++) {
            func_00325830(name, "mc_lv_%d_%d_p", i, 2 - j);
            Movie_FindClip(movie, name, &count[j]);
        }
        if (gTeamSelect->team[0][i].id < 0) {
            digit2[0] = DIGIT_BLANK;
            digit2[1] = DIGIT_BLANK;
            digit2[2] = DIGIT_BLANK;
            digit2[3] = DIGIT_END;
            Digits_Draw(movie, count, 0, 0, gTeamSelect->font, digit2);
        } else {
            Digits_SetZeros(digit2, gTeamSelect->team[0][i].level, 3, 1);
            Digits_Draw(movie, count, 0, 0, gTeamSelect->font, digit2);
        }
    }
    for (i = 0; i < TEAM_MAX; i++) {
        for (j = 0; j < 3; j++) {
            func_00325830(name, "mc_lv_%d_%d_e", i, 2 - j);
            Movie_FindClip(movie, name, &count[j]);
        }
        if (gTeamSelect->team[1][i].id < 0) {
            digit2[0] = DIGIT_BLANK;
            digit2[1] = DIGIT_BLANK;
            digit2[2] = DIGIT_BLANK;
            digit2[3] = DIGIT_END;
            Digits_Draw(movie, count, 0, 0, gTeamSelect->font, digit2);
        } else {
            Digits_SetZeros(digit2, gTeamSelect->team[1][i].level, 3, 1);
            Digits_Draw(movie, count, 0, 0, gTeamSelect->font, digit2);
        }
    }
    for (i = 0; i < 2; i++) {
        rect.left = 0;
        rect.top = i * 32;
        rect.right = 0x100;
        rect.bottom = i * 32 + 32;
        func_00325830(name, "mc_confirmation_dummy_%d", i);
        Movie_FindClip(movie, name, &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    rect.top = gTeamSelect->confirm * 32;
    rect.left = 0;
    rect.right = 0x100;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_confirmation_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, 1);
    Movie_FindClip(movie, "mc_confirmation_csr", &ref);
    Movie_SetClipPos(movie, &ref, 0, gTeamSelect->confirm * 32);
    rule = func_002AD630()->rule;
    for (i = 0; i < 2; i++) {
        func_00325830((char *)number, "mc_dummy_rule_title%d", i + 1);
        Movie_FindClip(movie, (char *)number, &ref);
        ScreenText_DrawColor(movie, &ref, 0, 0, gTeamSelect->texts, i ? 0x183 : 0x192, 0, 0xFCF5DE80, 0x874F1480);
        func_00325830((char *)number, "mc_dummy_rule_text%d", i + 1);
        Movie_FindClip(movie, (char *)number, &ref);
        ScreenText_Draw(movie, &ref, 0, 0, gTeamSelect->texts, i ? rule + 0x184 : rule + 0x193, 0);
    }
    movie = &gTeamSelect->movie[1];
    Movie_SetPos(movie, 0, 0x10);
    Movie_FindClip(movie, "mc_chara_cursor", &ref);
    Movie_SetClipPos(movie, &ref, gTeamSelect->column * 60, 0);
    for (i = 0; i < TEAM_MOVIES; i++) {
        Movie_Draw(&gTeamSelect->movie[i]);
    }
}

void TeamSelect_Step(void) {
    s32 i;

    for (i = 0; i < TEAM_MOVIES; i++) {
        Movie_Step(&gTeamSelect->movie[i]);
    }
    gTeamSelect->level[0] = 0;
    for (i = 0; i < TEAM_MAX; i++) {
        if (gTeamSelect->team[0][i].id >= 0) {
            gTeamSelect->level[0] += gTeamSelect->team[0][i].level;
        }
    }
}

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define SE_TURN 8
#define PLAY_SE(se) func_00297FE0(0, se, 0x40, 0x40, 1)

void TeamSelect_Control(s32 *isStart) {
    s32 old;

    if (!Movie_TakesPad(&gTeamSelect->movie[0])) {
        return;
    }
    switch (gTeamSelect->mode) {
    case TEAM_MEMBER:
        if (gPad[0].repeat & (PAD_UP | PAD_LEFT)) {
            if (gTeamSelect->num[0] >= 2) {
                gTeamSelect->cursor--;
                if (gTeamSelect->cursor < 0) {
                    gTeamSelect->cursor = gTeamSelect->num[0] - 1;
                }
                if (gTeamSelect->team[0][gTeamSelect->cursor].id < 0) {
                    gTeamSelect->flags |= TEAM_HIDE(0);
                } else {
                    TeamSelect_ChangeChara(0);
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & (PAD_DOWN | PAD_RIGHT)) {
            if (gTeamSelect->num[0] >= 2) {
                gTeamSelect->cursor++;
                if (gTeamSelect->cursor > gTeamSelect->num[0] - 1) {
                    gTeamSelect->cursor = 0;
                }
                if (gTeamSelect->team[0][gTeamSelect->cursor].id < 0) {
                    gTeamSelect->flags |= TEAM_HIDE(0);
                } else {
                    TeamSelect_ChangeChara(0);
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].pressed & PAD_CROSS) {
            if (gTeamSelect->team[0][gTeamSelect->cursor].id < 0) {
                while (gTeamSelect->choice[gTeamSelect->column].face == CHARA_LOCKED) {
                    gTeamSelect->column++;
                    if (gTeamSelect->column > gTeamSelect->choiceNum - 1) {
                        gTeamSelect->column = 0;
                    }
                }
                TeamSelect_SetFaces();
                Movie_SetRate(&gTeamSelect->movie[1], 60);
                Movie_Reset(&gTeamSelect->movie[1]);
                TeamSelect_SetMember();
                gTeamSelect->mode = TEAM_CHARA;
                TeamSelect_ChangeChara(0);
            } else {
                if (gTeamSelect->num[0] == gTeamSelect->chosen) {
                    gTeamSelect->confirm = 1;
                }
                Movie_GotoLabel(&gTeamSelect->movie[0], "fr_finalconfirmation");
                gTeamSelect->mode = TEAM_CONFIRM;
            }
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            if (gTeamSelect->choiceNum == 1) {
                PLAY_SE(SE_NO);
            } else if (gTeamSelect->team[0][gTeamSelect->cursor].id < 0) {
                PLAY_SE(SE_NO);
            } else {
                gTeamSelect->choice[gTeamSelect->team[0][gTeamSelect->cursor].choice].face =
                    gTeamSelect->choice[gTeamSelect->team[0][gTeamSelect->cursor].choice].id;
                gTeamSelect->chosen--;
                TeamSelect_ClearMember(gTeamSelect->cursor);
                gTeamSelect->flags |= TEAM_HIDE(0);
                PLAY_SE(SE_BACK);
            }
        }
        break;
    case TEAM_CHARA:
        if (gPad[0].repeat & PAD_LEFT) {
            if (gTeamSelect->choiceNum >= 2) {
                old = gTeamSelect->column;
                do {
                    gTeamSelect->column--;
                    if (gTeamSelect->column < 0) {
                        gTeamSelect->column = gTeamSelect->choiceNum - 1;
                    }
                } while (gTeamSelect->choice[gTeamSelect->column].face == CHARA_LOCKED);
                if (old != gTeamSelect->column) {
                    TeamSelect_SetMember();
                    TeamSelect_ChangeChara(0);
                    PLAY_SE(SE_TURN);
                }
            }
        } else if (gPad[0].repeat & PAD_RIGHT) {
            if (gTeamSelect->choiceNum >= 2) {
                old = gTeamSelect->column;
                do {
                    gTeamSelect->column++;
                    if (gTeamSelect->column > gTeamSelect->choiceNum - 1) {
                        gTeamSelect->column = 0;
                    }
                } while (gTeamSelect->choice[gTeamSelect->column].face == CHARA_LOCKED);
                if (old != gTeamSelect->column) {
                    TeamSelect_SetMember();
                    TeamSelect_ChangeChara(0);
                    PLAY_SE(SE_TURN);
                }
            }
        } else if (gPad[0].pressed & PAD_CROSS) {
            gTeamSelect->choice[gTeamSelect->column].face = CHARA_LOCKED;
            gTeamSelect->team[0][gTeamSelect->cursor].choice = gTeamSelect->column;
            gTeamSelect->chosen++;
            Movie_GotoLabel(&gTeamSelect->movie[1], "fr_out");
            gTeamSelect->mode = TEAM_MEMBER;
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            TeamSelect_ClearMember(gTeamSelect->cursor);
            gTeamSelect->flags |= TEAM_HIDE(0);
            Movie_GotoLabel(&gTeamSelect->movie[1], "fr_out");
            gTeamSelect->mode = TEAM_MEMBER;
            PLAY_SE(SE_BACK);
        }
        break;
    case TEAM_CONFIRM:
        if (gPad[0].repeat & PAD_UP) {
            gTeamSelect->confirm--;
            if (gTeamSelect->confirm < 0) {
                gTeamSelect->confirm = 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            gTeamSelect->confirm++;
            if (gTeamSelect->confirm > 1) {
                gTeamSelect->confirm = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            switch (gTeamSelect->confirm) {
            case 0:
                gTeamSelect->flags |= TEAM_EDIT;
                PLAY_SE(SE_OK);
                break;
            case 1:
                if (gTeamSelect->num[0] == gTeamSelect->chosen) {
                    Movie_GotoLabel(&gTeamSelect->movie[0], "fr_rule");
                    gTeamSelect->mode = TEAM_RULE;
                    PLAY_SE(SE_OK);
                } else {
                    PLAY_SE(SE_NO);
                }
                break;
            }
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            Movie_GotoLabel(&gTeamSelect->movie[0], "fr_finalconfirmation_back");
            gTeamSelect->mode = TEAM_MEMBER;
            PLAY_SE(SE_BACK);
        }
        break;
    case TEAM_RULE:
        if (gPad[0].pressed & PAD_CROSS) {
            gTeamSelect->flags |= TEAM_START;
            gTeamSelect->flags |= TEAM_LEAVE;
            gTeamSelect->time = 15;
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            Movie_GotoLabel(&gTeamSelect->movie[0], "fr_rule_out");
            gTeamSelect->mode = TEAM_MEMBER;
            PLAY_SE(SE_BACK);
        }
        break;
    }
}

void TeamSelect_Edit(void) {
    s32 value[EDIT_VALUES];
    s32 isOpen = 1;
    s32 kind;

    if (!(gTeamSelect->flags & TEAM_EDIT_LOAD)) {
        gTeamSelect->flags |= TEAM_EDIT_LOAD;
        File_LoadStep(gGameWork->fileBase + 0xE, 0, 1);
        ScreenFade_Out(0, 0, 0);
    } else if (!(gTeamSelect->flags & TEAM_EDIT_OPEN)) {
        D_003876AC = (s32)File_LoadStep(0, 0, 0);
        if (D_003876AC != 0) {
            gTeamSelect->flags |= TEAM_EDIT_OPEN;
            gGameWork->edit.idx = gTeamSelect->team[0][gTeamSelect->cursor].save;
            kind = gGameWork->unk1C;
            gGameWork->unk1C = SCREEN_KIND_37;
            while (isOpen) {
                switch (gGameWork->unk1C) {
                case SCREEN_KIND_37:
                    if (CharaEdit_Run(1)) {
                        gGameWork->unk1C = SCREEN_KIND_38;
                    } else {
                        isOpen = 0;
                    }
                    break;
                case SCREEN_KIND_38:
                    ItemList_Run(2);
                    gGameWork->unk1C = SCREEN_KIND_37;
                    break;
                }
            }
            Items_AddParams(gTeamSelect->item, gTeamSelect->param, gSaveData->chara[gGameWork->edit.idx].item, value,
                            20);
            gTeamSelect->team[0][gTeamSelect->cursor].level = Items_SumParams(value);
            gGameWork->unk1C = kind;
            gTeamSelect->flags &= ~TEAM_EDIT;
            gTeamSelect->flags &= ~TEAM_EDIT_LOAD;
            gTeamSelect->flags &= ~TEAM_EDIT_OPEN;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)D_003876AC);
            D_003876AC = 0;
        }
    }
}

s32 TeamSelect_Run(void) {
    s32 isStart = 1;

    TeamSelect_Init();
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        TeamSelect_Load();
        func_0028B090();
        func_0028BDA0();
        func_00297978();
        ScreenFade_Update();
        TeamSelect_Step();
        TeamSelect_Draw();
        func_002A0800();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (gTeamSelect->flags & TEAM_EDIT) {
            if (gTeamSelect->loadState == LOAD_DONE) {
                TeamSelect_Edit();
            }
        } else if (ScreenFade_IsOut()) {
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gTeamSelect->flags & TEAM_LEAVE) {
            if (gTeamSelect->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            TeamSelect_Control(&isStart);
        }
    }
    if (isStart) {
        CharaInfo *info = gBattle->files.unk4;
        TeamRule *rule;
        s32 i;
        s32 j;

        Battle_ClearSetup();
        Battle_SetSide(0, gTeamSelect->num[0], 0, 0);
        Battle_SetSide(1, gTeamSelect->num[1], 1, 0);
        for (i = 0; i < BATTLE_SIDES; i++) {
            for (j = 0; j < gTeamSelect->num[i]; j++) {
                s32 value[EDIT_VALUES];
                u64 flags;
                s32 health;
                s32 chara;

                if (i == 0) {
                    flags = Items_AddParams(gTeamSelect->item, gTeamSelect->param,
                                            gSaveData->chara[gTeamSelect->team[0][j].save].item, value, 20);
                    health = info[gTeamSelect->team[0][j].id].unk0 + func_0024B7F0(value[0]);
                } else {
                    SaveSlot slot[EDIT_SLOTS];

                    TeamSelect_GetSlots(slot, j);
                    flags = Items_AddParams(gTeamSelect->item, gTeamSelect->param, slot, value, 125);
                    health = info[gTeamSelect->team[1][j].id].unk0 + func_0024B7F0(value[0]);
                }
                chara = gTeamSelect->team[i][j].id * 9 + gTeamSelect->team[i][j].color;
                Battle_SetMember(&Battle_GetSide(i)->member[j], chara, 0,
                                 gTeamSelect->enemies[j].unk14[gGameWork->unk2C.unkC], gTeamSelect->enemies[j].unk4,
                                 gTeamSelect->enemies[j].unk8, value[0], value[1], value[2], value[3], value[4],
                                 value[5], value[6], value[7], flags, health, health,
                                 info[gTeamSelect->team[i][j].id].unk4);
            }
        }
        rule = func_002AD630();
        Battle_SetSetup(1, rule->bgm, rule->unk8, 0, rule->rule, rule->unk0);
        gGameWork->unk2C.unk10 = gTeamSelect->level[1];
    }
    TeamSelect_Term();
    func_0028B218();
    Adx_StopAll();
    return isStart;
}
