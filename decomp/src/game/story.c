#include "common.h"
#include "battle/battle_menu.h"
#include "battle/battle_phase.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/cam_anim.h"
#include "battle/chara_model.h"
#include "battle/chara_pose.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "game/story.h"
#include "gfx/gfx_frame.h"
#include "gfx/packet.h"
#include "gfx/picture.h"
#include "gfx/stage.h"
#include "screen/film.h"
#include "screen/loading.h"
#include "screen/map_info.h"
#include "screen/team_select.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/spu_mem.h"
#include "sys/vif_list.h"
#ifdef BT2_PC
#include "pc_settings.h"
#endif

/*
 * The story: its small map, its sounds, which scene comes next, loading it, and the loop that runs it.
 * A scene is a script; its number says the story, the chapter and the part of the chapter.
 */

#define FILE_MODEL 0xACBB /* 9 files for each character */

#define MAP_EARTH 0x3E07
#define MAP_NAMEK 0x3E08

#define FILE_COMMON 0x33CB
#define FILE_MAP_INFO 0x767
#define FILE_MAP_INFO_NAMEK 0x768

/* Numbers of the scripts */
#define SCRIPT_FIRST 0x21 /* STORY_PARTS for each chapter: the map, ... */
#define SCRIPT_PLACE 0x28E
#define SCRIPT_VISIT 0x298
#define SCRIPT_OPENING 0x2FF /* one for each story */
#define SCRIPT_WISH 0x2E6 /* with all seven dragon balls (guess) */
#define SCRIPT_WISH_NAMEK 0x2FE
#define STORY_PARTS 3

/* Parts of a script */
#define PART_START 1001 /* guess */
#define PART_POINT 2000 /* what happens at a place of the map */
#define PART_POINT_NAMEK 3000

#define ITEM_BALL 0x164 /* the seven dragon balls */
#define ITEM_ZENI 1000  /* guess */

#define SCENE_FLAG_MAP 0x2000000000
#define SCENE_FLAG_VISIT 0x1000000000
#define SCENE_FLAG_CHARA 0x800000000

/* The small map */
#define MAP_TEX_BLOCK 0x2A00 /* where its picture stands in the chip's memory */
#define MAP_CLUT_BLOCK 0x2B00
#define MAP_SIZE 256
#define MAP_CENTER 2048.0f
#define MAP_SCALE 0.03657143f

#define MAP_HALF 3500.0f /* the stage repeats behind its edges */
#define MAP_WHOLE 7000.0f

#define MAP_SLIDE_MAX 200
#define MAP_SLIDE_STEP 32

#define MAP_WHITE 0x80FFFFFF
#define MAP_RED 0x800000FF
#define MAP_YELLOW 0x8000FFFF

#define MAP_POINTS 24
#define MAP_TEX_PART 18 /* of the archive */

#define GS_RGBAQ_REG 0x01
#define GS_TEXFLUSH 0x3F

#define PUT(lo, hi)                                                                               \
    pkt[0] = lo;                                                                                  \
    pkt[1] = hi;                                                                                  \
    pkt += 2

/* Sounds */
#define FILE_SOUND_COMMON 0x33D3
#define FILE_SOUND_STAGE 0x33D5
#define FILE_PART_WAIT 1000 /* the part of a script that runs while something is loaded (guess) */

/* The voices exist once per language. */
#define VOICE_FILE(idx) ((gSaveData->flags & 1) ? (idx) + 0xAC2F : (idx) + 0xABA3)

/* A change made over several frames. File numbers are negative where nothing is to be loaded. */
typedef struct {
    s32 state;
    s32 commonFile;
    s32 stageFile;
    s32 voiceFile;
    s32 unk10;
    StoryRun *run;
    s32 unk18;
} StorySoundTask;

typedef struct {
    s32 state;
    StoryRun *run;
    u8 unk8[0x14];
} StoryScriptTask;

void Battle_ClearFlagA8(void);
void Battle_ClearSetup(void);
s32 Battle_GetResultFlag14(void);
s32 Battle_GetResultFlag3(void);
s32 Battle_IsFlagA8Clear(void);
s32 Battle_Main(s32 a);
void Battle_SetFlagA8(void);
void Battle_SetSetup(s32 mode, s32 bgm, s32 c, s32 d, s32 rule, s32 stage);
void CharaDraw_Draw(s32 view);
void CharaDraw_SetViews(s32 a, s32 b, f32 c);
void CharaDraw_Update(void);
s32 CharaModel_CountUsed(void);
void CharaWork_Init(s32 kind);
void CharaWork_Term(void);
void EftDemo_SetId(s32 id);
void ModelLoad_Clear(void);
void ModelLoad_FreeAll(void);
void ModelLoad_Init(s32 num);
void ModelLoad_Term(void);
s32 Reward_Run(s32 isLast);
s32 SaveScreen_Run(void);
void SceneCam_Free(void);
void SceneCam_Init(void);
void SceneCam_Term(void);
void SceneModel_UpdateAll(void);
void StageFile_Free(void);
void StageFile_Init(void);
void StageFile_Term(void);
void TexFile_Fix(void *out, void *file, void *base);
void TexFile_SendOne(PictureTex *tex, s32 idx, s32 block, s32 clutBlock);
u64 TexSize_GetLog2(s32 size);
void Stage_Draw(Camera *camera);
void Stage_DrawFar(Camera *camera);
void Stage_MarkSeen(Camera *camera);
void Stage_Update(void);
void Text_Draw(void);
void PostFx_Init(void);
void PostFx_Term(void);
void PostFx_Update(void);
void PostFx_DrawStage(void);
void PostFx_UpdateFade(void);
void PostFx_DrawViews(void);
void PostFx_DrawLast(void);
void Curtain_Reset(void);
void Curtain_Start(s32 a, s32 b, f32 c);
void func_00298158(s32 a);
void Cur_SetUnit(void);
void Cur_Move(f32 *offset);
void Cur_MoveTurn(f32 *pos, f32 *angle);
void Cur_Store(VuMtx out);
void Cur_Mul(VuMtx mtx);
void Gsc_Init(const void *commands);
void Gsc_Term(void);
void Gsc_Step(void);
void Gsc_Draw(void);
s32 Gsc_Load(void *file);
void Gsc_Unload(s32 id);
s32 Gsc_IsRunning(s32 id);
s32 Gsc_StartFirst(s32 script);
s32 Gsc_Start(s32 scriptId, s32 part);
s32 Gsc_HasPart(s32 scriptId, s32 part);
void Demo_Init(void);
void Demo_FinishLoad(void);
void Demo_Update(void);
void Demo_Draw(void);
void Demo_Term(void);
s32 Demo_GetValue(s32 idx);
void TaskQueue_Clear(void);
void TaskQueue_Init(void);
void TaskQueue_Term(void);
void TaskQueue_Add(void *task, s32 (*func)(), s32 a);
s32 rand(void);

extern VuVec gVecZeroPoint;
extern s32 gDemoCmds[]; /* the commands of the scripts */

void Story_FreeScene(void);
s32 Story_GoOn(void);
s32 Story_IsStopped(void);
void Story_ClearRun(void);
void Story_ClearFlags(void);
void Story_SetFile(s32 file);
void Story_InitBattle(void);
void StoryMenu_Init(void);
void StoryMenu_Exit(void);
void StoryMenu_Draw(void);
s32 StoryChapter_IsOver(void);
s32 StoryChapter_GoNext(void);
void StoryScene_Reset(s32 file, s32 point);
void StoryPoint_Read(s32 point, s32 *file, s32 *isMain);

