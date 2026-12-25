#include "common.h"
#include "menu/duel.h"
#include "screen/screen_line.h"

/* The menu of the duel: who fights, then with one or two characters each; the last entry are the battle's settings. */

#define ENTRIES 4
#define ENTRY_SETTING 3
#define TEXTURES 15
#define ANIMS 2
#define HAPAS 3
#define IDLE_MAX 3600 /* pictures until the guide says something */
#define BGM_SURROUND 0x3E0C
#define VOICE 0x36A3
#define VOICE_2 0x3ABC

/* The guide's texts; behind the greeting one for each entry. */
#define TEXT_GREETING 0
#define TEXT_ENTRY 1
#define TEXT_KIND 5 /* to 7 */
#define TEXT_IDLE 7

/* The moving pictures. */
#define ANIM_BACK 0
#define ANIM_MENU 1

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *voiceTexts;
    u32 *texts;
    Movie movie[ANIMS];       /* 0x10 */
    ScreenTex *tex[TEXTURES]; /* 0x60 */
    MoviePic *picture[19];    /* 0x9C */
    MoviePic *pictureBack[2]; /* 0xE8 */
    s32 flags;                /* 0xF0 */
    s32 cursor;
    s32 text;
    s32 kind;
    s32 wait; /* 0x100 */
    s32 isGreeted;
    s32 eye;
    s32 mouth;
    s32 sound; /* 0x110: how many of the movie's sounds were played */
    s32 idle;
    s32 time[2 + HAPAS]; /* 0x118: of the pictures with cells: CELLS_... */
    s32 cell[2 + HAPAS]; /* 0x12C */
} DuelMenu; /* 0x140 */

/* DuelMenu.flags */
#define MENU_CHOSEN 1
#define MENU_LEAVE 2
#define MENU_KIND 4      /* the kind is being chosen */
#define MENU_NO_PAD_2 8

#define SE_NO_PAD 7

/* DuelMenu.time and cell */
#define CELLS_LINE 0
#define CELLS_SWORD 1
#define CELLS_HAPA 2

DuelMenu *gDuelMenu = NULL;

void Map_Play(s32 id);
void Map_SetVolume(s32 volume);
void Map_Stop(void);

#define ANIM(i) (&gDuelMenu->movie[i])
#define SAY() ScreenVoice_Play(gDuelMenu->voiceTexts, VOICE, VOICE_2, 0, gDuelMenu->text)

s32 DuelMenu_GetVolume(void) {
    f32 volume;

    if (gSaveData->bgmVolume == 0) {
        return -960;
    }
    if (gSaveData->bgmVolume == 9) {
        volume = -96.0f;
    } else {
        volume = (gSaveData->bgmVolume - 9) * 24.0f + -96.0f;
    }
    return volume;
}

#define SET_PICTURE(idx, texture, clut) gDuelMenu->picture[idx] = TEX_PICTURE(gDuelMenu->tex[texture], clut)

