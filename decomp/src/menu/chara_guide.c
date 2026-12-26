#include "common.h"
#include "menu/guide.h"

/*
 * The guide to the characters: a list of those that the player knows, and for each a text that scrolls, a picture, a
 * voice and the model itself.
 */

#define CHARAS 130
#define LINES 4      /* of the list on the screen */
#define TEXT_LINES 7 /* of a text on the screen */
#define TEXTURES 16
#define NEWS 0x5EE /* the first of the files with the pictures */
#define VOICES 40
#define FADE_STEP 0.075f

typedef struct GuideChara {
    struct GuideChara *prev;
    s32 id;
    struct GuideChara *next;
} GuideChara; /* 0xC */

typedef struct {
    u32 *file;
    u32 *archive;
    void *packed; /* the picture's file */
    void *face;   /* the same, unpacked */
    u32 *guideTexts; /* 0x10 */
    u32 *voiceTexts;
    s32 idNum;
    s32 *ids;   /* the characters in the order of the list, or -1 */
    u32 *names; /* 0x20 */
    u32 *forms;
    u32 *texts;
    Movie movie;              /* 0x2C */
    ScreenTex *tex[TEXTURES]; /* 0x54 */
    MoviePic *picture[28];    /* 0x94 */
    ScreenTex *fadeTex;       /* 0x104 */
    s32 flags;                /* 0x108 */
    s32 line;                 /* what the guide says */
    s32 cursor;               /* 0x110: 0 to 3 */
    GuideChara *top;          /* the first one on the screen */
    GuideChara chara[CHARAS]; /* 0x118 */
    s32 num;                  /* 0x730 */
    s32 time;
    s32 isGreeted;
    s32 eye;
    s32 mouth; /* 0x740 */
    s32 state;
    s32 lastId;
    s32 loadState;
    f32 faceAlpha; /* 0x750 */
    s32 textLine;
    s32 scroll; /* follows textLine */
    s32 lineHeight;
    s32 textLines; /* 0x760 */
    s32 voiceState;
    s32 voice;
    f32 fade;
    s32 wait; /* 0x770: until the cursor moves again */
} CharaGuide; /* 0x774 */

/* CharaGuide.flags */
#define GUIDE_LEAVE 2
#define GUIDE_TURNS 4     /* the pages of a text turn, or the text is shown */
#define GUIDE_NEW_TEXT 8  /* shows the chosen character, else the last one */
#define GUIDE_LOAD 0x10   /* another picture */
#define GUIDE_FACE 0x20   /* the picture is there */
#define GUIDE_MODEL 0x40  /* shows the model */

/* CharaGuide.state */
#define GUIDE_LIST 0
#define GUIDE_TEXT 1
#define GUIDE_END 2

/* CharaGuide.loadState */
#define LOAD_START 1
#define LOAD_WAIT 2
#define LOAD_UNPACK 3
#define LOAD_READY 4
#define LOAD_CANCEL 5
#define LOAD_AGAIN 6

/* CharaGuide.voiceState */
#define VOICE_CHOOSE 1
#define VOICE_PLAY 10

CharaGuide *gCharaGuide = NULL;

void ModelTest_Init(void);
void ModelTest_Exit(void);
void ModelTest_Update(void);
s32 ModelTest_Show(s32 idx);

static inline SaveSkill *Save_GetChara(struct SaveData *save, s32 id) {
    s32 n;

    if (id < 98) {
        n = id * 4 + 0x25E8;
    } else {
        n = id * 4 + 0x25E4;
    }
    return (SaveSkill *)((u32)save + n);
}

static inline s32 SaveChara_GetNum(struct SaveData *save, s32 id) {
    s32 n;

    if (id >= 98) {
        n = id * 4 + 0x25E4;
    } else {
        n = id * 4 + 0x25E8;
    }
    return ((SaveSkill *)((u32)save + n))->unk2;
}

static inline GuideChara *CharaGuide_GetChosen(void) {
    GuideChara *chara = gCharaGuide->top;
    s32 i;

    for (i = 0; i < gCharaGuide->cursor; i++) {
        chara = chara->next;
    }
    return chara;
}