StoryInfo gStoryInfo[STORY_NUM] = {
    { 1, 17, MAP_EARTH, 0 },
    { 1, 3, MAP_EARTH, 0 },
    { 1, 3, MAP_EARTH, 0 },
    { 1, 3, MAP_NAMEK, 1 },
    { 1, 20, MAP_NAMEK, 1 },
    { 1, 3, MAP_EARTH, 0 },
    { 1, 5, MAP_EARTH, 0 },
    { 1, 7, MAP_NAMEK, 1 },
    { 1, 3, MAP_EARTH, 0 },
    { 1, 24, MAP_EARTH, 0 },
    { 1, 5, MAP_EARTH, 0 },
    { 1, 7, MAP_EARTH, 0 },
    { 1, 3, MAP_EARTH, 0 },
    { 1, 8, MAP_EARTH, 0 },
    { 1, 21, MAP_EARTH, 0 },
    { 1, 6, MAP_EARTH, 0 },
    { 1, 11, MAP_EARTH, 0 },
    { 1, 7, MAP_EARTH, 0 },
    { 1, 5, MAP_EARTH, 0 },
    { 1, 6, MAP_EARTH, 0 },
    { 1, 6, MAP_EARTH, 0 },
    { 1, 9, MAP_EARTH, 0 },
    { 1, 9, MAP_NAMEK, 1 },
    { 0, 7, MAP_EARTH, 0 },
    { 1, 9, MAP_EARTH, 0 },
};

StorySceneFuncs gStorySceneFuncs[5] = {
    { NULL },
    { StoryField_Begin, StoryField_Update, StoryField_Draw, StoryField_IsOver, StoryField_End, StoryField_Free },
    { StoryEvent_Begin, StoryEvent_Update, NULL, StoryEvent_IsOver, NULL, NULL },
    { StoryVisit_Begin, StoryVisit_Update, StoryVisit_Draw, StoryVisit_IsOver, StoryVisit_End, StoryVisit_Free },
    { StoryEvent_Begin, StoryEvent_Update, NULL, StoryEvent_IsOver, NULL, NULL },
};

PictureTex *gStoryMapTex = NULL;
u8 gStoryIsRetry = 0;
BattlePlayers gStoryPlayers = { 1, 0 };

/* The small map of the story's stage: the player, the one who is met, and the places that are open. */

void StoryWindows_HideHelp(void) {
    StoryWindows *windows = &gStory.windows;

    if (windows->isHelpOpen) {
        MapInfo_HideHelp();
        windows->isHelpOpen = 0;
    }
}

void StoryWindows_HideMapButton(void) {
    MapInfo_HideMapButton();
}

void StoryWindows_ShowMapButton(void) {
    MapInfo_ShowMapButton();
}

/* 0x21 and up: three scripts for each chapter; 0x2FF and up: one for each story. */
void StoryScript_GetChapter(s32 *story, s32 *chapter, s32 file) {
    s32 i;
    s32 j;

    if ((u32)(file - 0x21) < 0x26D) {
        file -= 0x21;
        j = 0;
        for (i = 0; i < STORY_NUM; i++) {
            s32 left = file - gStoryInfo[i].chapterNum * 3;

            if (left < 0) {
                for (j = 0; j < gStoryInfo[i].chapterNum; j++) {
                    if (file - 3 < 0) {
                        break;
                    }
                    file -= 3;
                }
                break;
            }
            file = left;
        }
        *story = i;
        *chapter = j;
    } else {
        file -= 0x2FF;
        if ((u32)file < STORY_NUM) {
            *story = file;
            *chapter = 0;
        }
    }
}

/* From the stage to the map, seen from above. */
void StoryMap_MakeMtx(VuMtx out, VuMtx view, f32 *pos, f32 zoom, f32 scale, f32 x, f32 y) {
    VuMtx mtx;
    VuVec move;
    VuVec angle;

    Cur_SetUnit();
    move[0] = x;
    move[1] = y;
    move[2] = 0.0f;
    move[3] = 1.0f;
    Cur_Move(move);
    sceVu0UnitMatrix(mtx);
    mtx[2][2] = mtx[1][1] = mtx[0][0] = zoom * scale;
    Cur_Mul(mtx);
    mtx[0][0] = 1.0f;
    mtx[0][1] = 0.0f;
    mtx[0][2] = 0.0f;
    mtx[0][3] = 0.0f;
    mtx[1][0] = 0.0f;
    mtx[1][1] = 0.0f;
    mtx[1][2] = 0.0f;
    mtx[1][3] = 0.0f;
    mtx[2][0] = 0.0f;
    mtx[2][1] = -1.0f;
    mtx[2][2] = 0.0f;
    mtx[2][3] = 0.0f;
    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = 0.0f;
    mtx[3][3] = 1.0f;
    Cur_Mul(mtx);
    if (view != NULL) {
        angle[0] = 0.0f;
        angle[1] = atan2f(view[2][0], view[0][0]);
        angle[1] = 0.0f;
        angle[2] = 0.0f;
        angle[3] = 0.0f;
        Cur_MoveTurn(gVecZeroPoint, angle);
    }
    if (pos != NULL) {
        move[0] = -pos[0];
        move[1] = -pos[1];
        move[2] = -pos[2];
        move[3] = 1.0f;
        Cur_Move(move);
    }
    Cur_Store(out);
}

/* What follows is drawn into a picture of its own. */
u64 *StoryMap_WriteTarget(u64 *pkt, s32 width, s32 height) {
    PUT(0x1000000000000006, 0xE);
    PUT((u64)(width / 64) << 16 | 0xE0, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT((u64)(((0x1000 - width) >> 1) << 4) | ((u64)(((0x1000 - height) >> 1) << 4) << 32), GS_XYOFFSET_1);
    PUT(((u64)(width - 1) << 16) | ((u64)(height - 1) << 48), GS_SCISSOR_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_CLAMP_1);
    return pkt;
}

static inline void Tex_GetSize(u64 tex0, s32 *width, s32 *height) {
    *height = 1 << ((s32)(tex0 >> 30) & 0xF);
    *width = 1 << ((s32)(tex0 >> 26) & 0xF);
}

u64 *StoryMap_WriteBack(u64 *pkt) {
    u64 tex0;
    s32 width;
    s32 height;

    PUT(0x1000000000000003, 0xE);
    PUT(0x3F80000000000000, GS_RGBAQ_REG);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(0x46, 0);
    PUT(0x2400000000008001, 0x55);
    PUT(0x78007800, 0x88008800);
    tex0 = gStoryMapTex->entry[0].tex0 | 0x5600C00002A00;
    Tex_GetSize(tex0, &width, &height);
    PUT(0x1000000000000006, 0xE);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x44, GS_ALPHA_1);
    PUT(tex0, GS_TEX0_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x156, 0);
    PUT(0x30000, GS_TEST_1);
    PUT(0x4400000000008001, 0x5353);
    PUT(0x80008, 0x78007800);
    PUT(GS_UV((width << 4) + 8, (height << 4) + 8), 0x88008800);
    PUT(0x1000000000000001, 0xE);
    PUT(0x44, GS_ALPHA_1);
    return pkt;
}

#ifdef BT2_PC
#define MAP_LEFT (gStory.windows.slide - 192)
#define MAP_TOP Picture_GetY(240)
#define MAP_BOTTOM Picture_GetY(440)

/* From the map's own picture (its middle at 2048) to the place where the finished map stands on the screen. */
static u64 StoryMap_PlaceXY(s32 x, s32 y) {
    x = GS_X(MAP_LEFT) + (x - 0x7800) * 200 / MAP_SIZE;
    y = GS_Y(MAP_TOP) + (y - 0x7800) * (MAP_BOTTOM - MAP_TOP) / MAP_SIZE;
    return GS_UV(x, y);
}
#define MAP_XY(x, y) StoryMap_PlaceXY(x, y)
#else
#define MAP_XY(x, y) GS_UV(x, y)
#endif

