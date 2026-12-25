#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "screen/screen_list.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/vif_list.h"

/* The introduction to a scene: five lines of a text that are spoken one after the other, with faces on both sides. */

#define LINES 5
#define TEXTS 5
#define SCENES_PER_TEX 8

typedef struct {
    s32 right;
    s32 left;
} SceneFaces;

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts;
    void *faceFile;
    ScreenTex *faces; /* 0x10 */
    s32 *hasMenu;     /* one for each scene (guess) */
    Movie movie[2];   /* 0x18: behind, in front */
    ScreenTex *tex[TEXTS]; /* 0x68 */
    MoviePic *picture[10]; /* 0x7C */
    MoviePic *backPicture[4]; /* 0xA4 */
    s32 flags; /* 0xB4 */
    s32 line;
    SceneFaces change[LINES]; /* 0xBC: the faces that a line brings, or -1 */
    f32 textAlpha; /* 0xE4 */
    f32 rightAlpha;
    f32 leftAlpha;
} SceneIntro; /* 0xF0 */

/* SceneIntro.flags */
#define INTRO_TEXT_OUT 1
#define INTRO_LEFT_OUT 2
#define INTRO_RIGHT_OUT 4
#define INTRO_TALKS 8
#define INTRO_NEXT 0x10 /* the button was pressed */

#define FADE_STEP 0.075f
#define VOICE_IS_OVER 5

extern u32 *D_004213AC;

SceneIntro *gSceneIntro = NULL;

void func_002A0800(void);
void Sound_Update(void);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e);
s32 Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);

#define SET_FACES(n, l, r)                \
    gSceneIntro->change[n].left = (l);    \
    gSceneIntro->change[n].right = (r)

