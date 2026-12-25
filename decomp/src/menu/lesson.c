#include "common.h"
#include "battle/battle_main.h"
#include "menu/training.h"

/* A lesson of the training: two characters talk, a window explains the technique with pictures, then comes a task. */

#define ANIMS 5
#define TEXS 14
#define LESSONS 21

/* LessonStep.flags: the low byte is the kind. */
#define STEP_KIND 0xFF
#define STEP_END 0
#define STEP_NARRATOR 1
#define STEP_LEFT 2
#define STEP_RIGHT 3
#define STEP_EXPLAIN 4
#define STEP_TASK 5
#define STEP_FRAME_RIGHT 0x100

typedef struct {
    s32 flags;
    s32 face; /* up to 4: which portrait */
    s32 text;
    s32 shot; /* the picture beside an explanation */
} LessonStep; /* 0x10 */

typedef struct {
    s32 chara[2]; /* the player's team; negative: none */
    s32 enemy;
    s32 stage;
    s32 unk10[2]; /* for the member of each side */
} LessonEntry; /* 0x18 */

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts;
    u32 *voices;
    LessonStep *step; /* 0x10: NULL: the lesson has none (guess) */
    s32 stepNum;
    LessonEntry *lesson;
    s32 lessonNum;
    void *shotFile; /* 0x20 */
    u32 *shotTex;
    Movie movie[ANIMS];   /* 0x28: by the kind of the step */
    ScreenTex *tex[TEXS]; /* 0xF0 */
    MoviePic *picture0[5]; /* 0x128 */
    MoviePic *picture1[6]; /* 0x13C */
    MoviePic *picture2[6]; /* 0x154 */
    MoviePic *picture3[10]; /* 0x16C */
    s32 flags;             /* 0x194 */
    s32 state;             /* a step of Lesson_Control */
    s32 cur;
    s32 cursorTime; /* 0x1A0 */
    s32 cursorCell;
    s32 line;
    s32 unk1AC;
    s32 taskLine[2]; /* 0x1B0 */
    s32 shotStep;
    f32 shotAlpha;
    s32 shot; /* 0x1C0: the one shown */
} Lesson; /* 0x1C4 */

/* Lesson.flags; the lowest five: the parts of the picture that are shown. */
#define LESSON_ANIM(i) (1 << (i))
#define LESSON_SHOT_RELOAD 0x20
#define LESSON_SHOT_READY 0x40
#define LESSON_SHOT_FADE 0x80
#define LESSON_TEXT 0x100

/* Lesson.shotStep */
#define SHOT_LOAD 1
#define SHOT_WAIT 2
#define SHOT_UNPACK 3
#define SHOT_IDLE 4
#define SHOT_FREE 5
#define SHOT_FREE_2 6

/* Lesson.state */
#define STATE_NEXT 0
#define STATE_OPEN 10
#define STATE_OPENING 11
#define STATE_SPEAK 12
#define STATE_BUTTON 20
#define STATE_CLOSE 30
#define STATE_CLOSING 31
#define STATE_END 40
#define STATE_ENDING 41
#define STATE_LEAVE 50
#define STATE_FIGHT 51

Lesson *gLesson = NULL;

#define STEP (gLesson->step[gLesson->cur])
#define NEXT_STEP (gLesson->step[gLesson->cur + 1])
#define KIND(step) ((step).flags & STEP_KIND)
#define ENTRY (gLesson->lesson[TRAINING->lesson])

s32 func_0024AF50(u32 idx);
void TextIcon_SetTex(ScreenTex *tex);
s32 TextIcon_Begin(s32 block);
void TextIcon_Step(struct TextEntry *entry, u64 **pkt, s32 *x, s32 *y, u16 **text, s32 block);

