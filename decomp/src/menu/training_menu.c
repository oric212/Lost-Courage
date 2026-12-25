#include "common.h"
#include "menu/training.h"
#include "screen/screen_line.h"

/*
 * The menu of the training. Vegeta receives the player: he offers the training and a free fight. The training has two
 * lists: lessons (lesson.c) and explanations with pictures. Who has finished all lessons gets an item and can take
 * Vegeta's daughter as the guide.
 */

#define ANIMS 4
#define EXPLAINS 17
#define ROWS 3
#define ROW_HEIGHT 60
#define IDLE_MAX 600 /* frames until the guide says something */

#define ANIM_BACK 0
#define ANIM_GUIDE 1
#define ANIM_LIST 2
#define ANIM_MENU 3

typedef struct {
    s32 kind; /* LIST_LESSON or LIST_EXPLAIN */
    s32 num;
} TrainingList;

#define LIST_LESSON 0
#define LIST_EXPLAIN 1
#define LISTS 2

/* What is said before and after a lesson; line 0 ends one lesson's part. */
typedef struct {
    s32 line;
    s32 isBulma;
    s32 isVegeta2; /* his other face */
} TrainingTalk; /* 0xC */

/* A page of an explanation; text is negative behind the last one. */
typedef struct {
    s32 text;
    s32 shot;
} TrainingPage;

/* Who speaks. */
#define SPEAKER_VEGETA 0
#define SPEAKER_VEGETA_2 1
#define SPEAKER_BULMA 2
#define SPEAKER_BRA 3
#define SPEAKERS 4

typedef struct {
    void *file;
    u32 *archive;
    u32 *lines;
    u32 *voices;
    u32 *texts; /* 0x10 */
    u32 *pageTexts;
    u32 *itemNames;
    void *shotFile;
    u32 *shotTex; /* 0x20 */
    s32 shot;     /* the one shown */
    Movie movie[ANIMS];      /* 0x28 */
    PictureTex *back;        /* 0xC8 */
    ScreenTex *vegeta[2];    /* 0xCC: his two faces */
    ScreenTex *listTex;      /* 0xD4 */
    ScreenTex *icons;        /* 0xD8 */
    MoviePic *picture3[11];  /* 0xDC */
    MoviePic *picture2[15];  /* 0x108 */
    MoviePic *picture0[1];   /* 0x144 */
    MoviePic *picture1[11];  /* 0x148 */
    s32 flags;               /* 0x174 */
    s32 cursor;              /* 0: training, 1: free fight */
    s32 line;                /* of the guide */
    s32 mode;                /* 0x180 */
    s32 listIdx;
    s32 top;
    s32 row;
    s32 speaker; /* 0x190 */
    s32 listStep; /* a step of TrainingMenu_Step: the lists change, or an explanation is shown */
    s32 talkStep; /* a step of TrainingMenu_Talk */
    s32 time;
    s32 isGreeted; /* 0x1A0 */
    s32 pageIdx;
    s32 idle;
    TrainingList *list;
    s32 listNum; /* 0x1B0 */
    TrainingTalk *talks;
    TrainingTalk *talk;
    s32 talkNum;
    s32 explainNum; /* 0x1C0 */
    s32 *explain;   /* for each explanation the place of its pages, counted from here */
    TrainingPage *page;
    s32 eye[SPEAKERS];   /* 0x1CC */
    s32 mouth[SPEAKERS]; /* 0x1DC */
    s32 shotStep;        /* 0x1EC */
    f32 shotAlpha;
} TrainingMenu; /* 0x1F4 */

/* TrainingMenu.flags */
#define MENU_CHOSEN 1
#define MENU_LEAVE 2
#define MENU_BRA 4      /* she is the guide */
#define MENU_SPEAKING 8 /* no buttons but the one to go on */
#define MENU_NOT_IDLE 0x10
#define MENU_ALL_DONE 0x20 /* the item is given */
#define MENU_SHOT_RELOAD 0x40
#define MENU_SHOT_READY 0x80
#define MENU_SHOT_FADE 0x100

/* TrainingMenu.mode */
#define MODE_TOP 0
#define MODE_LIST 1

/* TrainingMenu.shotStep */
#define SHOT_LOAD 1
#define SHOT_WAIT 2
#define SHOT_UNPACK 3
#define SHOT_IDLE 4
#define SHOT_FREE 5
#define SHOT_FREE_2 6

TrainingMenu *gTrainingMenu = NULL;

#define ANIM(i) (&gTrainingMenu->movie[i])
#define LIST (gTrainingMenu->list[gTrainingMenu->listIdx])
#define ENTRY (gTrainingMenu->top + gTrainingMenu->row)
#define EXPLAIN_SHOT(n) (gTrainingMenu->explain[(n) * 2 + gTrainingMenu->explain[ENTRY] + 1])
#define SAY() ScreenVoice_Play(gTrainingMenu->voices, 0x3711, 0x3B2A, 0, gTrainingMenu->line)
#define IS_VOICE_OVER() (Voice_GetStat() == VOICE_IS_OVER)
#define IS_PRESSED(button) (!ScreenFade_IsOut() && Movie_TakesPad(ANIM(ANIM_MENU)) && (gPad[0].pressed & (button)))
#define IS_AT_END(i) (Movie_GetFlags(ANIM(i)) & MOVIE_END)

s64 func_00339410(void);
void ScreenEye_Init(s32 *frame);
void SaveData_AddItem(s32 id, s32 max, s32 num);
void TextIcon_SetTex(ScreenTex *tex);
s32 TextIcon_Begin(s32 block);
void TextIcon_Step(struct TextEntry *entry, u64 **pkt, s32 *x, s32 *y, u16 **text, s32 block);

