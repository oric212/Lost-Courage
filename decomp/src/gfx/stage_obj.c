#include "common.h"
#include "gfx/stage.h"

/* Things of a stage that can be broken: their pieces fly off. */

typedef struct {
    f32 x, y, z, w;
} ObjPoint;

f32 Camera_GetDepth(f32 *pos);
s32 Battle_GetSetup18(void);
void DropItem_Drop(f32 *pos, f32 *speed, f32 *spin);
s32 StageFx_AddCloudLit(VuPoint *pos, f32 scale, f32 time, s32 way, f32 light);
s32 Water_AddPlainSplash(f32 *pos, f32 scale);
void Side_ShakeViewNear(f32 *pos, f32, f32, f32, f32);
void Side_ShakePadNear(f32 *pos, f32, f32, f32, f32);
void Sound_PlayCryAt(f32 *pos, s32 id, f32, f32);
s32 Sim_Add(f32 *pos, f32 radius, void *contacts);
void Sim_Throw(s32 id, f32 *dir, s32 kind);
void Sim_Remove(s32 id);
s32 Sim_GetMtx(VuMtx mtx, s32 id);
void Cur_SetUnit(void);
void Cur_MoveTurnOrder(f32 *pos, f32 *angle, s32 order);
void Cur_Store(VuMtx mtx);

#define OBJ_FALLS 0x200 /* kind */
#define OBJ_LIST() STAGE_PART(StageObj, D_00387AB0->obj)
#define BODY_PLACE(body) ((body)->mtx[3])

/* The axes of something that points along `dir`. */
void StageObj_MakeAxes(VuMtx mtx, f32 *dir) {
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec side;

    sceVu0OuterProduct(side, dir, up);
    sceVu0Normalize(side, side);
    sceVu0OuterProduct(up, side, dir);
    sceVu0Normalize(up, up);
    sceVu0UnitMatrix(mtx);
    mtx[0][0] = side[0];
    mtx[1][0] = up[0];
    mtx[2][0] = dir[0];
    mtx[0][1] = side[1];
    mtx[1][1] = up[1];
    mtx[2][1] = dir[1];
    mtx[0][2] = side[2];
    mtx[1][2] = up[2];
    mtx[2][2] = dir[2];
}

s32 StageBody_IsFree(StageBody *body) {
    return body->keyNum == 1;
}

/* Fades out at the end. */
static f32 StageObj_GetFade(f32 time, f32 end) {
    f32 left = end - time;

    if (left < 30.0f) {
        return left / 30.0f;
    }
    return 1.0f;
}

/* Fades out near the camera. */
f32 StageObj_GetAlpha(f32 *pos, f32 fade) {
    f32 depth = Camera_GetDepth(pos);
    f32 alpha = fade;

    if (depth <= 0.0f) {
        return 0.0f;
    }
    if (!(depth > 100.0f)) {
        if (depth > 75.0f) {
            alpha = 0.0f;
            alpha = (depth - 75.0f) / 25.0f * fade;
        } else {
            alpha = 0.0f;
        }
    }
    return alpha;
}

void StageObj_GetPartPos(StageBlock *part, f32 *pos) {
    sceVu0CopyVector(pos, BODY_PLACE(STAGE_PART(StageBody, part->body)));
}

#define KEY_COPY(key)                                 \
    pos[0] = (key)->pos[0];                           \
    pos[1] = (key)->pos[1];                           \
    pos[2] = (key)->pos[2];                           \
    angle[0] = (key)->angle[0] / 180.0f * STAGE_PI;   \
    angle[1] = (key)->angle[1] / 180.0f * STAGE_PI;   \
    angle[2] = (key)->angle[2] / 180.0f * STAGE_PI

#define KEY_ANGLE(k) \
    ((((key[i].angle[k] + 3600.0f) - (key[i - 1].angle[k] + 3600.0f)) * ratio + key[i - 1].angle[k]) / 180.0f * STAGE_PI)

static inline void StageBody_Place(StageBody *body, f32 *pos, f32 *angle, f32 *out) {
    Cur_SetUnit();
    Cur_MoveTurnOrder(pos, angle, 2);
    Cur_Store(body->mtx);
    sceVu0CopyVector(out, BODY_PLACE(body));
}