void DuelMenu_Init(s32 part) {
    s32 i;

    gDuelMenu = Mem_Alloc(sizeof(DuelMenu));
    memset(gDuelMenu, 0, sizeof(DuelMenu));
    gDuelMenu->file = ARCHIVE_PART(gDuelFile, part);
    gDuelMenu->archive = func_002B24C8(gDuelMenu->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 12, 16, 7, 5, 14, 11, 10, 13, 6, 3, 4, 9, 8, 29, 32 };

        TexFile_Fix(&gDuelMenu->tex[i], ARCHIVE_PART(gDuelMenu->archive, parts[i]),
                    ARCHIVE_PART(gDuelMenu->archive, parts[i]));
    }
    SET_PICTURE(1, 13, 0);
    SET_PICTURE(0, 13, 1);
    SET_PICTURE(4, 3, 0);
    SET_PICTURE(5, 3, 1);
    SET_PICTURE(2, 5, 0);
    SET_PICTURE(6, 6, 0);
    SET_PICTURE(3, 7, 1);
    SET_PICTURE(11, 8, 0);
    SET_PICTURE(12, 8, 0);
    SET_PICTURE(13, 8, 0);
    SET_PICTURE(15, 8, 5);
    SET_PICTURE(10, 7, 0);
    SET_PICTURE(14, 9, 0);
    SET_PICTURE(7, 5, 1);
    SET_PICTURE(8, 6, 1);
    SET_PICTURE(9, 10, 0);
    SET_PICTURE(16, 11, 0);
    SET_PICTURE(17, 12, 0);
    SET_PICTURE(18, 14, 0);
    gDuelMenu->pictureBack[0] = TEX_PICTURE(gDuelMenu->tex[1], 0);
    gDuelMenu->pictureBack[1] = TEX_PICTURE(gDuelMenu->tex[2], 0);
    ScreenLine_Init(ARCHIVE_PART(gDuelMenu->archive, 31), TEX_PICTURE(gDuelMenu->tex[4], 0));
    Movie_Open(ANIM(ANIM_BACK), (u8 *)ARCHIVE_PART(gDuelMenu->archive, 2), gDuelMenu->pictureBack);
    Movie_SetRate(ANIM(ANIM_BACK), 60);
    Movie_Open(ANIM(ANIM_MENU), (u8 *)ARCHIVE_PART(gDuelMenu->archive, 1), gDuelMenu->picture);
    Movie_SetRate(ANIM(ANIM_MENU), 60);
    gDuelMenu->voiceTexts = ARCHIVE_PART(gDuelMenu->archive, 17);
    gDuelMenu->texts = ARCHIVE_PART(gDuelMenu->archive, 30);
    gDuelMenu->cursor = DUEL->mode;
    gDuelMenu->kind = DUEL->kind;
    for (i = 0; i < HAPAS; i++) {
        gDuelMenu->time[CELLS_HAPA + i] = rand() % 4;
    }
    if (gPad[1].state != 1 || Pad_IsDigital(1)) {
        gDuelMenu->flags |= MENU_NO_PAD_2;
    }
    Map_Play(BGM_SURROUND);
    Map_SetVolume(DuelMenu_GetVolume());
}

void DuelMenu_Term(void) {
    s32 i;

    Map_Stop();
    ScreenLine_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(ANIM(i));
    }
    Mem_Free(gDuelMenu->archive);
    Mem_Free(gDuelMenu);
}

