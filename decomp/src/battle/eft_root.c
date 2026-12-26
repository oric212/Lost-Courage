#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/bubble.h"
#include "gfx/cloud.h"
#include "gfx/edge_wall.h"
#include "gfx/geyser.h"
#include "gfx/smoke.h"
#include "gfx/snow.h"
#include "gfx/spray.h"
#include "gfx/storm.h"
#include "gfx/surface.h"
#include "gfx/water.h"
#include "gfx/weather.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The effects that belong to a stage: which of them exist depends on the stage's file and settings. */

#define STAGE_EFT_MAX 11
#define STAGE_EFT_VISIBLE 0x2

typedef struct {
    EftGroup *group;
    EftTask *parent;
    s32 flags;
} StageEft; /* 0xC */

typedef struct {
    EftClass *cls;
    s32 kind; /* above 0: a number of the stage's settings, below: see StageEft_IsKindUsed */
} StageEftEntry;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftHeap_Reset(s32 heap);
void EftHeap_SetCur(s32 heap);
s32 EftHeap_GetCur(void);
void StageFx_LoadColor(void);
void EftTask_DeleteGroup(EftTask *parent);
f32 Stage_GetRadius(void);
f32 Stage_GetTop(void);
s32 Stage_HasFx(s32 kind);
s32 Stage_HasFlag10(void);
void FxFade_GetColor(s32 *color);


EftClass gStageEftClass = { StageEft_Update, StageEft_Init, StageEft_Term };
StageEftEntry gStageEftTable[STAGE_EFT_MAX] = {
    { &gCloudClass, 4 },   { &gWeatherClass, 6 },    { &gSurfaceClass, -3 }, { &gSmokeSetClass, 11 },
    { &gSpraySetClass, 12 },   { &gGeyserSetClass, 10 }, { &gEdgeWallSetClass, -2 }, { &gStormClass, -4 },
    { &gSnowClass, -5 },    { &gWaterClass, 7 },       { &gBubbleClass, 7 },
};
StageEft *gStageEft = NULL;

void StageEft_Restart(void) {
    BtlScene_FreeLayer0();
    BtlScene_CreateLayer0();
    StageFx_LoadColor();
}

void StageEft_Clear(void) {
    BtlScene_Reset(0);
    StageEft_FreeTasks();
}

s32 StageEft_IsVisible(void) {
    s32 isVisible = 0;

    if (gStageEft != NULL) {
        isVisible = (gStageEft->flags >> 1) & 1;
    }
    return isVisible;
}

void StageEft_SetVisible(u8 isVisible) {
    if (gStageEft != NULL) {
        if (isVisible) {
            gStageEft->flags |= STAGE_EFT_VISIBLE;
        } else {
            gStageEft->flags &= ~STAGE_EFT_VISIBLE;
        }
    }
}

void StageEft_Init(EftTask *parent, void *param) {
    EftHeap_SetCur(2);
    gStageEft = EftHeap_Alloc(EftHeap_GetCur(), sizeof(StageEft));
    memset(gStageEft, 0, sizeof(StageEft));
    gStageEft->parent = parent;
    StageEft_CreateTasks();
    StageEft_SetVisible(1);
}

void StageEft_Term(EftTask *task) {
    EftHeap_SetCur(2);
    EftHeap_Free(EftHeap_GetCur(), gStageEft);
    gStageEft = NULL;
    EftHeap_Reset(2);
}

void StageEft_Update(EftTask *task) {
}

void StageEft_FreeTasks(void) {
    if (gStageEft->group != NULL) {
        EftHeap_SetCur(2);
        EftTask_DeleteGroup(gStageEft->parent);
        gStageEft->group = NULL;
    }
}

void StageEft_CreateTasks(void) {
    StageEftEntry *entry;
    s32 i;

    if (gStageEft->group != NULL) {
        return;
    }
    gStageEft->group = EftTask_MakeGroup(gStageEft->parent, STAGE_EFT_MAX, 0);
    entry = gStageEftTable;
    for (i = 0; i < STAGE_EFT_MAX; i++, entry++) {
        if (entry->cls != NULL && StageEft_IsKindUsed(entry->kind)) {
            EftTask_Add(gStageEft->group, entry->cls, NULL);
        }
    }
}

s32 StageEft_IsKindUsed(s32 kind) {
    s32 isUsed = 1;
    u32 *file = gBattle->unk4;
    s64 flags = gBattle->flags;

    if (flags & 0x4000000000000000) {
        file += 16;
    }
    if (kind > 0) {
        isUsed = 0;
        if (Stage_HasFx(kind)) {
            isUsed = 1;
        }
    } else if (kind == -1) {
        isUsed = 0;
        if (Stage_HasFx(7)) {
            return 0;
        }
        if (file[0x13] != file[0x12]) {
            isUsed = 1;
        }
    } else if (kind == -2) {
        isUsed = 0;
        if (flags & 3) {
            isUsed = 1;
        }
    } else if (kind == -3) {
        isUsed = 0;
        if (file[0xE] != file[0xD]) {
            isUsed = 1;
        }
    } else if (kind == -4) {
        isUsed = 0;
        if (file[0xF] != file[0xE]) {
            isUsed = 1;
        }
    } else if (kind == -5) {
        isUsed = Stage_HasFlag10() != 0;
    }
    return isUsed;
}

/* Two opposite places, away from the middle (guess: where the fighters start). */
void Stage_GetStartPos(s32 side, f32 *pos) {
    f32 y = Stage_GetTop();
    f32 dist = Stage_GetRadius() * 0.6f;
    f32 height = 270.0f;

    if (side == 0) {
        pos[0] = -dist;
        pos[1] = y - height;
        pos[2] = -dist;
        pos[3] = 1.0f;
    } else {
        pos[0] = dist;
        pos[1] = y - height;
        pos[2] = dist;
        pos[3] = 1.0f;
    }
}

f32 Stage_GetBrightness(void) {
    s32 color[4];
    f32 bright = 1.0f;

    FxFade_GetColor(color);
    bright -= color[3] / 100.0f;
    if (bright > 1.0f) {
        bright = 1.0f;
    }
    if (bright < 0.5f) {
        bright = 0.5f;
    }
    return bright;
}