void Lesson_LoadShot(void) {
    ScreenTex *tex;

    switch (gLesson->shotStep) {
        case SHOT_FREE:
            gLesson->shotStep = SHOT_FREE_2;
            break;
        case SHOT_FREE_2:
            if (gLesson->flags & LESSON_SHOT_RELOAD) {
                gLesson->flags ^= LESSON_SHOT_RELOAD;
            }
            gLesson->shotStep = SHOT_LOAD;
            break;
        case SHOT_LOAD: {
            s32 first[LESSONS] = { 0x6E6, 0x6F7, 0x6FF, 0x705, 0x70D, 0x713, 0x715, 0x71E, 0x723, 0x729, 0x732,
                                   0x736, 0x739, 0x73F, 0x743, 0x746, 0x74D, 0x74F, 0x755, 0x75A, 0x75E };

            File_QueueAdd(first[TRAINING->lesson] + STEP.shot, gLesson->shotFile, 1);
            File_QueueStep(1);
            gLesson->shotStep = SHOT_WAIT;
            break;
        }
        case SHOT_WAIT:
            if (File_QueueStep(0)) {
                gLesson->shotStep = SHOT_UNPACK;
            }
            break;
        case SHOT_UNPACK:
            func_002B24C8(gLesson->shotFile, gLesson->shotTex, 0);
            tex = (ScreenTex *)gLesson->shotTex;
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            gLesson->picture3[6] = TEX_PICTURE(tex, 0);
            gLesson->flags |= LESSON_SHOT_READY;
            gLesson->shotStep = SHOT_IDLE;
            break;
        case SHOT_IDLE:
            if (gLesson->flags & LESSON_SHOT_RELOAD) {
                gLesson->shotStep = SHOT_FREE_2;
            }
            break;
    }
}

void Lesson_ReloadShot(void) {
    if (gLesson->flags & LESSON_SHOT_READY) {
        gLesson->flags ^= LESSON_SHOT_READY;
    } else {
        gLesson->shotStep = SHOT_FREE;
    }
    gLesson->flags |= LESSON_SHOT_RELOAD;
}

/* ScreenText_Draw with the lesson's texts, moved so that one or two lines stand in the middle. */
void Lesson_DrawTitle(Movie *movie, MovieRef *ref, s32 idx, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;
    u32 *archive = gLesson->texts;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, ref);
    switch (Text_CountLines(ARCHIVE_PART(archive, idx))) {
        case 1:
            y += 6;
            break;
        case 2:
            y -= 5;
            break;
        default:
            y -= 5;
            break;
    }
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetColorRgba(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020);
    Text_PrintAt(x, y, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

/* ScreenText_DrawLines in other colours. */
void Lesson_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide, u32 color,
                      u32 shadow) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, ref);
    if (isWide == 0) {
        x += 16;
    } else {
        x += 128;
    }
    switch (Text_CountLines(ARCHIVE_PART(archive, idx + 1))) {
        case 1:
            y += 36;
            break;
        case 2:
            y += 28;
            break;
        case 3:
            y += 16;
            break;
        case 4:
            y += 6;
            break;
    }
    Text_PushStyle();
    Text_SetColorRgba(color >> 24, color >> 16, color >> 8, (s32)((color & 0xFF) * alpha));
    Text_SetEdge(TEXT_EDGE_SHADOW);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor((shadow >> 24) | (((shadow >> 16) & 0xFF) << 8) | (((shadow >> 8) & 0xFF) << 16) |
                      ((s32)((shadow & 0xFF) * alpha) << 24));
    Text_PrintAt(x + dx, y + dy, ARCHIVE_PART(archive, idx + 1));
    Text_PopStyle();
}

