#include "common.h"
#include "game/demo.h"
#include "game/story.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* What the story's scripts show in a scene. */

#define ARCHIVE_PART(archive, idx) ((archive) + ((archive)[(idx) + 1] >> 2))

#define SLIDE_TIME 37 /* that a face or a window takes to come in */
#define SLIDE_TIME_F 37.0f

#define SPRITE_BLOCK 0x2A00
#define SPRITE_CLUT_BLOCK 0x2DC0

extern u8 gBattleFlagA8; /* the file queue is to be started anew */

void EftDemo_SetFile(u32 *file);
void ItemWish_Init(void *file, u32 *archive);
void ItemWish_Term(void);
void SceneCam_SetFixed(f32 *pos, f32 *angle);
s32 SceneModel_GetMotion(u16 idx, s32 *motion, f32 *time);
void SceneModel_SetDrawA8(u16 idx, f32 value);

#define QUEUE_FILE(var, file)                             \
    var = File_QueueAdd(file, NULL, gBattleFlagA8 != 0); \
    if (gBattleFlagA8) {                                  \
        gBattleFlagA8 = 0;                                \
    }

#define FIX_TEX(part) \
    tex = (part);      \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void Demo_Reset(void) {
    DemoStyle *style;

    memset(&gDemo, 0, sizeof(DemoWork));
    gDemo.lastPicture = -1;
    gDemo.lastSide = -1;
    style = &gDemo.usual;
    style->pos[0][0] = 0;
    style->pos[0][1] = 0;
    style->pos[1][0] = 0;
    style->pos[1][1] = 0;
    style->pos[2][0] = 0;
    style->pos[2][1] = 0;
    style->text.scaleX = 1.0f;
    style->text.scaleY = 1.0f;
    style->text.scale = 1.0f;
    style->text.color = 0x80FFFFFF;
    style->text.spaceX = 2;
    style->text.spaceY = 5;
    style->text.edge = TEXT_EDGE_ALL;
    style->text.align = TEXT_LEFT;
    style->text.mode = 0;
    style->text.edgeColor = 0x40000000;
    style->text.edgeX = 1;
    style->text.edgeY = 2;
    style->text.left = 0;
    style->text.top = 0;
    style->text.right = 511;
    style->text.bottom = 447;
    gDemo.style = *style;
}

void Demo_Init(void) {
    Demo_Reset();
}

/* Once the files are there. */
void Demo_FinishLoad(void) {
    DemoWork *demo = &gDemo;
    s32 i;
    TexFile *tex;

    for (i = 0; i < DEMO_PICTURES; i++) {
        if (demo->picture[i] != NULL) {
            FIX_TEX(Demo_GetPicture(i));
        }
    }
    if (demo->windowTex != NULL) {
        FIX_TEX(Demo_GetWindowTex());
    }
    if (demo->spriteTex != NULL) {
        FIX_TEX(Demo_GetSpriteTex());
    }
    if (demo->effects != NULL) {
        EftDemo_SetFile(Demo_GetEffects());
    }
    if (demo->wish != NULL) {
        demo->wishWork = Mem_Alloc(0x62800);
        ItemWish_Init(demo->wish, demo->wishWork);
    }
}

void Demo_Free(void) {
    DemoWork *demo = &gDemo;
    s32 i;

    if (demo->texts != NULL) {
        Mem_Free(demo->texts);
    }
    for (i = 0; i < DEMO_PICTURES; i++) {
        if (demo->picture[i] != NULL) {
            Mem_Free(demo->picture[i]);
        }
    }
    if (demo->windowTex != NULL) {
        Mem_Free(demo->windowTex);
    }
    if (demo->spriteTex != NULL) {
        Mem_Free(demo->spriteTex);
    }
    if (demo->effects != NULL) {
        Mem_Free(demo->effects);
    }
    if (demo->wish != NULL) {
        ItemWish_Term();
        Mem_Free(demo->wish);
    }
    if (demo->wishWork != NULL) {
        Mem_Free(demo->wishWork);
    }
    Demo_Reset();
}