/* ScreenText_Draw with the menu's texts, moved so that one or two lines stand in the middle. */
void TrainingMenu_DrawTitle(Movie *movie, MovieRef *ref, s32 idx, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;
    u32 *archive = gTrainingMenu->texts;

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

void TrainingMenu_SetVegeta(s32 face) {
    switch (face) {
        case 0:
            gTrainingMenu->picture1[0] = TEX_PICTURE(gTrainingMenu->vegeta[0], 0);
            gTrainingMenu->picture1[2] = TEX_PICTURE(gTrainingMenu->vegeta[0], 0);
            gTrainingMenu->picture1[1] = TEX_PICTURE(gTrainingMenu->vegeta[0], 0);
            gTrainingMenu->picture1[6] = NULL;
            gTrainingMenu->picture1[7] = NULL;
            break;
        case 1:
            gTrainingMenu->picture1[0] = TEX_PICTURE(gTrainingMenu->vegeta[1], 0);
            gTrainingMenu->picture1[6] = TEX_PICTURE(gTrainingMenu->vegeta[1], 0);
            gTrainingMenu->picture1[7] = TEX_PICTURE(gTrainingMenu->vegeta[1], 0);
            gTrainingMenu->picture1[2] = NULL;
            gTrainingMenu->picture1[1] = NULL;
            break;
    }
}

/* A text with pictures of the buttons in it. */
void TrainingMenu_DrawIconText(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align,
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

void TrainingMenu_LoadShot(void) {
    ScreenTex *tex;

    switch (gTrainingMenu->shotStep) {
        case SHOT_FREE:
            gTrainingMenu->shotStep = SHOT_FREE_2;
            break;
        case SHOT_FREE_2:
            if (gTrainingMenu->flags & MENU_SHOT_RELOAD) {
                gTrainingMenu->flags ^= MENU_SHOT_RELOAD;
            }
            gTrainingMenu->shotStep = SHOT_LOAD;
            break;
        case SHOT_LOAD: {
            s32 first[EXPLAINS] = { 0x6AB, 0x6AF, 0x6B1, 0x6B5, 0x6B9, 0x6BB, 0x6BE, 0x6C0, 0x6C3,
                                    0x6C8, 0x6CC, 0x6CF, 0x6D3, 0x6D6, 0x6DA, 0x6DF, 0x6E2 };

            File_QueueAdd(first[TRAINING->lesson] + gTrainingMenu->page[gTrainingMenu->pageIdx].shot, gTrainingMenu->shotFile, 1);
            File_QueueStep(1);
            gTrainingMenu->shotStep = SHOT_WAIT;
            break;
        }
        case SHOT_WAIT:
            if (File_QueueStep(0)) {
                gTrainingMenu->shotStep = SHOT_UNPACK;
            }
            break;
        case SHOT_UNPACK:
            func_002B24C8(gTrainingMenu->shotFile, gTrainingMenu->shotTex, 0);
            tex = (ScreenTex *)gTrainingMenu->shotTex;
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            gTrainingMenu->picture2[14] = TEX_PICTURE(tex, 0);
            gTrainingMenu->flags |= MENU_SHOT_READY;
            gTrainingMenu->shotStep = SHOT_IDLE;
            break;
        case SHOT_IDLE:
            if (gTrainingMenu->flags & MENU_SHOT_RELOAD) {
                gTrainingMenu->shotStep = SHOT_FREE_2;
            }
            break;
    }
}

void TrainingMenu_ReloadShot(void) {
    if (gTrainingMenu->flags & MENU_SHOT_READY) {
        gTrainingMenu->flags ^= MENU_SHOT_READY;
    } else {
        gTrainingMenu->shotStep = SHOT_FREE;
    }
    gTrainingMenu->flags |= MENU_SHOT_RELOAD;
}

#define OPEN_TEX(part)                                             \
    tex = (ScreenTex *)ARCHIVE_PART(gTrainingMenu->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void TrainingMenu_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gTrainingMenu = Mem_Alloc(sizeof(TrainingMenu));
    memset(gTrainingMenu, 0, sizeof(TrainingMenu));
    gTrainingMenu->listIdx = TRAINING->kind;
    gTrainingMenu->cursor = TRAINING->guide;
    gTrainingMenu->file = ARCHIVE_PART(gTrainingFile, part);
    gTrainingMenu->archive = func_002B24C8(gTrainingMenu->file, NULL, 0);
    srand((s32)func_00339410());
    OPEN_TEX(4);
    gTrainingMenu->back = (PictureTex *)tex;
    OPEN_TEX(14);
    gTrainingMenu->picture3[4] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture3[0] = TEX_PICTURE(tex, 1);
    OPEN_TEX(15);
    ScreenLine_Init(ARCHIVE_PART(gTrainingMenu->archive, 26), TEX_PICTURE(tex, 0));
    gTrainingMenu->picture3[6] = TEX_PICTURE(tex, 1);
    OPEN_TEX(12);
    gTrainingMenu->picture3[2] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture3[3] = TEX_PICTURE(tex, 1);
    OPEN_TEX(13);
    gTrainingMenu->listTex = tex;
    gTrainingMenu->picture3[1] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture2[5] = TEX_PICTURE(tex, 3);
    if (gTrainingMenu->listIdx == 1) {
        gTrainingMenu->picture2[1] = TEX_PICTURE(gTrainingMenu->listTex, 4);
        gTrainingMenu->picture2[4] = TEX_PICTURE(gTrainingMenu->listTex, 5);
    } else {
        gTrainingMenu->picture2[1] = TEX_PICTURE(gTrainingMenu->listTex, 1);
        gTrainingMenu->picture2[4] = TEX_PICTURE(gTrainingMenu->listTex, 2);
    }
    OPEN_TEX(5);
    gTrainingMenu->picture3[5] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture2[12] = TEX_PICTURE(tex, 0);
    OPEN_TEX(28);
    gTrainingMenu->picture3[8] = TEX_PICTURE(tex, 0);
    OPEN_TEX(29);
    gTrainingMenu->picture3[9] = TEX_PICTURE(tex, 0);
    OPEN_TEX(30);
    gTrainingMenu->picture3[7] = TEX_PICTURE(tex, 0);
    movie = ANIM(ANIM_MENU);
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTrainingMenu->archive, 1), gTrainingMenu->picture3);
    Movie_SetRate(movie, 60);
    OPEN_TEX(2);
    gTrainingMenu->picture2[10] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture2[11] = TEX_PICTURE(tex, 1);
    OPEN_TEX(3);
    gTrainingMenu->picture2[9] = TEX_PICTURE(tex, 0);
    OPEN_TEX(11);
    gTrainingMenu->picture2[0] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture2[2] = TEX_PICTURE(tex, 1);
    gTrainingMenu->picture2[3] = TEX_PICTURE(tex, 2);
    OPEN_TEX(31);
    gTrainingMenu->picture2[8] = TEX_PICTURE(tex, 0);
    Movie_Open(ANIM(ANIM_LIST), (u8 *)ARCHIVE_PART(gTrainingMenu->archive, 21), gTrainingMenu->picture2);
    OPEN_TEX(17);
    gTrainingMenu->picture0[0] = TEX_PICTURE(tex, 0);
    movie = ANIM(ANIM_BACK);
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTrainingMenu->archive, 18), gTrainingMenu->picture0);
    Movie_SetRate(movie, 60);
    OPEN_TEX(9);
    gTrainingMenu->vegeta[0] = tex;
    gTrainingMenu->picture1[0] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture1[2] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture1[1] = TEX_PICTURE(tex, 0);
    OPEN_TEX(10);
    gTrainingMenu->vegeta[1] = tex;
    OPEN_TEX(8);
    gTrainingMenu->picture1[3] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture1[4] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture1[5] = TEX_PICTURE(tex, 0);
    OPEN_TEX(7);
    gTrainingMenu->picture1[8] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture1[9] = TEX_PICTURE(tex, 0);
    gTrainingMenu->picture1[10] = TEX_PICTURE(tex, 0);
    movie = ANIM(ANIM_GUIDE);
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTrainingMenu->archive, 6), gTrainingMenu->picture1);
    Movie_SetRate(movie, 60);
    gTrainingMenu->voices = ARCHIVE_PART(gTrainingMenu->archive, 20);
    gTrainingMenu->lines = ARCHIVE_PART(gTrainingMenu->archive, 19);
    gTrainingMenu->texts = ARCHIVE_PART(gTrainingMenu->archive, 23);
    gTrainingMenu->pageTexts = ARCHIVE_PART(gTrainingMenu->archive, 24);
    gTrainingMenu->itemNames = ARCHIVE_PART(gTrainingMenu->archive, 32);
    {
        s32 *data = (s32 *)ARCHIVE_PART(gTrainingMenu->archive, 27);

        gTrainingMenu->talkNum = *data;
        gTrainingMenu->talks = (TrainingTalk *)(data + 1);
    }
    gTrainingMenu->list = (TrainingList *)(ARCHIVE_PART(gTrainingMenu->archive, 22) + 1);
    gTrainingMenu->listNum = gTrainingMenu->archive[gTrainingMenu->archive[22] >> 2];
    gTrainingMenu->icons = (ScreenTex *)ARCHIVE_PART(gTrainingMenu->archive, 33);
    TexFile_Fix(&gTrainingMenu->icons, (u32 *)gTrainingMenu->icons, (u32 *)gTrainingMenu->icons);
    {
        s32 *data = (s32 *)ARCHIVE_PART(gTrainingMenu->archive, 34);

        gTrainingMenu->explainNum = *data;
        gTrainingMenu->explain = data + 1;
    }
    gTrainingMenu->page = NULL;
    for (i = 0; i < SPEAKERS; i++) {
        ScreenEye_Init(&gTrainingMenu->eye[i]);
    }
    gTrainingMenu->line = -1;
    gTrainingMenu->flags |= MENU_NOT_IDLE;
    if (TRAINING->lesson >= LIST.num - 1) {
        gTrainingMenu->top = TRAINING->lesson - 2;
        gTrainingMenu->row = 2;
    } else if (TRAINING->lesson <= 0) {
        gTrainingMenu->top = 0;
        gTrainingMenu->row = 0;
    } else {
        gTrainingMenu->top = TRAINING->lesson - 1;
        gTrainingMenu->row = 1;
    }
    if (TRAINING->step >= 2) {
        gTrainingMenu->isGreeted = 1;
        gTrainingMenu->talkStep = 0x65;
        gTrainingMenu->mode = MODE_LIST;
        ScreenLine_Close();
        Movie_GotoLabel(ANIM(ANIM_MENU), "fr_syugyo_return");
        Movie_SetRate(ANIM(ANIM_LIST), 60);
        Movie_GotoLabel(ANIM(ANIM_LIST), "fr_syugyo_return");
        Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_Vegeta_in");
        TRAINING_DONE |= 1 << TRAINING->lesson;
        if (!TRAINING_HAS_ITEM) {
            s32 num = 0;

            for (i = 0; i < LISTS; i++) {
                if (i != LIST_EXPLAIN) {
                    num += gTrainingMenu->list[i].num;
                }
            }
            if ((TRAINING_DONE & ((1 << num) - 1)) == (1 << num) - 1) {
                gTrainingMenu->flags |= MENU_ALL_DONE;
            }
        }
    }
    TRAINING->step = 0;
    gTrainingMenu->shotFile = Mem_Alloc(SHOT_FILE_SIZE);
    gTrainingMenu->shotTex = Mem_Alloc(SHOT_TEX_SIZE);
    gTrainingMenu->shotStep = SHOT_IDLE;
}