/* Puts a part where it is at a time. */
void StageObj_MovePart(StageBlock *part, f32 *out, f32 time) {
    VuVec pos;
    VuVec angle;
    StageBody *body = STAGE_PART(StageBody, part->body);
    StageKey *key = STAGE_PART(StageKey, body->key);
    s32 i;
    f32 ratio;

    angle[3] = 1.0f;
    pos[3] = 1.0f;
    if ((f32)body->time <= time) {
        KEY_COPY(&key[body->keyNum - 1]);
        StageBody_Place(body, pos, angle, out);
    } else {
        for (i = 1; i < body->keyNum; i++) {
            if ((f32)key[i - 1].time == time) {
                KEY_COPY(&key[i - 1]);
                StageBody_Place(body, pos, angle, out);
                break;
            }
            if ((f32)key[i - 1].time < time && time < (f32)key[i].time) {
                ratio = (time - (f32)key[i - 1].time) / ((f32)key[i].time - (f32)key[i - 1].time);

                angle[0] = KEY_ANGLE(0);
                angle[1] = KEY_ANGLE(1);
                angle[2] = KEY_ANGLE(2);
                pos[0] = (key[i].pos[0] - key[i - 1].pos[0]) * ratio + key[i - 1].pos[0];
                pos[1] = (key[i].pos[1] - key[i - 1].pos[1]) * ratio + key[i - 1].pos[1];
                pos[2] = (key[i].pos[2] - key[i - 1].pos[2]) * ratio + key[i - 1].pos[2];
                StageBody_Place(body, pos, angle, out);
                break;
            }
            if (time == (f32)key[i].time) {
                KEY_COPY(&key[i]);
                StageBody_Place(body, pos, angle, out);
                break;
            }
        }
    }
}

/* The dust that its parts leave behind: 0 to 2; -1: none. */
s32 StageObj_GetDust(StageObj *obj, f32 *light) {
    if (!(obj->kind & 7)) {
        return -1;
    }
    if (obj->kind & 0x200) {
        *light = 0.7f;
    } else {
        *light = 1.0f;
    }
    if (obj->kind & 1) {
        return 0;
    }
    if (obj->kind & 2) {
        return 1;
    }
    return (obj->kind & 4) ? 2 : 0;
}

s32 StageObj_GetMaterial(StageObj *obj) {
    if (obj->kind & 1) {
        return 0;
    }
    if (obj->kind & 2) {
        return 1;
    }
    return (obj->kind & 4) ? 2 : 0;
}

/* Where the thing that it holds falls out of it. */
s32 StageObj_GetDropPos(f32 *pos, StageObj *obj, s32 idx) {
    if (!(obj->kind & 0x20000000)) {
        return 0;
    }
    {
        StageInfo *info = D_00387AB0->info;
        StageItem *list = (StageItem *)((s32 *)info + info->item);

        sceVu0CopyVector(pos, (f32 *)((s32 *)info + list[idx].place / 4));
        return 1;
    }
}

#define BLOCK_SHOW(ofs)                         \
    if ((ofs) != 0) {                           \
        block = STAGE_PART(StageBlock, ofs);    \
        block->flags |= 1;                      \
    }

#define BLOCK_HIDE(ofs)                         \
    if ((ofs) != 0) {                           \
        block = STAGE_PART(StageBlock, ofs);    \
        block->flags &= ~1;                     \
    }

/* All things are whole (0) or broken (1). */
void StageObj_ResetAll(s32 flags) {
    StageObj *obj = OBJ_LIST();
    StageBlock *block;
    u32 i;

    if (flags == STAGE_OBJ_BROKEN) {
        for (i = 0; i < D_00387AB0->objNum; i++) {
            BLOCK_HIDE(obj[i].whole);
            BLOCK_HIDE(obj[i].whole2);
            BLOCK_HIDE(obj[i].whole3);
            BLOCK_SHOW(obj[i].broken);
            BLOCK_SHOW(obj[i].broken2);
            BLOCK_SHOW(obj[i].broken3);
            obj[i].flags = flags;
            obj[i].time = 0;
            obj[i].power = 0;
        }
    } else {
        for (i = 0; i < D_00387AB0->objNum; i++) {
            BLOCK_SHOW(obj[i].whole);
            BLOCK_SHOW(obj[i].whole2);
            BLOCK_SHOW(obj[i].whole3);
            BLOCK_HIDE(obj[i].broken);
            BLOCK_HIDE(obj[i].broken2);
            BLOCK_HIDE(obj[i].broken3);
            obj[i].flags = flags;
            obj[i].time = 0;
            StageObj_Reset(&obj[i], i);
        }
    }
}

