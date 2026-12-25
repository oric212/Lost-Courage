#include "common.h"
#include "battle/stg_col.h"
#include "sys/lib.h"

/* The stage against fighters and blasts. Heights grow downwards. */

#define FAR 3.4028233e38f

typedef struct {
    StgGround *ground;
    f32 top;
} GroundWork;

typedef struct {
    ColSweep sweep;
    f32 time;
    s32 unk84[3];
    VuVec pos;
    ColTri tri;
    u8 isHit;
} SweepWork; /* 0xF0 */

typedef struct {
    u8 isHit;
    ColSphere sphere;
    ColBox box;
    ColPoly poly;
} PushWork; /* 0x70 */

s32 Side_BreaksWeakObjects(s32 idx);
s32 Side_BreaksObjects(s32 idx);
void PoseBody_Place(Chara *chara, s32 kind);
void CharaPose_MakeMatrix(Chara *chara);
void CharaPose_MakeNodes(Chara *chara);

extern u8 D_00387E88;    /* 0: zones and objects, 1: unbroken objects */
extern void *D_00387F28; /* the mesh that is searched */

void StgGround_ExtendBoxDown(ColBox *box) {
    VuVec center;
    VuVec half;

    ColBox_GetCenter(box, center);
    ColBox_GetHalf(box, half);
    half[1] = (half[1] * 2.0f + 8000.0f) * 0.5f;
    center[1] = box->min[1] + half[1];
    ColBox_Set(box, center, half);
}

s32 StgGround_TestTri(StgGround *ground, ColTri *tri, u32 flags, f32 top) {
    s32 isBelow = 0;
    s32 isInside = 0;
    f32 x0 = tri->vert[0][0];
    f32 z0 = tri->vert[0][2];
    f32 x1 = tri->vert[1][0];
    f32 z1 = tri->vert[1][2];
    f32 x2 = tri->vert[2][0];
    f32 z2 = tri->vert[2][2];
    f32 x = ground->x;
    f32 z = ground->z;
    f32 d = (x2 - x0) * (z - z0) - (z2 - z0) * (x - x0);
    f32 y = (tri->normal[3] - tri->normal[0] * x - tri->normal[2] * z) / tri->normal[1];

    if (d <= 0.001f) {
        d = (x1 - x2) * (z - z2) - (z1 - z2) * (x - x2);
        if (d <= 0.001f) {
            d = (x0 - x1) * (z - z1) - (z0 - z1) * (x - x1);
            if (d <= 0.001f) {
                isInside = 1;
            }
        }
    }
    if (top < y && y < ground->y && isInside) {
        ground->y = y;
        ground->flags = flags;
        sceVu0CopyVector(ground->normal, tri->normal);
        isBelow = 1;
    }
    return isBelow;
}