/* The speaker of the chosen language. */
static inline s32 CharaGuide_GetVoiceText(s32 id) {
    return (gSaveData->flags & 1) ? id + 0x10C : id + 0x83;
}

#define SAY() ScreenVoice_Play(gCharaGuide->voiceTexts, GUIDE_VOICE, GUIDE_VOICE_2, 0, gCharaGuide->line)

/* Draws a text of which `lines` lines are seen, moved up by `scroll`. */
void CharaGuide_DrawText(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, s32 scroll,
                         s32 lines) {
    s32 pos[2];
    s32 space[2] = { 0, 2 };
    s32 clip[4];
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &pos[0], &pos[1]);
    alpha = Movie_GetClipAlpha(movie, ref);
    pos[0] += dx;
    pos[1] += dy;
    clip[0] = pos[0] - space[0];
    clip[1] = pos[1] - space[1];
    clip[2] = 512;
    clip[3] = Text_GetLineHeight() * lines + space[1] * (lines - 1) + pos[1];
    clip[1] += 2;
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetSpace(space[0], space[1]);
    Text_SetClip(clip[0], clip[1], clip[2], clip[3]);
    Text_SetColorRgba(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020);
    Text_PrintAt(pos[0], pos[1] - scroll, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

/* Links the characters that the player knows. */
void CharaGuide_BuildList(void) {
    GuideChara *last = NULL;
    s32 i;

    gCharaGuide->num = 0;
    gCharaGuide->top = NULL;
    memset(gCharaGuide->chara, 0, sizeof(gCharaGuide->chara));
    for (i = 0; i < CHARAS; i++) {
        s32 id = gCharaGuide->ids[i];

        if (id < 0) {
            continue;
        }
        if (SaveChara_GetNum(gSaveData, id) <= 0) {
            continue;
        }
        if (i >= gCharaGuide->idNum) {
            break;
        }
        if (gCharaGuide->top == NULL) {
            gCharaGuide->top = &gCharaGuide->chara[i];
        }
        gCharaGuide->chara[i].prev = last;
        gCharaGuide->chara[i].id = id;
        gCharaGuide->num++;
        if (last != NULL) {
            last->next = &gCharaGuide->chara[i];
        }
        last = &gCharaGuide->chara[i];
    }
    gCharaGuide->cursor = 0;
}

#define PART(n) ARCHIVE_PART(gCharaGuide->archive, n)
#define TEX(i, clut) TEX_PICTURE(gCharaGuide->tex[i], clut)

void CharaGuide_Init(s32 part) {
    Movie *movie;
    u32 *table;
    s32 i;

    gCharaGuide = Mem_Alloc(sizeof(CharaGuide));
    memset(gCharaGuide, 0, sizeof(CharaGuide));
    gCharaGuide->file = ARCHIVE_PART(gGuideFile, part);
    gCharaGuide->archive = func_002B24C8(gCharaGuide->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 18, 19, 20, 21, 24 };
        u32 *tex = PART(parts[i]);

        TexFile_Fix(&gCharaGuide->tex[i], tex, tex);
    }
    gCharaGuide->picture[0] = TEX(10, 0);
    gCharaGuide->picture[1] = TEX(13, 0);
    gCharaGuide->picture[2] = TEX(13, 0);
    gCharaGuide->picture[3] = TEX(13, 0);
    gCharaGuide->picture[4] = TEX(14, 0);
    gCharaGuide->picture[5] = TEX(14, 1);
    gCharaGuide->picture[6] = TEX(5, 0);
    gCharaGuide->picture[7] = TEX(12, 0);
    gCharaGuide->picture[8] = TEX(15, 0);
    gCharaGuide->picture[9] = TEX(4, 0);
    gCharaGuide->picture[10] = TEX(4, 1);
    gCharaGuide->picture[13] = TEX(0, 0);
    gCharaGuide->picture[14] = TEX(3, 0);
    gCharaGuide->picture[15] = TEX(8, 1);
    gCharaGuide->picture[16] = TEX(8, 0);
    gCharaGuide->picture[17] = TEX(6, 0);
    gCharaGuide->picture[18] = TEX(2, 0);
    gCharaGuide->picture[19] = TEX(1, 0);
    gCharaGuide->picture[25] = TEX(9, 0);
    gCharaGuide->picture[26] = TEX(7, 1);
    gCharaGuide->picture[27] = TEX(7, 0);
    {
        u32 *tex = PART(25);

        TexFile_Fix(&gCharaGuide->fadeTex, tex, tex);
    }
    movie = &gCharaGuide->movie;
    Movie_Open(movie, (u8 *)PART(1), gCharaGuide->picture);
    Movie_SetRate(movie, 60);
    gCharaGuide->voiceTexts = PART(23);
    gCharaGuide->guideTexts = PART(22);
    gCharaGuide->names = PART(15);
    gCharaGuide->forms = PART(16);
    gCharaGuide->texts = PART(17);
    table = PART(14);
    gCharaGuide->idNum = *table++;
    gCharaGuide->ids = (s32 *)table;
    gCharaGuide->packed = Mem_Alloc(0xB000);
    gCharaGuide->face = Mem_Alloc(0x10560);
    gCharaGuide->line = 4;
    gCharaGuide->lineHeight = Text_GetLineHeight() + 2;
    CharaGuide_BuildList();
    ModelTest_Init();
    gCharaGuide->loadState = LOAD_READY;
}