u64 *StoryMap_WriteMark(u64 *pkt, MapMark *mark, f32 scale) {
    s32 point[4][4] __attribute__((aligned(16)));
    VuVec shape[4] = {
        { -16.2f, 27.0f, 0.0f, 1.0f },
        { 16.2f, 27.0f, 0.0f, 1.0f },
        { 0.0f, -27.0f, 0.0f, 1.0f },
        { 0.0f, 16.2f, 0.0f, 1.0f },
    };
    VuVec turned[4];
    s32 i;

    if (!mark->isUsed) {
        return pkt;
    }
    if (!mark->isDot) {
        f32 s = sinf(mark->angle);
        f32 c = cosf(mark->angle);

        for (i = 0; i < 4; i++) {
            turned[i][0] = shape[i][0] * scale * c - shape[i][1] * scale * s;
            turned[i][1] = shape[i][0] * scale * s + shape[i][1] * scale * c;
            point[i][0] = mark->x << 4;
            point[i][1] = mark->y << 4;
            point[i][0] += (s32)turned[i][0] << 2;
            point[i][1] += (s32)turned[i][1] << 2;
        }
        PUT(0x6400000000008002, 0xF5DD10);
        PUT(0x4, 0x3F80000000000000 | mark->color);
        PUT(MAP_XY(point[0][0], point[0][1]), MAP_XY(point[3][0], point[3][1]));
        PUT(MAP_XY(point[2][0], point[2][1]), 0);
        PUT(0xC4, 0x3F80000000000000 | mark->color);
        PUT(MAP_XY(point[1][0], point[1][1]), MAP_XY(point[3][0], point[3][1]));
        PUT(MAP_XY(point[2][0], point[2][1]), 0);
        PUT(0x8400000000008001, 0x55555D10);
        PUT(0x2, 0x3F80000080000000);
        PUT(MAP_XY(point[1][0], point[1][1]), MAP_XY(point[2][0], point[2][1]));
        PUT(MAP_XY(point[0][0], point[0][1]), MAP_XY(point[3][0], point[3][1]));
        PUT(MAP_XY(point[1][0], point[1][1]), MAP_XY(point[2][0], point[2][1]));
    } else {
        point[0][0] = (mark->x - 3) << 4;
        point[0][1] = (mark->y - 3) << 4;
        point[1][0] = (mark->x + 3) << 4;
        point[1][1] = (mark->y + 3) << 4;
        PUT(0x4400000000008001, 0x5510);
        PUT(0x6, 0x3F80000000000000 | mark->color);
        PUT(MAP_XY(point[0][0], point[0][1]), MAP_XY(point[1][0], point[1][1]));
        PUT(0x8400000000008001, 0xF5555D10);
        PUT(0x2, 0x3F80000080000000);
        PUT(MAP_XY(point[0][0], point[0][1]), MAP_XY(point[0][0], point[1][1]));
        PUT(MAP_XY(point[1][0], point[1][1]), MAP_XY(point[1][0], point[0][1]));
        PUT(MAP_XY(point[0][0], point[0][1]), 0);
    }
    return pkt;
}

/* Back to the screen, and the finished map onto it. */
u64 *StoryMap_WriteScreen(u64 *pkt) {
    StoryWindows *windows = &gStory.windows;
    u64 width;
    u64 height;

    PUT(0x100000000000800B, 0xE);
    PUT(GS_FRAME_DRAW, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_CLAMP_1);
    PUT(0x8000000044, GS_ALPHA_1);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0, GS_TEXFLUSH);
    width = TexSize_GetLog2(MAP_SIZE);
    height = TexSize_GetLog2(MAP_SIZE);
    PUT((width << 26) | (height << 30) | 0x400011C00, GS_TEX0_1);
    PUT(0x156, 0);
    PUT(0x4400000000008001, 0x5353);
    PUT(0x80008, GS_UV(GS_X(windows->slide - 192), GS_Y(Picture_GetY(240))));
    PUT(0x10081008, GS_UV(GS_X(windows->slide + 8), GS_Y(Picture_GetY(440))));
    return pkt;
}

void StoryMap_Update(void) {
    StoryScene *scene = &gStory.scene;
    StoryWindows *windows = &gStory.windows;
    StoryMap *map = &windows->map;
    VuMtx mtx;
    VuVec pos;
    VuVec at;
    VuVec viewPos;
    VuVec viewAngle;
    VuVec viewAt;
    MapMark *mark;
    PoseChara *model;
    PoseCoord *coord;
    s32 i;

    memset(map, 0, sizeof(StoryMap));
    if (windows->isMapOpen) {
        windows->slide += MAP_SLIDE_STEP;
    } else {
        windows->slide -= MAP_SLIDE_STEP;
    }
    if (windows->slide > MAP_SLIDE_MAX) {
        windows->slide = MAP_SLIDE_MAX;
    }
    if (windows->slide < 0) {
        windows->slide = 0;
        return;
    }
    map->isUsed = 1;
    StoryMap_MakeMtx(mtx, NULL, NULL, 1.0f, MAP_SCALE, MAP_CENTER, MAP_CENTER);
    if (gStory.run.flags & STORY_RUN_ENEMY) {

        mark = &map->other;
        mark->isUsed = 1;
        mark->isDot = 0;
        mark->color = MAP_RED;
        model = (PoseChara *)&gCharaModels->model[1];
        coord = &model->coord;
        sceVu0CopyVector(pos, model->coord.nodePos);
        pos[1] = 0.0f;
        mark->angle = coord->oldAngle[1] + STORY_PI;
        if (pos[0] < -MAP_HALF) {
            pos[0] += MAP_WHOLE;
        }
        if (pos[2] < -MAP_HALF) {
            pos[2] += MAP_WHOLE;
        }
        if (pos[0] > MAP_HALF) {
            pos[0] += -MAP_WHOLE;
        }
        if (pos[2] > MAP_HALF) {
            pos[2] += -MAP_WHOLE;
        }
        sceVu0ApplyMatrix(at, mtx, pos);
        mark->x = at[0];
        mark->y = at[1];
    }
    {

        mark = &map->player;
        mark->isUsed = 1;
        mark->isDot = 0;
        mark->color = MAP_WHITE;
        model = (PoseChara *)&gCharaModels->model[0];
        coord = &model->coord;
        sceVu0CopyVector(pos, model->coord.nodePos);
        pos[1] = 0.0f;
        mark->angle = coord->oldAngle[1] + STORY_PI;
        if (pos[0] < -MAP_HALF) {
            pos[0] = -MAP_HALF;
        }
        if (pos[2] < -MAP_HALF) {
            pos[2] = -MAP_HALF;
        }
        if (pos[0] > MAP_HALF) {
            pos[0] = MAP_HALF;
        }
        if (pos[2] > MAP_HALF) {
            pos[2] = MAP_HALF;
        }
        sceVu0ApplyMatrix(at, mtx, pos);
        mark->x = at[0];
        mark->y = at[1];
    }
    for (i = 0; i < MAP_POINTS; i++) {
        s32 bit = 1 << i;

        if ((scene->openPoints & bit) && (scene->newPoints & bit)) {
            if (Stage_GetView(i, viewPos, viewAngle) > 0) {
                s32 kind = StoryScene_GetKind(StoryPoint_GetFile(i));
                u32 color;

                switch (kind) {
                    case 2:
                        color = MAP_RED;
                        break;
                    case 3:
                        color = MAP_YELLOW;
                        break;
                    default:
                        color = MAP_YELLOW;
                        break;
                }
                if (i == 0) {
                    color = MAP_WHITE;
                }
                mark = &map->point[i];
                viewPos[1] = 0.0f;
                sceVu0ApplyMatrix(viewAt, mtx, viewPos);
                mark->isUsed = 1;
                mark->isDot = 1;
                mark->color = color;
                mark->x = viewAt[0];
                mark->y = viewAt[1];
            }
        }
    }
}

#ifdef BT2_PC
#define MAP_OPAQUE 0x70
#define MAP_TEX_DECAL 0x800000000

/*
 * The map straight onto the screen. By way of a picture of its own, 256 pixels wide, it was no sharper than that,
 * whatever its texture and the screen are. There, the glow around the land was blended twice, first with black: here it
 * is drawn that much darker.
 */