void SceneIntro_LoadFaces(s32 scene) {
    switch (scene) {
        case 0:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 2);
            SET_FACES(2, -1, -1);
            SET_FACES(3, -1, 3);
            SET_FACES(4, -1, -1);
            break;
        case 1:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 2);
            SET_FACES(2, -1, -1);
            SET_FACES(3, -1, -1);
            SET_FACES(4, -1, -1);
            break;
        case 2:
            SET_FACES(0, -1, 3);
            SET_FACES(1, -1, -1);
            SET_FACES(2, 1, -1);
            SET_FACES(3, -1, 4);
            SET_FACES(4, 2, -1);
            break;
        case 3:
            SET_FACES(0, -1, 2);
            SET_FACES(1, -1, -1);
            SET_FACES(2, 1, -1);
            SET_FACES(3, -1, -1);
            SET_FACES(4, -1, -1);
            break;
        case 4:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, -1, -1);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 5:
            SET_FACES(0, -1, 3);
            SET_FACES(1, -1, -1);
            SET_FACES(2, 1, -1);
            SET_FACES(3, 2, -1);
            SET_FACES(4, -1, -1);
            break;
        case 6:
            SET_FACES(0, -1, -1);
            SET_FACES(1, -1, 3);
            SET_FACES(2, 1, -1);
            SET_FACES(3, -1, 4);
            SET_FACES(4, 2, -1);
            break;
        case 7:
            SET_FACES(0, -1, 4);
            SET_FACES(1, -1, -1);
            SET_FACES(2, 1, -1);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 8:
            SET_FACES(0, -1, -1);
            SET_FACES(1, -1, 3);
            SET_FACES(2, -1, 4);
            SET_FACES(3, 1, -1);
            SET_FACES(4, 2, -1);
            break;
        case 9:
            SET_FACES(0, -1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, 1, -1);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 10:
            SET_FACES(0, -1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, 1, -1);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 11:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, 2, -1);
            SET_FACES(3, -1, 5);
            SET_FACES(4, 3, -1);
            break;
        case 12:
            SET_FACES(0, -1, 3);
            SET_FACES(1, 1, -1);
            SET_FACES(2, -1, 4);
            SET_FACES(3, -1, -1);
            SET_FACES(4, 2, -1);
            break;
        case 13:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, -1, 5);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 14:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, -1, 5);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 15:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 5);
            SET_FACES(2, 2, -1);
            SET_FACES(3, 3, -1);
            SET_FACES(4, 4, -1);
            break;
        case 16:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 3);
            SET_FACES(2, -1, 4);
            SET_FACES(3, -1, 5);
            SET_FACES(4, 2, -1);
            break;
        case 17:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 4);
            SET_FACES(2, 2, -1);
            SET_FACES(3, -1, -1);
            SET_FACES(4, 3, -1);
            break;
        case 18:
            SET_FACES(0, 1, -1);
            SET_FACES(1, 2, -1);
            SET_FACES(2, -1, 4);
            SET_FACES(3, -1, 5);
            SET_FACES(4, 3, -1);
            break;
        case 19:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, 3);
            SET_FACES(2, -1, 4);
            SET_FACES(3, 2, -1);
            SET_FACES(4, -1, -1);
            break;
        case 20:
            SET_FACES(0, -1, 4);
            SET_FACES(1, 1, -1);
            SET_FACES(2, -1, 5);
            SET_FACES(3, 2, -1);
            SET_FACES(4, 3, -1);
            break;
        case 21:
            SET_FACES(0, -1, 2);
            SET_FACES(1, 1, -1);
            SET_FACES(2, -1, 3);
            SET_FACES(3, -1, 4);
            SET_FACES(4, -1, 5);
            break;
        case 22:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, -1);
            SET_FACES(2, -1, 3);
            SET_FACES(3, -1, -1);
            SET_FACES(4, 2, -1);
            break;
        case 23:
            SET_FACES(0, -1, 2);
            SET_FACES(1, -1, 3);
            SET_FACES(2, -1, 4);
            SET_FACES(3, 1, -1);
            SET_FACES(4, -1, 5);
            break;
        case 24:
            SET_FACES(0, 1, -1);
            SET_FACES(1, -1, -1);
            SET_FACES(2, -1, 3);
            SET_FACES(3, 2, -1);
            SET_FACES(4, -1, 4);
            break;
    }
    File_LoadStep(gGameWork->unk2C.story + 0x68A, 0, 1);
    while ((gSceneIntro->faceFile = (void *)File_LoadStep(0, 0, 0)) == NULL) {
    }
    gSceneIntro->faces = (ScreenTex *)func_002B24C8(gSceneIntro->faceFile, NULL, 0);
    TexFile_Fix(&gSceneIntro->faces, (u32 *)gSceneIntro->faces, (u32 *)gSceneIntro->faces);
    gSceneIntro->picture[2] = TEX_PICTURE(gSceneIntro->faces, 0);
    if (gSceneIntro->change[0].left > 0) {
        gSceneIntro->picture[7] = TEX_PICTURE(gSceneIntro->faces, gSceneIntro->change[0].left);
    }
    if (gSceneIntro->change[0].right > 0) {
        gSceneIntro->picture[8] = TEX_PICTURE(gSceneIntro->faces, gSceneIntro->change[0].right);
    }
    gSceneIntro->picture[3] = TEX_PICTURE(gSceneIntro->tex[3], gGameWork->unk2C.story / SCENES_PER_TEX);
    if (gSceneIntro->hasMenu[scene]) {
        gSceneIntro->backPicture[0] = TEX_PICTURE(gSceneIntro->tex[0], 4);
        gSceneIntro->backPicture[1] = TEX_PICTURE(gSceneIntro->tex[0], 5);
        gSceneIntro->backPicture[2] = TEX_PICTURE(gSceneIntro->tex[0], 6);
        gSceneIntro->backPicture[3] = TEX_PICTURE(gSceneIntro->tex[0], 7);
    }
}