s32 StageObj_Break(s32 idx, f32 *dir) {
    VuVec pos;
    StageObj *list = OBJ_LIST();
    StageObj *obj = (StageObj *)(idx * sizeof(StageObj) + (u32)list);
    StageBlock *block = NULL;
    s32 hasPos = 0;
    f32 radius = 1.0f;
    f32 min;
    f32 max;

    if (obj->flags & STAGE_OBJ_BROKEN) {
        return 0;
    }
    if (obj->whole != 0) {
        block = STAGE_PART(StageBlock, obj->whole);
        block->flags &= ~1;
    }
    if (block != NULL) {
        sceVu0CopyVector(pos, block->center);
        radius = block->radius;
        hasPos = 1;
    }
    if (obj->whole2 != 0) {
        block = STAGE_PART(StageBlock, obj->whole2);
        block->flags &= ~1;
    }
    if (obj->whole3 != 0) {
        block = STAGE_PART(StageBlock, obj->whole3);
        block->flags &= ~1;
    }
    if (obj->broken != 0) {
        block = STAGE_PART(StageBlock, obj->broken);
        block->flags |= 1;
    }
    if (obj->broken2 != 0) {
        block = STAGE_PART(StageBlock, obj->broken2);
        block->flags |= 1;
    }
    if (obj->broken3 != 0) {
        block = STAGE_PART(StageBlock, obj->broken3);
        block->flags |= 1;
    }
    obj->power = 0;
    obj->flags = STAGE_OBJ_BROKEN | STAGE_OBJ_FLYING;
    obj->time = 0;
    sceVu0CopyVector(obj->dir, dir);
    if (!hasPos) {
        return 1;
    }
    min = 200.0f;
    max = 1500.0f;
    min = radius + min;
    max = radius + max;
    Sound_PlayCryAt(pos, 8, min, max);
    if (obj->kind & 0x70) {
        f32 strength = 0.0f;
        f32 time = 0.0f;
        f32 near = 100.0f;
        s32 isShaking = 0;
        f32 far = 1500.0f;
        f32 farPad = 1000.0f;
        f32 padStrength = 0.0f;
        f32 padTime = 0.0f;

        if (obj->kind & 0x10) {
            isShaking = 1;
            strength = 1.0f;
            time = 0.3f;
            padStrength = 0.5f;
            padTime = 0.1f;
            near = 100.0f;
            far = 1500.0f;
            farPad = 1000.0f;
        }
        if (obj->kind & 0x20) {
            isShaking = 1;
            strength = 2.0f;
            time = 0.5f;
            padStrength = 0.8f;
            padTime = 0.2f;
            near = 100.0f;
            far = 1500.0f;
            farPad = 1000.0f;
        }
        if (obj->kind & 0x40) {
            isShaking = 1;
            strength = 3.0f;
            time = 0.7f;
            padStrength = 1.0f;
            padTime = 0.3f;
            near = 300.0f;
            far = 1500.0f;
            farPad = 1000.0f;
        }
        if (isShaking) {
            near += radius;
            far += radius;
            farPad += radius;
            Side_ShakeViewNear(pos, near, far, strength, time);
            Side_ShakePadNear(pos, near, farPad, padStrength, padTime);
        }
    }
    return 1;
}

s32 StageObj_IsBroken(s32 idx) {
    StageObj *list = OBJ_LIST();

    if (list[idx].flags & STAGE_OBJ_BROKEN) {
        return 1;
    }
    return 0;
}

s32 StageObj_Hit(s32 idx, s32 damage) {
    StageObj *list = OBJ_LIST();

    if (list[idx].flags & STAGE_OBJ_BROKEN) {
        return 0;
    }
    list[idx].power -= damage;
    return list[idx].power <= 0;
}

s32 StageObj_GetKind(s32 idx) {
    StageObj *list = OBJ_LIST();

    if (list[idx].flags & STAGE_OBJ_BROKEN) {
        return 0;
    }
    return list[idx].kind;
}

/* The flying parts are drawn. */
void StageObj_MarkParts(u8 *mark) {
    StageObj *obj = OBJ_LIST();
    u32 i;
    u32 j;
    s32 n;

    for (i = 0; i < D_00387AB0->objNum; i++) {
        if (obj[i].flags & STAGE_OBJ_FLYING) {
            f32 fade = StageObj_GetFade((f32)obj[i].time, (f32)obj[i].end);
            s32 *list = STAGE_PART(s32, obj[i].part);

            for (j = 0; j < obj[i].partNum; j++) {
                StageBlock *part = STAGE_PART(StageBlock, list[j]);

                if (part->body != 0) {
                    s32 *mesh = STAGE_PART(s32, part->mesh);
                    StageBody *body = STAGE_PART(StageBody, part->body);

                    if (body->sim >= 0) {
                        f32 rate = StageObj_GetAlpha(BODY_PLACE(body), fade);
                        u8 alpha = rate < 1.0f ? rate * 128.0f : 0x80;

                        if (alpha != 0) {
                            for (n = 0; n < part->meshNum; n++) {
                                StageMesh *cur = STAGE_PART(StageMesh, mesh[n]);

                                cur->alpha = alpha;
                                mark[cur->idx] = 1;
                            }
                        }
                    }
                }
            }
        }
    }
}