/* Loads the picture of the chosen character. */
void CharaGuide_StepLoad(void) {
    switch (gCharaGuide->loadState) {
        case LOAD_CANCEL:
            gCharaGuide->loadState = LOAD_AGAIN;
            break;
        case LOAD_AGAIN:
            if (gCharaGuide->flags & GUIDE_LOAD) {
                gCharaGuide->flags ^= GUIDE_LOAD;
            }
            gCharaGuide->loadState = LOAD_START;
            break;
        case LOAD_START: {
            GuideChara *chara = CharaGuide_GetChosen();

            File_QueueAdd(NEWS + chara->id, gCharaGuide->packed, 1);
            File_QueueStep(1);
            gCharaGuide->loadState = LOAD_WAIT;
            break;
        }
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gCharaGuide->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK: {
            ScreenTex *tex;

            func_002B24C8(gCharaGuide->packed, gCharaGuide->face, 0);
            tex = gCharaGuide->face;
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            gCharaGuide->picture[20] = TEX_PICTURE(tex, 0);
            gCharaGuide->flags |= GUIDE_FACE;
            gCharaGuide->loadState = LOAD_READY;
            break;
        }
        case LOAD_READY:
            if (gCharaGuide->flags & GUIDE_LOAD) {
                gCharaGuide->loadState = LOAD_AGAIN;
            }
            break;
    }
}

void CharaGuide_RequestFace(void) {
    if (gCharaGuide->flags & GUIDE_FACE) {
        gCharaGuide->flags ^= GUIDE_FACE;
    } else {
        gCharaGuide->loadState = LOAD_CANCEL;
    }
    gCharaGuide->flags |= GUIDE_LOAD;
}

void CharaGuide_Term(void) {
    s32 i;

    ModelTest_Exit();
    for (i = 0; i < 1; i++) {
        Movie_Close(&gCharaGuide->movie);
    }
    Mem_Free(gCharaGuide->packed);
    Mem_Free(gCharaGuide->face);
    Mem_Free(gCharaGuide->archive);
    Mem_Free(gCharaGuide);
}

#define COUNT_TEXT_LINES(chosen)                                                           \
    gCharaGuide->textLines = Text_CountLines(ARCHIVE_PART(gCharaGuide->texts, (chosen)->id + 1)); \
    gCharaGuide->textLine = 0;                                                             \
    gCharaGuide->scroll = 0