void TrainingMenu_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(ANIM(i));
    }
    Mem_Free(gTrainingMenu->shotFile);
    Mem_Free(gTrainingMenu->shotTex);
    Mem_Free(gTrainingMenu->archive);
    Mem_Free(gTrainingMenu);
}

void TrainingMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw(gTrainingMenu->back, 0, 0x80);
    movie = ANIM(ANIM_MENU);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gTrainingMenu->lines, gTrainingMenu->line, 1);
    for (i = 0; i < 2; i++) {
        MovieRef on;

        rect.top = i * 32;
        rect.bottom = rect.top + 32;
        rect.left = 0;
        rect.right = 0x100;
        Movie_FindClip(movie, i ? "mc_training_s" : "mc_training_r", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        if (i == gTrainingMenu->cursor) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "mc_text_on", &on);
            Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref));
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    }
    rect.top = gTrainingMenu->cursor * 32;
    rect.bottom = rect.top + 32;
    rect.left = 0;
    rect.right = 0x100;
    Movie_FindClip(movie, "mc_text_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipPos(movie, &ref, gTrainingMenu->cursor * 46, gTrainingMenu->cursor * 53);
    Movie_FindClip(movie, "mc_button_icon_next", &ref);
    Movie_SetClipPos(movie, &ref, 0, 0);
    if (gTrainingMenu->flags & MENU_SPEAKING) {
        rect.top = 0x20;
        rect.bottom = 0x40;
        rect.left = 0;
        rect.right = 0x100;
        Movie_SetClipRect(movie, &ref, &rect);
    } else {
        rect.top = 0;
        rect.bottom = 0x20;
        rect.left = 0;
        rect.right = 0x100;
        Movie_SetClipRect(movie, &ref, &rect);
    }
    Movie_FindClip(movie, "mc_button_icon_mode", &ref);
    Movie_SetClipPos(movie, &ref, 0, 0);
    if (gTrainingMenu->mode != MODE_TOP || (gTrainingMenu->flags & MENU_SPEAKING)) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        rect.top = 0x40;
        rect.bottom = 0x60;
        rect.left = 0;
        rect.right = 0x100;
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    Movie_FindClip(movie, "mc_button_icon_change", &ref);
    Movie_SetClipPos(movie, &ref, 0, 0);
    if (TRAINING_HAS_ITEM && !(gTrainingMenu->flags & MENU_SPEAKING)) {
        if (gTrainingMenu->mode != MODE_TOP) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.top = 0x60;
            rect.bottom = 0x80;
            rect.left = 0;
            rect.right = 0x100;
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    Movie_FindClip(movie, "mc_item_name", &ref);
    ScreenText_Draw(movie, &ref, 0, 0, gTrainingMenu->itemNames, TRAINING_ITEM + 1, 1);
    movie = ANIM(ANIM_LIST);
    for (i = 0; i < 2; i++) {
        rect.top = i * 32;
        rect.bottom = i * 32 + 32;
        rect.left = 0;
        rect.right = 0x20;
        Movie_FindClip(movie, i ? "mc_yazirusi_down" : "mc_yazirusi_up", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        switch (i) {
            case 0:
                if (gTrainingMenu->top != 0) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                }
                break;
            case 1:
                if (LIST.num < ROWS + 1 || gTrainingMenu->top == LIST.num - ROWS) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                }
                break;
        }
        rect.top = i * 32;
        rect.bottom = i * 32 + 32;
        rect.left = 0x20;
        rect.right = 0x40;
        Movie_FindClip(movie, i ? "mc_yazirusi_r" : "mc_yazirusi_l", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        if (i) {
            if (gTrainingMenu->listIdx > 0) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        } else {
            if (gTrainingMenu->listIdx <= 0) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    Movie_FindClip(movie, "mc_training_main_text", &ref);
    ScreenText_Draw(movie, &ref, 0, 0, gTrainingMenu->texts, LIST.kind + 0x16, 1);
    { /* a second pair of braces: the names' place on the stack is used again */
        {
            char text[ROWS][0x40] = { "mc_training_menu_text_1", "mc_training_menu_text_2",
                                      "mc_training_menu_text_3" };
            s32 first = 0;

            for (i = 0; i < ROWS; i++) {
                MovieRef on;

                Movie_FindClip(movie, text[i], &ref);
                if (i < LIST.num) {
                    switch (LIST.kind) {
                        case LIST_LESSON:
                            first = 1;
                            break;
                        case LIST_EXPLAIN:
                            first = 0x19;
                            break;
                    }
                    TrainingMenu_DrawTitle(movie, &ref, first + gTrainingMenu->top + i, 1);
                }
                if (gTrainingMenu->row == i) {
                    Movie_FindClip(movie, "mc_training_plate_on", &on);
                    Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref));
                }
            }
        }
    }
    Movie_FindClip(movie, "mc_training_plate_on", &ref);
    Movie_SetClipPos(movie, &ref, 0, gTrainingMenu->row * ROW_HEIGHT);
    {
        char plate[ROWS][0x40] = { "mc_training_menu_plate_2_1", "mc_training_menu_plate_2_2",
                                   "mc_training_menu_plate_2_3" };

        for (i = 0; i < ROWS; i++) {
            Movie_FindClip(movie, plate[i], &ref);
            if (i < LIST.num) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
    }
    {
        char mark[ROWS][0x40] = { "mc_clear_mark_1", "mc_clear_mark_2", "mc_clear_mark_3" };

        for (i = 0; i < ROWS; i++) {
            Movie_FindClip(movie, mark[i], &ref);
            if (LIST.kind > LIST_LESSON) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                s32 bit = 1 << (gTrainingMenu->top + i);

                if (TRAINING_DONE & bit) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                }
            }
        }
    }
    if (LIST.kind == LIST_EXPLAIN) {
        s32 first;

        Movie_FindClip(movie, "mc_training_menu_text4", &ref);
        TrainingMenu_DrawTitle(movie, &ref, ENTRY + 0x19, 1);
        first = 0;
        i = 0; /* here: how far the text is moved down */
        switch (ENTRY) {
            case 0:
                first = 90;
                break;
            case 1:
                first = 50;
                break;
            case 2:
                first = 53;
                break;
            case 3:
                first = 59;
                break;
            case 4:
                first = 65;
                break;
            case 5:
                first = 69;
                break;
            case 6:
                first = 1;
                break;
            case 7:
                first = 47;
                break;
            case 8:
                first = 73;
                break;
            case 9:
                first = 35;
                break;
            case 10:
                first = 24;
                break;
            case 11:
                first = 27;
                break;
            case 12:
                first = 8;
                break;
            case 13:
                first = 19;
                break;
            case 14:
                first = 40;
                break;
            case 15:
                first = 15;
                break;
            case 16:
                first = 3;
                break;
        }
        gTrainingMenu->page = (TrainingPage *)(gTrainingMenu->explain + gTrainingMenu->explain[ENTRY]);
        Movie_FindClip(movie, "mc_explanation_text", &ref);
        switch (Text_CountLines(ARCHIVE_PART(gTrainingMenu->pageTexts,
                                             first + gTrainingMenu->page[gTrainingMenu->pageIdx].text))) {
            case 1:
                i = 30;
                break;
            case 2:
                i = 22;
                break;
            case 3:
                i = 10;
                break;
        }
        TrainingMenu_DrawIconText(movie, &ref, 0, i, gTrainingMenu->pageTexts,
                                  first + gTrainingMenu->page[gTrainingMenu->pageIdx].text, 1, gTrainingMenu->icons);
        rect.top = 0x20;
        rect.bottom = 0x40;
        rect.left = 0;
        rect.right = 0x100;
        Movie_FindClip(movie, "mc_button_icon_next2", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_explanation_screenshot", &ref);
        Movie_SetClipAlpha(movie, &ref, gTrainingMenu->shotAlpha);
    }
    movie = ANIM(ANIM_GUIDE);
    {
        char face[SPEAKERS][2][0x40] = { { "mc_Guide_eye_v", "mc_Guide_mouth_v" },
                                         { "mc_Guide_eye_v2", "mc_Guide_mouth_v2" },
                                         { "mc_Guide_eye_b", "mc_Guide_mouth_b" },
                                         { "mc_Guide_eye_bura", "mc_Guide_mouth_bura" } };

        for (i = 0; i < SPEAKERS; i++) {
            Movie_FindClip(movie, face[i][0], &ref);
            ScreenEye_Update(movie, &ref, &gTrainingMenu->eye[i], 1);
            Movie_FindClip(movie, face[i][1], &ref);
            if (gTrainingMenu->speaker == i) {
                ScreenMouth_Update(movie, &ref, &gTrainingMenu->mouth[i], 3);
            } else {
                ScreenMouth_Reset(movie, &ref, 3);
            }
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(ANIM(i));
    }
    ScreenLine_Step();
}

/* The guide tells about the entry under the cursor. */
void TrainingMenu_SayEntry(void) {
    if (gTrainingMenu->flags & MENU_BRA) {
        gTrainingMenu->line = gTrainingMenu->cursor * 2 + 4;
        gTrainingMenu->speaker = SPEAKER_BRA;
    } else {
        gTrainingMenu->line = gTrainingMenu->cursor * 2 + 3;
        gTrainingMenu->speaker = SPEAKER_VEGETA;
    }
    SAY();
}

void TrainingMenu_Step(void) {
    s32 i;

    if (gTrainingMenu->flags & MENU_SHOT_FADE) {
        gTrainingMenu->shotAlpha -= 0.075f;
        if (gTrainingMenu->shotAlpha < 0.0f) {
            gTrainingMenu->shotAlpha = 0.0f;
            TrainingMenu_ReloadShot();
            gTrainingMenu->flags &= ~MENU_SHOT_FADE;
        }
    } else if (gTrainingMenu->flags & MENU_SHOT_READY) {
        gTrainingMenu->shotAlpha += 0.075f;
        if (gTrainingMenu->shotAlpha > 1.0f) {
            gTrainingMenu->shotAlpha = 1.0f;
        }
    }
    if (gTrainingMenu->isGreeted) {
        if (gTrainingMenu->line == 0) {
            if (IS_VOICE_OVER()) {
                if (gTrainingMenu->mode == MODE_TOP) {
                    gTrainingMenu->line = 1;
                    gTrainingMenu->speaker = SPEAKER_BULMA;
                    SAY();
                } else {
                    TrainingMenu_SayEntry();
                    gTrainingMenu->flags &= ~MENU_NOT_IDLE;
                }
            }
        } else if (gTrainingMenu->line == 1) {
            if (IS_VOICE_OVER()) {
                gTrainingMenu->line = gTrainingMenu->cursor * 2 + 3;
                gTrainingMenu->speaker = SPEAKER_VEGETA;
                SAY();
                gTrainingMenu->flags &= ~MENU_NOT_IDLE;
            }
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Step(ANIM(i));
    }
    if (gTrainingMenu->listStep == 0) {
        return;
    }
    switch (gTrainingMenu->listStep) {
        case 1:
            if (gTrainingMenu->listIdx <= 0) {
                gTrainingMenu->listStep = 0;
            } else {
                Movie_GotoLabel(ANIM(ANIM_LIST), "fr_category_chage");
                PLAY_SE(SE_MOVE);
                gTrainingMenu->listStep++;
            }
            break;
        case 2:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->listIdx--;
                if (gTrainingMenu->listIdx < 0) {
                    gTrainingMenu->listIdx = 0;
                }
                gTrainingMenu->picture2[1] = TEX_PICTURE(gTrainingMenu->listTex, 1);
                gTrainingMenu->picture2[4] = TEX_PICTURE(gTrainingMenu->listTex, 2);
                gTrainingMenu->top = 0;
                gTrainingMenu->row = 0;
                gTrainingMenu->listStep++;
            }
            break;
        case 3:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->listStep = 0;
            }
            break;
        case 0x15:
            if (gTrainingMenu->listIdx > 0) {
                gTrainingMenu->listStep = 0;
            } else {
                Movie_GotoLabel(ANIM(ANIM_LIST), "fr_category_chage");
                PLAY_SE(SE_MOVE);
                gTrainingMenu->listStep++;
            }
            break;
        case 0x16:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->listIdx++;
                if (gTrainingMenu->listIdx >= LISTS) {
                    gTrainingMenu->listIdx = LISTS - 1;
                }
                gTrainingMenu->picture2[1] = TEX_PICTURE(gTrainingMenu->listTex, 4);
                gTrainingMenu->picture2[4] = TEX_PICTURE(gTrainingMenu->listTex, 5);
                gTrainingMenu->top = 0;
                gTrainingMenu->row = 0;
                gTrainingMenu->listStep++;
            }
            break;
        case 0x17:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->listStep = 0;
            }
            break;
        /* An explanation is shown. */
        case 0x29:
            if (gTrainingMenu->flags & MENU_BRA) {
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_bura_out");
            } else {
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_Vegeta_out");
            }
            Movie_GotoLabel(ANIM(ANIM_MENU), "fr_syugyo_out");
            Movie_GotoLabel(ANIM(ANIM_LIST), "fr_ouyou");
            gTrainingMenu->flags |= MENU_SHOT_FADE;
            gTrainingMenu->listStep++;
            break;
        case 0x2A:
        case 0x2D:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->listStep++;
            }
            break;
        case 0x2B:
            if (IS_PRESSED(PAD_CROSS)) {
                gTrainingMenu->pageIdx++;
                if (gTrainingMenu->page[gTrainingMenu->pageIdx].text >= 0) {
                    if (gTrainingMenu->shot != EXPLAIN_SHOT(gTrainingMenu->pageIdx)) {
                        gTrainingMenu->flags |= MENU_SHOT_FADE;
                    }
                    gTrainingMenu->shot = EXPLAIN_SHOT(gTrainingMenu->pageIdx);
                } else {
                    gTrainingMenu->pageIdx--;
                    gTrainingMenu->listStep++;
                }
                PLAY_SE(SE_OK);
            } else if (IS_PRESSED(PAD_TRIANGLE)) {
                gTrainingMenu->listStep++;
                PLAY_SE(SE_BACK);
            }
            break;
        case 0x2C:
            if (gTrainingMenu->flags & MENU_BRA) {
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_bura_in");
            } else {
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_Vegeta_in");
            }
            Movie_GotoLabel(ANIM(ANIM_MENU), "fr_syugyo_return");
            Movie_GotoLabel(ANIM(ANIM_LIST), "fr_ouyou_out");
            gTrainingMenu->listStep++;
            break;
        case 0x2E:
            gTrainingMenu->listStep = 0;
            break;
    }
}

