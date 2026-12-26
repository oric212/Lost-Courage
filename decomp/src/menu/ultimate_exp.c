#include "common.h"
#include "battle/battle_work.h"
#include "menu/ultimate.h"

/* Ultimate Battle: the experience after a battle, and the levels of the characters before and after it. */

#define EXP_MOVIES 2
#define EXP_CHARAS 2
#define EXP_STEP 3
#define EXP_DIGITS 5
#define LEVEL_DIGITS 3
#define LEVEL_PLAIN 8 /* of a character without items */
#define LEVEL_MAX 20

typedef struct {
    void *file;
    u32 *archive;
    u32 *faces; /* 8 */
    u32 *voices;
    u32 *names; /* 0x10 */
    u32 *forms;
    Movie movie[EXP_MOVIES]; /* 0x18: behind, in front */
    PictureTex *back; /* 0x68 */
    MoviePic *picture[14]; /* 0x6C */
    MoviePic *backPicture[3]; /* 0xA4 */
    u8 unkB0[4];
    s32 flags; /* 0xB4 */
    u8 unkB8[4];
    s32 shown; /* 0xBC: counts up to `exp` */
    s32 exp;
    s32 num; /* 0xC4 */
    s32 time;
    s32 isBegun; /* 0xCC */
    s32 mouth;
    s32 level[EXP_CHARAS][2]; /* 0xD4: before, after */
    Item *item; /* 0xE4 */
    ItemParam *param;
    ExpTable *table;
    MovieRect *font; /* 0xF0 */
} UltimateExp; /* 0xF4 */

/* UltimateExp.flags */
#define EXP_FLAG_1 1
#define EXP_LEAVE 2
#define EXP_LEVEL_UP(n) (4 << (n))
#define EXP_ANY_LEVEL_UP 0xC
#define EXP_COUNTS 0x10

UltimateExp *gUltimateExp = NULL;

#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gUltimateExp->faces, (id) + 1))

#define LOAD_TEX(part)                                            \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateExp->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void UltimateExp_Init(s32 part) {
    s32 value[8];
    ScreenTex *tex = NULL;
    Movie *movie;
    f32 exp;
    s32 i;

    gUltimateExp = Mem_Alloc(sizeof(UltimateExp));
    memset(gUltimateExp, 0, sizeof(UltimateExp));
    gUltimateExp->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateExp->archive = func_002B24C8(gUltimateExp->file, NULL, 0);
    LOAD_TEX(15);
    gUltimateExp->back = (PictureTex *)tex;
    LOAD_TEX(35);
    gUltimateExp->picture[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(34);
    gUltimateExp->picture[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(33);
    gUltimateExp->picture[13] = TEX_PICTURE(tex, 0);
    gUltimateExp->picture[5] = TEX_PICTURE(tex, 1);
    LOAD_TEX(32);
    gUltimateExp->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(37);
    gUltimateExp->picture[0] = TEX_PICTURE(tex, 0);
    gUltimateExp->picture[1] = TEX_PICTURE(tex, 1);
    LOAD_TEX(7);
    gUltimateExp->picture[3] = TEX_PICTURE(tex, 0);
    gUltimateExp->picture[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(24);
    gUltimateExp->picture[7] = TEX_PICTURE(tex, 0);
    movie = &gUltimateExp->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateExp->archive, 23), gUltimateExp->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(17);
    gUltimateExp->backPicture[1] = TEX_PICTURE(tex, 0);
    gUltimateExp->backPicture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    gUltimateExp->backPicture[2] = TEX_PICTURE(tex, 0);
    movie = &gUltimateExp->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateExp->archive, 16), gUltimateExp->backPicture);
    Movie_SetRate(movie, 60);
    gUltimateExp->faces = func_002B24C8(ARCHIVE_PART(gUltimateExp->archive, 27), NULL, 0);
    for (i = 0; i < ULTIMATE_FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gUltimateExp->names = ARCHIVE_PART(gUltimateExp->archive, 25);
    gUltimateExp->forms = ARCHIVE_PART(gUltimateExp->archive, 26);
    gUltimateExp->item = (Item *)(ARCHIVE_PART(gUltimateExp->archive, 28) + 1);
    gUltimateExp->param = (ItemParam *)(ARCHIVE_PART(gUltimateExp->archive, 29) + 1);
    gUltimateExp->table = (ExpTable *)ARCHIVE_PART(gUltimateExp->archive, 41);
    gUltimateExp->voices = ARCHIVE_PART(gUltimateExp->archive, 20);
    gUltimateExp->font = (MovieRect *)ARCHIVE_PART(gUltimateExp->archive, 36);
    if (ULTIMATE.chara[1] < 0) {
        gUltimateExp->num = 1;
        tex = FACE_TEX(ULTIMATE.chara[0]);
        gUltimateExp->picture[10] = TEX_PICTURE(tex, 0);
    } else {
        gUltimateExp->num = 2;
        tex = FACE_TEX(ULTIMATE.chara[0]);
        gUltimateExp->picture[10] = TEX_PICTURE(tex, 0);
        tex = FACE_TEX(ULTIMATE.chara[1]);
        gUltimateExp->picture[11] = TEX_PICTURE(tex, 0);
    }
    exp = ULTIMATE.exp;
    if (gBattle->result.flags2 & 1) {
        exp *= gUltimateExp->table->end[2];
    } else if (gBattle->result.flags2 & 8) {
        exp *= gUltimateExp->table->end[1];
    }
    exp *= gUltimateExp->table->level[ULTIMATE.level];
    gUltimateExp->exp = exp;
    gUltimateExp->flags |= EXP_COUNTS;
    for (i = 0; i < gUltimateExp->num; i++) {
        s32 bit = ULTIMATE_ITEMS(i);

        if (!(ULTIMATE.flags & bit)) {
            gUltimateExp->level[i][0] = LEVEL_PLAIN;
        } else {
            Items_AddParams(gUltimateExp->item, gUltimateExp->param, gSaveData->chara[ULTIMATE.idx[i]].item, value,
                            LEVEL_MAX);
            gUltimateExp->level[i][0] = Items_SumParams(value);
            Items_AddExp(gUltimateExp->item, gSaveData->chara[ULTIMATE.idx[i]].item, gUltimateExp->table,
                         gUltimateExp->exp);
            Items_AddParams(gUltimateExp->item, gUltimateExp->param, gSaveData->chara[ULTIMATE.idx[i]].item, value,
                            LEVEL_MAX);
            gUltimateExp->level[i][1] = Items_SumParams(value);
            if (gUltimateExp->level[i][0] < gUltimateExp->level[i][1]) {
                gUltimateExp->flags |= EXP_LEVEL_UP(i);
            }
        }
    }
}

