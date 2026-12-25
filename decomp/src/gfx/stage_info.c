#include "common.h"
#include "gfx/collision.h"
#include "gfx/stage.h"

/* What the game has to know about the stage: places, light, water, effects. */

#define BATTLE_FLAG_ALT 0x4000000000000000 /* the stage's file has a head of 0x40 bytes more */
#define STAGE_HIGH -700.0f /* above all that one can stand on */
#define TWO_PI 6.2831853f

/* What lies below a place. */
typedef struct {
    f32 pos[3];
    u8 unkC[0x24];
} StageGround; /* 0x30 */

f32 atan2f(f32 y, f32 x);
f32 sqrtf(f32 x);
void StgGround_Probe(s32 zone, ColBox *box, StageGround *ground, f32 top);

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

VuVec D_00344BA0 = { 0.0f, 0.0f, 0.0f, 1.0f }; /* the last ones, for when there is no stage */
VuVec D_00344BB0 = { 0.0f, 0.0f, 0.0f, 1.0f };
VuVec D_00344BC0 = { 1.0f, 0.0f, 0.0f, 1.0f };

u8 gStageHasWater = 0;
f32 gStageWaterHeight = 0.0f;

/* The angle under which the second place looks at the first. */
f32 Stage_GetAngle(f32 x0, f32 z0, f32 x1, f32 z1) {
    VuVec dir;
    f32 length;
    f32 angle;

    memset(dir, 0, sizeof(dir));
    dir[0] = x0 - x1;
    dir[1] = 1.0f;
    dir[2] = z0 - z1;
    dir[3] = 1.0f;
    length = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (length > 0.0f) {
        dir[0] /= length;
        dir[1] /= length;
        dir[2] /= length;
    } else {
        dir[0] = 0.0f; dir[1] = 0.0f; dir[2] = 0.0f;
    }
    angle = atan2f(dir[0], dir[2]) - STAGE_PI;
    if (angle > STAGE_PI) {
        angle -= TWO_PI;
    }
    if (angle < -STAGE_PI) {
        angle += TWO_PI;
    }
    return angle;
}

void Stage_FindInfo(StageWork *stage) {
    u32 *file;

    if (stage->info == NULL) {
        if (gBattle->flags & BATTLE_FLAG_ALT) {
            file = (u32 *)gBattle->unk4 + 0x10;
            file += file[2] >> 2;
            stage->info = (StageInfo *)file;
        } else {
            file = gBattle->unk4;
            file += file[2] >> 2;
            stage->info = (StageInfo *)file;
        }
    }
}

/* Returns whether there is water. */
s32 Stage_GetWater(f32 *height) {
    StageInfo *info;

    if (!Stage_IsUsed()) {
        *height = gStageWaterHeight;
        return gStageHasWater;
    }
    info = D_00387AB0->info;
    if (info != NULL) {
        if (info->hasWater) {
            gStageHasWater = 1;
            gStageWaterHeight = info->waterHeight;
        } else {
            gStageHasWater = 0;
            gStageWaterHeight = 0.0f;
        }
    }
    *height = gStageWaterHeight;
    return gStageHasWater;
}

/* Finds the ground below a place; returns its zone. */
s32 Stage_FindGround(s32 zone, f32 *pos, StageGround *ground) {
    ColBox box;
    VuVec half = { 1.0f, 1.0f, 1.0f, 1.0f };
    s32 found;
    f32 *h = half;

    if (!Stage_IsUsed()) {
        return zone;
    }
    memset(ground, 0, sizeof(StageGround));
    found = StageZone_FindNear(zone, pos);
    ground->pos[0] = pos[0];
    ground->pos[1] = pos[1];
    ground->pos[2] = pos[2];
    ColBox_Set(&box, pos, h);
    StgGround_Probe(found, &box, ground, box.min[1]);
    return found;
}

#define GET_START(start)                                                                          \
    yaw = Stage_GetAngle((start).from[0], (start).from[2], (start).to[0], (start).to[2]);         \
    pos[0] = (start).from[0];                                                                     \
    pos[1] = STAGE_HIGH;                                                                          \
    pos[2] = (start).from[2];                                                                     \
    pos[3] = 1.0f