void DuelMenu_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gDuelMenu->tex[0], 0, 0x80);
    movie = ANIM(ANIM_MENU);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gDuelMenu->texts, gDuelMenu->text, 0);
    Movie_FindClip(movie, "mcGuideEye", &ref);
    ScreenEye_Update(movie, &ref, &gDuelMenu->eye, 1);
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gDuelMenu->mouth, 3);
    {
        {
            s32 x[ENTRIES] = { 0, 0, 6, 20 };
            MovieRect rect;

            Movie_FindClip(movie, "mc_menutext_on_1pvscom", &ref);
            Movie_SetClipPos(movie, &ref, x[gDuelMenu->cursor], gDuelMenu->cursor * 40);
            if (gDuelMenu->flags & MENU_KIND) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
                Movie_SetClipAlpha(movie, &ref, 0.85f);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
            }
            rect.top = gDuelMenu->cursor * 32;
            rect.bottom = rect.top + 32;
            rect.left = 0;
            rect.right = 512;
            Movie_FindClip(movie, "mc_menutext_onanime", &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (!(gDuelMenu->flags & MENU_KIND)) {
                {
                    MovieRect rect = { 0, 0, 512, 32 };

                    Movie_FindClip(movie, "mc_menulineanime", &ref);
                    Movie_StepClipRect(movie, &ref, &gDuelMenu->time[CELLS_LINE],
                                       &gDuelMenu->cell[CELLS_LINE], &rect, 1, 6, 2);
                }
                {
                    MovieRect rect = { 0, 0, 64, 64 };

                    Movie_FindClip(movie, "mc_sword", &ref);
                    Movie_StepClipRect(movie, &ref, &gDuelMenu->time[CELLS_SWORD],
                                       &gDuelMenu->cell[CELLS_SWORD], &rect, 6, 1, 4);
                }
            }
        }
    }
    {
        char names[ENTRIES][0xFF] = { "mc_menutext_1pvscom", "mc_menutext_1pvs2p", "mc_menutext_comvscom",
                                      "mc_menutext_1p2pvscom" };

        for (i = 0; i < ENTRIES; i++) {
            MovieRect rect;
            MovieRef on;

            rect.top = i * 32;
            rect.bottom = rect.top + 32;
            rect.left = 0;
            rect.right = 512;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i == gDuelMenu->cursor) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                if (!(gDuelMenu->flags & MENU_KIND)) {
                    Movie_FindClip(movie, "mc_menutext_on_1pvscom", &on);
                    Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref));
                }
            } else {
                if (i == DUEL_1P_VS_2P) {
                    if (gDuelMenu->flags & MENU_NO_PAD_2) {
                        Movie_SetClipBright(movie, &ref, 0.4f);
                    } else {
                        Movie_SetClipBright(movie, &ref, 1.0f);
                    }
                }
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        MovieRect rects[DUEL_KINDS] = { { 0, 0, 256, 128 }, { 0, 128, 256, 256 }, { 256, 0, 512, 128 } };
        MovieRect rect;

        Movie_FindClip(movie, "mc_tagsingle_on", &ref);
        Movie_SetClipRect(movie, &ref, &rects[gDuelMenu->kind]);
        rect.left = 32;
        rect.top = 0;
        rect.right = 64;
        rect.bottom = 32;
        Movie_FindClip(movie, "mc_sel_yazirushi_r", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    movie = ANIM(ANIM_BACK);
    {
        MovieRect rect = { 0, 0, 64, 64 };
        char names[HAPAS][0xFF] = { "mc_hapa_anime1", "mc_hapa_anime2", "mc_hapa_anime3" };

        for (i = 0; i < HAPAS; i++) {
            Movie_FindClip(movie, names[i], &ref);
            Movie_StepClipRect(movie, &ref, &gDuelMenu->time[CELLS_HAPA + i],
                               &gDuelMenu->cell[CELLS_HAPA + i], &rect, 6, 1, 4);
        }
    }
    ScreenLine_Step();
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(ANIM(i));
    }
}

/* Shows and speaks the text of the entry. */
void DuelMenu_Say(void) {
    if (gDuelMenu->flags & MENU_KIND) {
        gDuelMenu->text = gDuelMenu->kind + TEXT_KIND;
    } else {
        gDuelMenu->text = gDuelMenu->cursor + TEXT_ENTRY;
    }
    SAY();
}

void DuelMenu_Step(void) {
    s32 i;

    if (gDuelMenu->text == TEXT_GREETING && gDuelMenu->isGreeted && Voice_GetStat() == VOICE_IS_OVER) {
        gDuelMenu->text = gDuelMenu->cursor + TEXT_ENTRY;
        SAY();
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Step(ANIM(i));
    }
    if (Movie_GetFlags(ANIM(ANIM_MENU)) & MOVIE_SOUND) {
        switch (gDuelMenu->sound) {
            case 0:
                Sound_Play(2, 1, 0x40, 0x40, 1);
                gDuelMenu->sound++;
                break;
            case 1:
                Sound_Play(2, 0, 0x40, 0x40, 1);
                gDuelMenu->sound++;
                break;
        }
    }
}

void DuelMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(ANIM(ANIM_MENU))) {
        return;
    }
    if (gDuelMenu->flags & MENU_KIND) {
        if (gPad[0].repeat & PAD_LEFT) {
            gDuelMenu->idle = 0;
            gDuelMenu->kind--;
            if (gDuelMenu->kind < 0) {
                gDuelMenu->kind = DUEL_KINDS - 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_RIGHT) {
            gDuelMenu->idle = 0;
            gDuelMenu->kind++;
            if (gDuelMenu->kind >= DUEL_KINDS) {
                gDuelMenu->kind = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gDuelMenu->idle = 0;
            if (gDuelMenu->cursor == DUEL_1P_VS_2P) {
                if (gPad[1].state != 1 || Pad_IsDigital(1)) {
                    PLAY_SE(SE_NO_PAD);
                    return;
                }
                gGameWork->flags |= GAME_FLAG_CARD;
                gGameWork->flags &= ~GAME_FLAG_CARD_DONE;
            }
            if (gDuelMenu->kind == DUEL_SINGLE) {
                gGameWork->unk1C = DUEL_STEP_SINGLE;
            } else if (gDuelMenu->kind == DUEL_TAG) {
                gGameWork->unk1C = DUEL_STEP_TAG;
            } else {
                gGameWork->unk1C = DUEL_STEP_TEAM;
            }
            gDuelMenu->flags |= MENU_CHOSEN;
            gDuelMenu->flags |= MENU_LEAVE;
            gDuelMenu->wait = 15;
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gDuelMenu->idle = 0;
            gDuelMenu->flags &= ~MENU_KIND;
            DuelMenu_Say();
            PLAY_SE(SE_BACK);
            Movie_GotoLabel(ANIM(ANIM_MENU), "fr_singletagout");
        }
    } else {
        if (gPad[0].repeat & PAD_UP) {
            gDuelMenu->idle = 0;
            gDuelMenu->cursor--;
            if (gDuelMenu->cursor == DUEL_1P_VS_2P && (gDuelMenu->flags & MENU_NO_PAD_2)) {
                gDuelMenu->cursor = DUEL_1P_VS_COM;
            }
            if (gDuelMenu->cursor < 0) {
                gDuelMenu->idle = 0;
                gDuelMenu->cursor = ENTRIES - 1;
            }
            DuelMenu_Say();
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            gDuelMenu->idle = 0;
            gDuelMenu->cursor++;
            if (gDuelMenu->cursor == DUEL_1P_VS_2P && (gDuelMenu->flags & MENU_NO_PAD_2)) {
                gDuelMenu->cursor = DUEL_COM_VS_COM;
            }
            if (gDuelMenu->cursor >= ENTRIES) {
                gDuelMenu->cursor = 0;
            }
            DuelMenu_Say();
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gDuelMenu->idle = 0;
            if (gDuelMenu->cursor == ENTRY_SETTING) {
                gGameWork->unk1C = DUEL_STEP_SETTING;
                gDuelMenu->flags |= MENU_CHOSEN;
                gDuelMenu->flags |= MENU_LEAVE;
                gDuelMenu->wait = 15;
                PLAY_SE(SE_OK);
                Movie_GotoLabel(ANIM(ANIM_MENU), "fr_go_battle_setting");
            } else {
                if (gDuelMenu->cursor == DUEL_1P_VS_2P) {
                    if (gPad[1].state != 1 || Pad_IsDigital(1)) {
                        PLAY_SE(SE_NO_PAD);
                        return;
                    }
                }
                gDuelMenu->flags |= MENU_KIND;
                PLAY_SE(SE_OK);
                Movie_GotoLabel(ANIM(ANIM_MENU), "fr_singletag");
            }
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gDuelMenu->idle = 0;
            ScreenFade_Out(0, 0, 0);
            *isOn = 0;
            PLAY_SE(SE_BACK);
        } else {
            gDuelMenu->idle++;
            if (gDuelMenu->idle == IDLE_MAX) {
                gDuelMenu->text = TEXT_IDLE;
                SAY();
                gDuelMenu->idle = 0;
            }
        }
    }
}

s32 DuelMenu_Run(s32 part) {
    s32 isOn = 1;

    DuelMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        if ((gDuelMenu->flags & MENU_NO_PAD_2) && gPad[1].state == 1 && !Pad_IsDigital(1)) {
            gDuelMenu->flags ^= MENU_NO_PAD_2;
        }
        DuelMenu_Step();
        DuelMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gDuelMenu->isGreeted && Movie_TakesPad(ANIM(ANIM_MENU))) {
            gDuelMenu->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (!isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gDuelMenu->flags & MENU_LEAVE) {
            if (gDuelMenu->wait-- == 0) {
                ScreenFade_Out(0, 0, 0);
                DUEL->mode = gDuelMenu->cursor;
                DUEL->kind = gDuelMenu->kind;
            }
        } else {
            DuelMenu_Control(&isOn);
        }
    }
    DuelMenu_Term();
    VifList_Reset();
    return isOn;
}
