#include "common.h"
#include "battle/stg_col.h"
#include "sys/lib.h"

/* The stage against fighters, blasts, sight lines and shadows. Heights grow downwards. */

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

typedef struct {
    ColSphere sphere;
    ColSeg seg;
    ColBox box;
    ColRay ray;
    f32 dist;
    VuVec pos;
    ColPoly poly;
    StgColList *list;
    s32 obj;
    u8 isHit;
} TraceWork; /* 0xD0 */

typedef struct {
    StgShadow *shadow;
    VuVec center;
    f32 bottom;
} ShadowWork; /* 0x30 */

s32 func_0020AA78(s32 idx);
s32 func_0020AB00(s32 idx);
void func_002605A0(Chara *chara, s32 kind);
void func_00260A50(Chara *chara);
void func_00260D48(Chara *chara);
f32 func_002693A0(f32 dist); /* how dark a shadow is */

extern u8 D_00387E88;    /* 0: zones and objects, 1: unbroken objects */
extern void *D_00387F28; /* the mesh that is searched */
extern StgColHit D_003885A0;
extern TraceWork D_003885F0;

void StgGround_ExtendBoxDown(ColBox *box) {
    VuVec center;
    VuVec half;

    func_0028D0A0(box, center);
    func_0028D0F8(box, half);
    half[1] = (half[1] * 2.0f + 8000.0f) * 0.5f;
    center[1] = box->min[1] + half[1];
    func_0028CF10(box, center, half);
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
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    if (sceVu0InnerProduct(D_00344C60, poly->normal) < 0.0f) {
        func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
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
    func_0028D0A0(box, center);
    area = *box;
    StgGround_ExtendBoxDown(&area);
    memset(&work, 0, sizeof(work));
    work.ground = ground;
    work.top = top;
    z = func_00273248(func_00273090(zone, center));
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
        func_0028CF10(&box, center, half);
        contact->ground.x = coord->unk20[0];
        contact->ground.y = coord->unk20[1];
        contact->ground.z = coord->unk20[2];
        StgGround_Probe(coord->zone, &box, &contact->ground, sphere->pos[1]);
    }
}