void UltimateExp_Term(void) {
    s32 i;

    ScreenBgm_Stop();
    for (i = 0; i < EXP_MOVIES; i++) {
        Movie_Close(&gUltimateExp->movie[i]);
    }
    Mem_Free(gUltimateExp->faces);
    Mem_Free(gUltimateExp->archive);
    Mem_Free(gUltimateExp);
}

void UltimateExp_Draw(void) {
    MovieRef ref;
    char name[32];
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw(gUltimateExp->back, 0, 0x80);
    movie = &gUltimateExp->movie[1];
    Movie_FindClip(movie, "mc_Guide_Mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gUltimateExp->mouth, 1);
    for (i = 0; i < EXP_CHARAS; i++) {
        if (i < gUltimateExp->num) {
            s32 chara = ULTIMATE.chara[i];

            sprintf(name, "mc_name_%d", i);
            Movie_FindClip(movie, name, &ref);
            ScreenText_DrawFit225(movie, &ref, 0, 0, gUltimateExp->names, chara, 0);
            sprintf(name, "mc_fome_%d", i);
            Movie_FindClip(movie, name, &ref);
            ScreenText_DrawFit212(movie, &ref, 0, 0, gUltimateExp->forms, chara, 0);
        }
    }
    {
        char name[32];
        MovieRef number[EXP_DIGITS];
        u8 digit[EXP_DIGITS + 1];

        for (i = 0; i < EXP_DIGITS; i++) {
            sprintf(name, "mc_exp_namber_%d", 4 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        Digits_Set(digit, gUltimateExp->shown, EXP_DIGITS);
        Digits_Draw(movie, number, 0, 0, gUltimateExp->font, digit);
    }
    if (!(gUltimateExp->flags & EXP_ANY_LEVEL_UP)) {
        Movie_FindClip(movie, "mc_lv_up_text", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    {
        char name[32];
        MovieRef number[LEVEL_DIGITS];
        u8 digit[LEVEL_DIGITS + 1];

        for (i = 0; i < EXP_CHARAS; i++) {
            if (!(gUltimateExp->flags & EXP_LEVEL_UP(i))) {
                sprintf(name, "mc_lv_up_icon_%d", i);
                Movie_FindClip(movie, name, &ref);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
        for (i = 0; i < EXP_CHARAS; i++) {
            sprintf(name, "mc_lv_icon_%d", i);
            Movie_FindClip(movie, name, &ref);
            if (gUltimateExp->flags & EXP_LEVEL_UP(i)) {
                Movie_SetClipClut(movie, &ref, 1);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
        for (i = 0; i < EXP_CHARAS; i++) {
            for (j = 0; j < LEVEL_DIGITS; j++) {
                sprintf(name, "mc_lv_%d_%d_a", i, 2 - j);
                Movie_FindClip(movie, name, &number[j]);
            }
            if (i < gUltimateExp->num) {
                Digits_SetZeros(digit, gUltimateExp->level[i][0], LEVEL_DIGITS, 1);
                Digits_Draw(movie, number, 0, 0, gUltimateExp->font, digit);
            } else {
                digit[0] = DIGIT_BLANK;
                digit[1] = DIGIT_BLANK;
                digit[2] = DIGIT_BLANK;
                digit[3] = DIGIT_END;
                Digits_Draw(movie, number, 0, 0, gUltimateExp->font, digit);
            }
        }
        for (i = 0; i < EXP_CHARAS; i++) {
            for (j = 0; j < LEVEL_DIGITS; j++) {
                sprintf(name, "mc_lv_%d_%d_b", i, 2 - j);
                Movie_FindClip(movie, name, &number[j]);
                Movie_SetClipClut(movie, &number[j], 1);
            }
            if (!(gUltimateExp->flags & EXP_LEVEL_UP(i))) {
                digit[0] = DIGIT_BLANK;
                digit[1] = DIGIT_BLANK;
                digit[2] = DIGIT_BLANK;
                digit[3] = DIGIT_END;
                Digits_Draw(movie, number, 0, 0, gUltimateExp->font, digit);
            } else if (i < gUltimateExp->num) {
                Digits_SetZeros(digit, gUltimateExp->level[i][1], LEVEL_DIGITS, 1);
                Digits_Draw(movie, number, 0, 0, gUltimateExp->font, digit);
            } else {
                digit[0] = DIGIT_BLANK;
                digit[1] = DIGIT_BLANK;
                digit[2] = DIGIT_BLANK;
                digit[3] = DIGIT_END;
                Digits_Draw(movie, number, 0, 0, gUltimateExp->font, digit);
            }
        }
    }
    movie = &gUltimateExp->movie[0];
    Movie_FindClip(movie, "mc_halo", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    for (i = 0; i < EXP_MOVIES; i++) {
        Movie_Draw(&gUltimateExp->movie[i]);
    }
}

void UltimateExp_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateExp->movie[1])) {
        return;
    }
    if (gPad[0].pressed & PAD_CROSS) {
        if ((ULTIMATE.flags & (ULTIMATE_FLAG_4 | ULTIMATE_FLAG_10000)) == (ULTIMATE_FLAG_4 | ULTIMATE_FLAG_10000)) {
            gUltimateExp->flags |= EXP_FLAG_1;
            gUltimateExp->flags |= EXP_LEAVE;
            gUltimateExp->time = MENU_LEAVE_TIME;
        } else {
            gUltimateExp->flags |= EXP_FLAG_1;
            gUltimateExp->flags |= EXP_LEAVE;
            gUltimateExp->time = MENU_LEAVE_TIME;
            *isOn = 0;
            ULTIMATE.flags |= ULTIMATE_FLAG_10;
        }
        PLAY_SE(SE_OK);
    }
}

void UltimateExp_Step(void) {
    s32 i;

    for (i = 0; i < EXP_MOVIES; i++) {
        Movie_Step(&gUltimateExp->movie[i]);
    }
    if (gUltimateExp->flags & EXP_COUNTS) {
        if (gUltimateExp->shown < gUltimateExp->exp) {
            gUltimateExp->shown += EXP_STEP;
            if (gUltimateExp->shown >= gUltimateExp->exp) {
                gUltimateExp->shown = gUltimateExp->exp;
                gUltimateExp->flags ^= EXP_COUNTS;
            }
        }
    }
}

s32 UltimateExp_Run(s32 part) {
    s32 isOn = 1;

    UltimateExp_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateExp_Step();
        UltimateExp_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gUltimateExp->isBegun && Movie_TakesPad(&gUltimateExp->movie[1])) {
            gUltimateExp->isBegun = 1;
            PLAY_LINE(gUltimateExp->voices, 0x1B);
            if (gUltimateExp->flags & EXP_ANY_LEVEL_UP) {
                ScreenBgm_Play(8, -80);
            }
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gUltimateExp->flags & EXP_LEAVE) {
            if (gUltimateExp->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            UltimateExp_Control(&isOn);
        }
    }
    UltimateExp_Term();
    VifList_Reset();
    return isOn;
}