void SceneIntro_Init(s32 part) {
    s32 i;

    gSceneIntro = Mem_Alloc(sizeof(SceneIntro));
    memset(gSceneIntro, 0, sizeof(SceneIntro));
    gSceneIntro->file = ARCHIVE_PART(D_004213AC, part);
    gSceneIntro->archive = func_002B24C8(gSceneIntro->file, NULL, 0);
    for (i = 0; i < TEXTS; i++) {
        s32 texPart[TEXTS] = { 3, 4, 5, 7, 6 };
        u32 *tex = ARCHIVE_PART(gSceneIntro->archive, texPart[i]);

        TexFile_Fix(&gSceneIntro->tex[i], tex, tex);
    }
    gSceneIntro->picture[0] = TEX_PICTURE(gSceneIntro->tex[1], 1);
    gSceneIntro->picture[1] = TEX_PICTURE(gSceneIntro->tex[2], 0);
    gSceneIntro->picture[4] = TEX_PICTURE(gSceneIntro->tex[1], 0);
    gSceneIntro->picture[5] = TEX_PICTURE(gSceneIntro->tex[4], 1);
    gSceneIntro->picture[6] = TEX_PICTURE(gSceneIntro->tex[4], 0);
    gSceneIntro->backPicture[0] = TEX_PICTURE(gSceneIntro->tex[0], 0);
    gSceneIntro->backPicture[1] = TEX_PICTURE(gSceneIntro->tex[0], 1);
    gSceneIntro->backPicture[2] = TEX_PICTURE(gSceneIntro->tex[0], 2);
    gSceneIntro->backPicture[3] = TEX_PICTURE(gSceneIntro->tex[0], 3);
    Movie_Open(&gSceneIntro->movie[1], (u8 *)ARCHIVE_PART(gSceneIntro->archive, 1), gSceneIntro->picture);
    Movie_Open(&gSceneIntro->movie[0], (u8 *)ARCHIVE_PART(gSceneIntro->archive, 2), gSceneIntro->backPicture);
    Movie_SetRate(&gSceneIntro->movie[0], 60);
    gSceneIntro->texts = ARCHIVE_PART(gSceneIntro->archive, 8);
    gSceneIntro->hasMenu = (s32 *)(ARCHIVE_PART(gSceneIntro->archive, 9) + 1);
    SceneIntro_LoadFaces(gGameWork->unk2C.story);
}

void SceneIntro_Term(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        Movie_Close(&gSceneIntro->movie[i]);
    }
    Mem_Free(gSceneIntro->faceFile);
    Mem_Free(gSceneIntro->faces);
    Mem_Free(gSceneIntro->archive);
    Mem_Free(gSceneIntro);
}

void SceneIntro_PlayVoice(void) {
    ScreenVoice_Play(0, 0x1F39, 0x332F, 0, gGameWork->unk2C.story * 6 + gSceneIntro->line + 1);
}

void SceneIntro_Step(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;

    if (Movie_GetFlags(&gSceneIntro->movie[1]) & 8) {
        Movie_GotoLabel(&gSceneIntro->movie[0], "fr_scrollTOP");
    }
    if (Movie_GetFlags(&gSceneIntro->movie[1]) & 0x10) {
        Sound_Play(2, 0, 0x40, 0x40, 1);
    }
    if ((gSceneIntro->flags & INTRO_TALKS) &&
        (Voice_GetStat() == VOICE_IS_OVER ||
         (Voice_GetStat() != VOICE_IS_OVER && (gSceneIntro->flags & INTRO_NEXT)))) {
        if (!(gSceneIntro->flags & INTRO_TEXT_OUT) && gSceneIntro->textAlpha >= 1.0f) {
            if (gSceneIntro->line < LINES - 1) {
                gSceneIntro->line++;
                gSceneIntro->flags |= INTRO_TEXT_OUT;
                if (gSceneIntro->change[gSceneIntro->line].left > 0) {
                    gSceneIntro->flags |= INTRO_LEFT_OUT;
                }
                if (gSceneIntro->change[gSceneIntro->line].right > 0) {
                    gSceneIntro->flags |= INTRO_RIGHT_OUT;
                }
            } else if (!ScreenFade_IsOut() && !ScreenFade_IsOutOver()) {
                ScreenFade_Out(0, 0, 0);
            }
        }
        if (gSceneIntro->flags & INTRO_TEXT_OUT) {
            gSceneIntro->textAlpha -= FADE_STEP;
            if (gSceneIntro->textAlpha <= 0.0f) {
                gSceneIntro->textAlpha = 0.0f;
                gSceneIntro->flags &= ~INTRO_TEXT_OUT;
            }
        } else if (!(gSceneIntro->textAlpha >= 1.0f)) {
            gSceneIntro->textAlpha += FADE_STEP;
            if (gSceneIntro->textAlpha >= 1.0f) {
                gSceneIntro->textAlpha = 1.0f;
                SceneIntro_PlayVoice();
                gSceneIntro->flags &= ~INTRO_NEXT;
            }
        }
        if (gSceneIntro->flags & INTRO_LEFT_OUT) {
            gSceneIntro->leftAlpha -= FADE_STEP;
            if (gSceneIntro->leftAlpha < 0.0f) {
                gSceneIntro->leftAlpha = 0.0f;
                gSceneIntro->flags &= ~INTRO_LEFT_OUT;
                gSceneIntro->picture[7] =
                    TEX_PICTURE(gSceneIntro->faces, gSceneIntro->change[gSceneIntro->line].left);
            }
        } else {
            gSceneIntro->leftAlpha += FADE_STEP;
            if (gSceneIntro->leftAlpha > 1.0f) {
                gSceneIntro->leftAlpha = 1.0f;
            }
        }
        if (gSceneIntro->flags & INTRO_RIGHT_OUT) {
            gSceneIntro->rightAlpha -= FADE_STEP;
            if (gSceneIntro->rightAlpha < 0.0f) {
                gSceneIntro->rightAlpha = 0.0f;
                gSceneIntro->flags &= ~INTRO_RIGHT_OUT;
                gSceneIntro->picture[8] =
                    TEX_PICTURE(gSceneIntro->faces, gSceneIntro->change[gSceneIntro->line].right);
            }
        } else {
            gSceneIntro->rightAlpha += FADE_STEP;
            if (gSceneIntro->rightAlpha > 1.0f) {
                gSceneIntro->rightAlpha = 1.0f;
            }
        }
    }
    if (Movie_GetFlags(&gSceneIntro->movie[1]) & 0x200) {
        movie = &gSceneIntro->movie[1];
        gSceneIntro->flags |= INTRO_TALKS;
        SceneIntro_PlayVoice();
        gSceneIntro->flags &= ~INTRO_NEXT;
        Movie_FindClip(movie, "mc_dummy_text", &ref);
        gSceneIntro->textAlpha = Movie_GetClipAlpha(movie, &ref);
        Movie_FindClip(movie, "mc_chara_l", &ref);
        gSceneIntro->leftAlpha = Movie_GetClipAlpha(movie, &ref);
        Movie_FindClip(movie, "mc_chara_r", &ref);
        gSceneIntro->rightAlpha = Movie_GetClipAlpha(movie, &ref);
    }
    for (i = 0; i < 2; i++) {
        Movie_Step(&gSceneIntro->movie[i]);
    }
}

