#include "common.h"
#include "gfx/camera.h"
#include "gfx/stage.h"

/* The zones of a stage, its size, and which pieces of it are seen. */

/* The camera's field seen from above. */
typedef struct {
    f32 posX;
    f32 posZ;
    f32 x[3];
    f32 z[3];
} Field;

typedef struct {
    u32 num;
    s32 block;
    u32 num2; /* only in the stages with `unk10` set */
    s32 block2;
} StageAlways;

extern f32 D_00387EA0; /* the last ones, for when there is no stage */
extern f32 D_00387EA4;
extern f32 D_00387EA8;

#define IS_OUTSIDE(max, min, pos) \
    ((max)[0] < (pos)[0] || (max)[2] < (pos)[2] || (pos)[0] < (min)[0] || (pos)[2] < (min)[2])

/* The zone of a place; -1: none. */
s32 StageZone_Find(f32 *pos) {
    StageZone *zone = STAGE_PART(StageZone, D_00387AB0->zone);
    u32 i;

    for (i = 0; i < D_00387AB0->zoneNum; i++, zone++) {
        VuVec min;
        VuVec max;

        min[0] = zone->center[0] - zone->half[0];
        min[2] = zone->center[2] - zone->half[2];
        max[0] = zone->center[0] + zone->half[0];
        max[2] = zone->center[2] + zone->half[2];
        if (!IS_OUTSIDE(max, min, pos)) {
            return i;
        }
    }
    return -1;
}

f32 Stage_GetRadius(void) {
    StageBounds *bounds;

    if (!Stage_IsUsed()) {
        return D_00387EA0;
    }
    bounds = STAGE_PART(StageBounds, D_00387AB0->bounds);
    D_00387EA0 = bounds->radius;
    return bounds->radius;
}

f32 Stage_GetInnerRadius(void) {
    StageBounds *bounds;

    if (!Stage_IsUsed()) {
        return D_00387EA0;
    }
    bounds = STAGE_PART(StageBounds, D_00387AB0->bounds);
    D_00387EA0 = bounds->radius;
    return bounds->radius - 100.0f;
}

f32 Stage_GetTop(void) {
    StageBounds *bounds;

    if (!Stage_IsUsed()) {
        return D_00387EA4;
    }
    bounds = STAGE_PART(StageBounds, D_00387AB0->bounds);
    D_00387EA4 = bounds->top;
    return bounds->top;
}

f32 Stage_GetBottom(void) {
    StageBounds *bounds;

    if (!Stage_IsUsed()) {
        return D_00387EA8;
    }
    bounds = STAGE_PART(StageBounds, D_00387AB0->bounds);
    D_00387EA8 = bounds->bottom;
    return bounds->bottom;
}

/* The zone of a place, looked for first in `zone` and beside it. */
s32 StageZone_FindNear(s32 zone, f32 *pos) {
    StageZone *list = STAGE_PART(StageZone, D_00387AB0->zone);
    s32 *next;
    s32 i;
    s32 found;

    if (zone < D_00387AB0->zoneNum && zone >= 0) {
        VuVec min;
        VuVec max;

        min[0] = list[zone].center[0] - list[zone].half[0];
        min[2] = list[zone].center[2] - list[zone].half[2];
        max[0] = list[zone].center[0] + list[zone].half[0];
        max[2] = list[zone].center[2] + list[zone].half[2];
        if (!IS_OUTSIDE(max, min, pos)) {
            return zone;
        }
        next = STAGE_PART(s32, list[zone].next);
        for (i = 0; i < list[zone].nextNum; i++) {
            min[0] = list[next[i]].center[0] - list[next[i]].half[0];
            min[2] = list[next[i]].center[2] - list[next[i]].half[2];
            max[0] = list[next[i]].center[0] + list[next[i]].half[0];
            max[2] = list[next[i]].center[2] + list[next[i]].half[2];
            if (!IS_OUTSIDE(max, min, pos)) {
                return next[i];
            }
        }
    }
    found = StageZone_Find(pos);
    return found == -1 ? 0 : found;
}

StageZone *StageZone_Get(s32 zone) {
    StageZone *list = STAGE_PART(StageZone, D_00387AB0->zone);

    return list + zone;
}