/* Where a fighter begins; returns the zone. */
s32 Stage_GetStart(s32 side, f32 *pos, f32 *angle, u8 isAlone) {
    StageGround ground;
    StageInfo *info;
    f32 yaw;
    s32 zone;

    Stage_IsUsed();
    info = D_00387AB0->info;
    if (isAlone == 1) {
        GET_START(info->startAlone);
    } else if (side == 0) {
        GET_START(info->start[0]);
    } else {
        GET_START(info->start[1]);
    }
    angle[0] = 0.0f;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 1.0f;
    zone = Stage_FindGround(-1, pos, &ground);
    pos[1] = ground.pos[1];
    return zone;
}

s32 Stage_GetStartAgain(f32 *pos, f32 *angle) {
    StageGround ground;
    StageInfo *info;
    f32 yaw;
    s32 zone;

    Stage_IsUsed();
    info = D_00387AB0->info;
    GET_START(info->startAgain);
    angle[0] = 0.0f;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 1.0f;
    zone = Stage_FindGround(-1, pos, &ground);
    pos[1] = ground.pos[1];
    return zone;
}

/* Nothing calls it. */
void Stage_GetVec30(f32 *out) {
    StageInfo *info;

    if (!Stage_IsUsed()) {
        sceVu0CopyVector(out, D_00344BA0);
        return;
    }
    info = D_00387AB0->info;
    out[0] = info->unk30[0];
    out[1] = info->unk30[1];
    out[2] = info->unk30[2];
    out[3] = 1.0f;
    sceVu0CopyVector(D_00344BA0, out);
}

void Stage_GetLightDir(f32 *dir) {
    StageInfo *info;

    if (!Stage_IsUsed()) {
        sceVu0CopyVector(dir, D_00344BB0);
        return;
    }
    info = D_00387AB0->info;
    dir[0] = info->lightDir[0];
    dir[1] = info->lightDir[1];
    dir[2] = info->lightDir[2];
    dir[3] = 1.0f;
    sceVu0CopyVector(D_00344BB0, dir);
}

void StageObj_Reset(StageObj *obj, s32 idx) {
    StageInfo *info = D_00387AB0->info;
    StageItem *list = (StageItem *)((s32 *)info + info->item);

    obj->power = list[idx].power;
    obj->kind = list[idx].kind;
}

#define FX_LIST(info) ((StageFxHead *)((s32 *)(info) + (info)->fx))

void *Stage_GetFx(s32 kind) {
    StageInfo *info;
    StageFxHead *list;

    if (D_00387AB0 == NULL) {
        return NULL;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return NULL;
    }
    list = FX_LIST(info);
    return list + kind;
}

s32 Stage_HasFx(s32 kind) {
    StageInfo *info;
    StageFxHead *list;

    if (D_00387AB0 == NULL) {
        return 0;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return 0;
    }
    list = FX_LIST(info);
    return list[kind].isUsed;
}

/* One of the parts of the stage's file from the fourth on; NULL: it is empty. */
void *StageFile_GetPart(s32 idx) {
    void *part = NULL;

    if (gBattle->flags & BATTLE_FLAG_ALT) {
        u32 *file = (u32 *)gBattle->unk4 + 0x10;

        if (file[idx + 4] != file[idx + 3]) {
            part = file + (file[idx + 3] >> 2);
        }
    } else {
        u32 *file = gBattle->unk4;

        if (file[idx + 4] != file[idx + 3]) {
            part = file + (file[idx + 3] >> 2);
        }
    }
    return part;
}

void *Stage_GetGeysers(void) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        return NULL;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return NULL;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return NULL;
    }
    return info->geyser;
}

void *Stage_GetSmoke(void) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        return NULL;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return NULL;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return NULL;
    }
    return info->smoke;
}

void *Stage_GetSprays(void) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        return NULL;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return NULL;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return NULL;
    }
    return info->spray;
}

/* Nothing calls it. */
s32 Stage_GetColor(s32 *color) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        color[0] = 0x80;
        color[1] = 0x80;
        color[2] = 0x80;
        color[3] = 0x80;
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        color[0] = 0x80;
        color[1] = 0x80;
        color[2] = 0x80;
        color[3] = 0x80;
        return 0;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        color[0] = 0x80;
        color[1] = 0x80;
        color[2] = 0x80;
        color[3] = 0x80;
        return 0;
    }
    color[0] = info->color[0];
    color[1] = info->color[1];
    color[2] = info->color[2];
    return 1;
}