/* What the guide says, and what happens with it: each group of steps is one event. */
void TrainingMenu_Talk(s32 *isOn) {
    s32 i;

    if (gTrainingMenu->talkStep == 0) {
        return;
    }
    switch (gTrainingMenu->talkStep) {
        /* Square: Vegeta tells about himself (guess). */
        case 0x15:
            gTrainingMenu->flags |= MENU_SPEAKING;
            gTrainingMenu->line = 7;
            gTrainingMenu->talkStep++;
            gTrainingMenu->speaker = SPEAKER_VEGETA;
            SAY();
            gTrainingMenu->talkStep = 0x20;
            break;
        case 0x20:
            if (IS_VOICE_OVER()) {
                gTrainingMenu->talkStep++;
            } else if (IS_PRESSED(PAD_CROSS)) {
                gTrainingMenu->talkStep++;
                PLAY_SE(SE_OK);
            }
            break;
        case 0x21:
            gTrainingMenu->flags ^= MENU_SPEAKING;
            gTrainingMenu->talkStep = 0;
            TrainingMenu_SetVegeta(0);
            break;
        /* The same with his daughter. */
        case 0x29:
            gTrainingMenu->flags |= MENU_SPEAKING;
            gTrainingMenu->line = 13;
            gTrainingMenu->talkStep++;
            gTrainingMenu->speaker = SPEAKER_BRA;
            SAY();
            break;
        case 0x2A:
            if (IS_VOICE_OVER()) {
                gTrainingMenu->talkStep++;
            }
            if (IS_PRESSED(PAD_CROSS)) {
                gTrainingMenu->talkStep = 0x2B;
                PLAY_SE(SE_OK);
            }
            break;
        case 0x2B:
            gTrainingMenu->flags ^= MENU_SPEAKING;
            gTrainingMenu->talkStep = 0;
            break;
        /* The player goes back. */
        case 0x3D:
            gTrainingMenu->talkStep++;
            gTrainingMenu->speaker = SPEAKER_VEGETA;
            gTrainingMenu->line = 14;
            SAY();
            break;
        case 0x3E:
            if (IS_VOICE_OVER()) {
                gTrainingMenu->talkStep++;
            }
            break;
        case 0x3F:
            ScreenFade_Out(0, 0, 0);
            *isOn = 0;
            gTrainingMenu->talkStep = 0;
            break;
        /* The daughter comes. */
        case 0xA1:
            gTrainingMenu->talkStep++;
        case 0xA2:
            if (IS_AT_END(ANIM_GUIDE)) {
                gTrainingMenu->line = 2;
                gTrainingMenu->talkStep++;
                gTrainingMenu->speaker = SPEAKER_BRA;
                SAY();
                gTrainingMenu->flags |= MENU_SPEAKING;
            }
            break;
        case 0xA3:
            if (IS_VOICE_OVER() || IS_PRESSED(PAD_CROSS)) {
                gTrainingMenu->talkStep++;
                if (IS_PRESSED(PAD_CROSS)) {
                    PLAY_SE(SE_OK);
                }
            }
            break;
        case 0xA4:
            gTrainingMenu->line = gTrainingMenu->cursor * 2 + 4;
            gTrainingMenu->speaker = SPEAKER_BRA;
            SAY();
            gTrainingMenu->flags ^= MENU_SPEAKING;
            gTrainingMenu->talkStep = 0;
            break;
        /* Vegeta comes back. */
        case 0xB5:
            gTrainingMenu->talkStep++;
        case 0xB6:
            if (IS_AT_END(ANIM_GUIDE)) {
                gTrainingMenu->line = gTrainingMenu->cursor * 2 + 3;
                gTrainingMenu->talkStep++;
                gTrainingMenu->speaker = SPEAKER_VEGETA;
                SAY();
            }
            break;
        case 0xB7:
            gTrainingMenu->talkStep = 0;
            break;
        /* A lesson is chosen. */
        case 0x51:
            if (gTrainingMenu->flags & MENU_BRA) {
                gTrainingMenu->line = rand() % 3 + 0x2D;
                gTrainingMenu->speaker = SPEAKER_BRA;
                gTrainingMenu->flags |= MENU_SPEAKING;
            } else {
                gTrainingMenu->talk = gTrainingMenu->talks;
                for (i = 0; i < ENTRY * 2 && gTrainingMenu->talk != NULL; i++) {
                    do {
                        gTrainingMenu->talk++;
                    } while (gTrainingMenu->talk->line != 0);
                }
                if (gTrainingMenu->talk != NULL && ENTRY > 0) {
                    gTrainingMenu->talk++;
                }
                if (gTrainingMenu->talk->line == 0) {
                    gTrainingMenu->talkStep = 0x55;
                    break;
                }
                gTrainingMenu->flags |= MENU_SPEAKING;
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_buruma_in");
            }
            Movie_GotoLabel(ANIM(ANIM_LIST), "fr_menu_change_return");
            gTrainingMenu->talkStep = 0x56;
            break;
        case 0x52:
            if (gTrainingMenu->flags & MENU_BRA) {
                gTrainingMenu->talkStep = 0x55;
                break;
            }
            if (gTrainingMenu->talk != NULL) {
                gTrainingMenu->talk++;
                gTrainingMenu->talkStep++;
            } else {
                gTrainingMenu->talkStep = 0x55;
                break;
            }
        case 0x53:
            if (gTrainingMenu->flags & MENU_BRA) {
                SAY();
                gTrainingMenu->talkStep++;
                break;
            }
            if (gTrainingMenu->talk != NULL) {
                if (gTrainingMenu->talk->line != 0) {
                    gTrainingMenu->line = gTrainingMenu->talk->line;
                    if (!gTrainingMenu->talk->isBulma) {
                        if (!gTrainingMenu->talk->isVegeta2) {
                            gTrainingMenu->speaker = SPEAKER_VEGETA;
                        } else {
                            gTrainingMenu->speaker = SPEAKER_VEGETA_2;
                        }
                    } else {
                        gTrainingMenu->speaker = SPEAKER_BULMA;
                    }
                    TrainingMenu_SetVegeta(gTrainingMenu->speaker == SPEAKER_BULMA ? 0 : gTrainingMenu->speaker);
                    SAY();
                    gTrainingMenu->talkStep++;
                        } else {
                    gTrainingMenu->talkStep = 0x55;
                }
            } else {
                gTrainingMenu->talkStep = 0x55;
            }
            break;
        case 0x54:
            if (IS_VOICE_OVER() || IS_PRESSED(PAD_CROSS)) {
                ScreenVoice_Stop();
                gTrainingMenu->talkStep = 0x52;
                if (IS_PRESSED(PAD_CROSS)) {
                    PLAY_SE(SE_OK);
                }
            }
            break;
        case 0x55:
            gTrainingMenu->flags |= MENU_CHOSEN;
            gTrainingMenu->flags |= MENU_LEAVE;
            gTrainingMenu->time = 15;
            gGameWork->unk1C = TRAINING_KIND_LESSON;
            gTrainingMenu->talkStep = 0;
            break;
        case 0x56:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->talkStep = 0x53;
            }
            break;
        /* Back from a lesson that is won. */
        case 0x65:
            if (gTrainingMenu->flags & MENU_BRA) {
                gTrainingMenu->talkStep = 0x69;
                break;
            }
            gTrainingMenu->talk = gTrainingMenu->talks;
            for (i = 0; i < TRAINING->lesson * 2 + 1 && gTrainingMenu->talk != NULL; i++) {
                do {
                    gTrainingMenu->talk++;
                } while (gTrainingMenu->talk->line != 0);
            }
            if (gTrainingMenu->talk != NULL) {
                gTrainingMenu->talk++;
            }
            if (gTrainingMenu->talk->line == 0) {
                gTrainingMenu->talkStep = 0x6A;
                break;
            }
            gTrainingMenu->flags |= MENU_SPEAKING;
            Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_buruma_in");
            gTrainingMenu->talkStep = 0x6B;
            Movie_GotoLabel(ANIM(ANIM_LIST), "fr_menu_change_return");
            break;
        case 0x66:
            if (gTrainingMenu->talk != NULL) {
                gTrainingMenu->talk++;
                gTrainingMenu->talkStep++;
            } else {
                gTrainingMenu->talkStep = 0x69;
                break;
            }
        case 0x67:
            if (gTrainingMenu->talk != NULL) {
                if (gTrainingMenu->talk->line != 0) {
                    gTrainingMenu->line = gTrainingMenu->talk->line;
                    if (!gTrainingMenu->talk->isBulma) {
                        if (!gTrainingMenu->talk->isVegeta2) {
                            gTrainingMenu->speaker = SPEAKER_VEGETA;
                        } else {
                            gTrainingMenu->speaker = SPEAKER_VEGETA_2;
                        }
                    } else {
                        gTrainingMenu->speaker = SPEAKER_BULMA;
                    }
                    TrainingMenu_SetVegeta(gTrainingMenu->speaker == SPEAKER_BULMA ? 0 : gTrainingMenu->speaker);
                    SAY();
                    gTrainingMenu->talkStep++;
                        } else {
                    gTrainingMenu->talkStep = 0x69;
                }
            } else {
                gTrainingMenu->talkStep = 0x69;
            }
            break;
        case 0x68:
            if (IS_VOICE_OVER() || IS_PRESSED(PAD_CROSS)) {
                ScreenVoice_Stop();
                gTrainingMenu->talkStep = 0x66;
                if (IS_PRESSED(PAD_CROSS)) {
                    PLAY_SE(SE_OK);
                }
            }
            break;
        case 0x69:
            if (!(gTrainingMenu->flags & MENU_BRA)) {
                if (!(gTrainingMenu->flags & MENU_ALL_DONE)) {
                    Movie_GotoLabel(ANIM(ANIM_LIST), "fr_menu_change");
                }
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_buruma_out");
            }
            gTrainingMenu->talkStep++;
            break;
        case 0x6A:
            if (gTrainingMenu->flags & MENU_ALL_DONE) {
                gTrainingMenu->talkStep = 0x8D;
            } else {
                gTrainingMenu->talkStep = 0;
                gTrainingMenu->flags &= ~MENU_SPEAKING;
            }
            break;
        case 0x6B:
            if (IS_AT_END(ANIM_LIST)) {
                gTrainingMenu->talkStep = 0x67;
            }
            break;
        /* The item for all lessons. */
        case 0x8D:
            gTrainingMenu->line = 0x2C;
            gTrainingMenu->talkStep++;
            gTrainingMenu->speaker = SPEAKER_VEGETA;
            SAY();
            break;
        case 0x8E:
            if (IS_VOICE_OVER() || IS_PRESSED(PAD_CROSS)) {
                ScreenVoice_Stop();
                gTrainingMenu->talkStep++;
                Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_Vegeta_out");
                if (IS_PRESSED(PAD_CROSS)) {
                    PLAY_SE(SE_OK);
                }
            }
            break;
        case 0x8F:
            Movie_GotoLabel(ANIM(ANIM_MENU), "fr_item_get");
            gTrainingMenu->talkStep++;
            Sound_Play(2, 8, 0x40, 0x40, 1);
            break;
        case 0x91:
            if (IS_PRESSED(PAD_CROSS)) {
                gTrainingMenu->talkStep++;
                Movie_GotoLabel(ANIM(ANIM_MENU), "fr_item_get_out");
                PLAY_SE(SE_OK);
            }
            break;
        case 0x90:
        case 0x92:
            if (IS_AT_END(ANIM_MENU)) {
                gTrainingMenu->talkStep++;
            }
            break;
        case 0x93:
            Movie_GotoLabel(ANIM(ANIM_LIST), "fr_menu_change");
            Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_Vegeta_in");
            gTrainingMenu->flags &= ~MENU_SPEAKING;
            SaveData_AddItem(TRAINING_ITEM, 1, 1);
            gTrainingMenu->talkStep = 0;
            gTrainingMenu->flags &= ~MENU_ALL_DONE;
            break;
    }
}