static u64 *StoryMap_WriteDirect(u64 *pkt) {
    u64 tex0 = gStoryMapTex->entry[0].tex0 | 0x5600C00002A00;
    s32 width;
    s32 height;
    s32 i;

    Tex_GetSize(tex0, &width, &height);
    PUT(0x1000000000000004, 0xE);
    PUT(0, GS_CLAMP_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x156, 0);
    for (i = 0; i < 2; i++) { /* the glow, then the land */
        PUT(0x1000000000000003, 0xE);
        PUT(i == 0 ? tex0 & ~MAP_TEX_DECAL : tex0, GS_TEX0_1); /* the glow takes the colour below */
        PUT(0x30001 | (i == 0 ? 2 : 5) << 1 | MAP_OPAQUE << 4, GS_TEST_1);
        PUT(i == 0 ? 0x3F80000080383838 : 0x3F80000080808080, GS_RGBAQ_REG);
        PUT(0x4400000000008001, 0x5353);
        PUT(0x80008, GS_UV(GS_X(MAP_LEFT), GS_Y(MAP_TOP)));
        PUT(GS_UV((width << 4) + 8, (height << 4) + 8), GS_UV(GS_X(MAP_LEFT + 200), GS_Y(MAP_BOTTOM)));
    }
    PUT(0x1000000000000001, 0xE);
    PUT(0x30000, GS_TEST_1);
    return pkt;
}
#endif

void StoryMap_Draw(void) {
    StoryWindows *windows = &gStory.windows;
    StoryMap *map = &windows->map;
    u64 *pkt;
    s32 i;

    if (!map->isUsed) {
        return;
    }
    TexFile_SendOne(gStoryMapTex, 0, MAP_TEX_BLOCK, MAP_CLUT_BLOCK);
    pkt = VifList_Begin();
#ifdef BT2_PC
    pkt = StoryMap_WriteDirect(pkt);
#else
    pkt = StoryMap_WriteTarget(pkt, MAP_SIZE, MAP_SIZE);
    pkt = StoryMap_WriteBack(pkt);
#endif
    for (i = 0; i < MAP_POINTS; i++) {
        if (map->point[i].isUsed) {
            pkt = StoryMap_WriteMark(pkt, &map->point[i], 1.0f);
        }
    }
    if (gStory.run.flags & STORY_RUN_ENEMY) {
        pkt = StoryMap_WriteMark(pkt, &map->other, 1.0f);
    }
    pkt = StoryMap_WriteMark(pkt, &map->player, 1.0f);
#ifndef BT2_PC
    pkt = StoryMap_WriteScreen(pkt);
#endif
    VifList_End(pkt);
}

void StoryWindows_Reset(void) {
    StoryWindows *windows = &gStory.windows;

    MapInfo_Reset();
    memset(windows, 0, sizeof(StoryWindows));
    windows->help = -1;
    windows->point = -1;
    windows->oldHelp = -1;
    windows->oldPoint = -1;
}

void StoryMap_InitTex(void) {
    u32 *archive = *(u32 **)gBattle->unk28;

    archive += archive[MAP_TEX_PART] >> 2;
    gStoryMapTex = (PictureTex *)archive;
    TexFile_Fix(&gStoryMapTex, archive, archive);
}

void StoryWindows_Update(void) {
    StoryMap_Update();
}

void StoryWindows_Draw(void) {
    StoryMap_Draw();
}

/* The sounds of a scene: loaded, changed between two scenes, and read while a script runs. */

s32 StorySoundTask_Load(StorySoundTask *task) {
    BattleWork *work = gBattle;
    StoryRun *run;
    s32 idx;

    switch (task->state) {
        case 0:
            run = task->run;
            work->unk10 = File_QueueAdd(FILE_SOUND_COMMON, NULL, 1);
            if (run->sound == 0) {
                run->sound = FILE_SOUND_STAGE;
            }
            run->soundLoaded = run->sound;
            task->stageFile = run->soundLoaded;
            if (task->stageFile > 0) {
                work->unk14 = File_QueueAdd(task->stageFile, work->unk14, 0);
            }
            if (run->voiceChara != 0 && gStory.scene.kind == STORY_SCENE_MAP) {
                idx = (run->voiceChara - FILE_MODEL) / 9;
                run->voice = VOICE_FILE(idx);
            } else {
                run->voice = VOICE_FILE(0);
            }
            run->voiceLoaded = run->voice;
            task->voiceFile = run->voiceLoaded;
            if (task->voiceFile > 0) {
                work->unkC = File_QueueAdd(task->voiceFile, work->unkC, 0);
            }
            File_QueueStep(1);
            task->state++;
            return 0;
        case 1:
            if (!File_QueueStep(0)) {
                return 0;
            }
            task->state++;
            /* fallthrough */
        case 2:
            memset(gBattle->unk90, 0, sizeof(gBattle->unk90));
            gBattle->unkA0 = 0;
            gBattle->unkA8 = 0;
            SndBank_SetLoopBits(work->unk10, (u8 *)gBattle->unk90);
            if (task->voiceFile > 0) {
                SndBank_SetLoopBits(work->unkC, (u8 *)&gBattle->unkA0);
            }
            SpuMem_Push();
            Sound_LoadBankStep(0, work->unk10, 0);
            task->state++;
            break;
        case 3:
            if (!Sound_IsSending()) {
                break;
            }
            Mem_Free(work->unk10);
            if (task->stageFile > 0) {
                Sound_LoadBankStep(0, work->unk14, 0);
                task->state = 4;
                break;
            }
            if (task->voiceFile > 0) {
                Sound_LoadBankStep(0, work->unkC, 0);
                task->state = 5;
                break;
            }
            return 1;
        case 4:
            if (!Sound_IsSending()) {
                break;
            }
            if (task->voiceFile > 0) {
                Sound_LoadBankStep(0, work->unkC, 0);
                task->state = 5;
                break;
            }
            return 1;
        case 5:
            if (!Sound_IsSending()) {
                break;
            }
            return 1;
        default:
            return 1;
    }
    return 0;
}

void StorySound_LoadAll(StoryRun *run) {
    StorySoundTask task;

    task.state = 0;
    task.commonFile = FILE_SOUND_COMMON;
    task.stageFile = -1;
    task.voiceFile = -1;
    task.unk10 = -1;
    task.run = run;
    TaskQueue_Add(&task, StorySoundTask_Load, 0);
}

s32 StorySoundTask_Change(StorySoundTask *task) {
    BattleWork *work = gBattle;
    StoryRun *run;
    s32 isFirst;
    s32 idx;

    switch (task->state) {
        case 0:
            run = task->run;
            isFirst = 1;
            if (run->sound == 0 || run->soundLoaded == run->sound) {
                task->stageFile = -1;
            } else {
                run->soundLoaded = run->sound;
                task->stageFile = run->sound;
            }
            if (task->stageFile > 0) {
                work->unk14 = File_QueueAdd(task->stageFile, work->unk14, isFirst);
                isFirst = 0;
            }
            if (gStory.scene.kind == STORY_SCENE_MAP && run->voiceChara != 0) {
                idx = (run->voiceChara - FILE_MODEL) / 9;
                run->voice = VOICE_FILE(idx);
            } else {
                run->voice = run->voiceLoaded;
            }
            if (run->voiceLoaded == run->voice) {
                task->voiceFile = -1;
            } else {
                run->voiceLoaded = run->voice;
                task->voiceFile = run->voice;
            }
            if (task->voiceFile > 0) {
                work->unkC = File_QueueAdd(task->voiceFile, work->unkC, isFirst);
                isFirst = 0;
            }
            if (isFirst) {
                return 1;
            }
            File_QueueStep(1);
            task->state++;
            break;
        case 1:
            if (!File_QueueStep(0)) {
                break;
            }
            task->state++;
            break;
        case 2:
            if (task->stageFile > 0) {
                task->state = 3;
                Sound_RequestSwap(2, work->unk14);
                return 0;
            }
            task->state = 4;
            Sound_RequestSwap(3, work->unkC);
            return 0;
        case 3:
            if (!Sound_IsSwapOver()) {
                break;
            }
            if (task->voiceFile > 0) {
                task->state = 4;
                Sound_RequestSwap(3, work->unkC);
                break;
            }
            return 1;
        case 4:
            if (!Sound_IsSwapOver()) {
                break;
            }
            gBattle->unkA0 = 0;
            SndBank_SetLoopBits(work->unkC, (u8 *)&gBattle->unkA0);
            return 1;
        default:
            return 1;
    }
    return 0;
}

