#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/stage_fx.h"
#include "sys/lib.h"

/* Set-up, end and the calls in every picture of the dust, stones and rings of the ground. */

#define H_NUM 400
#define H_NUM_SPLIT 30 /* with two pictures on the screen */
#define B_NUM 400
#define B_NUM_SPLIT 32
#define COMMON_FILE_TEX 0x1E
#define STAGE_FILE_COLOR 5

typedef struct {
    u8 kind;
    u8 color[4];
} StageDustDesc;

StageDustDesc *func_002768D8(s32 idx);

void StageFx_UpdateListA(void);
void StageFx_DrawListA(void);
void StageFx_LeaveTrails(void);
void StageFx_UpdateSides(void);
void StageFx_UpdateListB(void);
void StageFx_DrawListB(void);
void StageFx_UpdateListC(void);
void StageFx_DrawListC(void);
void StageFx_UpdateListD(void);
void StageFx_DrawListD(void);
void StageFx_UpdateListE(void);
void StageFx_DrawListE(void);
void StageFx_UpdateListF(void);
void StageFx_DrawListF(void);
void StageFx_UpdateListG(void);
void StageFx_DrawListG(void);
void StageFx_UpdateListH(void);
void StageFx_DrawListH(void);
void StageFx_UpdateListI(void);
void StageFx_DrawListI(void);
void StageFx_SendTex(s32 arg0, s32 arg1);
void StageFx_ClearLists(void);

void StageFx_LoadColor(void);
void StageFx_ClearListA(void);
void StageFx_Update(EftTask *task);
void StageFx_Init(EftTask *task, void *param);
void StageFx_Term(EftTask *task);
void StageFx_PostUpdate(EftTask *task);
void StageFx_Reset(EftTask *task);
void StageFx_Draw(EftTask *task);

EftClass gStageFxClass = {
    StageFx_Update, StageFx_Init, StageFx_Term, StageFx_PostUpdate, StageFx_Reset, StageFx_Draw,
};

void StageFx_GetColor(f32 *color) {
    color[0] = gStageFx->color[0];
    color[1] = gStageFx->color[1];
    color[2] = gStageFx->color[2];
    color[3] = gStageFx->color[3];
}

void StageFx_SetColor(f32 *color) {
    Vec4_Copy(gStageFx->color, color);
}

/* The dust's colour comes with the stage. */
void StageFx_LoadColor(void) {
    if (gStageFx != NULL) {
        StageDustDesc *desc = func_002768D8(STAGE_FILE_COLOR);
        VuVec color;

        if (desc != NULL) {
            color[0] = desc->color[0];
            color[1] = desc->color[1];
            color[2] = desc->color[2];
            color[3] = desc->color[3];
            gStageFx->kind = desc->kind;
        } else {
            color[0] = 128.0f;
            color[1] = 128.0f;
            color[2] = 128.0f;
            color[3] = 128.0f;
            gStageFx->kind = 0;
        }
        Vec4_Copy(gStageFx->color, color);
    }
}

#define ALLOC(member, size) \
    if (gStageFx->member == NULL) { \
        gStageFx->member = EftHeap_Alloc(EftHeap_GetCur(), size); \
        memset(gStageFx->member, 0, size); \
    }

void StageFx_Init(EftTask *task, void *param) {
    s32 numH = H_NUM_SPLIT;
    s32 numB = B_NUM_SPLIT;
    s32 numI = STAGE_FX_I_NUM;

    if (BtlScene_IsWholeScreen()) {
        numH = H_NUM;
        numB = B_NUM;
    }
    if (gStageFx == NULL) {
        gStageFx = EftHeap_Alloc(EftHeap_GetCur(), sizeof(StageFx));
        memset(gStageFx, 0, sizeof(StageFx));
    }
    ALLOC(side, sizeof(StageFxSide) * 2)
    ALLOC(listB, sizeof(StageFxB) * numB)
    ALLOC(listC, sizeof(StageFxC) * STAGE_FX_C_NUM)
    ALLOC(listD, sizeof(StageFxD) * STAGE_FX_D_NUM)
    ALLOC(listE, 0x12C0)
    ALLOC(listF, 0xF00)
    ALLOC(listG, 0x7D0)
    ALLOC(listH, sizeof(StageFxH) * numH)
    ALLOC(listI, sizeof(StageFxH) * numI)
    gStageFx->maxH = numH;
    gStageFx->maxI = numI;
    gStageFx->maxB = numB;
    func_001F3DC8(&gStageFx->tex, BtlScene_GetCommonEntry(COMMON_FILE_TEX));
    StageFx_LoadColor();
    StageFx_ClearListA();
}

#define FREE(member) \
    if (gStageFx->member != NULL) { \
        EftHeap_Free(EftHeap_GetCur(), gStageFx->member); \
        gStageFx->member = NULL; \
    }

void StageFx_Term(EftTask *task) {
    FREE(listI)
    FREE(listH)
    FREE(listG)
    FREE(listF)
    FREE(listE)
    FREE(listD)
    FREE(listC)
    FREE(listB)
    FREE(side)
    if (gStageFx != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gStageFx);
        gStageFx = NULL;
    }
}

void StageFx_Update(EftTask *task) {
    StageFx_LeaveTrails();
}

void StageFx_PostUpdate(EftTask *task) {
    StageFx_UpdateListA();
    StageFx_UpdateSides();
    StageFx_UpdateListB();
    StageFx_UpdateListC();
    StageFx_UpdateListD();
    StageFx_UpdateListE();
    StageFx_UpdateListF();
    StageFx_UpdateListG();
    StageFx_UpdateListH();
    StageFx_UpdateListI();
    StageFx_SendTex(1, 0);
}

void StageFx_Draw(EftTask *task) {
    if (gStageFx->isShown) {
        Mtx_Transpose(gStageFx->toView, (VuVec *)D_00387A34);
        gStageFx->toView[3][0] = gStageFx->toView[3][1] = gStageFx->toView[3][2] = 0.0f;
        StageFx_DrawListA();
        StageFx_DrawListB();
        StageFx_DrawListC();
        StageFx_DrawListD();
        StageFx_DrawListE();
        StageFx_DrawListF();
        StageFx_DrawListG();
        StageFx_DrawListH();
        StageFx_DrawListI();
    }
}

void StageFx_Reset(EftTask *task) {
    StageFx_ClearLists();
    StageFx_LoadColor();
}

void StageFx_ClearListA(void) {
    StageFxA *part = gStageFx->listA;
    s32 i;

    for (i = 0; i < STAGE_FX_A_NUM; i++) {
        memset(part, 0, sizeof(StageFxA));
        part++;
    }
}

/* A free part of the first list, or NULL. */
StageFxA *StageFx_AllocA(void) {
    StageFxA *part = gStageFx->listA;
    s32 i;

    for (i = 0; i < STAGE_FX_A_NUM; i++) {
        if (!part->isUsed) {
            memset(part, 0, sizeof(StageFxA));
            return part;
        }
        part++;
    }
    return NULL;
}