/* Number of the surroundings; -1: none. */
s32 Stage_GetKind(void) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        return -1;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return -1;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return -1;
    }
    return info->sound;
}

s32 Stage_GetView(s32 idx, f32 *pos, f32 *angle) {
    StageInfo *info;
    f32 x;
    f32 z;
    f32 yaw;

    if (D_00387AB0 == NULL) {
        return -1;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return -1;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return -1;
    }
    x = info->view[idx].from[0];
    z = info->view[idx].from[2];
    yaw = Stage_GetAngle(x, z, info->view[idx].to[0], info->view[idx].to[2]);
    pos[0] = x;
    pos[1] = 0.0f;
    pos[2] = z;
    pos[3] = 1.0f;
    angle[0] = 0.0f;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 1.0f;
    return 1;
}

/* Nothing calls it. */
s32 Stage_GetVec20(f32 *out) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        sceVu0CopyVector(out, D_00344BC0);
        return -1;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        sceVu0CopyVector(out, D_00344BC0);
        return -1;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        sceVu0CopyVector(out, D_00344BC0);
        return -1;
    }
    sceVu0CopyVector(out, info->unk20);
    sceVu0CopyVector(D_00344BC0, info->unk20);
        return 1;
}

/* Nothing calls it. */
s32 Stage_GetViewOrOrigin(s32 idx, f32 *pos, f32 *angle) {
    StageInfo *info;

    if (D_00387AB0 == NULL || (gBattle->flags & BATTLE_FLAG_2000) || (info = D_00387AB0->info) == NULL) {
        sceVu0CopyVector(pos, gVecZeroPoint);
        sceVu0CopyVector(angle, gVecZeroPoint);
        return -1;
    }
    if (Stage_GetView(idx, pos, angle) < 0) {
        sceVu0CopyVector(pos, gVecZeroPoint);
        sceVu0CopyVector(angle, gVecZeroPoint);
    }
    return 1;
}

s32 Stage_HasFlag10(void) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return 0;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return 0;
    }
    return info->unk10 != 0;
}

s32 Stage_HasFlag11(void) {
    StageInfo *info;

    if (D_00387AB0 == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return 0;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return 0;
    }
    return info->unk11 != 0;
}

/* Nothing calls it. */
s32 Stage_HasFlag10Or11(void) {
    if (Stage_HasFlag10()) {
        return 1;
    }
    return Stage_HasFlag11() != 0;
}

/* Nothing calls it. */
s32 Stage_GetFirstStart(f32 *pos, f32 *angle) {
    StageInfo *info;
    f32 yaw;

    if (D_00387AB0 == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return 0;
    }
    info = D_00387AB0->info;
    if (info == NULL) {
        return 0;
    }
    yaw = Stage_GetAngle(info->start[0].from[0], info->start[0].from[2], info->start[0].to[0],
                         info->start[0].to[2]);
    pos[0] = info->start[0].from[0];
    pos[1] = 0.0f;
    pos[2] = info->start[0].from[2];
    pos[3] = 1.0f;
    angle[0] = 0.0f;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 1.0f;
    return 1;
}

/* The stage that this one can become; -1: none. */
s32 Stage_GetNext(void) {
    StageInfo *info;

    if (!Stage_IsUsed()) {
        return -1;
    }
    info = D_00387AB0->info;
    if (info->unk13) {
        return 15;
    }
    return info->unk14 ? 3 : -1;
}

void Stage_UpdateTexAnims(void) {
    StageTexAnim *anim;
    u32 i;

    if (!(gBattle->flags & BATTLE_FLAG_100) && D_00387AB0->animNum != 0) {
        anim = STAGE_PART(StageTexAnim, D_00387AB0->anim);
        for (i = 0; i < D_00387AB0->animNum; i++) {
            anim[i].time += 0.13333333f;
            anim[i].flags &= ~4;
            if (anim[i].time > anim[i].interval) {
                anim[i].flags |= 4;
                anim[i].time = 0.0f;
            }
        }
    }
}

void Stage_Update(void) {
    if (!(gBattle->flags & BATTLE_FLAG_2000)) {
        Stage_UpdateTexAnims();
        StageObj_Update();
        StageSound_Update();
        StageItem_Update();
    }
}