#define RESET_IDLE()         \
    gTrainingMenu->idle = 0; \
    gTrainingMenu->flags &= ~MENU_NOT_IDLE

void TrainingMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(ANIM(ANIM_MENU))) {
        return;
    }
    switch (gTrainingMenu->mode) {
        case MODE_TOP:
            if (gPad[0].repeat & PAD_UP) {
                RESET_IDLE();
                gTrainingMenu->cursor--;
                if (gTrainingMenu->cursor < 0) {
                    gTrainingMenu->cursor = 1;
                }
                TrainingMenu_SayEntry();
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].repeat & PAD_DOWN) {
                RESET_IDLE();
                gTrainingMenu->cursor++;
                if (gTrainingMenu->cursor >= 2) {
                    gTrainingMenu->cursor = 0;
                }
                TrainingMenu_SayEntry();
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].pressed & PAD_SQUARE) {
                RESET_IDLE();
                if (gTrainingMenu->flags & MENU_BRA) {
                    gTrainingMenu->talkStep = 0x29;
                } else {
                    gTrainingMenu->talkStep = 0x15;
                }
                PLAY_SE(SE_OK);
            } else if ((gPad[0].pressed & PAD_CIRCLE) && TRAINING_HAS_ITEM) {
                RESET_IDLE();
                if (gTrainingMenu->flags & MENU_BRA) {
                    Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_chara_in");
                    gTrainingMenu->flags ^= MENU_BRA;
                    gTrainingMenu->talkStep = 0xB5;
                } else {
                    Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_chara_out");
                    gTrainingMenu->flags |= MENU_BRA;
                    gTrainingMenu->talkStep = 0xA1;
                }
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_CROSS) {
                RESET_IDLE();
                switch (gTrainingMenu->cursor) {
                    case 0:
                        Movie_GotoLabel(ANIM(ANIM_MENU), "fr_menu_change");
                        Movie_SetRate(ANIM(ANIM_LIST), 60);
                        Movie_GotoLabel(ANIM(ANIM_LIST), "fr_menu_change");
                        ScreenLine_Close();
                        if (!(gTrainingMenu->flags & MENU_BRA)) {
                            Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_buruma_out");
                        }
                        gTrainingMenu->mode = MODE_LIST;
                        break;
                    case 1:
                        gTrainingMenu->flags |= MENU_CHOSEN;
                        gTrainingMenu->flags |= MENU_LEAVE;
                        gTrainingMenu->time = 15;
                        gGameWork->unk1C = TRAINING_KIND_FREE;
                        break;
                }
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                RESET_IDLE();
                if (gTrainingMenu->flags & MENU_BRA) {
                    ScreenFade_Out(0, 0, 0);
                    *isOn = 0;
                } else {
                    gTrainingMenu->talkStep = 0x3D;
                }
                PLAY_SE(SE_BACK);
            } else {
                if (!(gTrainingMenu->flags & MENU_NOT_IDLE)) {
                    gTrainingMenu->idle++;
                    if (gTrainingMenu->idle == IDLE_MAX) {
                        if (gTrainingMenu->flags & MENU_BRA) {
                            gTrainingMenu->line = 0x31;
                            gTrainingMenu->speaker = SPEAKER_BRA;
                        } else {
                            gTrainingMenu->line = 0x30;
                            gTrainingMenu->speaker = SPEAKER_VEGETA;
                        }
                        SAY();
                        gTrainingMenu->idle = 0;
                        gTrainingMenu->flags |= MENU_NOT_IDLE;
                    }
                }
            }
            break;
        case MODE_LIST:
            if (gPad[0].repeat & PAD_LEFT) {
                RESET_IDLE();
                gTrainingMenu->listStep = 1;
            } else if (gPad[0].repeat & PAD_RIGHT) {
                RESET_IDLE();
                gTrainingMenu->listStep = 0x15;
            } else if (gPad[0].repeat & PAD_UP) {
                gTrainingMenu->row--;
                if (gTrainingMenu->row < 0) {
                    gTrainingMenu->row = 0;
                    gTrainingMenu->top--;
                    if (gTrainingMenu->top < 0) {
                        gTrainingMenu->top = 0;
                    } else {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].repeat & PAD_DOWN) {
                gTrainingMenu->row++;
                if (gTrainingMenu->row >= LIST.num) {
                    gTrainingMenu->row = LIST.num - 1;
                } else if (gTrainingMenu->row >= ROWS) {
                    gTrainingMenu->row = ROWS - 1;
                    gTrainingMenu->top++;
                    if (gTrainingMenu->top + ROWS > LIST.num) {
                        gTrainingMenu->top = LIST.num - ROWS;
                    } else {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    PLAY_SE(SE_MOVE);
                }
            } else if ((gPad[0].pressed & PAD_CROSS) && Movie_TakesPad(ANIM(ANIM_LIST))) {
                TRAINING->lesson = ENTRY;
                TRAINING->step = 0;
                if (LIST.kind == LIST_EXPLAIN) {
                    gTrainingMenu->pageIdx = 0;
                    gTrainingMenu->shot = EXPLAIN_SHOT(0);
                    gTrainingMenu->shotAlpha = 0.0f;
                    gTrainingMenu->listStep = 0x29;
                } else {
                    gTrainingMenu->talkStep = 0x51;
                }
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                Movie_GotoLabel(ANIM(ANIM_MENU), "fr_menu_change_return");
                Movie_GotoLabel(ANIM(ANIM_LIST), "fr_menu_change_return");
                ScreenLine_Open();
                if (!(gTrainingMenu->flags & MENU_BRA)) {
                    Movie_GotoLabel(ANIM(ANIM_GUIDE), "fr_buruma_in");
                }
                gTrainingMenu->mode = MODE_TOP;
                PLAY_SE(SE_BACK);
            } else {
                if (!(gTrainingMenu->flags & MENU_NOT_IDLE)) {
                    gTrainingMenu->idle++;
                    if (gTrainingMenu->idle == IDLE_MAX) {
                        if (gTrainingMenu->flags & MENU_BRA) {
                            gTrainingMenu->line = 0x31;
                            gTrainingMenu->speaker = SPEAKER_BRA;
                        } else {
                            gTrainingMenu->line = 0x30;
                            gTrainingMenu->speaker = SPEAKER_VEGETA;
                        }
                        SAY();
                        gTrainingMenu->idle = 0;
                        gTrainingMenu->flags |= MENU_NOT_IDLE;
                    }
                }
            }
            break;
    }
}