void SceneIntro_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie = &gSceneIntro->movie[1];
    s32 i;

    Movie_FindClip(movie, "mc_dummy_text", &ref);
    if (gSceneIntro->flags & INTRO_TEXT_OUT) {
        ScreenText_Draw(movie, &ref, 0, 0, gSceneIntro->texts,
                        gGameWork->unk2C.story * LINES + gSceneIntro->line + 0xE7, 1);
    } else {
        ScreenText_Draw(movie, &ref, 0, 0, gSceneIntro->texts,
                        gGameWork->unk2C.story * LINES + gSceneIntro->line + 0xE8, 1);
    }
    if (gSceneIntro->flags & INTRO_TALKS) {
        Movie_SetClipAlpha(movie, &ref, gSceneIntro->textAlpha);
    }
    if (gSceneIntro->flags & INTRO_TALKS) {
        Movie_FindClip(movie, "mc_chara_l", &ref);
        Movie_SetClipAlpha(movie, &ref, gSceneIntro->leftAlpha);
        Movie_FindClip(movie, "mc_chara_r", &ref);
        Movie_SetClipAlpha(movie, &ref, gSceneIntro->rightAlpha);
    }
    rect.left = gGameWork->unk2C.story % SCENES_PER_TEX % 2 * 256;
    rect.top = gGameWork->unk2C.story % SCENES_PER_TEX / 2 * 64;
    rect.right = rect.left + 256;
    rect.bottom = rect.top + 64;
    Movie_FindClip(&gSceneIntro->movie[1], "mc_scene_title", &ref);
    Movie_SetClipRect(&gSceneIntro->movie[1], &ref, &rect);
    for (i = 0; i < 2; i++) {
        Movie_Draw(&gSceneIntro->movie[i]);
    }
}

void SceneIntro_Control(s32 *isOn) {
    if (gPad[0].pressed & PAD_CROSS) {
        if (Voice_GetStat() != VOICE_IS_OVER) {
            gSceneIntro->flags |= INTRO_NEXT;
            ScreenVoice_Stop();
        }
    } else if (gPad[0].pressed & PAD_START) {
        ScreenFade_Out(0, 0, 0);
    }
}

s32 SceneIntro_Run(s32 part) {
    s32 isOn = 1;

    SceneIntro_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        SceneIntro_Step();
        SceneIntro_Draw();
        func_002A0800();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !(Movie_GetFlags(&gSceneIntro->movie[1]) & 1)) {
            Movie_SetRate(&gSceneIntro->movie[1], 60);
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else {
            SceneIntro_Control(&isOn);
        }
    }
    SceneIntro_Term();
    VifList_Reset();
    return isOn;
}