void StorySound_Change(StoryRun *run, s32 voiceFile) {
    StorySoundTask task;

    task.state = 0;
    task.commonFile = -1;
    task.stageFile = -1;
    if (voiceFile <= 0) {
        voiceFile = -1;
    }
    task.voiceFile = voiceFile;
    task.run = run;
    TaskQueue_Add(&task, StorySoundTask_Change, 0);
}

/* The script says what it needs before its scene is loaded. */
s32 StoryScriptTask_Load(StoryScriptTask *task) {
    StoryRun *run;

    switch (task->state) {
        case 0:
            run = task->run;
            Battle_SetFlagA8();
            run->thread = Gsc_Start(run->script, FILE_PART_WAIT);
            while (Gsc_IsRunning(run->thread)) {
                Gsc_Step();
            }
            if (!Battle_IsFlagA8Clear()) {
                return 1;
            }
            File_QueueStep(1);
            task->state++;
            break;
        case 1:
            if (File_QueueStep(0)) {
                return 1;
            }
            break;
        default:
            return 1;
    }
    return 0;
}

void StoryScript_LoadFiles(StoryRun *run) {
    StoryScriptTask task;

    task.state = 0;
    task.run = run;
    run->voiceChara = 0;
    run->sound = 0;
    TaskQueue_Add(&task, StoryScriptTask_Load, 0);
}

void StorySound_Load(StoryRun *run, s32 unused) {
    if (run->flags & STORY_RUN_1) {
        StorySound_Change(run, VOICE_FILE(0));
    } else {
        StorySound_LoadAll(run);
        run->flags |= STORY_RUN_1;
    }
}

/* The scenes */

s32 Story_CountCharas(void) {
    return CharaModel_CountUsed();
}

void Story_Init(void) {
    BattleWork *work = gBattle;
    s32 file;
    void *data;

    gBattle->flags &= ~0x8000;
    gBattle->flags &= ~0x100;
    gBattle->flags &= ~0x800;
    gBattle->flags &= ~0x1000;
    gBattle->flags &= ~0x2000;
    gBattle->flags &= ~0x200;
    gBattle->flags &= ~0x400;
    gBattle->flags &= ~1;
    gBattle->flags &= ~2;
    work->unkC = Mem_Alloc(0x74800);
    work->unk14 = Mem_Alloc(0x32000);
    Adx_StopAll();
    Sound_StopAll();
    TaskQueue_Init();
    ModelLoad_Clear();
    StageFile_Init();
    SceneCam_Init();
    ModelLoad_Init(2);
    CharaWork_Init(2);
    PostFx_Init();
    CamAnim_Init();
    Packet_Init();
    Gsc_Init(gDemoCmds);
    Demo_Init();
    Story_ClearRun();
    Curtain_Reset();
    work->unk24 = File_Load(FILE_COMMON);
    StoryMenu_Init();
    file = FILE_MAP_INFO;
    if (gStory.run.isNamek == 1) {
        file = FILE_MAP_INFO_NAMEK;
    }
    *(void **)work->unk28 = Mem_Alloc(0x7D000);
    data = File_Load(file);
    MapInfo_Init(data, *(void **)work->unk28);
    Mem_Free(data);
    StoryMap_InitTex();
}

void Story_Term(void) {
    BattleWork *work = gBattle;

    StoryMenu_Exit();
    MapInfo_Term();
    Gsc_Term();
    CamAnim_Term();
    Packet_Term();
    PostFx_Term();
    CharaWork_Term();
    SceneCam_Term();
    StageFile_Term();
    ModelLoad_Term();
    TaskQueue_Term();
    Curtain_Reset();
    Battle_ClearFlagA8();
    Sound_FreeBank();
    Sound_FreeBank();
    Sound_FreeBank();
    SpuMem_Pop();
    Sound_StopAll();
    Adx_StopAll();
    Mem_Free(work->unkC);
    Mem_Free(work->unk14);
    Mem_Free(work->unk24);
    Mem_Free(*(void **)work->unk28);
    VifList_Reset();
    gBattle->flags &= ~8;
}

/* 1 on the way there, 2 on the way back (guess). */
s32 Story_CheckRetry(void) {
    StoryRun *run = &gStory.run;
    StoryScene *scene = &gStory.scene;

    if (scene->retryKind == 1) {
        if (run->file == scene->retryNext) {
            return 1;
        }
    } else if (scene->retryKind == 2) {
        if (run->oldFile == scene->retryNext) {
            return 2;
        }
    }
    return 0;
}

/* Returns 1 when the scene was only a script that is over already. */
s32 Story_LoadScene(void) {
    StoryRun *run = &gStory.run;
    StoryScene *scene = &gStory.scene;
    s32 file;

    Adx_StopAll();
    run->isPointChosen = 0;
    run->isCamFree = 0;
    if (Story_CheckRetry()) {
        file = scene->retryFile;
    } else {
        file = run->file;
    }
    run->scriptFile = File_Load(file);
    run->script = Gsc_Load(run->scriptFile);
    StoryScene_Reset(file, run->point);
    if (run->point != -1) {
        run->oldPoint = run->point;
    }
    run->point = -1;
    Story_ClearFlags();
    gBattle->flags &= ~SCENE_FLAG_MAP;
    gBattle->flags &= ~SCENE_FLAG_VISIT;
    gBattle->flags &= ~SCENE_FLAG_CHARA;
    switch (scene->kind) {
        case STORY_SCENE_0:
            run->funcs = &gStorySceneFuncs[0];
            break;
        case STORY_SCENE_MAP:
            gBattle->flags |= SCENE_FLAG_MAP;
            run->funcs = &gStorySceneFuncs[1];
            run->nextFile = run->file;
            break;
        case STORY_SCENE_2:
            gBattle->flags |= SCENE_FLAG_VISIT;
            run->funcs = &gStorySceneFuncs[2];
            break;
        case STORY_SCENE_3:
            gBattle->flags |= SCENE_FLAG_VISIT;
            run->funcs = &gStorySceneFuncs[3];
            break;
        case STORY_SCENE_4:
            gBattle->flags |= SCENE_FLAG_CHARA;
            run->funcs = &gStorySceneFuncs[4];
            break;
    }
    TaskQueue_Clear();
    StoryScript_LoadFiles(run);
    StorySound_Load(run, scene->kind);
    Loading_RunSequence();
    Demo_FinishLoad();
    run->thread = Gsc_Start(run->script, PART_START);
    while (Gsc_IsRunning(run->thread)) {
        Gsc_Step();
    }
    gStory.run.flags &= ~STORY_RUN_100;
    gStory.run.flags &= ~STORY_RUN_200;
    if (scene->next == STORY_NEXT_3) {
        gStory.run.flags |= STORY_RUN_ENEMY;
        if (scene->openPoints & 1) {
            scene->openPoints &= ~1;
        }
    }
    if (scene->next == STORY_NEXT_2) {
        run->funcs = &gStorySceneFuncs[0];
        Gsc_Step();
        Demo_Update();
        Story_FreeScene();
        Story_GoOn();
        return 1;
    }
    run->thread = Gsc_StartFirst(run->script);
    if (Stage_IsUsed()) {
        EftDemo_SetId(file);
        BtlScene_SetCharCount(Story_CountCharas());
        BtlScene_Init(2);
    }
    return 0;
}