/* Returns 0 if the player goes back; gGameWork->unk1C says what comes next. */
s32 TrainingMenu_Run(s32 part) {
    s32 isOn = 1;

    TrainingMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        TrainingMenu_LoadShot();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        TrainingMenu_Step();
        TrainingMenu_Talk(&isOn);
        TrainingMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gTrainingMenu->isGreeted && Movie_TakesPad(ANIM(ANIM_MENU))) {
            gTrainingMenu->isGreeted = 1;
            gTrainingMenu->line = 0;
            gTrainingMenu->speaker = SPEAKER_VEGETA;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (!isOn || gGameWork->unk1C == TRAINING_KIND_FREE) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            if (gTrainingMenu->shotStep == SHOT_IDLE) {
                if (gTrainingMenu->flags & MENU_CHOSEN) {
                    TRAINING->kind = gTrainingMenu->listIdx;
                    TRAINING->guide = gTrainingMenu->cursor;
                }
                break;
            }
        } else if (gTrainingMenu->flags & MENU_LEAVE) {
            if (gTrainingMenu->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else if (gTrainingMenu->listStep == 0 && gTrainingMenu->talkStep == 0) {
            TrainingMenu_Control(&isOn);
        }
    }
    TrainingMenu_Term();
    VifList_Reset();
    return isOn;
}