/* A text with pictures of the buttons in it. */
void Lesson_DrawIconText(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align,
                         ScreenTex *icons) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, ref);
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetColorRgba(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020);
    Text_SetSpace(0, 4);
    TextIcon_SetTex(icons);
    Text_SetBeginFunc(TextIcon_Begin);
    Text_SetStepFunc(TextIcon_Step);
    Text_PrintAt(x + dx, y + dy, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

/* The same in the middle of a window of four lines. */
void Lesson_DrawIconLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align,
                          ScreenTex *icons) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, ref);
    switch (Text_CountLines(ARCHIVE_PART(archive, idx))) {
        case 1:
            y += 36;
            break;
        case 2:
            y += 28;
            break;
        case 3:
            y += 16;
            break;
        case 4:
            y += 6;
            break;
    }
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetColorRgba(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020);
    Text_SetSpace(0, 4);
    TextIcon_SetTex(icons);
    Text_SetBeginFunc(TextIcon_Begin);
    Text_SetStepFunc(TextIcon_Step);
    Text_PrintAt(x + dx, y + dy, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

void Lesson_Init(s32 part) {
    s32 i;
    s32 parts;
    s32 count;
    u8 *anim;

    gLesson = Mem_Alloc(sizeof(Lesson));
    memset(gLesson, 0, sizeof(Lesson));
    gLesson->file = ARCHIVE_PART(gTrainingFile, part);
    gLesson->archive = func_002B24C8(gLesson->file, NULL, 0);
    for (i = 0; i < TEXS; i++) {
        s32 texPart[TEXS] = { 22, 1, 23, 2, 5, 7, 9, 3, 14, 13, 15, 16, 17, 20 };

        TexFile_Fix(&gLesson->tex[i], ARCHIVE_PART(gLesson->archive, texPart[i]),
                    ARCHIVE_PART(gLesson->archive, texPart[i]));
    }
    gLesson->picture0[0] = TEX_PICTURE(gLesson->tex[6], 0);
    gLesson->picture0[1] = TEX_PICTURE(gLesson->tex[6], 2);
    gLesson->picture0[2] = TEX_PICTURE(gLesson->tex[6], 1);
    gLesson->picture0[4] = TEX_PICTURE(gLesson->tex[3], 0);
    gLesson->picture1[0] = TEX_PICTURE(gLesson->tex[4], 0);
    gLesson->picture1[2] = TEX_PICTURE(gLesson->tex[5], 1);
    gLesson->picture1[3] = TEX_PICTURE(gLesson->tex[5], 0);
    gLesson->picture1[5] = TEX_PICTURE(gLesson->tex[3], 0);
    gLesson->picture2[0] = TEX_PICTURE(gLesson->tex[4], 0);
    gLesson->picture2[2] = TEX_PICTURE(gLesson->tex[5], 1);
    gLesson->picture2[3] = TEX_PICTURE(gLesson->tex[5], 0);
    gLesson->picture2[5] = TEX_PICTURE(gLesson->tex[3], 0);
    gLesson->picture3[0] = TEX_PICTURE(gLesson->tex[12], 1);
    gLesson->picture3[1] = TEX_PICTURE(gLesson->tex[10], 0);
    gLesson->picture3[2] = TEX_PICTURE(gLesson->tex[10], 1);
    gLesson->picture3[3] = TEX_PICTURE(gLesson->tex[11], 0);
    gLesson->picture3[7] = TEX_PICTURE(gLesson->tex[9], 0);
    gLesson->picture3[8] = TEX_PICTURE(gLesson->tex[8], 0);
    Movie_Open(&gLesson->movie[0], (u8 *)ARCHIVE_PART(gLesson->archive, 8), gLesson->picture0);
    Movie_Open(&gLesson->movie[1], (u8 *)ARCHIVE_PART(gLesson->archive, 4), gLesson->picture1);
    Movie_Open(&gLesson->movie[2], (u8 *)ARCHIVE_PART(gLesson->archive, 6), gLesson->picture2);
    anim = (u8 *)ARCHIVE_PART(gLesson->archive, 10);
    Movie_Open(&gLesson->movie[4], anim, gLesson->picture3);
    Movie_Open(&gLesson->movie[3], anim, gLesson->picture3);
    gLesson->texts = ARCHIVE_PART(gLesson->archive, 11);
    gLesson->voices = ARCHIVE_PART(gLesson->archive, 19);
    {
        s32 *data = (s32 *)ARCHIVE_PART(gLesson->archive, 12);

        gLesson->stepNum = *data;
        gLesson->step = (LessonStep *)(data + 1);
    }
    {
        s32 *data = (s32 *)ARCHIVE_PART(gLesson->archive, 21);

        gLesson->lessonNum = *data;
        gLesson->lesson = (LessonEntry *)(data + 1);
    }
    /* Each lesson has two parts, before and after the fight; each ends with a step of kind 0. */
    count = 0;
    parts = TRAINING->lesson * 2 + TRAINING->step;
    for (i = 0; i < gLesson->stepNum && count < parts; i++) {
        if (KIND(gLesson->step[i]) == STEP_END) {
            count++;
        }
        if (count >= parts && i < gLesson->stepNum - 1) {
            gLesson->step = &gLesson->step[i + 1];
            break;
        }
    }
    if (i == gLesson->stepNum) {
        gLesson->step = NULL;
    }
    gLesson->shot = -1;
    gLesson->shotFile = Mem_Alloc(SHOT_FILE_SIZE);
    gLesson->shotTex = Mem_Alloc(SHOT_TEX_SIZE);
    gLesson->shotStep = SHOT_IDLE;
}

void Lesson_Term(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gLesson->movie[i]);
    }
    Mem_Free(gLesson->shotFile);
    Mem_Free(gLesson->shotTex);
    Mem_Free(gLesson->archive);
    Mem_Free(gLesson);
}