void Story_FreeScene(void) {
    StoryRun *run = &gStory.run;
    const StorySceneFuncs *funcs = run->funcs;

    VifList_Reset();
    if (Stage_IsUsed()) {
        BtlScene_Term();
    }
    StageFile_Free();
    SceneCam_Free();
    Demo_Term();
    Gsc_Unload(run->script);
    if (run->scriptFile != NULL) {
        Mem_Free(run->scriptFile);
    }
    if (funcs->free != NULL) {
        funcs->free();
    } else {
        CharaModel_FreeAll();
        ModelLoad_FreeAll();
    }
    run->scriptFile = NULL;
}

void Story_RunScene(void) {
    StoryRun *run = &gStory.run;
    const StorySceneFuncs *funcs = run->funcs;
    s32 isOver = 0;
#ifdef BT2_PC
    s32 stepKind = PC_SETTINGS->stepKind;

    PC_SETTINGS->stepKind = PC_STEP_SCENE;
#endif

    if (funcs->begin != NULL) {
        funcs->begin();
    }
    gBattle->flags &= ~BATTLE_FLAG_100;
    Curtain_Start(0, 1, 1.0f);
    StoryWindows_Reset();
    Story_InitBattle();
    do {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        if (funcs->update != NULL) {
            funcs->update();
        }
        if (!(gBattle->flags & BATTLE_FLAG_100)) {
            Gsc_Step();
            Demo_Update();
        }
        SceneModel_UpdateAll();
        if (gBattle->unk4 != NULL) {
            BtlScene_Update();
            BtlScene_PostUpdate();
        }
        if (Stage_IsUsed()) {
            Stage_Update();
        }
        PostFx_Update();
        if (CamAnim_CheckOn()) {
            CamAnim_Update();
        }
        if (gBattle->flags & SCENE_FLAG_CHARA) {
            StoryChara_UpdateAll();
        }
        if (Stage_IsUsed()) {
            Stage_MarkSeen(gCamera);
            Stage_Draw(gCamera);
        }
        PostFx_DrawStage();
        if (Stage_IsUsed()) {
            Stage_DrawFar(gCamera);
        }
        CharaDraw_Update();
        CharaDraw_SetViews(0, -1, 0.0f);
        CharaDraw_Draw(0);
        PostFx_UpdateFade();
        if (Stage_IsUsed()) {
            BtlScene_Draw(1);
            Packet_Send();
        }
        PostFx_DrawViews();
        MapInfo_Draw();
        if (funcs->draw != NULL) {
            funcs->draw();
        }
        Gsc_Draw();
        Demo_Draw();
        StoryMenu_Draw();
        Text_Draw();
        PostFx_DrawLast();
        Gfx_WaitFrame();
        if (funcs->isOver != NULL) {
            if (funcs->isOver()) {
                isOver = 1;
            }
        } else if (!Gsc_IsRunning(run->thread)) {
            isOver = 1;
        }
    } while (!isOver);
    if (funcs->end != NULL) {
        funcs->end();
    }
    if (Battle_GetResultFlag3() && !Battle_GetResultFlag14()) {
        gStory.run.flags |= STORY_RUN_20000;
    }
    Adx_StopAll();
#ifdef BT2_PC
    PC_SETTINGS->stepKind = stepKind;
#endif
}

/* Chooses the next scene. Returns 0 when a battle or the end of the chapter comes first. */
s32 Story_GoOn(void) {
    StoryScene *scene = &gStory.scene;
    StoryRun *run = &gStory.run;

    if (scene->kind == STORY_SCENE_4) {
        scene->retryKind = 0;
        if (gStoryIsRetry) {
            gStoryIsRetry = 0;
            return 0;
        }
        return 1;
    }
    gStoryIsRetry = 0;
    switch (scene->next) {
        case STORY_NEXT_0:
            if (scene->kind == STORY_SCENE_3) {
                Story_SetFile(run->nextFile);
            }
            return 1;
        case STORY_NEXT_BATTLE:
            run->result = scene->kind;
            if (scene->nextFile == -1) {
                Story_SetFile(run->nextFile);
            } else {
                Story_SetFile(scene->nextFile);
            }
            if (Story_CheckRetry() == 2) {
                gStoryIsRetry = 1;
                return 1;
            }
            return 0;
        case STORY_NEXT_6:
            gStory.run.flags |= STORY_RUN_20000;
            return 0;
        case STORY_NEXT_2:
        case STORY_NEXT_3:
        case STORY_NEXT_4:
            Story_SetFile(scene->nextFile);
            return 1;
        case STORY_NEXT_1:
            return 1;
    }
    return 0;
}

/* Until a battle comes or the player stops. */
s32 Story_RunScenes(void) {
    s32 isDone = 0;
    s32 isChapterOver;

    Story_Init();
    do {
        isChapterOver = 0;
        gBattle->flags |= 8;
        while (Story_LoadScene()) {
        }
        Story_RunScene();
        func_00298158(1);
        Story_FreeScene();
        gBattle->flags &= ~8;
        if (Story_IsStopped()) {
            break;
        }
        if (StoryChapter_IsOver()) {
            isChapterOver = 1;
        }
        if (!Story_GoOn()) {
            isDone = 1;
        }
        if (isChapterOver) {
            StoryChapter_GoNext();
            if (gStory.story == 20 && gStory.chapter == gStoryInfo[20].chapterNum) {
                Film_PlayEnding();
            }
            func_00298158(0);
            SaveScreen_Run();
            func_00298158(1);
        }
    } while (isDone != 1);
    Story_Term();
    return 1;
}

void Story_ChooseTeam(void) {
    gBattle->flags = 0;
    func_00298158(0);
    TeamSelect_Run();
    func_00298158(1);
}

/* The battle was given up: back to the map. */
void Story_GoBack(void) {
    StoryRun *run = &gStory.run;

    run->isPassed = 0;
    run->file = run->nextFile;
    run->oldFile = run->nextFile;
}

void Story_GiveReward(void) {
    StoryWork *story = &gStory;
    StoryRun *run = &gStory.run;
    s32 isLast = 0;

    if (story->chapter + 1 == gStoryInfo[story->story].chapterNum) {
        isLast = run->result == STORY_SCENE_2;
    }
    func_00298158(0);
    if (!Reward_Run(isLast)) {
        Story_GoBack();
    }
    func_00298158(1);
}

s32 Story_Loop(void) {
    do {
        Story_RunScenes();
        if (Story_IsStopped()) {
            break;
        }
        Story_ChooseTeam();
        Battle_Main(0);
        if (Story_IsStopped()) {
            break;
        }
        Story_GiveReward();
    } while (1);
    return 1;
}

void Story_Reset(void) {
    StoryRun *run = &gStory.run;
    StoryWork *story = &gStory;
    s32 num = 0;
    s32 i = 0;

    memset(run, 0, sizeof(StoryRun));
    memset(&gStory.scene, 0, sizeof(StoryScene));
    if (story->chapter < 0) {
        story->chapter = 0;
        run->file = story->story + SCRIPT_OPENING;
    } else {
        for (;; i++) {
            run->mapFile = gStoryInfo[i].mapFile;
            run->isNamek = gStoryInfo[i].isNamek;
            if (i == story->story) {
                break;
            }
            num += gStoryInfo[i].chapterNum * STORY_PARTS;
        }
        num += story->chapter * STORY_PARTS;
        num += SCRIPT_FIRST;
        run->file = num;
    }
}