void Demo_Update(void) {
    DemoWork *demo = &gDemo;
    s32 i;
    s32 motion;
    f32 motionTime;
    DemoCam *cam = &demo->cam;
    DemoSprite *sprite;

    for (i = 0; i < DEMO_MODELS; i++) {
        if (SceneModel_GetMotion(i, &motion, &motionTime)) {
            switch (motion) {
            case 27:
                if (!demo->isSe24Played[i] && motionTime >= 26.0f) {
                    Sound_Play(1, 24, 0x40, 0x40, 0);
                    demo->isSe24Played[i] = 1;
                }
                break;
            case 29:
                if (!demo->isSe48Played[i] && motionTime >= 24.0f) {
                    Sound_Play(1, 48, 0x40, 0x40, 0);
                    demo->isSe48Played[i] = 1;
                }
                break;
            default:
                demo->isSe24Played[i] = 0;
                demo->isSe48Played[i] = 0;
                break;
            }
        } else {
            demo->isSe24Played[i] = 0;
            demo->isSe48Played[i] = 0;
        }
    }

    if (cam->isOn) {
        DemoCamPoint *point = &cam->point[cam->idx];
        DemoCamPoint *next = &cam->point[cam->idx + 1];

        if (cam->idx < DEMO_CAM_POINTS - 1 && (next->isUsed & 1)) {
            VuVec pos;
            VuVec angle;
            f32 part;
            s32 len = next->time * 300.0f;

            cam->time += 10;
            part = (f32)cam->time / (f32)len;
            if (part > 1.0f) {
                part = 1.0f;
            }
            sceVu0SubVector(pos, next->pos, point->pos);
            sceVu0SubVector(angle, next->angle, point->angle);
            sceVu0ScaleVector(pos, pos, part);
            sceVu0ScaleVector(angle, angle, part);
            sceVu0AddVector(pos, pos, point->pos);
            sceVu0AddVector(angle, angle, point->angle);
            SceneCam_SetFixed(pos, angle);
            if (cam->time > len) {
                cam->time = 0;
                cam->idx++;
            }
        } else {
            cam->isOn = 0;
            cam->time = 0;
            cam->idx = 0;
        }
    }

    for (i = 0; i < DEMO_MODELS; i++) {
        if (demo->isShaded[i]) {
            SceneModel_SetDrawA8(i, demo->shade[i]);
        }
    }

    for (i = 0, sprite = demo->sprite; i < DEMO_SPRITES; i++, sprite++) {
        if (sprite->isUsed && sprite->fade != 0) {
            f32 len;
            f32 time;

            sprite->fadeTime += 10;
            if (sprite->fadeTime >= sprite->fadeLen) {
                sprite->fadeTime = sprite->fadeLen;
            }
            len = sprite->fadeLen;
            time = sprite->fadeTime;
            switch (sprite->fade) {
            case DEMO_FADE_IN:
                sprite->a = (s32)(time * 128.0f / len);
                break;
            case DEMO_FADE_OUT:
                sprite->a = (s32)(128.0f - time * 128.0f / len);
                break;
            }
            if (sprite->fadeTime >= sprite->fadeLen) {
                sprite->fade = 0;
            }
        }
    }
}

static inline StoryRun *Story_GetRun(void) {
    return &gStory.run;
}

