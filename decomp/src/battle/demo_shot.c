#include "common.h"
#include "battle/eft_task.h"
#include "battle/focus_lines.h"
#include "battle/shot.h"
#include "sys/lib.h"
#include "sys/vu0.h"

#include "common.h"
#include "battle/eft_task.h"
#include "battle/shot.h"

/*
 * Attacks that a scene shows. Each kind has a slot, which prepares the attack out of the scene's file, and a shot,
 * which fires it and ends at once.
 */

void EftDemo_SetSide(s32 side);
void EftDemo_SetTarget(s32 side, s32 target);

/* ---- A ---- */

void DemoSlotA_Init(EftTask *task, void *param);
void DemoSlotA_Term(EftTask *task);
void DemoSlotA_Update(EftTask *task);
void DemoShotA_Init(EftTask *task, void *param);
void DemoShotA_Term(EftTask *task);
void DemoShotA_Update(EftTask *task);
void DemoShotA_Reset(EftTask *task);

EftClass gDemoSlotAClass = { DemoSlotA_Update, DemoSlotA_Init, DemoSlotA_Term };
EftClass gDemoShotAClass = { DemoShotA_Update, DemoShotA_Init, DemoShotA_Term, NULL, DemoShotA_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotA_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x16D;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(0, 0, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotA_Term(EftTask *task) {
}

void DemoSlotA_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotA_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 0;
    req.unk8 = 0;
    req.size = 1.0f;
    req.time = 1.0f;
    req.speed = 0.0f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    Shot_Request(&req);
}

void DemoShotA_Term(EftTask *task) {
}

void DemoShotA_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotA_Reset(EftTask *task) {
}

/* ---- B ---- */

void DemoSlotB_Init(EftTask *task, void *param);
void DemoSlotB_Term(EftTask *task);
void DemoSlotB_Update(EftTask *task);
void DemoShotB_Init(EftTask *task, void *param);
void DemoShotB_Term(EftTask *task);
void DemoShotB_Update(EftTask *task);
void DemoShotB_Reset(EftTask *task);

EftClass gDemoSlotBClass = { DemoSlotB_Update, DemoSlotB_Init, DemoSlotB_Term };
EftClass gDemoShotBClass = { DemoShotB_Update, DemoShotB_Init, DemoShotB_Term, NULL, DemoShotB_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotB_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x16F;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        def->node[0] = 23;
        def->node[1] = 23;
        def->node[2] = 23;
        def->node[3] = 23;
        def->node[4] = 23;
        def->node[5] = 23;
        ShotFile_Set(0, 0, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotB_Term(EftTask *task) {
}

void DemoSlotB_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotB_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 0;
    req.unk8 = 0;
    req.size = 1.0f;
    req.time = 1.0f;
    req.speed = 0.0f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    Shot_Request(&req);
}

void DemoShotB_Term(EftTask *task) {
}

void DemoShotB_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotB_Reset(EftTask *task) {
}

/* ---- C ---- */

void DemoSlotC_Init(EftTask *task, void *param);
void DemoSlotC_Term(EftTask *task);
void DemoSlotC_Update(EftTask *task);
void DemoShotC_Init(EftTask *task, void *param);
void DemoShotC_Term(EftTask *task);
void DemoShotC_Update(EftTask *task);
void DemoShotC_Reset(EftTask *task);

EftClass gDemoSlotCClass = { DemoSlotC_Update, DemoSlotC_Init, DemoSlotC_Term };
EftClass gDemoShotCClass = { DemoShotC_Update, DemoShotC_Init, DemoShotC_Term, NULL, DemoShotC_Reset };

/* Prepares the attack out of part 2 of the scene's file. */
void DemoSlotC_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[2] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x170;
        def->flags |= 4;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        def->node[0] = 17;
        def->node[1] = 17;
        def->node[2] = 17;
        def->node[3] = 17;
        def->node[4] = 17;
        def->node[5] = 17;
        ShotFile_Set(1, 1, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotC_Term(EftTask *task) {
}

void DemoSlotC_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotC_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 1;
    req.slot = 1;
    req.unk8 = 0;
    req.size = 1.0f;
    req.time = 10.0f;
    req.speed = 0.0f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    Shot_Request(&req);
}

void DemoShotC_Term(EftTask *task) {
}

void DemoShotC_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotC_Reset(EftTask *task) {
}

/* ---- D ---- */

void DemoSlotD_Init(EftTask *task, void *param);
void DemoSlotD_Term(EftTask *task);
void DemoSlotD_Update(EftTask *task);
void DemoShotD_Init(EftTask *task, void *param);
void DemoShotD_Term(EftTask *task);
void DemoShotD_Update(EftTask *task);
void DemoShotD_Reset(EftTask *task);

EftClass gDemoSlotDClass = { DemoSlotD_Update, DemoSlotD_Init, DemoSlotD_Term };
EftClass gDemoShotDClass = { DemoShotD_Update, DemoShotD_Init, DemoShotD_Term, NULL, DemoShotD_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotD_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x16E;
        def->flags |= 4;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        def->node[0] = 45;
        def->node[1] = 45;
        def->node[2] = 45;
        def->node[3] = 45;
        def->node[4] = 45;
        def->node[5] = 45;
        ShotFile_Set(0, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotD_Term(EftTask *task) {
}

void DemoSlotD_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotD_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 1.0f;
    req.time = 1.9f;
    req.speed = 8.0f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 1);
    Shot_Request(&req);
}

void DemoShotD_Term(EftTask *task) {
}

void DemoShotD_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotD_Reset(EftTask *task) {
}

/* ---- E ---- */

void DemoSlotE_Init(EftTask *task, void *param);
void DemoSlotE_Term(EftTask *task);
void DemoSlotE_Update(EftTask *task);
void DemoShotE_Init(EftTask *task, void *param);
void DemoShotE_Term(EftTask *task);
void DemoShotE_Update(EftTask *task);
void DemoShotE_Reset(EftTask *task);

EftClass gDemoSlotEClass = { DemoSlotE_Update, DemoSlotE_Init, DemoSlotE_Term };
EftClass gDemoShotEClass = { DemoShotE_Update, DemoShotE_Init, DemoShotE_Term, NULL, DemoShotE_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotE_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x16D;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(0, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotE_Term(EftTask *task) {
}

void DemoSlotE_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotE_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 1.0f;
    req.time = 10.0f;
    req.speed = 0.0f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 1);
    Shot_Request(&req);
}

void DemoShotE_Term(EftTask *task) {
}

void DemoShotE_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotE_Reset(EftTask *task) {
}

/* ---- F ---- */

void DemoSlotF_Init(EftTask *task, void *param);
void DemoSlotF_Term(EftTask *task);
void DemoSlotF_Update(EftTask *task);
void DemoShotF_Init(EftTask *task, void *param);
void DemoShotF_Term(EftTask *task);
void DemoShotF_Update(EftTask *task);
void DemoShotF_Reset(EftTask *task);

EftClass gDemoSlotFClass = { DemoSlotF_Update, DemoSlotF_Init, DemoSlotF_Term };
EftClass gDemoShotFClass = { DemoShotF_Update, DemoShotF_Init, DemoShotF_Term, NULL, DemoShotF_Reset };

/* Prepares the attack out of part 2 of the scene's file. */
void DemoSlotF_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[2] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x176;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(1, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotF_Term(EftTask *task) {
}

void DemoSlotF_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotF_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 1;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 1.0f;
    req.time = 10.0f;
    req.speed = 0.4f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 0);
    Shot_Request(&req);
}

void DemoShotF_Term(EftTask *task) {
}

void DemoShotF_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotF_Reset(EftTask *task) {
}

/* ---- G ---- */

void DemoSlotG_Init(EftTask *task, void *param);
void DemoSlotG_Term(EftTask *task);
void DemoSlotG_Update(EftTask *task);
void DemoShotG_Init(EftTask *task, void *param);
void DemoShotG_Term(EftTask *task);
void DemoShotG_Update(EftTask *task);
void DemoShotG_Reset(EftTask *task);

EftClass gDemoSlotGClass = { DemoSlotG_Update, DemoSlotG_Init, DemoSlotG_Term };
EftClass gDemoShotGClass = { DemoShotG_Update, DemoShotG_Init, DemoShotG_Term, NULL, DemoShotG_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotG_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x174;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(0, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotG_Term(EftTask *task) {
}

void DemoSlotG_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotG_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 0.7f;
    req.time = 3.0f;
    req.speed = 20.0f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 1);
    Shot_Request(&req);
}

void DemoShotG_Term(EftTask *task) {
}

void DemoShotG_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotG_Reset(EftTask *task) {
}

/* ---- H ---- */

void DemoSlotH_Init(EftTask *task, void *param);
void DemoSlotH_Term(EftTask *task);
void DemoSlotH_Update(EftTask *task);
void DemoShotH_Init(EftTask *task, void *param);
void DemoShotH_Term(EftTask *task);
void DemoShotH_Update(EftTask *task);
void DemoShotH_Reset(EftTask *task);

EftClass gDemoSlotHClass = { DemoSlotH_Update, DemoSlotH_Init, DemoSlotH_Term };
EftClass gDemoShotHClass = { DemoShotH_Update, DemoShotH_Init, DemoShotH_Term, NULL, DemoShotH_Reset };

/* Prepares the attack out of part 2 of the scene's file. */
void DemoSlotH_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[3] != file[2]) {
        u32 *pack = file + (file[2] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x175;
        def->flags |= 0x2000;
        def->unk4 = 1;
        def->unk8 = 1;
        def->unk20 = 0;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(1, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotH_Term(EftTask *task) {
}

void DemoSlotH_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotH_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 1;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 1.2f;
    req.time = 100.0f;
    req.speed = 0.5f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 0);
    Shot_Request(&req);
}

void DemoShotH_Term(EftTask *task) {
}

void DemoShotH_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotH_Reset(EftTask *task) {
}

/* ---- I ---- */

void DemoSlotI_Init(EftTask *task, void *param);
void DemoSlotI_Term(EftTask *task);
void DemoSlotI_Update(EftTask *task);
void DemoShotI_Init(EftTask *task, void *param);
void DemoShotI_Term(EftTask *task);
void DemoShotI_Update(EftTask *task);
void DemoShotI_Reset(EftTask *task);

EftClass gDemoSlotIClass = { DemoSlotI_Update, DemoSlotI_Init, DemoSlotI_Term };
EftClass gDemoShotIClass = { DemoShotI_Update, DemoShotI_Init, DemoShotI_Term, NULL, DemoShotI_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotI_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x172;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(1, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotI_Term(EftTask *task) {
}

void DemoSlotI_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotI_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 1;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 0.5f;
    req.time = 100.0f;
    req.speed = 0.4f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 0);
    Shot_Request(&req);
}

void DemoShotI_Term(EftTask *task) {
}

void DemoShotI_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotI_Reset(EftTask *task) {
}

/* ---- J ---- */

void DemoSlotJ_Init(EftTask *task, void *param);
void DemoSlotJ_Term(EftTask *task);
void DemoSlotJ_Update(EftTask *task);
void DemoShotJ_Init(EftTask *task, void *param);
void DemoShotJ_Term(EftTask *task);
void DemoShotJ_Update(EftTask *task);
void DemoShotJ_Reset(EftTask *task);

EftClass gDemoSlotJClass = { DemoSlotJ_Update, DemoSlotJ_Init, DemoSlotJ_Term };
EftClass gDemoShotJClass = { DemoShotJ_Update, DemoShotJ_Init, DemoShotJ_Term, NULL, DemoShotJ_Reset };

/* Prepares the attack out of part 2 of the scene's file. */
void DemoSlotJ_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[2] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x173;
        def->frame[0] = -1;
        def->frame[1] = -1;
        def->frame[2] = -1;
        def->frame[3] = -1;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(0, 2, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotJ_Term(EftTask *task) {
}

void DemoSlotJ_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotJ_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 2;
    req.unk8 = 0;
    req.size = 0.5f;
    req.time = 100.0f;
    req.speed = 0.4f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 1);
    Shot_Request(&req);
}