void StageZone_ClearFlags(void) {
    StageZone *zone = STAGE_PART(StageZone, D_00387AB0->zone);
    u32 i;

    for (i = 0; i < D_00387AB0->zoneNum; i++) {
        zone[i].flags = 0;
    }
}

/* A square in the field: 0: inside, 1: in part, 2: outside. */
s32 Field_TestSquare(Field *field, f32 x, f32 z, f32 half) {
    s32 any = 0;
    s32 all = -1;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            f32 cornerX = j == 0 ? x - half : x + half;
            f32 cornerZ = i == 0 ? z - half : z + half;
            s32 out = 0;
            s32 bit = 1;

            for (k = 0; k < 3; k++, bit <<= 1) {
                f32 dist = field->x[k] * (cornerX - field->posX) + field->z[k] * (cornerZ - field->posZ);

                if (dist < 0.0f) {
                    out |= bit;
                }
            }
            any |= out;
            all &= out;
        }
    }
    if (any == 0) {
        return 0;
    }
    return all ? 2 : 1;
}

s32 Field_TestBlock(StageBlock *block, Field *field) {
    f32 x = block->center[0] - field->posX;
    f32 z = block->center[2] - field->posZ;
    f32 radius = block->radius;
    s32 isSeen = 1;
    s32 state = 0;
    s32 i;

    for (i = 0; i < 3; i++) {
        f32 dist = field->x[i] * x + field->z[i] * z;

        if (dist < -radius) {
            isSeen = 0;
        } else if (!(radius < dist)) {
            state = 1;
        }
    }
    return isSeen ? state : 2;
}

static inline u16 StageBlock_IsShown(StageBlock *block) {
    return block->flags & 1;
}

/* Every piece of a block is drawn. */
#define BLOCK_MARK(block, n)                                     \
    {                                                            \
        s32 *mesh = STAGE_PART(s32, (block)->mesh);              \
                                                                 \
        for (n = 0; n < (block)->meshNum; n++) {                 \
            StageMesh *cur = STAGE_PART(StageMesh, mesh[n]);     \
                                                                 \
            mark[cur->idx] = 1;                                  \
        }                                                        \
    }

/* Marks what is seen of a square of the ground. */
void StageNode_Mark(StageNode *node, f32 size, s32 state) {
    Field *field = (Field *)&gCamera->field;
    u8 *mark = STAGE_PART(u8, D_00387AB0->mark);
    s32 *list;
    s32 i;
    s32 j;
    f32 half = (size + size) / (f32)(2 << node->level);

    if (state == 1) {
        state = Field_TestSquare(field, node->x, node->z, half);
        if (state == 2) {
            node->state = state;
            return;
        }
    }
    node->state = 0;
    list = STAGE_PART(s32, node->block);
    for (i = 0; i < node->blockNum; i++) {
        StageBlock *block = STAGE_PART(StageBlock, list[i]);

        if (StageBlock_IsShown(block) && Field_TestBlock(block, field) != 2) {
            BLOCK_MARK(block, j);
        }
    }
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 2; i++) {
            if (node->child[j][i] != 0) {
                StageNode_Mark(STAGE_PART(StageNode, node->child[j][i]), size, state);
            }
        }
    }
}

void Stage_MarkSeen(void *view) {
    u8 *mark;
    StageAlways *always;
    StageNode *node;
    StageBlock *block;
    u32 i;
    s32 j;

    if (!(gBattle->flags & BATTLE_FLAG_2000)) {
        mark = STAGE_PART(u8, D_00387AB0->mark);
        always = STAGE_PART(StageAlways, D_00387AB0->always);
        node = STAGE_PART(StageNode, D_00387AB0->node);
        memset(mark, 0, D_00387AB0->markNum);
        if (!(D_00387AB0->flags & 1)) {
            StageNode_Mark(node, D_00387AB0->size, 1);
            if (always->num != 0) {
                block = STAGE_PART(StageBlock, always->block);
                for (i = 0; i < always->num; i++) {
                    BLOCK_MARK(&block[i], j);
                }
            }
            if (Stage_HasFlag10() == 1 && always->num2 != 0) {
                block = STAGE_PART(StageBlock, always->block2);
                for (i = 0; i < always->num2; i++) {
                    BLOCK_MARK(&block[i], j);
                }
            }
            StageObj_MarkParts(mark);
        }
    }
}