void CharaGuide_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char name[0x20];
    Movie *movie;
    GuideChara *chosen = gCharaGuide->top;
    GuideChara *chara;
    s32 i;

    for (i = 0; i < gCharaGuide->cursor; i++) {
        chosen = chosen->next;
    }
    Picture_Draw((PictureTex *)gCharaGuide->tex[11], 0, 0x80);
    movie = &gCharaGuide->movie;
    Movie_FindClip(movie, "mcGuideEye", &ref);
    ScreenEye_Update(movie, &ref, &gCharaGuide->eye, 1);
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gCharaGuide->mouth, 3);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gCharaGuide->guideTexts, gCharaGuide->line, 1);
    Movie_FindClip(movie, "mc_csr_on", &ref);
    for (i = 0; i < LINES; i++) {
        if (i == gCharaGuide->cursor) {
            Movie_SetClipPos(movie, &ref, 0, i * 58);
            break;
        }
    }
    chara = gCharaGuide->top;
    Movie_FindClip(movie, "mc_yazirusi_t_z", &ref);
    if (gCharaGuide->textLine <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    Movie_FindClip(movie, "mc_yazirusi_t", &ref);
    if (gCharaGuide->top->prev != NULL) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    rect.left = 32;
    rect.top = 0;
    rect.right = 64;
    rect.bottom = 32;
    for (i = 0; i < LINES; i++) {
        if (chara != NULL) {
            chara = chara->next;
        }
    }
    Movie_FindClip(movie, "mc_yazirusi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (chara != NULL) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    Movie_FindClip(movie, "mc_yazirusi_l_z", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gCharaGuide->textLine >= gCharaGuide->textLines - TEXT_LINES) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    rect.left = 0;
    rect.top = 32;
    rect.right = 32;
    rect.bottom = 64;
    {
        GuideChara *cur = gCharaGuide->top;

        Movie_FindClip(movie, "mc_button_icon", &ref);
        rect.top = 0;
        if (gCharaGuide->cursor == 0) {
            if (cur->prev == NULL) {
                rect.top += 32;
            }
        }
        for (i = 0; i < gCharaGuide->cursor; i++) {
            if (cur != NULL) {
                cur = cur->next;
            }
        }
        if (cur != NULL && cur->next == NULL) {
            rect.top = 64;
        }
    }
    rect.left = 0;
    rect.right = 512;
    rect.bottom = rect.top + 32;
    Movie_SetClipRect(movie, &ref, &rect);
    chara = gCharaGuide->top;
    for (i = 0; i < LINES; i++) {
        sprintf(name, "mc_memory_name_%d", i);
        Movie_FindClip(movie, name, &ref);
        if (Movie_GetClipAlpha(movie, &ref) < 0.01f) {
            if (gCharaGuide->state == GUIDE_TEXT) {
                gCharaGuide->flags |= GUIDE_TURNS;
                COUNT_TEXT_LINES(CharaGuide_GetChosen());
            } else {
                gCharaGuide->flags &= ~GUIDE_TURNS;
            }
            gCharaGuide->flags |= GUIDE_NEW_TEXT;
        }
        if (gCharaGuide->flags & GUIDE_TURNS) {
            if (gCharaGuide->flags & GUIDE_NEW_TEXT) {
                ScreenText_DrawFit225(movie, &ref, 0, 0, gCharaGuide->names, chosen->id, 0);
            } else {
                ScreenText_DrawFit225(movie, &ref, 0, 0, gCharaGuide->names, gCharaGuide->lastId, 0);
            }
        } else if (i == gCharaGuide->cursor) {
            ScreenText_DrawFitColor(movie, &ref, 8, 2, gCharaGuide->names, chara->id + 1, 0, 0x100, 0x212FA1FF,
                                    0xFFFFFF00);
        } else {
            ScreenText_DrawFitColor(movie, &ref, 8, 2, gCharaGuide->names, chara->id + 1, 0, 0x100, 0x212FA1FF,
                                    0xFFFFFF00);
        }
        sprintf(name, "mc_memory_form_%d", i);
        Movie_FindClip(movie, name, &ref);
        if (gCharaGuide->flags & GUIDE_TURNS) {
            if (gCharaGuide->flags & GUIDE_NEW_TEXT) {
                ScreenText_DrawFit212(movie, &ref, 0, 0, gCharaGuide->forms, chosen->id, 0);
            } else {
                ScreenText_DrawFit212(movie, &ref, 0, 0, gCharaGuide->forms, gCharaGuide->lastId, 0);
            }
        } else {
            ScreenText_DrawFitColor(movie, &ref, 8, 4, gCharaGuide->forms, chara->id + 1, 0, 0xF6, 0xFFFFFFFF, 0x60FF);
        }
        if (gCharaGuide->flags & GUIDE_TURNS) {
            break;
        }
        chara = chara->next;
    }
    Movie_FindClip(movie, "mc_cv_dummy", &ref);
    if (gCharaGuide->flags & GUIDE_NEW_TEXT) {
        ScreenText_Draw(movie, &ref, 0, 8, gCharaGuide->texts,
                        CharaGuide_GetVoiceText(chosen->id), 0);
    } else {
        ScreenText_Draw(movie, &ref, 0, 8, gCharaGuide->texts,
                        CharaGuide_GetVoiceText(gCharaGuide->lastId), 0);
    }
    Movie_FindClip(movie, "mc_main_dummy", &ref);
    if (gCharaGuide->flags & GUIDE_NEW_TEXT) {
        CharaGuide_DrawText(movie, &ref, 0, 5, gCharaGuide->texts, chosen->id + 1, 0, gCharaGuide->scroll,
                            TEXT_LINES);
    } else {
        CharaGuide_DrawText(movie, &ref, 0, 5, gCharaGuide->texts, gCharaGuide->lastId + 1, 0, gCharaGuide->scroll,
                            TEXT_LINES);
    }
    if (gCharaGuide->flags & GUIDE_FACE) {
        gCharaGuide->faceAlpha += FADE_STEP;
        if (gCharaGuide->faceAlpha >= 1.0f) {
            gCharaGuide->faceAlpha = 1.0f;
        }
    } else {
        gCharaGuide->faceAlpha = 0.0f;
    }
    Movie_FindClip(movie, "mc_chara_face", &ref);
    Movie_SetClipAlpha(movie, &ref, gCharaGuide->faceAlpha);
    {
        u32 y;
        f32 size;
        GuideChara *cur = gCharaGuide->top;
        s32 num = gCharaGuide->num;
        s32 above = 0;

        while (cur->prev != NULL) {
            cur = cur->prev;
        }
        for (; cur != NULL; cur = cur->next, above++) {
            if (cur == gCharaGuide->top) {
                break;
            }
        }
        size = 4.0f / (f32)num * 7.5f;
        y = (f32)above * 240.0f / (f32)num;
        Movie_FindClip(movie, "mc_information_ber", &ref);
        Movie_SetClipScale(movie, &ref, 1.0f, size);
        Movie_SetClipPos(movie, &ref, 0, y);
    }
    Movie_Draw(&gCharaGuide->movie);
}

/* Nothing calls it. */
void CharaGuide_Say(void) {
    SAY();
}

static inline s32 CharaGuide_GetVoiceFile(s32 id, s32 voice) {
    s32 file = id * 100;

    if (gSaveData->flags & 1) {
        return file + voice + 0x74F3;
    }
    return file + voice + 0x3E43;
}

/* Plays a random voice of the chosen character. */
void CharaGuide_StepVoice(void) {
    GuideChara *chara = gCharaGuide->top;
    s32 file;
    s32 i;

    if (gCharaGuide->voiceState == 0) {
        return;
    }
    for (i = 0; i < gCharaGuide->cursor; i++) {
        if (chara != NULL) {
            chara = chara->next;
        }
    }
    if (chara == NULL) {
        return;
    }
    switch (gCharaGuide->voiceState) {
        case VOICE_CHOOSE:
            gCharaGuide->voice = rand() % VOICES;
            file = CharaGuide_GetVoiceFile(chara->id, gCharaGuide->voice);
            if (gPad[0].pressed & (PAD_L1 | PAD_R1 | PAD_TRIANGLE)) {
                gCharaGuide->voiceState = 0;
            } else if (File_GetSize(file) > FILE_SECTOR) {
                gCharaGuide->voiceState = VOICE_PLAY;
            }
            break;
        case VOICE_PLAY:
            AdxSe_Play(0, chara->id, gCharaGuide->voice, 0, 0);
            gCharaGuide->voiceState = 0;
            break;
    }
}

void CharaGuide_Step(void) {
    s32 i;

    if (gCharaGuide->textLine * gCharaGuide->lineHeight < gCharaGuide->scroll) {
        gCharaGuide->scroll -= (s32)((f32)gCharaGuide->lineHeight * 0.2f);
        if (gCharaGuide->scroll < gCharaGuide->textLine * gCharaGuide->lineHeight) {
            gCharaGuide->scroll = gCharaGuide->textLine * gCharaGuide->lineHeight;
        }
    } else if (gCharaGuide->scroll < gCharaGuide->textLine * gCharaGuide->lineHeight) {
        gCharaGuide->scroll += (s32)((f32)gCharaGuide->lineHeight * 0.2f);
        if (gCharaGuide->textLine * gCharaGuide->lineHeight < gCharaGuide->scroll) {
            gCharaGuide->scroll = gCharaGuide->textLine * gCharaGuide->lineHeight;
        }
    }
    if (gCharaGuide->flags & GUIDE_MODEL) {
        gCharaGuide->fade += FADE_STEP;
        if (gCharaGuide->fade > 1.0f) {
            gCharaGuide->fade = 1.0f;
        }
    } else {
        gCharaGuide->fade -= FADE_STEP;
        if (gCharaGuide->fade < 0.0f) {
            gCharaGuide->fade = 0.0f;
        }
    }
    if (Movie_GetFlags(&gCharaGuide->movie) & MOVIE_END) {
        SAY();
    }
    if (gCharaGuide->wait > 0) {
        gCharaGuide->wait--;
    }
    for (i = 0; i < 1; i++) {
        Movie_Step(&gCharaGuide->movie);
    }
}

#define TURN_PAGE(label)                                \
    Movie_GotoLabel(&gCharaGuide->movie, label);        \
    gCharaGuide->flags &= ~GUIDE_NEW_TEXT;              \
    CharaGuide_RequestFace();                           \
    Sound_Play(2, 0, 0x40, 0x40, 1)

/* Is there a character below the screen? */
#define CHECK_BELOW(isMore, chara, i)        \
    isMore = 1;                              \
    for (i = 0; i < LINES; i++) {            \
        if (chara->next == NULL) {           \
            isMore = 0;                      \
        } else {                             \
            chara = chara->next;             \
        }                                    \
    }

void CharaGuide_Control(s32 *isOn) {
    GuideChara *chosen = gCharaGuide->top;
    GuideChara *chara;
    s32 i;
    s32 j;

    for (i = 0; i < gCharaGuide->cursor; i++) {
        chosen = chosen->next;
    }
    if (!Movie_TakesPad(&gCharaGuide->movie)) {
        return;
    }
    if (gCharaGuide->flags & GUIDE_MODEL) {
        return;
    }
    switch (gCharaGuide->state) {
        case GUIDE_LIST:
            if (gPad[0].repeat & (PAD_UP | PAD_DOWN)) {
                if ((gPad[0].repeat & PAD_UP) && gCharaGuide->wait <= 0) {
                    if (--gCharaGuide->cursor < 0) {
                        gCharaGuide->cursor = 0;
                        chara = gCharaGuide->top;
                        if (chara->prev != NULL && chara != chara->prev) {
                            gCharaGuide->top = chara->prev;
                            PLAY_SE(SE_MOVE);
                        }
                    } else {
                        PLAY_SE(SE_MOVE);
                    }
                    gCharaGuide->wait = 6;
                } else if ((gPad[0].repeat & PAD_DOWN) && gCharaGuide->wait <= 0) {
                    chara = gCharaGuide->top;
                    if (++gCharaGuide->cursor >= LINES) {
                        s32 isMore;

                        gCharaGuide->cursor = LINES - 1;
                        CHECK_BELOW(isMore, chara, i);
                        if (isMore && gCharaGuide->top != gCharaGuide->top->next) {
                            gCharaGuide->top = gCharaGuide->top->next;
                            PLAY_SE(SE_MOVE);
                        }
                    } else {
                        PLAY_SE(SE_MOVE);
                    }
                    gCharaGuide->wait = 6;
                }
            } else if (gPad[0].repeat & (PAD_LEFT | PAD_RIGHT | PAD_L1 | PAD_R1)) {
                if (gPad[0].repeat & (PAD_LEFT | PAD_L1)) {
                    if (gCharaGuide->top->prev != NULL) {
                        for (i = 0; i < LINES; i++) {
                            if (gCharaGuide->top->prev != NULL) {
                                gCharaGuide->top = gCharaGuide->top->prev;
                            }
                        }
                        PLAY_SE(SE_MOVE);
                    } else if (gCharaGuide->cursor > 0) {
                        gCharaGuide->cursor = 0;
                        PLAY_SE(SE_MOVE);
                    }
                } else if (gPad[0].repeat & (PAD_RIGHT | PAD_R1)) {
                    s32 isMore;

                    chara = gCharaGuide->top;
                    CHECK_BELOW(isMore, chara, j);
                    if (isMore) {
                        for (i = 0; i < LINES; i++) {
                            chara = gCharaGuide->top;
                            CHECK_BELOW(isMore, chara, j);
                            if (isMore) {
                                gCharaGuide->top = gCharaGuide->top->next;
                            }
                        }
                        PLAY_SE(SE_MOVE);
                    } else if (gCharaGuide->cursor < LINES - 1) {
                        gCharaGuide->cursor = LINES - 1;
                        PLAY_SE(SE_MOVE);
                    }
                }
            } else if (gPad[0].pressed & PAD_L2) {
                if (gCharaGuide->top->prev != NULL || gCharaGuide->cursor != 0) {
                    while (gCharaGuide->top->prev != NULL) {
                        gCharaGuide->top = gCharaGuide->top->prev;
                    }
                    gCharaGuide->cursor = 0;
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].pressed & PAD_R2) {
                GuideChara *first = gCharaGuide->top;

                chara = gCharaGuide->top;
                i = 0;
                while (chara != NULL && i < LINES) {
                    chara = chara->next;
                    i++;
                }
                if (i < LINES) {
                    return;
                }
                while (gCharaGuide->top->next != NULL) {
                    gCharaGuide->top = gCharaGuide->top->next;
                }
                for (i = 0; i < LINES - 1; i++) {
                    if (gCharaGuide->top->prev != NULL) {
                        gCharaGuide->top = gCharaGuide->top->prev;
                    }
                }
                gCharaGuide->cursor = LINES - 1;
                if (first != gCharaGuide->top) {
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].pressed & PAD_CROSS) {
                if (Save_GetChara(gSaveData, chosen->id)->unk2 > 0) {
                    gCharaGuide->state = GUIDE_TEXT;
                    PLAY_SE(SE_OK);
                    Movie_GotoLabel(&gCharaGuide->movie, "fr_zukan");
                    CharaGuide_RequestFace();
                    COUNT_TEXT_LINES(CharaGuide_GetChosen());
                    ScreenVoice_Stop();
                } else {
                    PLAY_SE(SE_NO);
                }
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gCharaGuide->state = GUIDE_END;
                gCharaGuide->flags = GUIDE_LEAVE;
                *isOn = 0;
                PLAY_SE(SE_BACK);
            }
            break;
        case GUIDE_TEXT:
            if (gPad[0].repeat & (PAD_L1 | PAD_R1)) {
                gCharaGuide->lastId = chosen->id;
                if (gPad[0].repeat & PAD_L1) {
                    if (--gCharaGuide->cursor < 0) {
                        gCharaGuide->cursor = 0;
                        if (gCharaGuide->top->prev != NULL) {
                            gCharaGuide->top = gCharaGuide->top->prev;
                            TURN_PAGE("fr_page_down");
                        }
                    } else {
                        TURN_PAGE("fr_page_down");
                    }
                } else if (gPad[0].repeat & PAD_R1) {
                    chara = gCharaGuide->top;
                    if (++gCharaGuide->cursor >= LINES) {
                        s32 isMore;

                        gCharaGuide->cursor = LINES - 1;
                        CHECK_BELOW(isMore, chara, i);
                        if (isMore) {
                            gCharaGuide->top = gCharaGuide->top->next;
                            TURN_PAGE("fr_page_up");
                        }
                    } else {
                        TURN_PAGE("fr_page_up");
                    }
                }
            } else if (gPad[0].now & (PAD_UP | PAD_DOWN)) {
                if (gCharaGuide->textLines <= TEXT_LINES) {
                    return;
                }
                if (((f32)gCharaGuide->textLine - 0.5f) * (f32)gCharaGuide->lineHeight <= (f32)gCharaGuide->scroll &&
                    (f32)gCharaGuide->scroll <= ((f32)gCharaGuide->textLine + 0.5f) * (f32)gCharaGuide->lineHeight) {
                    if (gPad[0].now & PAD_UP) {
                        gCharaGuide->textLine--;
                        if (gCharaGuide->textLine < 0) {
                            gCharaGuide->textLine = 0;
                        } else {
                            PLAY_SE(SE_MOVE);
                        }
                    } else if (gPad[0].now & PAD_DOWN) {
                        gCharaGuide->textLine++;
                        if (gCharaGuide->textLine > gCharaGuide->textLines - TEXT_LINES) {
                            gCharaGuide->textLine = gCharaGuide->textLines - TEXT_LINES;
                        } else {
                            PLAY_SE(SE_MOVE);
                        }
                    }
                }
            } else if (gPad[0].pressed & PAD_SQUARE) {
                gCharaGuide->voiceState = VOICE_CHOOSE;
            } else if (gPad[0].pressed & PAD_CIRCLE) {
                gCharaGuide->flags |= GUIDE_MODEL;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gCharaGuide->state = GUIDE_LIST;
                PLAY_SE(SE_BACK);
                Movie_GotoLabel(&gCharaGuide->movie, "fr_back");
                AdxSe_Stop(0);
            }
            break;
    }
}

s32 CharaGuide_Run(s32 part) {
    s32 isOn = 1;
    GuideChara *chara;
    s32 i;

    CharaGuide_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        ModelTest_Update();
        CharaGuide_StepLoad();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        CharaGuide_Step();
        CharaGuide_Draw();
        if (gCharaGuide->voiceState != 0) {
            CharaGuide_StepVoice();
        }
        Text_Draw();
        Picture_Draw((PictureTex *)gCharaGuide->fadeTex, 0, (s32)(gCharaGuide->fade * 128.0f));
        if (gCharaGuide->flags & GUIDE_MODEL) {
            chara = gCharaGuide->top;
            for (i = 0; chara != NULL && i < gCharaGuide->cursor; i++) {
                chara = chara->next;
            }
            if (chara == NULL) {
                gCharaGuide->flags &= ~GUIDE_MODEL;
            } else if (ModelTest_Show(chara->id)) {
                gCharaGuide->flags &= ~GUIDE_MODEL;
            }
        }
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gCharaGuide->isGreeted && Movie_TakesPad(&gCharaGuide->movie)) {
            gCharaGuide->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver() && gCharaGuide->state == GUIDE_END) {
            if (gCharaGuide->loadState != LOAD_READY) {
                continue;
            }
            break;
        } else if (gCharaGuide->flags & GUIDE_LEAVE) {
            if (gCharaGuide->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            CharaGuide_Control(&isOn);
        }
    }
    CharaGuide_Term();
    VifList_Reset();
    return isOn;
}