void DemoShotJ_Term(EftTask *task) {
}

void DemoShotJ_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotJ_Reset(EftTask *task) {
}

/* ---- K ---- */

void DemoSlotK_Init(EftTask *task, void *param);
void DemoSlotK_Term(EftTask *task);
void DemoSlotK_Update(EftTask *task);
void DemoShotK_Init(EftTask *task, void *param);
void DemoShotK_Term(EftTask *task);
void DemoShotK_Update(EftTask *task);
void DemoShotK_Reset(EftTask *task);

EftClass gDemoSlotKClass = { DemoSlotK_Update, DemoSlotK_Init, DemoSlotK_Term };
EftClass gDemoShotKClass = { DemoShotK_Update, DemoShotK_Init, DemoShotK_Term, NULL, DemoShotK_Reset };

/* Prepares the attack out of part 1 of the scene's file. */
void DemoSlotK_Init(EftTask *task, void *param) {
    u32 *file = *(u32 **)param;

    if (file != NULL && file[2] != file[1]) {
        u32 *pack = file + (file[1] >> 2);
        ShotDef *def = (ShotDef *)(pack + (pack[1] >> 2));

        def->kind = 0x171;
        def->frame[0] = 0;
        def->frame[1] = 183;
        def->frame[2] = 2892;
        def->frame[3] = 2745;
        def->frame[4] = -1;
        def->frame[5] = -1;
        ShotFile_Set(0, 4, pack);
        EftTask_MakeGroup(task, 1, 0);
    }
}

void DemoSlotK_Term(EftTask *task) {
}

void DemoSlotK_Update(EftTask *task) {
}

/* Fires it; `param` is the side that attacks. */
void DemoShotK_Init(EftTask *task, void *param) {
    ShotRequest req;

    req.side = 0;
    req.slot = 4;
    req.unk8 = 0;
    req.size = 0.9f;
    req.time = 100.0f;
    req.speed = 0.2f;
    req.unk18 = 0.0f;
    EftDemo_SetSide((s32)param);
    EftDemo_SetTarget((s32)param, 1);
    Shot_Request(&req);
}

void DemoShotK_Term(EftTask *task) {
}

void DemoShotK_Update(EftTask *task) {
    EftTask_End(task);
}

void DemoShotK_Reset(EftTask *task) {
}