void StageObj_Update(void) {
    VuVec pos;
    VuVec before;
    VuVec center;
    VuVec from;
    VuMtx mtx;
    VuVec dir;
    VuVec spin;
    f32 light;
    StageBlock *part;
    StageBody *body;
    s32 *list;
    StageObj *obj = OBJ_LIST();
    u32 i;
    s32 j;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < D_00387AB0->objNum; i++) {
        if (obj[i].flags & STAGE_OBJ_FLYING) {
            s32 isFirst;
            if ((f32)obj[i].time == 0.0f) {
                isFirst = 1;
            } else {
                isFirst = 0;
            }

            obj[i].time += 2.0f;
            if (obj[i].end == 0) {
                obj[i].end = 0x94;
            }
            if ((f32)obj[i].end <= (f32)obj[i].time) {
                obj[i].flags ^= STAGE_OBJ_FLYING;
                obj[i].time = 0;
                list = STAGE_PART(s32, obj[i].part);
                for (j = 0; j < obj[i].partNum; j++) {
                    part = STAGE_PART(StageBlock, list[j]);
                    body = STAGE_PART(StageBody, part->body);

                    if (StageBody_IsFree(body) && body->sim >= 0) {
                        Sim_Remove(body->sim);
                    }
                }
                continue;
            }
            if (isFirst) {
                center[0] = 0;
                center[1] = 0;
                center[2] = 0;
                center[3] = 1.0f;
                list = STAGE_PART(s32, obj[i].part);
                for (j = 0; j < obj[i].partNum; j++) {
                    part = STAGE_PART(StageBlock, list[j]);

                    if (part->body != 0) {
                        StageObj_MovePart(part, pos, 0.0f);
                        sceVu0AddVector(center, center, pos);
                    }
                }
                sceVu0ScaleVectorXYZ(center, center, 1.0f / (f32)obj[i].partNum);
                if (Battle_GetSetup18() && StageObj_GetDropPos(from, &obj[i], i)) {
                    sceVu0Normalize(dir, obj[i].dir);
                    StageObj_MakeAxes(mtx, dir);
                    spin[0] = mtx[0][0] * 5.0f;
                    spin[1] = mtx[0][1] * 5.0f;
                    spin[2] = mtx[0][2] * 5.0f;
                    DropItem_Drop(from, obj[i].dir, spin);
                }
            }
            list = STAGE_PART(s32, obj[i].part);
            for (j = 0; j < obj[i].partNum; j++) {
                part = STAGE_PART(StageBlock, list[j]);

                if (part->body != 0) {
                    body = STAGE_PART(StageBody, part->body);

                    if (!isFirst) {
                        StageObj_GetPartPos(part, before);
                    }
                    if (StageBody_IsFree(body)) {
                        if (isFirst) {
                            StageObj_MovePart(part, pos, 0.0f);
                            body->sim = Sim_Add(pos, part->radius, NULL);
                            if (body->sim >= 0) {
                                Sim_Throw(body->sim, obj[i].dir, StageObj_GetMaterial(&obj[i]));
                            }
                        }
                        Sim_GetMtx(body->mtx, body->sim);
                    } else {
                        body->sim = 0;
                        StageObj_MovePart(part, pos, (f32)obj[i].time);
                    }
                    if (isFirst) {
                        switch (StageObj_GetDust(&obj[i], &light)) {
                            case 0:
                                if (j % 3 == 0) {
                                    StageFx_AddCloudLit(pos, 2.0f, 1.6f, 2, light);
                                }
                                break;
                            case 1:
                                if (j % 3 == 0) {
                                    StageFx_AddCloudLit(pos, 4.0f, 2.0f, 2, light);
                                }
                                break;
                            case 2:
                                if (j & 1) {
                                    StageFx_AddCloudLit(pos, 4.0f, 3.0f, 2, light);
                                }
                                break;
                        }
                    }
                    if (!isFirst) {
                        StageObj_GetPartPos(part, pos);
                        if (obj[i].kind & 0x80) {
                            if (before[1] < 0.0f && pos[1] > 0.0f) {
                                Water_AddPlainSplash(before, 3.0f);
                            }
                        }
                    }
                }
            }
        }
    }
}