s32 StgGround_Cb(ColNode *node, GroundWork *work) {
    ColTri tri;
    ColPoly *poly = ColMesh_GetPoly(D_00387F28, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    if (sceVu0InnerProduct(D_00344C60, poly->normal) < 0.0f) {
        ColMesh_GetVerts(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
        sceVu0CopyVector(tri.normal, poly->normal);
        return StgGround_TestTri(work->ground, &tri, poly->flags, work->top) != 0;
    }
    return 0;
}

void StgGround_Probe(s32 zone, ColBox *box, StgGround *ground, f32 top) {
    GroundWork work;
    StgColResult result;
    ColBox area;
    VuVec center;
    StgZone *z;

    if (ground != NULL) {
        ground->y = FAR;
    }
    ColBox_GetCenter(box, center);
    area = *box;
    StgGround_ExtendBoxDown(&area);
    memset(&work, 0, sizeof(work));
    work.ground = ground;
    work.top = top;
    z = StageZone_Get(StageZone_FindNear(zone, center));
    StgCol_SetModeAll();
    StgCol_QueryZone(&result, z, &area, &work, (ColFunc)StgGround_Cb);
}

void StgGround_UpdateFighter(Chara *chara) {
    ColBox box;
    VuVec center;
    VuVec half = {0.1f, 1.0f, 0.1f, 1.0f};
    CharaCoord *coord = &chara->coord;
    CharaContact *contact = &chara->contact;
    ColSphere *sphere = chara->body.sphere;

    if (sphere != NULL) {
        sceVu0CopyVector(center, coord->unk20);
        center[1] = sphere->pos[1];
        ColBox_Set(&box, center, half);
        contact->ground.x = coord->unk20[0];
        contact->ground.y = coord->unk20[1];
        contact->ground.z = coord->unk20[2];
        StgGround_Probe(coord->zone, &box, &contact->ground, sphere->pos[1]);
    }
}

void StgCol_SetModeAll(void) {
    D_00387E88 = 0;
}

void StgCol_SetModeObjects(void) {
    D_00387E88 = 1;
}

s32 StgCol_QueryZone(StgColResult *result, StgZone *zone, ColBox *box, void *work, ColFunc func) {
    StgObj *obj = (StgObj *)&D_00387AB0->file[D_00387AB0->obj];
    StgZoneObj *zoneObj = (StgZoneObj *)&D_00387AB0->file[zone->obj];
    s32 i;

    memset(result, 0, sizeof(*result));
    if (D_00387E88 == 0) {
        D_00387F28 = &D_00387AB0->file[zone->mesh];
        if (ColTree_Visit(D_00387F28, box, work, func)) {
            result->isHit = 1;
            result->isZoneHit = 1;
        }
    }
    for (i = 0; i < zone->objNum; i++) {
        if (zoneObj[i].isBroken) {
            if (!(obj[zoneObj[i].obj].flags & 1)) {
                continue;
            }
            if (D_00387E88 == 1) {
                continue;
            }
        } else if (obj[zoneObj[i].obj].flags & 1) {
            continue;
        }
        D_00387F28 = &D_00387AB0->file[zoneObj[i].mesh];
        if (ColTree_Visit(D_00387F28, box, work, func)) {
            result->isHit = 1;
            result->meshMask |= 1L << i;
            result->isObjHit = 1;
            if (!zoneObj[i].isBroken) {
                result->isWholeObjHit = 1;
                result->objMask |= 1L << zoneObj[i].obj;
            }
        }
    }
    return result->isHit;
}

s32 StgCol_FirstBit(u64 mask) {
    s32 i;

    for (i = 0; i < 64; i++) {
        if ((s32)((mask >> i) & 1)) {
            return i;
        }
    }
    return -1;
}

s32 StgCol_SweepCb(ColNode *node, SweepWork *work) {
    ColTri tri;
    VuVec pos = {0.0f, 0.0f, 0.0f, 1.0f};
    f32 time;
    ColPoly *poly = ColMesh_GetPoly(D_00387F28, node->poly);

    if (poly->flags & 0xC000060) {
        return 0;
    }
    ColMesh_GetVerts(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (ColSweep_VsTri(&work->sweep, &tri, pos, &time)) {
        if (time < work->time) {
            work->time = time;
            work->isHit = 1;
            sceVu0CopyVector(work->pos, pos);
            work->tri = tri;
            return 1;
        }
    }
    return 0;
}

s32 StgCol_TraceSphere(s32 zone, ColCapsule *path, f32 *pos, f32 *time, ColTri *tri) {
    ColBox box;
    SweepWork work;
    StgColResult result;
    VuVec dir;
    ColSeg longer;
    StgZone *z = StageZone_Get(zone);

    ColBox_FromCapsule(&box, path);
    memset(&work, 0, sizeof(work));
    work.sweep.path = *path;
    ColSeg_FromCapsuleDir(&longer, dir, &work.sweep.path);
    work.sweep.path.from[0] -= dir[0] * path->radius * 2.0f;
    work.sweep.path.from[1] -= dir[1] * path->radius * 2.0f;
    work.sweep.path.from[2] -= dir[2] * path->radius * 2.0f;
    sceVu0CopyVector(work.sweep.start.pos, work.sweep.path.from);
    work.sweep.start.radius = work.sweep.path.radius;
    work.sweep.start.radiusSq = work.sweep.path.radius * work.sweep.path.radius;
    sceVu0SubVector(work.sweep.move, work.sweep.path.to, work.sweep.path.from);
    work.sweep.length = sqrtf(sceVu0InnerProduct(work.sweep.move, work.sweep.move));
    if (work.sweep.length > 0.0f) {
        sceVu0ScaleVector(work.sweep.dir, work.sweep.move, 1.0f / work.sweep.length);
    } else {
        sceVu0CopyVector(work.sweep.dir, gVecZeroPoint);
    }
    work.time = work.sweep.length;
    StgCol_SetModeAll();
    if (StgCol_QueryZone(&result, z, &box, &work, (ColFunc)StgCol_SweepCb)) {
        if (time != NULL) {
            if (work.sweep.length > 0.0f) {
                *time = work.time / work.sweep.length;
            } else {
                *time = 0.0f;
            }
        }
        if (tri != NULL) {
            *tri = work.tri;
        }
        sceVu0CopyVector(pos, work.pos);
        return 1;
    }
    return 0;
}

/* Divides a way into steps of half a radius. */
s32 StgCol_SplitStep(f32 *step, f32 *move, f32 radius, f32 length) {
    f32 one;
    s32 num;

    do {
        radius *= 0.5f;
        one = 1.0f;
        num = length / radius;
        if (num == 0) {
            sceVu0CopyVector(step, move);
            return 1;
        }
        num++;
        sceVu0ScaleVector(step, move, one / num);
    } while (0);
    return num;
}

void StgCol_StepSphere(ColSphere *sphere, ColBox *box, f32 *step) {
    VuVec half;

    sceVu0AddVector(sphere->pos, sphere->pos, step);
    half[2] = half[1] = half[0] = sphere->radius + 0.1f;
    ColBox_Set(box, sphere->pos, half);
}

void StgCol_PushSphere(ColSphere *sphere, ColBox *box, f32 *point) {
    VuVec diff;
    VuVec push;
    VuVec half;
    f32 dist;

    sceVu0SubVector(diff, sphere->pos, point);
    dist = sqrtf(sceVu0InnerProduct(diff, diff));
    sceVu0ScaleVector(push, diff, (sphere->radius - dist) / dist);
    sceVu0AddVector(sphere->pos, sphere->pos, push);
    half[2] = half[1] = half[0] = sphere->radius + 1.1f;
    ColBox_Set(box, sphere->pos, half);
}

s32 StgCol_PushCb(ColNode *node, PushWork *work) {
    ColTri tri;
    VuVec point = {0.0f, 0.0f, 0.0f, 1.0f};
    ColPoly *poly = ColMesh_GetPoly(D_00387F28, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    ColMesh_GetVerts(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (ColSphere_VsTri(point, &work->sphere, &tri)) {
        StgCol_PushSphere(&work->sphere, &work->box, point);
        work->poly = *poly;
        work->isHit = 1;
        return 1;
    }
    return 0;
}

#ifdef NON_MATCHING
/* The fighter touches an unbroken object. */
static inline void TouchObj(Chara *chara, CharaContact *contact, s32 obj, f32 *dir) {
    s32 kind = StageObj_GetKind(obj);
    s32 isBreaking;

    if (!Side_BreaksWeakObjects(chara->idx)) {
        isBreaking = Side_BreaksObjects(chara->idx);
    } else {
        isBreaking = kind & 0x100;
    }
    if (isBreaking) {
        StageObj_Break(obj, dir);
        contact->flags |= 0x40;
    }
    if (contact->flags & 0x40) {
        if (kind & 0x800) {
            contact->flags |= 0x80;
        }
        if (kind & 0x2000) {
            contact->flags |= 0x100;
        }
        if (kind & 0x1000) {
            contact->flags |= 0x200;
        }
    }
}
s32 StgCol_MoveFighter(Chara *chara, PushWork *work, s32 zone, s32 num, f32 *step, f32 *dir, u8 isCrossing,
                       u8 isReset) {
    StgColResult result;
    CharaBody *body = &chara->body;
    CharaContact *contact = &chara->contact;
    CharaCoord *coord = &chara->coord;
    ColSphere *sphere = body->sphere;
    StgZone *z;
    ColSphere *ball;
    ColBox *box;
    s32 obj;
    s32 cur;

    if (!isCrossing) {
        z = StageZone_Get(zone);
        cur = zone;
    } else {
        cur = zone;
        z = NULL;
    }
    ball = &work->sphere;
    box = &work->box;
    do {
        StgCol_StepSphere(ball, box, step);
        if (isCrossing) {
            cur = StageZone_FindNear(cur, ball->pos);
            z = StageZone_Get(cur);
        }
        StgCol_SetModeAll();
        if (StgCol_QueryZone(&result, z, box, work, (ColFunc)StgCol_PushCb)) {
            if (result.isWholeObjHit) {
                obj = StgCol_FirstBit(result.objMask);
                if (obj >= 0) {
                    TouchObj(chara, contact, obj, dir);
                }
            }
        }
    } while (--num > 0);
    if (work->isHit) {
        contact->flags |= 0x20;
        contact->poly = work->poly;
        sceVu0SubVector(body->push, sphere->pos, ball->pos);
        coord->pos[0] -= body->push[0];
        coord->pos[1] -= body->push[1];
        coord->pos[2] -= body->push[2];
        coord->pos[3] = 1.0f;
        CharaPose_MakeMatrix(chara);
        CharaPose_MakeNodes(chara);
        if (isReset) {
            PoseBody_Place(chara, 0);
        } else {
            sceVu0CopyVector(sphere->pos, ball->pos);
        }
        return 1;
    }
    sceVu0CopyVector(body->push, gVecZeroPoint);
    return 0;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/stg_col", StgCol_MoveFighter);
#endif

static inline void Sphere_SetRadius(ColSphere *sphere, f32 radius) {
    sphere->radius = radius;
    sphere->radiusSq = radius * radius;
}

void StgCol_UpdateFighter(Chara *chara, u8 isReset) {
    VuVec step;
    VuVec move;
    PushWork work;
    PushWork start;
    CharaCoord *coord = &chara->coord;
    CharaContact *contact = &chara->contact;
    CharaBody *body = &chara->body;
    ColSphere *sphere = body->sphere;
    ColSphere *old = body->oldSphere;
    f32 length;
    s32 zone;
    s32 num;

    contact->flags &= ~0x20;
    contact->flags &= ~0x40;
    if (isReset) {
        PoseBody_Place(chara, 0);
    } else if (chara->stageSize != NULL) {
        f32 radius = chara->stageSize->radius;

        if (!(radius < 0.0f)) {
            Sphere_SetRadius(sphere, radius);
        } else {
            Sphere_SetRadius(sphere, body->radius * 2.0f);
        }
    } else {
        Sphere_SetRadius(sphere, 6.0f);
    }
    zone = StageZone_FindNear(coord->zone, sphere->pos);
    memset(&work, 0, sizeof(work));
    if (old != NULL) {
        work.sphere = *old;
        sceVu0SubVector(move, sphere->pos, old->pos);
        length = sqrtf(sceVu0InnerProduct(move, move));
    } else {
        work.sphere = *sphere;
        sceVu0CopyVector(move, gVecZeroPoint);
        length = 0.0f;
    }
    if (body->stageRadius < 4.0f) {
        body->stageRadius = 4.0f;
    }
    if (work.sphere.radius < body->stageRadius) {
        body->stageRadius = work.sphere.radius;
    }
    work.sphere.radius = body->stageRadius;
    work.sphere.radiusSq = body->stageRadius * body->stageRadius;
    body->stageRadius += 1.0f;
    num = StgCol_SplitStep(step, move, work.sphere.radius, length);
    start = work;
    if (old != NULL) {
        if (zone != coord->zone) {
            StgCol_MoveFighter(chara, &work, coord->zone, num, step, move, 1, isReset);
        } else {
            StgCol_MoveFighter(chara, &work, zone, num, step, move, 0, isReset);
        }
    } else {
        StgCol_MoveFighter(chara, &work, zone, num, step, move, 0, isReset);
    }
    coord->zone = zone;
}