void Lesson_Step(void) {
    s32 i;

    if (gLesson->flags & LESSON_SHOT_FADE) {
        gLesson->shotAlpha -= 0.075f;
        if (gLesson->shotAlpha < 0.0f) {
            gLesson->shotAlpha = 0.0f;
            Lesson_ReloadShot();
            gLesson->flags &= ~LESSON_SHOT_FADE;
        }
    } else if (gLesson->flags & LESSON_SHOT_READY) {
        gLesson->shotAlpha += 0.075f;
        if (gLesson->shotAlpha > 1.0f) {
            gLesson->shotAlpha = 1.0f;
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gLesson->movie[i]);
    }
}

void Lesson_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    s32 i;

    Picture_Draw((PictureTex *)gLesson->tex[ENTRY.stage], 0, 0x80);
    for (i = 0; i < ANIMS; i++) {
        Movie *movie = &gLesson->movie[i];

        if (i == 3) {
            Movie_SetPos(&gLesson->movie[3], 0, 0);
        }
        if ((gLesson->flags >> i) & 1) {
            Movie_SetVisible(movie, 1);
            if (i == 4) {
                if (gLesson->flags & LESSON_TEXT) {
                    Movie_FindClip(&gLesson->movie[4], "mc_dammy_sentence1", &ref);
                    Lesson_DrawIconText(&gLesson->movie[4], &ref, 0, 0, gLesson->texts, gLesson->taskLine[0] + 0x11C,
                                        0, gLesson->tex[13]);
                    Movie_FindClip(&gLesson->movie[4], "mc_dammy_sentence2", &ref);
                    Lesson_DrawIconText(&gLesson->movie[4], &ref, 0, 0, gLesson->texts, gLesson->taskLine[1] + 0x107,
                                        0, gLesson->tex[13]);
                }
            } else {
                if (i == 1 || i == 2) {
                    char left[2][0x80] = { "mc_frame_0_l", "mc_frame_0_r" };
                    char right[2][0x80] = { "mc_frame_1_l", "mc_frame_1_r" };

                    Movie_FindClip(&gLesson->movie[i], left[i == 1 ? 0 : 1], &ref);
                    if (STEP.flags & STEP_FRAME_RIGHT) {
                        Movie_ChangeClip(&gLesson->movie[i], &ref, MOVIE_CLIP_HIDE);
                    } else {
                        Movie_ChangeClip(&gLesson->movie[i], &ref, MOVIE_CLIP_SHOW);
                    }
                    Movie_FindClip(&gLesson->movie[i], right[i == 1 ? 0 : 1], &ref);
                    if (STEP.flags & STEP_FRAME_RIGHT) {
                        Movie_ChangeClip(&gLesson->movie[i], &ref, MOVIE_CLIP_SHOW);
                    } else {
                        Movie_ChangeClip(&gLesson->movie[i], &ref, MOVIE_CLIP_HIDE);
                    }
                    if ((KIND(STEP) == STEP_LEFT || KIND(STEP) == STEP_RIGHT) && STEP.face < 5) {
                        gLesson->picture1[1] =
                            TEX_PICTURE(gLesson->tex[7],
                                        STEP.face * 2 + (STEP.flags & STEP_FRAME_RIGHT ? 0 : 1));
                        gLesson->picture2[1] =
                            TEX_PICTURE(gLesson->tex[7],
                                        STEP.face * 2 + (STEP.flags & STEP_FRAME_RIGHT ? 0 : 1));
                    }
                }
                rect.left = 0;
                rect.top = 0x20;
                rect.right = 0x20;
                rect.bottom = 0x40;
                Movie_FindClip(movie, "mc_next_cursor", &ref);
                Movie_StepClipRect(movie, &ref, &gLesson->cursorTime, &gLesson->cursorCell, &rect, 2, 1, 8);
                {
                    char text[4][0x80] = { "mc_kaiwa_text_katari", "mc_kaiwa_text_l", "mc_kaiwa_text_r",
                                           "mc_explanation_text" };

                    Movie_FindClip(&gLesson->movie[i], text[i], &ref);
                    if (i == 3) {
                        if (gLesson->flags & LESSON_TEXT) {
                            Lesson_DrawIconLines(&gLesson->movie[3], &ref, 0, 0, gLesson->texts, gLesson->line, 1,
                                                 gLesson->tex[13]);
                        }
                    } else {
                        Lesson_DrawLines(&gLesson->movie[i], &ref, 0, 0, gLesson->texts, gLesson->line - 1, 0, 0x80,
                                         0x40404040);
                    }
                }
            }
            if (i == 3 || i == 4) {
                Movie_FindClip(&gLesson->movie[i], "mc_training_menu_text4", &ref);
                Lesson_DrawTitle(&gLesson->movie[i], &ref, TRAINING->lesson + 0x139, 1);
                rect.left = 0;
                rect.top = 0x20;
                rect.right = 0x100;
                rect.bottom = 0x40;
                Movie_FindClip(&gLesson->movie[i], "mc_button_icon_next2", &ref);
                Movie_SetClipRect(&gLesson->movie[i], &ref, &rect);
                rect.left = 0;
                rect.top = 0x40;
                rect.right = 0x200;
                rect.bottom = 0x80;
                Movie_FindClip(&gLesson->movie[i], "mc_training_text_2", &ref);
                Movie_SetClipRect(&gLesson->movie[i], &ref, &rect);
            }
            if (i == 3) {
                Movie_FindClip(&gLesson->movie[3], "mc_explanation_screenshot", &ref);
                Movie_SetClipAlpha(&gLesson->movie[3], &ref, gLesson->shotAlpha);
            }
        } else {
            Movie_SetVisible(movie, 0);
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gLesson->movie[i]);
    }
}