s32 StoryScript_Find(s32 file, s32 *story, s32 *chapter, s32 *part) {
    s32 num = 0;
    s32 no;
    s32 first;
    s32 chapterNo;
    s32 partNo;

    if (file < 0x54) {
        no = 0;
        first = 0x21;
    } else if (file < 0x5D) {
        no = 1;
        first = 0x54;
    } else if (file < 0x66) {
        no = 2;
        first = 0x5D;
    } else if (file < 0x6F) {
        no = 3;
        first = 0x66;
    } else if (file < 0xAB) {
        no = 4;
        first = 0x6F;
    } else if (file < 0xB4) {
        no = 5;
        first = 0xAB;
    } else if (file < 0xC3) {
        no = 6;
        first = 0xB4;
    } else if (file < 0xD8) {
        no = 7;
        first = 0xC3;
    } else if (file < 0xE1) {
        no = 8;
        first = 0xD8;
    } else if (file < 0x129) {
        no = 9;
        first = 0xE1;
    } else if (file < 0x138) {
        no = 10;
        first = 0x129;
    } else if (file < 0x14D) {
        no = 11;
        first = 0x138;
    } else if (file < 0x156) {
        no = 12;
        first = 0x14D;
    } else if (file < 0x16E) {
        no = 13;
        first = 0x156;
    } else if (file < 0x1AD) {
        no = 14;
        first = 0x16E;
    } else if (file < 0x1BF) {
        no = 15;
        first = 0x1AD;
    } else if (file < 0x1E0) {
        no = 16;
        first = 0x1BF;
    } else if (file < 0x1F5) {
        no = 17;
        first = 0x1E0;
    } else if (file < 0x204) {
        no = 18;
        first = 0x1F5;
    } else if (file < 0x216) {
        no = 19;
        first = 0x204;
    } else if (file < 0x228) {
        no = 20;
        first = 0x216;
    } else if (file < 0x243) {
        no = 21;
        first = 0x228;
    } else if (file < 0x25E) {
        no = 22;
        first = 0x243;
    } else if (file < 0x273) {
        no = 23;
        first = 0x25E;
    } else if (file < 0x28E) {
        no = 24;
        first = 0x273;
    } else {
        if (story != NULL) {
            *story = -1;
        }
        if (chapter != NULL) {
            *chapter = -1;
        }
        if (part != NULL) {
            *part = -1;
        }
        return 0;
    }
    while (first != file) {
        first++;
        num++;
    }
    chapterNo = num / STORY_PARTS;
    partNo = num % STORY_PARTS;
    if (story != NULL) {
        *story = no;
    }
    if (chapter != NULL) {
        *chapter = chapterNo;
    }
    if (part != NULL) {
        *part = partNo;
    }
    return 1;
}

s32 Story_Begin(void) {
    StoryRun *run = &gStory.run;
    StoryWork *story = &gStory;

    memset(run, 0, sizeof(StoryRun));
    story->story = gGameWork->unk2C.story;
    story->chapter = gGameWork->unk2C.chapter;
    Story_Reset();
    return 1;
}

void Story_End(void) {
}

s32 Story_IsStopped(void) {
    return (gStory.run.flags & (STORY_RUN_QUIT | STORY_RUN_20000)) != 0;
}

void Story_ClearFlags(void) {
    StoryRun *run = &gStory.run;

    run->flags &= 0xFFFFFF;
}

void Story_ClearRun(void) {
    StoryRun *run = &gStory.run;

    run->flags &= ~STORY_RUN_1;
    run->flags &= ~STORY_RUN_100;
    run->flags &= ~STORY_RUN_200;
    Story_ClearFlags();
}

s32 StorySound_FindFile(s32 stage) {
    s32 list[44][2] = {
        { 0x3E07, 0x33D5 },
        { 0x3E08, 0x33D5 },
        { 0x9A3, 0x33DD },
        { 0x9A4, 0x33DD },
        { 0x9A5, 0x33DD },
        { 0x9A6, 0x33DD },
        { 0x9A7, 0x33DD },
        { 0x9A8, 0x33E0 },
        { 0x9A9, 0x33D5 },
        { 0x9AA, 0x33DD },
        { 0x9AB, 0x33D4 },
        { 0x9AC, 0x33D5 },
        { 0x9AD, 0x33DE },
        { 0x9AE, 0x33DF },
        { 0x9AF, 0x33E2 },
        { 0x9B0, 0x33D8 },
        { 0x9B1, 0x33DA },
        { 0x9B2, 0x33D9 },
        { 0x9B3, 0x33DC },
        { 0x9B4, 0x33DB },
        { 0x9B5, 0x33D4 },
        { 0x9B7, 0x33D4 },
        { 0x9C2, 0x33D5 },
        { 0x9C3, 0x33D5 },
        { 0x9C4, 0x33D5 },
        { 0x9C5, 0x33D5 },
        { 0x9C6, 0x33D5 },
        { 0x9C7, 0x33D5 },
        { 0x9C8, 0x33D5 },
        { 0x9C9, 0x33D5 },
        { 0x9CA, 0x33D5 },
        { 0x9CB, 0x33D5 },
        { 0x9CC, 0x33D5 },
        { 0x9CE, 0x33D5 },
        { 0x9B8, 0x33D5 },
        { 0x9B9, 0x33D5 },
        { 0x9BA, 0x33D5 },
        { 0x9BB, 0x33D5 },
        { 0x9BC, 0x33DE },
        { 0x9BD, 0x33D5 },
        { 0x9BE, 0x33D5 },
        { 0x9BF, 0x33D5 },
        { 0x9C0, 0x33D5 },
        { 0x9C1, 0x33D5 },
    };
    s32 i;

    for (i = 0; i < 44; i++) {
        if (stage == list[i][0]) {
            return list[i][1];
        }
    }
    return 0x33D4;
}

s32 StoryChapter_IsOver(void) {
    StoryScene *scene = &gStory.scene;
    StoryRun *run = &gStory.run;
    s32 part;

    switch (scene->kind) {
        case STORY_SCENE_0:
        case STORY_SCENE_MAP:
        case STORY_SCENE_3:
            run->isPassed = 0;
            break;
        case STORY_SCENE_2:
            StoryScript_Find(run->file, NULL, NULL, &part);
            if (part != 2) {
                break;
            }
            if (scene->retryKind == 2) {
                run->isPassed = 1;
                break;
            }
            run->isPassed = 0;
            return 1;
        case STORY_SCENE_4:
            if (!run->isPassed) {
                break;
            }
            run->isPassed = 0;
            return 1;
    }
    return 0;
}

static inline void Story_KeepFound(void) {
    StoryScene *scene = &gStory.scene;
    StoryWork *work = &gStory;

    work->found = scene->found;
}
static inline void Story_KeepFound2(StoryRun *run) {
    *(StoryFound *)((u8 *)run - 0x4C) = *(StoryFound *)((u8 *)run + 0x36C);
}
static inline void Story_KeepFound3(StoryWork *work) {
    work->found = gStory.scene.found;
}
static inline void Story_KeepFound4(StoryWork *work) {
    work->found = work->scene.found;
}

s32 StoryChapter_GoNext(void) {
    StoryRun *run = &gStory.run;
    StoryWork *work = &gStory;
    s32 story;
    s32 chapter;
    s32 part;

    if (work->chapter + 1 == gStoryInfo[work->story].chapterNum) {
        work->run.flags |= STORY_RUN_NEXT;
        work->chapter++;
        work->found = work->scene.found;
        return 1;
    } else {
        StoryScript_Find(run->file, &story, &chapter, &part);
        if (part == 0 || chapter + 1 == gStoryInfo[story].chapterNum) {
            work->story = story;
            work->chapter = chapter;
            work->found = work->scene.found;
        }
    }
    return 1;
}

s32 Story_IsCamFree(void) {
    return gStory.run.isCamFree;
}

void Story_SetCamFree(u8 isFree) {
    gStory.run.isCamFree = isFree;
}

void Story_SetFile(s32 file) {
    StoryRun *run = &gStory.run;

    run->oldFile = run->file;
    run->file = file;
}

/* The menu of the battle serves as the pause menu. */
void Story_InitBattle(void) {
    StoryScene *scene = &gStory.scene;

    Battle_ClearSetup();
    if (scene->kind == STORY_SCENE_MAP || scene->kind == STORY_SCENE_3) {
        Battle_SetSetup(7, 0, 0, 0, 0, 0);
    } else {
        Battle_SetSetup(8, 0, 0, 0, 0, 0);
    }
    BattleMenu_Reset();
}

void StoryMenu_Init(void) {
    BattleMenu_Init(0);
}

void StoryMenu_Exit(void) {
    BattleMenu_Exit();
}