s32 gStgColMisses = 0;
s32 gStgColVisits = 0;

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
        if (func_0028DB40(D_00387F28, box, work, func)) {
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
        if (func_0028DB40(D_00387F28, box, work, func)) {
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
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (poly->flags & 0xC000060) {
        return 0;
    }
    func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (func_002927E8(&work->sweep, &tri, pos, &time)) {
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
    StgZone *z = func_00273248(zone);

    func_00294788(&box, path);
    memset(&work, 0, sizeof(work));
    work.sweep.path = *path;
    func_00294BE0(&longer, dir, &work.sweep.path);
    work.sweep.path.from[0] -= dir[0] * path->radius * 2.0f;
    work.sweep.path.from[1] -= dir[1] * path->radius * 2.0f;
    work.sweep.path.from[2] -= dir[2] * path->radius * 2.0f;
    sceVu0CopyVector(work.sweep.start.pos, work.sweep.path.from);
    work.sweep.start.radius = work.sweep.path.radius;
    work.sweep.start.radiusSq = work.sweep.path.radius * work.sweep.path.radius;
    sceVu0SubVector(work.sweep.move, work.sweep.path.to, work.sweep.path.from);
    work.sweep.length = sqrtf(sceVu0InnerProduct(work.sweep.move, work.sweep.move));
    if (work.sweep.length > 0.0f) {
        func_00312680(work.sweep.dir, work.sweep.move, 1.0f / work.sweep.length);
    } else {
        sceVu0CopyVector(work.sweep.dir, D_00344BE0);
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
        func_00312680(step, move, one / num);
    } while (0);
    return num;
}

void StgCol_StepSphere(ColSphere *sphere, ColBox *box, f32 *step) {
    VuVec half;

    func_00312638(sphere->pos, sphere->pos, step);
    half[2] = half[1] = half[0] = sphere->radius + 0.1f;
    func_0028CF10(box, sphere->pos, half);
}

void StgCol_PushSphere(ColSphere *sphere, ColBox *box, f32 *point) {
    VuVec diff;
    VuVec push;
    VuVec half;
    f32 dist;

    sceVu0SubVector(diff, sphere->pos, point);
    dist = sqrtf(sceVu0InnerProduct(diff, diff));
    func_00312680(push, diff, (sphere->radius - dist) / dist);
    func_00312638(sphere->pos, sphere->pos, push);
    half[2] = half[1] = half[0] = sphere->radius + 1.1f;
    func_0028CF10(box, sphere->pos, half);
}

s32 StgCol_PushCb(ColNode *node, PushWork *work) {
    ColTri tri;
    VuVec point = {0.0f, 0.0f, 0.0f, 1.0f};
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (func_002946D8(point, &work->sphere, &tri)) {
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
    s32 kind = func_00274680(obj);
    s32 isBreaking;

    if (!func_0020AA78(chara->idx)) {
        isBreaking = func_0020AB00(chara->idx);
    } else {
        isBreaking = kind & 0x100;
    }
    if (isBreaking) {
        func_00274338(obj, dir);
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
        z = func_00273248(zone);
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
            cur = func_00273090(cur, ball->pos);
            z = func_00273248(cur);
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
        func_00260A50(chara);
        func_00260D48(chara);
        if (isReset) {
            func_002605A0(chara, 0);
        } else {
            sceVu0CopyVector(sphere->pos, ball->pos);
        }
        return 1;
    }
    sceVu0CopyVector(body->push, D_00344BE0);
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
        func_002605A0(chara, 0);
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
    zone = func_00273090(coord->zone, sphere->pos);
    memset(&work, 0, sizeof(work));
    if (old != NULL) {
        work.sphere = *old;
        sceVu0SubVector(move, sphere->pos, old->pos);
        length = sqrtf(sceVu0InnerProduct(move, move));
    } else {
        work.sphere = *sphere;
        sceVu0CopyVector(move, D_00344BE0);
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

s32 StgCol_SegCb(ColNode *node, TraceWork *work) {
    ColTri tri;
    VuVec pos;
    f32 dist;
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (func_00292E88(&work->seg, &tri, pos, &dist)) {
        if (work->dist > dist) {
            work->poly = *poly;
            sceVu0CopyVector(work->pos, pos);
            work->dist = dist;
            work->isHit = 1;
            return 1;
        }
    }
    return 0;
}

s32 StgCol_CollectCb(ColNode *node, TraceWork *work) {
    ColTri tri;
    VuVec point;
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (func_002946D8(point, &work->sphere, &tri)) {
        if (work->list != NULL) {
            if (work->list->num < 0x40) {
                *(work->list->tri + work->list->num) = tri;
                work->list->num++;
            }
        }
        work->isHit = 1;
        return 1;
    }
    return 0;
}

void StgCol_InitSegWork(TraceWork *work, ColSeg *seg) {
    memset(work, 0, sizeof(*work));
    work->seg = *seg;
    func_00294A98(&work->box, seg);
    work->dist = func_0029E000(seg->from, seg->to);
    func_00294940(&work->ray, seg);
    work->dist = FAR;
    work->obj = -1;
}

void StgCol_InitSphereWork(TraceWork *work, ColSphere *sphere, StgColList *list) {
    memset(work, 0, sizeof(*work));
    work->sphere = *sphere;
    func_00294890(&work->box, sphere);
    work->list = list;
    if (list != NULL) {
        list->num = 0;
    }
    work->obj = -1;
}

void StgCol_GetZoneBox(ColBox *box, s32 idx) {
    StgZone *zone = (StgZone *)&D_00387AB0->file[D_00387AB0->zone];
    VuVec min = {0.0f, -10000.0f, 0.0f, 1.0f};
    VuVec max = {0.0f, 10000.0f, 0.0f, 1.0f};

    func_0028CEE8(box);
    min[0] = zone[idx].center[0] - zone[idx].half[0];
    min[2] = zone[idx].center[2] - zone[idx].half[2];
    max[0] = zone[idx].center[0] + zone[idx].half[0];
    max[2] = zone[idx].center[2] + zone[idx].half[2];
    func_0028D010(box, min);
    func_0028D010(box, max);
}

/* The bounds of the part of the segment that lies in a zone. */
void StgCol_ClipSegToZone(ColBox *box, s32 zone, s32 first, s32 last, TraceWork *work, ColBox *zoneBox, f32 *point) {
    ColRay ray;

    func_0028CEE8(box);
    if (first == last) {
        *box = work->box;
    } else if (zone == first) {
        func_0028CF78(box, work->seg.from);
        ray = work->ray;
        sceVu0CopyVector(ray.from, work->seg.to);
        func_00312FB0(ray.dir, ray.dir, -1.0f);
        if (func_0028D5A0(zoneBox, &ray, point)) {
            func_0028CF78(box, point);
        }
    } else if (zone == last) {
        func_0028CF78(box, work->seg.to);
        func_0028CF78(box, point);
    } else {
        ray = work->ray;
        sceVu0CopyVector(ray.from, work->seg.to);
        func_00312FB0(ray.dir, ray.dir, -1.0f);
        func_0028CF78(box, point);
        if (func_0028D5A0(zoneBox, &ray, point)) {
            func_0028CF78(box, point);
        }
    }
}

#ifdef NON_MATCHING
void StgCol_TraceZone(s32 idx, s32 first, s32 last, TraceWork *work) {
    StgColResult result;
    ColBox box;
    ColBox part;
    VuVec point;
    StgZone *zone = (StgZone *)&D_00387AB0->file[D_00387AB0->zone];
    s32 isLast;
    s32 *next;
    s32 obj;
    s32 i;

    if (!(zone[idx].flags & 1)) {
        zone[idx].flags |= 1;
        isLast = last == idx;
        gStgColVisits++;
        StgCol_GetZoneBox(&box, idx);
        if (func_0028D520(&box, &work->box) && func_0028D5A0(&box, &work->ray, point)) {
            StgCol_ClipSegToZone(&part, idx, first, last, work, &box, point);
            StgCol_SetModeAll();
            if (StgCol_QueryZone(&result, &zone[idx], &part, work, (ColFunc)StgCol_SegCb)) {
                obj = StgCol_FirstBit(result.objMask);
                if (obj >= 0 && !func_002745F8(obj)) {
                    work->obj = obj;
                }
            } else {
                gStgColMisses++;
                if (!isLast) {
                    next = &D_00387AB0->file[zone[idx].next];
                    for (i = 0; i < zone[idx].nextNum; i++) {
                        StgCol_GetZoneBox(&box, next[i]);
                        if (func_0028D1E8(&box, point)) {
                            StgCol_TraceZone(next[i], first, last, work);
                        }
                    }
                }
            }
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/stg_col", StgCol_TraceZone);
#endif

#ifdef NON_MATCHING
void StgCol_CollectZone(s32 idx, TraceWork *work) {
    StgColResult result;
    StgZone *zone = (StgZone *)&D_00387AB0->file[D_00387AB0->zone];
    s32 obj;

    StgCol_SetModeAll();
    if (StgCol_QueryZone(&result, &zone[idx], &work->box, work, (ColFunc)StgCol_CollectCb)) {
        obj = StgCol_FirstBit(result.objMask);
        if (obj >= 0 && !func_002745F8(obj)) {
            work->obj = obj;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/stg_col", StgCol_CollectZone);
#endif

s32 StgCol_TraceSegment(ColSeg *seg) {
    s32 first;
    s32 last;

    memset(&D_003885A0, 0, sizeof(D_003885A0));
    func_00273268();
    first = func_00273090(-1, seg->from);
    last = func_00273090(-1, seg->to);
    StgCol_InitSegWork(&D_003885F0, seg);
    gStgColMisses = 0;
    gStgColVisits = 0;
    StgCol_TraceZone(first, first, last, &D_003885F0);
    if (D_003885F0.isHit) {
        D_003885A0.isHit = 1;
        sceVu0CopyVector(D_003885A0.pos, D_003885F0.pos);
        memcpy(&D_003885A0.poly, &D_003885F0.poly, sizeof(ColPoly));
        D_003885A0.obj = D_003885F0.obj;
        return 1;
    }
    return 0;
}

s32 StgCol_GetHitPos(f32 *pos) {
    if (D_003885F0.isHit) {
        sceVu0CopyVector(pos, D_003885F0.pos);
        return 1;
    }
    return 0;
}

StgColHit *StgCol_GetHit(void) {
    return &D_003885A0;
}

s32 StgCol_CollectSphere(ColSphere *sphere, StgColList *list) {
    s32 zone;

    memset(&D_003885A0, 0, sizeof(D_003885A0));
    func_00273268();
    zone = func_00273090(-1, sphere->pos);
    StgCol_InitSphereWork(&D_003885F0, sphere, list);
    gStgColMisses = 0;
    gStgColVisits = 0;
    StgCol_CollectZone(zone, &D_003885F0);
    return D_003885F0.isHit != 0;
}

s32 StgShadow_AddTri(ShadowWork *work, ColTri *tri, u32 flags) {
    StgShadowOut *out;
    f32 y;

    if (work->shadow->out->num >= 0x80) {
        return 0;
    }
    y = (tri->normal[3] - tri->normal[0] * work->center[0] - tri->normal[2] * work->center[2]) / tri->normal[1];
    tri->vert[0][3] = func_002693A0(y - (work->bottom - 5.0f));
    if (tri->vert[0][3] <= 0.0001f || ((flags & 0x1000000) && tri->normal[1] >= -0.999f)) {
        return 0;
    }
    out = work->shadow->out;
    *(out->tri + out->num++) = *tri;
    return 1;
}

s32 StgShadow_Cb(ColNode *node, ShadowWork *work) {
    ColTri tri;
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (!(sceVu0InnerProduct(D_00344C60, poly->normal) < 0.0f)) {
        return 0;
    }
    func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (poly->flags & 0xA000060) {
        return 0;
    }
    return StgShadow_AddTri(work, &tri, poly->flags) != 0;
}

void StgShadow_Collect(s32 zone, StgShadow *shadow) {
    ShadowWork work;
    StgColResult result;
    VuVec half;
    StgZone *z;

    if (shadow != NULL && shadow->out != NULL) {
        memset(&work, 0, sizeof(work));
        work.shadow = shadow;
        work.bottom = shadow->box.max[1];
        func_0028D0A0(&shadow->box, work.center);
        func_0028D0F8(&shadow->box, half);
        work.center[1] -= half[1] * 0.5f;
        z = func_00273248(func_00273090(zone, work.center));
        StgCol_SetModeAll();
        StgCol_QueryZone(&result, z, &shadow->area, &work, (ColFunc)StgShadow_Cb);
    }
}