#define CHARA(side, i) ((side) ? ENTRY.enemy : ENTRY.chara[i])

void Lesson_Control(s32 *isOn) {
    s32 i;
    s32 j;

    if (gLesson->step == NULL) {
        *isOn = 0;
        return;
    }
    switch (gLesson->state) {
        case STATE_NEXT:
            if (KIND(STEP) == STEP_END) {
                gLesson->state = STATE_END;
                break;
            }
            if (KIND(STEP) == STEP_TASK) {
                gLesson->taskLine[0] = TRAINING->lesson;
                gLesson->taskLine[1] = TRAINING->lesson;
            } else {
                switch (KIND(STEP)) {
                    case STEP_NARRATOR:
                        gLesson->line = STEP.text + 0x131;
                        break;
                    case STEP_LEFT:
                    case STEP_RIGHT:
                        gLesson->line = STEP.text + 1;
                        break;
                    case STEP_EXPLAIN:
                        gLesson->line = STEP.text + 0x63;
                        if (gLesson->shot != STEP.shot) {
                            gLesson->flags |= LESSON_SHOT_FADE;
                        }
                        gLesson->shot = STEP.shot;
                        break;
                }
            }
            gLesson->state = STATE_OPEN;
            break;
        case STATE_OPEN:
            gLesson->state = STATE_SPEAK;
            i = KIND(STEP) - 1;
            if (!((gLesson->flags >> i) & 1)) {
                Movie_Reset(&gLesson->movie[i]);
                Movie_SetRate(&gLesson->movie[i], 60);
                if (i == 4) {
                    Movie_GotoLabel(&gLesson->movie[4], "fr_kadai_in");
                }
                gLesson->flags |= LESSON_ANIM(i);
                gLesson->state = STATE_OPENING;
            }
            break;
        case STATE_OPENING:
            i = KIND(STEP) - 1;
            if (Movie_GetFlags(&gLesson->movie[i]) & MOVIE_END) {
                gLesson->flags |= LESSON_TEXT;
                gLesson->state++;
            }
            break;
        case STATE_SPEAK:
            if (KIND(STEP) == STEP_LEFT || KIND(STEP) == STEP_RIGHT) {
                ScreenVoice_Play(gLesson->voices, 0x3743, 0x3B5C, 0, STEP.text);
            }
            gLesson->state = STATE_BUTTON;
            break;
        case STATE_BUTTON:
            if (!ScreenFade_IsOut() && (gPad[0].pressed & PAD_CROSS)) {
                PLAY_SE(SE_OK);
                gLesson->state = STATE_CLOSE;
            }
            break;
        case STATE_CLOSE:
            gLesson->state = STATE_NEXT;
            for (i = 0; i < ANIMS; i++) {
                if ((gLesson->flags >> i) & 1) {
                    char label[ANIMS][0x80] = { "fr_katari_out", "fr_l_chara_out", "fr_r_chara_out", "fr_ouyou_out",
                                                "fr_kadai_out" };

                    if (KIND(NEXT_STEP) == STEP_END || KIND(STEP) != KIND(NEXT_STEP) || STEP.face != NEXT_STEP.face) {
                        Movie_GotoLabel(&gLesson->movie[i], label[i]);
                        gLesson->state = STATE_CLOSING;
                    }
                }
            }
            if (gLesson->state == STATE_NEXT) {
                gLesson->cur++;
            }
            break;
        case STATE_CLOSING:
            gLesson->flags &= ~LESSON_TEXT;
            for (i = 0; i < ANIMS; i++) {
                if (Movie_GetFlags(&gLesson->movie[i]) & MOVIE_END) {
                    gLesson->flags &= ~LESSON_ANIM(i);
                }
            }
            for (i = 0; i < ANIMS; i++) {
                if ((gLesson->flags >> i) & 1) {
                    return;
                }
            }
            gLesson->cur++;
            gLesson->state = STATE_NEXT;
            break;
        case STATE_END:
            for (i = 0; i < ANIMS; i++) {
                if ((gLesson->flags >> i) & 1) {
                    char label[ANIMS][0x80] = { "fr_katari_out", "fr_l_chara_out", "fr_r_chara_out", "fr_ouyou_out",
                                                "fr_kadai_out" };

                    Movie_GotoLabel(&gLesson->movie[i], label[i]);
                }
            }
            gLesson->state++;
            break;
        case STATE_ENDING:
            for (i = 0; i < ANIMS; i++) {
                if (Movie_GetFlags(&gLesson->movie[i]) & MOVIE_END) {
                    gLesson->flags &= ~LESSON_ANIM(i);
                }
            }
            for (i = 0; i < ANIMS; i++) {
                if ((gLesson->flags >> i) & 1) {
                    return;
                }
            }
            ScreenFade_Out(0, 0, 0);
            gLesson->state = STATE_LEAVE;
            break;
        case STATE_LEAVE:
            TRAINING->step++;
            *isOn = TRAINING->step & 1;
            gLesson->state++;
            break;
        case STATE_FIGHT:
            if (*isOn) {
                CharaInfo *info = gBattle->files.unk4;

                Battle_ClearSetup();
                gBattle->flags = 0;
                if (ENTRY.chara[1] >= 0) {
                    Battle_SetSide(0, 2, 0, 0);
                    Battle_SetSide(1, 1, 1, 0);
                } else {
                    Battle_SetSide(0, 1, 0, 0);
                    Battle_SetSide(1, 1, 1, 0);
                }
                for (i = 0; i < 2; i++) {
                    BattleSide *side = Battle_GetSide(i);

                    for (j = 0; j < 2; j++) {
                        if (i == 0) {
                            if (ENTRY.chara[j] < 0) {
                                continue;
                            }
                        } else if (j == 1) {
                            continue;
                        }
                        Battle_SetMember(&side->member[j], CHARA(i, j) * 9 + (CHARA(i, j) == 4 ? 2 : 0), 0, 2, 0,
                                         ENTRY.unk10[i] != 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, info[CHARA(i, j)].unk0,
                                         info[CHARA(i, j)].unk0, info[CHARA(i, j)].unk4);
                    }
                }
                Battle_SetSetup(4, 0x1C, 0, 3, 4, func_0024AF50(ENTRY.stage));
            }
            break;
    }
}

/* Returns whether a fight follows. */
s32 Lesson_Run(s32 part) {
    s32 isOn = 1;

    Lesson_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        Lesson_LoadShot();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        Lesson_Step();
        Lesson_Control(&isOn);
        Lesson_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOutOver()) {
            if (gLesson->shotStep == SHOT_IDLE) {
                break;
            }
        } else if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else {
            if (!isOn && ScreenFade_IsInOver()) {
                ScreenFade_Out(0, 0, 0);
            }
            if (gLesson->state >= STATE_LEAVE) {
                ScreenFade_Out(0, 0, 0);
            }
        }
    }
    Lesson_Term();
    VifList_Reset();
    return isOn;
}