/* Returns 1 when the player leaves the story. */
s32 StoryMenu_Update(void) {
    if (!BattleMenu_Update(0, 0) && BattlePlayers_CheckPause(&gStoryPlayers)) {
        gBattle->flags ^= BATTLE_FLAG_100;
        Adx_PauseVoices();
    }
    return Battle_GetResultFlag3() != 0;
}

void StoryMenu_Draw(void) {
    if (Menu_IsDirty()) {
        Menu_Draw();
    }
}

/* `point`: the place that was visited; negative: none. */
void StoryScene_Reset(s32 file, s32 point) {
    StoryScene *scene = &gStory.scene;
    s32 story = scene->story;
    s32 chapter = scene->chapter;
    s32 pointFile;
    s32 isMain;
    s32 open = 0;
    s32 main = 0;
    s32 kind;
    s32 i;

    kind = StoryScene_GetKind(file);
    switch (kind) {
        case STORY_SCENE_0:
            StoryScript_GetChapter(&story, &chapter, file);
            break;
        case STORY_SCENE_MAP:
            for (i = 0; i < 32; i++) {
                StoryPoint_Read(i, &pointFile, &isMain);
                if (pointFile != 0) {
                    open |= 1 << i;
                }
                if (isMain) {
                    main |= 1 << i;
                }
            }
            StoryScript_GetChapter(&story, &chapter, file);
            break;
        case STORY_SCENE_2:
            StoryScript_GetChapter(&story, &chapter, file);
            break;
        case STORY_SCENE_3:
        case STORY_SCENE_4:
            break;
    }
    if (kind != STORY_SCENE_4) {
        scene->next = 0;
        memset(&scene->nextFile, 0, 12);
        memset(&scene->rule, 0, sizeof(scene->rule));
        memset(scene->enemy, 0, sizeof(scene->enemy));
    }
    if (scene->story != story || scene->chapter != chapter) {
        scene->retryKind = 0;
        scene->retryFile = 0;
        scene->retryNext = 0;
        scene->newPoints = 0;
        scene->mainPoints = 0;
        scene->donePoints = 0;
        scene->openPoints = 0;
        memset(scene->own, 0, sizeof(scene->own));
    }
    if (point >= 0) {
        scene->donePoints |= 1 << point;
    }
    scene->kind = kind;
    scene->openPoints = open;
    scene->newPoints = open & ~(main & scene->donePoints);
    scene->mainPoints = main;
    scene->story = story;
    scene->chapter = chapter;
    scene->unk30C = 0;
}

s32 StoryScene_GetKind(s32 file) {
    s32 kind = 0;

    if (file < SCRIPT_FIRST) {
        kind = 0;
    } else if (file < SCRIPT_PLACE) {
        kind = STORY_SCENE_2;
    } else if (file < SCRIPT_VISIT) {
        kind = STORY_SCENE_4;
    } else if (file < SCRIPT_OPENING) {
        kind = STORY_SCENE_3;
    } else if (file < SCRIPT_OPENING + STORY_NUM) {
        kind = STORY_SCENE_0;
    }
    if (kind == STORY_SCENE_2 && (file - SCRIPT_FIRST) % STORY_PARTS == 0) {
        kind = STORY_SCENE_MAP;
    }
    return kind;
}

/* The part of the script for a place says through a command what is there. */
void StoryPoint_Read(s32 point, s32 *file, s32 *isMain) {
    StoryScene *scene = &gStory.scene;
    StoryRun *run = &gStory.run;
    s32 part = point + PART_POINT;
    s32 hasBalls;
    s32 i;
    void *thread;

    scene->pointFile = 0;
    scene->isMainPoint = 0;
    scene->unk308 = 0;
    if (run->isNamek) {
        part = point + PART_POINT_NAMEK;
        scene->unk308 = 0;
    }
    hasBalls = 1;
    for (i = 0; i < 7; i++) {
        if (gSaveData->unk24C0[i].unk2 <= 0) {
            hasBalls = 0;
            break;
        }
    }
    switch (part) {
        case PART_POINT:
            if (hasBalls) {
                scene->pointFile = SCRIPT_WISH;
                scene->isMainPoint = 0;
            }
            break;
        case PART_POINT_NAMEK:
            if (hasBalls) {
                scene->pointFile = SCRIPT_WISH_NAMEK;
                scene->isMainPoint = 0;
            }
            break;
        default:
            if (Gsc_HasPart(run->script, part)) {
                thread = Gsc_Start(run->script, part);
                while (Gsc_IsRunning(thread)) {
                    Gsc_Step();
                }
            }
            break;
    }
    if (file != NULL) {
        *file = scene->pointFile;
    }
    if (isMain != NULL) {
        *isMain = scene->isMainPoint;
    }
}

s32 StoryPoint_GetFile(s32 point) {
    s32 file;

    StoryPoint_Read(point, &file, NULL);
    return file;
}

s32 StoryVisit_GetPart(s32 idx) {
    return Demo_GetValue(idx);
}

void StoryItem_SetFound(s32 item) {
    StoryScene *scene = &gStory.scene;
    s32 *found = scene->found.bits;

    if (item >= ITEM_BALL) {
        if (item < ITEM_BALL + 7 || item == ITEM_ZENI) {
            return;
        }
    }
    found[item / 32] |= 1 << item;
}

/* The dragon balls that are missing and the money appear at random. */
s32 StoryItem_IsFound(s32 item, s32 num) {
    s32 isFound = 0;
    StoryScene *scene = &gStory.scene;
    s32 *found = scene->found.bits;

    switch (item) {
        case ITEM_ZENI:
            if (num <= 1000) {
                isFound = rand() % 6 != 0;
            }
            break;
        case ITEM_BALL ... ITEM_BALL + 6:
            isFound = gSaveData->unk1F30[item].unk2 > 0;
            if (!isFound) {
                if (gSaveData->unk24C0[25].unk2 > 0) {
                    isFound = rand() % 6 != 0;
                } else {
                    isFound = rand() % 3 != 0;
                }
            }
            break;
        default: {
            s32 word = item / 32;
            s32 bit = 1 << item;

            isFound = (found[word] & bit) != 0;
            break;
        }
    }
    return isFound;
}

TeamOwn *StoryTeam_GetOwn(void) {
    StoryScene *scene = &gStory.scene;
    TeamOwn *own = scene->own;
    s32 i;

    for (i = 0; i < 5; i++, own++) {
        if (own->unk0 != 0) {
            s32 idx = own->unk0 - FILE_MODEL;

            own->id = idx / 9;
            own->color = idx % 9;
        }
    }
    return scene->own;
}

s32 StoryTeam_CountOwn(void) {
    StoryScene *scene = &gStory.scene;
    s32 i;

    for (i = 0; i < 5; i++) {
        if (scene->own[i].unk0 == 0) {
            return i;
        }
    }
    return i;
}

TeamEnemy *StoryTeam_GetEnemy(void) {
    StoryScene *scene = &gStory.scene;
    TeamEnemy *enemy = scene->enemy;
    s32 i;

    for (i = 0; i < 5; i++, enemy++) {
        if (enemy->unk0 != 0) {
            s32 idx = enemy->unk0 - FILE_MODEL;

            enemy->id = idx / 9;
            enemy->color = idx % 9;
        }
    }
    return scene->enemy;
}

s32 StoryTeam_CountEnemy(void) {
    StoryScene *scene = &gStory.scene;
    TeamEnemy *enemy = scene->enemy;
    s32 i;

    for (i = 0; i < 5; i++, enemy++) {
        if (enemy->unk0 == 0) {
            return i;
        }
    }
    return i;
}

TeamRule *StoryTeam_GetRule(void) {
    StoryScene *scene = &gStory.scene;

    return &scene->rule;
}

/* How high the player can fly over the map; upwards is negative. */
f32 StoryField_GetTop(void) {
    f32 top = -120.0f;

    if (gStory.run.isNamek) {
        top = -150.0f;
    }
    return top;
}