/* 2 of 111 instructions differ: the constant 1 of the loop over the lines is loaded before the address of the lines, not after. */
#ifdef NON_MATCHING
void Demo_Draw(void) {
    s32 layer;
    s32 i;
    s32 j;
    s32 first;
    s32 x;
    s32 y;
    DemoLine *line;
    DemoSprite *sprite;

    for (layer = 0; layer < DEMO_LAYERS; layer++) {
        if (layer == 13) {
            first = Text_GetNum();
            Text_PushStyle();
            line = gDemo.line;
            for (i = 0; i < DEMO_LINES; i++, line++) {
                if (line->isShown) {
                    switch (line->side) {
                    case -1:
                        x = line->style.pos[2][0];
                        y = line->style.pos[2][1];
                        break;
                    case 0:
                        x = line->style.pos[0][0];
                        y = line->style.pos[0][1];
                        break;
                    case 1:
                        x = line->style.pos[1][0];
                        y = line->style.pos[1][1];
                        break;
                    default:
                        x = 0;
                        y = 0;
                        break;
                    }
                    /* one script has a line that is too long */
                    if (Story_GetRun()->file == 0x15B && i == 0) {
                        line->style.text.spaceX = 1;
                    }
                    Text_SetStyle(&line->style.text);
                    y -= Text_GetHeight(Demo_GetText(line->text)) / 2;
                    Text_PrintAt(x, y, Demo_GetText(line->text));
                }
            }
            Text_PopStyle();
            Text_DrawFrom(first);
        }
        for (j = 0, sprite = gDemo.sprite; j < DEMO_SPRITES; j++, sprite++) {
            if (sprite->isUsed && sprite->layer == layer) {
                DemoSprite_Draw(sprite);
            }
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/game/demo", Demo_Draw);
#endif

void Demo_Term(void) {
    Demo_Free();
}

void Demo_LoadTexts(s32 file) {
    QUEUE_FILE(gDemo.texts, file);
}

u32 *Demo_GetText(s32 idx) {
    return ARCHIVE_PART(gDemo.texts, idx);
}

void Demo_SetPlace(s32 idx, f32 *pos, f32 *angle) {
    sceVu0CopyVector(gDemo.pos[idx], pos);
    sceVu0CopyVector(gDemo.angle[idx], angle);
}

void Demo_GetPlace(s32 idx, f32 *pos, f32 *angle) {
    sceVu0CopyVector(pos, gDemo.pos[idx]);
    sceVu0CopyVector(angle, gDemo.angle[idx]);
    pos[3] = 0.0f;
    angle[3] = 0.0f;
}

void Demo_LoadPicture(s32 idx, s32 file) {
    QUEUE_FILE(gDemo.picture[idx], file);
}

TexFile *Demo_GetPicture(s32 idx) {
    return (TexFile *)ARCHIVE_PART(gDemo.picture[idx], 0);
}

void Demo_LoadWindowTex(s32 file) {
    QUEUE_FILE(gDemo.windowTex, file);
}

TexFile *Demo_GetWindowTex(void) {
    return (TexFile *)ARCHIVE_PART(gDemo.windowTex, 0);
}

void Demo_LoadSpriteTex(s32 file) {
    QUEUE_FILE(gDemo.spriteTex, file);
}

TexFile *Demo_GetSpriteTex(void) {
    return (TexFile *)ARCHIVE_PART(gDemo.spriteTex, 0);
}

void Demo_LoadEffects(s32 file) {
    QUEUE_FILE(gDemo.effects, file);
}

u32 *Demo_GetEffects(void) {
    return ARCHIVE_PART(gDemo.effects, 0);
}

void Demo_LoadWish(s32 file) {
    QUEUE_FILE(gDemo.wish, file);
}

u32 *Demo_GetWish(void) {
    return ARCHIVE_PART(gDemo.wish, 0);
}

void Demo_SetShade(s32 idx, u8 isOn, f32 value) {
    gDemo.isShaded[idx] = isOn;
    gDemo.shade[idx] = value;
}

DemoSprite *Demo_GetSprite(s32 idx) {
    return &gDemo.sprite[idx];
}

void Demo_SetLine(s32 idx, s32 text, s32 window, s32 picture, s32 face, s32 side, s32 voice, s32 mood, s32 model) {
    DemoLine *line = &gDemo.line[idx];

    line->isUsed = 1;
    line->text = text;
    line->window = window;
    line->picture = picture;
    line->face = face;
    line->side = side;
    line->voice = voice;
    line->mood = mood;
    line->model = model;
}

void Demo_SetLineNum(s32 num) {
    gDemo.lineNum = num;
}

s32 Demo_GetLineNum(void) {
    return gDemo.lineNum;
}

DemoLine *Demo_AddLine(void) {
    DemoLine *line = &gDemo.line[gDemo.lineNum];

    gDemo.lineNum++;
    return line;
}

DemoLine *Demo_GetLine(s32 idx) {
    return &gDemo.line[idx];
}

/* The face comes in, then the window opens, then the text is there. Returns 1 when all are shown. */
s32 Demo_StepLine(s32 idx, s32 time) {
    s32 isOpen = 1;
    s32 isShown = 1;
    DemoLine *line = Demo_GetLine(idx);

    if (line->side >= 0) {
        Demo_StepFrame(line->side, time);
        Demo_StepFace(line->side, line->picture, line->face, time);
        time -= SLIDE_TIME;
        gDemo.lastPicture = line->picture;
        gDemo.lastSide = line->side;
    } else {
        gDemo.lastPicture = -1;
        gDemo.lastSide = -1;
    }
    if (line->window >= 0) {
        Demo_StepWindow(line->side, line->window, time);
        time -= SLIDE_TIME;
        isShown = Demo_IsWindowShown(time);
        isOpen = Demo_IsWindowOpen(time);
        if (isOpen) {
            Demo_StepNext(line->side, time);
        }
    }
    if (isShown && line->text >= 0) {
        line->style = *Demo_GetStyle();
        line->isShown = 1;
    }
    return isOpen;
}

void Demo_HideLine(s32 idx) {
    DemoLine *line = Demo_GetLine(idx);
    DemoSprite *sprite = gDemo.sprite;

    if (line->window >= 0) {
        sprite[DEMO_SPRITE_NEXT].isUsed = 0;
        sprite[DEMO_SPRITE_WINDOW].isUsed = 0;
        sprite[DEMO_SPRITE_WINDOW + 1].isUsed = 0;
        sprite[DEMO_SPRITE_WINDOW + 2].isUsed = 0;
    }
    if (line->side >= 0) {
        sprite[DEMO_SPRITE_FRAME].isUsed = 0;
        sprite[DEMO_SPRITE_FACE].isUsed = 0;
    }
    if (line->text >= 0) {
        line->isShown = 0;
    }
}

DemoStyle *Demo_GetUsualStyle(void) {
    return &gDemo.usual;
}

DemoStyle *Demo_GetStyle(void) {
    return &gDemo.style;
}

void Demo_SetValue(s32 idx, s32 value) {
    gDemo.value[idx] = value;
}

s32 Demo_GetValue(s32 idx) {
    return gDemo.value[idx];
}

void Demo_StepFace(s32 side, s32 picture, s32 face, s32 time) {
    s32 x = 0;
    s32 y = 0;

    switch (side) {
    case -1:
    case 0:
        x = -2;
        y = 200;
        if (time < SLIDE_TIME) {
            x -= (s32)((1.0f - (f32)time / SLIDE_TIME_F) * 64.0f);
        }
        break;
    case 1:
        x = 386;
        y = 200;
        if (time < SLIDE_TIME) {
            x += (s32)((1.0f - (f32)time / SLIDE_TIME_F) * 64.0f);
        }
        break;
    }
    if (face >= (s32)Demo_GetPicture(picture)->num) {
        face = 0;
    }
    Demo_SetSprite(DEMO_SPRITE_FACE, 3, Demo_GetPicture(picture), face, x, y, x + 128, y + 256, 0x80, 0x80, 0x80, 0x80, 0, 0, 128, 256,
                   0);
}

void Demo_StepFrame(s32 side, s32 time) {
    s32 x = 0;
    s32 y = 0;
    s32 flip = 0;

    switch (side) {
    case -1:
    case 0:
        x = 0;
        y = 200;
        if (time < SLIDE_TIME) {
            x = -(s32)((1.0f - (f32)time / SLIDE_TIME_F) * 64.0f);
        }
        break;
    case 1:
        x = 384;
        y = 200;
        flip = 1;
        if (time < SLIDE_TIME) {
            x += (s32)((1.0f - (f32)time / SLIDE_TIME_F) * 64.0f);
        }
        break;
    }
    Demo_SetSprite(DEMO_SPRITE_FRAME, 3, Demo_GetWindowTex(), 0, x, y, x + 128, y + 256, 0x80, 0x80, 0x80, 0x80, 0, 0, 128, 256, flip);
}

/* It opens, and then swings a little, the more the louder the one who talks. */
void Demo_StepWindow(s32 side, s32 kind, s32 time) {
    s32 place[3][3] = { { 256, 351, 0 }, { 300, 351, 0 }, { 213, 353, 1 } }; /* the middle, and which way it looks */
    s32 *center = place[side + 1];
    s32 width;
    s32 height;
    s32 alpha;
    f32 scale;

    if (time < 0) {
        width = 0;
        height = 0;
        alpha = 0;
    } else if (time < SLIDE_TIME) {
        scale = (f32)time / SLIDE_TIME_F;

        if (kind != 2) {
            height = scale * 128.0f;
            width = scale * 256.0f;
            alpha = height;
        } else {
            width = scale * 384.0f;
            height = 128;
            alpha = 128;
        }
    } else {
        s32 period;
        s32 at;
        f32 swing;

        time -= SLIDE_TIME;
        switch (kind) {
        case 0:
            period = 150;
            swing = 0.02f;
            break;
        case 1:
            period = 37;
            swing = 0.06f;
            break;
        default:
            period = 1;
            swing = 0.0f;
            break;
        }
        if (!((time / period) & 1)) {
            at = time % period;
        } else {
            at = period - time % period;
        }
        scale = (f32)at / (f32)period * swing + 1.0f;
        width = scale * 256.0f;
        height = scale * 128.0f;
        alpha = 128;
        if (kind == 2) {
            width = 384;
        }
    }
    if (kind != 2) {
        kind += 2;
        Demo_SetSprite(DEMO_SPRITE_WINDOW, 6, Demo_GetWindowTex(), kind, center[0] - width, center[1] - height, center[0] + width,
                       center[1] + height, 0x80, 0x80, 0x80, alpha, 0, 0, 512, 256, center[2]);
    } else {
        s32 x = center[0] - 256;

        /* the left end, the stretched middle, the right end */
        Demo_SetSprite(DEMO_SPRITE_WINDOW, 6, Demo_GetWindowTex(), 4, x, center[1] - height, x + 64, center[1] + height, 0x80, 0x80,
                       0x80, alpha, 0, 0, 64, 256, center[2]);
        x += 64;
        Demo_SetSprite(DEMO_SPRITE_WINDOW + 1, 6, Demo_GetWindowTex(), 4, x, center[1] - height, x + width, center[1] + height, 0x80,
                       0x80, 0x80, alpha, 64, 0, 65, 256, center[2]);
        x += width;
        Demo_SetSprite(DEMO_SPRITE_WINDOW + 2, 6, Demo_GetWindowTex(), 4, x, center[1] - height, x + 64, center[1] + height, 0x80,
                       0x80, 0x80, alpha, 64, 0, 128, 256, center[2]);
    }
}

s32 Demo_IsWindowShown(s32 time) {
    return time > 0;
}

s32 Demo_IsWindowOpen(s32 time) {
    return time > SLIDE_TIME;
}

/* The blinking sign that waits for a button. */
void Demo_StepNext(s32 side, s32 time) {
    s32 picture = 0;
    s32 y = 0;
    s32 x = 0;
    s32 row = 0;
    s32 alpha;

    switch (side) {
    case -1:
        x = 420;
        y = 395;
        break;
    case 0:
        x = 448;
        y = 395;
        break;
    case 1:
        x = 352;
        y = 395;
        break;
    }
    alpha = 0;
    if (time >= 0) {
        row = 1;
        alpha = 0x80;
        picture = time / 50 % 2;
    }
    Demo_SetSprite(DEMO_SPRITE_NEXT, 6, Demo_GetWindowTex(), 1, x, y, x + 32, y + 32, 0x80, 0x80, 0x80, alpha, picture * 32, row * 32,
                   picture * 32 + 32, row * 32 + 32, 0);
}

static inline u64 TexFile_GetTex0(TexFile *tex, s32 idx, u64 block, u64 clutBlock) {
    return tex->entry[idx].tex0 | (clutBlock << 37) | block | 0x400000000;
}

void DemoSprite_Draw(DemoSprite *sprite) {
    s32 x0 = GS_X(sprite->x0);
    s32 y0 = GS_Y(sprite->y0);
    s32 x1 = GS_X(sprite->x1);
    s32 y1 = GS_Y(sprite->y1);
    u64 *pkt;

    switch (sprite->kind) {
    case 0:
        pkt = VifList_Begin();
        PUT(0x1000000000008003, 0xE);
        PUT(GS_ZBUF_DRAW, GS_ZBUF_1);
        PUT(0x50000, GS_TEST_1);
        PUT(0x44, GS_ALPHA_1);
        PUT(0x4400000000008001, 0x5510);
        PUT(0x46, GS_RGBAQ(sprite->r, sprite->g, sprite->b, sprite->a, 0x3F800000));
        PUT(GS_XYZ(x0, y0, 0xFFFFFFF), GS_XYZ(x1, y1, 0xFFFFFFF));
        VifList_End(pkt);
        break;
    case 1: {
        s32 u0;
        s32 v0;
        s32 u1;
        s32 v1;

        TexFile_SendOne(sprite->tex, sprite->picture, SPRITE_BLOCK, SPRITE_CLUT_BLOCK);
        u0 = sprite->u0 << 4;
        v0 = sprite->v0 << 4;
        u1 = sprite->u1 << 4;
        v1 = sprite->v1 << 4;
        pkt = VifList_Begin();
        PUT(0x1000000000008005, 0xE);
        PUT(GS_ZBUF_DRAW, GS_ZBUF_1);
        PUT(0x50000, GS_TEST_1);
        PUT(0x60, GS_TEX1_1);
        PUT(0x44, GS_ALPHA_1);
        PUT(5, GS_CLAMP_1);
        PUT(0x8400000000008001, 0x535316F0);
        PUT(0x156, 0);
        PUT(TexFile_GetTex0(sprite->tex, sprite->picture, SPRITE_BLOCK, SPRITE_CLUT_BLOCK),
            GS_RGBAQ(sprite->r, sprite->g, sprite->b, sprite->a, 0x3F800000));
        PUT(GS_UV(u0, v0), GS_XYZ(x0, y0, 0xFFFFFFF));
        PUT(GS_UV(u1, v1), GS_XYZ(x1, y1, 0xFFFFFFF));
        VifList_End(pkt);
        break;
    }
    }
}

DemoSprite *Demo_SetSprite(s32 idx, s8 layer, TexFile *tex, s32 picture, s32 x0, s32 y0, s32 x1, s32 y1, s32 r, s32 g, s32 b, s32 a, s32 u0,
                    s32 v0, s32 u1, s32 v1, s32 flip) {
    DemoSprite *sprite = Demo_GetSprite(idx);

    sprite->isUsed = 1;
    sprite->layer = layer;
    sprite->x0 = x0;
    sprite->y0 = y0;
    sprite->x1 = x1;
    sprite->y1 = y1;
    sprite->r = r;
    sprite->g = g;
    sprite->b = b;
    sprite->a = a;
    sprite->kind = 0;
    sprite->picture = picture;
    sprite->fade = 0;
    sprite->fadeLen = 0;
    sprite->fadeTime = 0;
    sprite->tex = tex;
    switch (flip) {
    case 1:
        sprite->u0 = u1;
        sprite->v0 = v0;
        sprite->u1 = u0;
        sprite->v1 = v1;
        break;
    case 2:
        sprite->u0 = u0;
        sprite->v0 = v1;
        sprite->u1 = u1;
        sprite->v1 = v0;
        break;
    default:
        sprite->u0 = u0;
        sprite->v0 = v0;
        sprite->u1 = u1;
        sprite->v1 = v1;
        break;
    }
    if (tex != NULL) {
        sprite->kind = 1;
    }
    return sprite;
}

DemoSprite *Demo_SetBox(s32 idx, s8 layer, s32 x0, s32 y0, s32 x1, s32 y1, s32 r, s32 g, s32 b, s32 a, s32 flip) {
    return Demo_SetSprite(idx, layer, NULL, 0, x0, y0, x1, y1, r, g, b, a, 0, 0, 0, 0, flip);
}

void Demo_ShowSprite(s32 idx, u8 isUsed) {
    Demo_GetSprite(idx)->isUsed = isUsed;
}

void Demo_PlayBgm(void) {
    Bgm_Play(gDemo.bgm);
}
