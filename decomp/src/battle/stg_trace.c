#include "common.h"
#include "battle/stg_col.h"
#include "sys/lib.h"

/* The stage against sight lines and shadows. Heights grow downwards. */

#define FAR 3.4028233e38f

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

f32 CharaShadow_GetFar(f32 dist); /* how dark a shadow is */

extern void *gStgColMesh; /* the mesh that is searched */
extern StgColHit gStgTraceHit;
extern TraceWork gStgTraceWork;

s32 gStgColMisses = 0;
s32 gStgColVisits = 0;

s32 StgCol_SegCb(ColNode *node, TraceWork *work) {
    ColTri tri;
    VuVec pos;
    f32 dist;
    ColPoly *poly = ColMesh_GetPoly(gStgColMesh, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    ColMesh_GetVerts(gStgColMesh, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (ColSeg_VsTri(&work->seg, &tri, pos, &dist)) {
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
    ColPoly *poly = ColMesh_GetPoly(gStgColMesh, node->poly);

    if (poly->flags & 0x8000000) {
        return 0;
    }
    ColMesh_GetVerts(gStgColMesh, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (ColSphere_VsTri(point, &work->sphere, &tri)) {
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
    ColBox_FromSeg(&work->box, seg);
    work->dist = Vec_GetDistance(seg->from, seg->to);
    ColRay_FromSeg(&work->ray, seg);
    work->dist = FAR;
    work->obj = -1;
}

void StgCol_InitSphereWork(TraceWork *work, ColSphere *sphere, StgColList *list) {
    memset(work, 0, sizeof(*work));
    work->sphere = *sphere;
    ColBox_FromSphere(&work->box, sphere);
    work->list = list;
    if (list != NULL) {
        list->num = 0;
    }
    work->obj = -1;
}

void StgCol_GetZoneBox(ColBox *box, s32 idx) {
    StgZone *zone = (StgZone *)&gStage->file[gStage->zone];
    VuVec min = {0.0f, -10000.0f, 0.0f, 1.0f};
    VuVec max = {0.0f, 10000.0f, 0.0f, 1.0f};

    ColBox_Clear(box);
    min[0] = zone[idx].center[0] - zone[idx].half[0];
    min[2] = zone[idx].center[2] - zone[idx].half[2];
    max[0] = zone[idx].center[0] + zone[idx].half[0];
    max[2] = zone[idx].center[2] + zone[idx].half[2];
    ColBox_AddPoint(box, min);
    ColBox_AddPoint(box, max);
}

/* The bounds of the part of the segment that lies in a zone. */
void StgCol_ClipSegToZone(ColBox *box, s32 zone, s32 first, s32 last, TraceWork *work, ColBox *zoneBox, f32 *point) {
    ColRay ray;

    ColBox_Clear(box);
    if (first == last) {
        *box = work->box;
    } else if (zone == first) {
        ColBox_AddPointW1(box, work->seg.from);
        ray = work->ray;
        sceVu0CopyVector(ray.from, work->seg.to);
        sceVu0ScaleVectorXYZ(ray.dir, ray.dir, -1.0f);
        if (ColBox_VsRay(zoneBox, &ray, point)) {
            ColBox_AddPointW1(box, point);
        }
    } else if (zone == last) {
        ColBox_AddPointW1(box, work->seg.to);
        ColBox_AddPointW1(box, point);
    } else {
        ray = work->ray;
        sceVu0CopyVector(ray.from, work->seg.to);
        sceVu0ScaleVectorXYZ(ray.dir, ray.dir, -1.0f);
        ColBox_AddPointW1(box, point);
        if (ColBox_VsRay(zoneBox, &ray, point)) {
            ColBox_AddPointW1(box, point);
        }
    }
}

void StgCol_TraceZone(s32 idx, s32 first, s32 last, TraceWork *work) {
    StgColResult result;
    ColBox box;
    ColBox part;
    VuVec point;
    StgZone *zone = (StgZone *)&gStage->file[gStage->zone];
    s32 isLast;
    s32 *next;
    s32 obj;
    s32 i;

    if (!(zone[idx].flags & 1)) {
        zone[idx].flags |= 1;
        isLast = last == idx;
        gStgColVisits++;
        StgCol_GetZoneBox(&box, idx);
        if (ColBox_VsBox(&box, &work->box) && ColBox_VsRay(&box, &work->ray, point)) {
            StgCol_ClipSegToZone(&part, idx, first, last, work, &box, point);
            StgCol_SetModeAll();
            if (StgCol_QueryZone(&result, &zone[idx], &part, work, (ColFunc)StgCol_SegCb)) {
                obj = StgCol_FirstBit(result.objMask);
                if (obj >= 0 && !StageObj_IsBroken(obj)) {
                    work->obj = obj;
                }
            } else {
                gStgColMisses++;
                if (!isLast) {
                    next = &gStage->file[zone[idx].next];
                    for (i = 0; i < zone[idx].nextNum; i++) {
                        StgCol_GetZoneBox(&box, next[i]);
                        if (ColBox_HasPoint(&box, point)) {
                            StgCol_TraceZone(next[i], first, last, work);
                        }
                    }
                }
            }
        }
    }
}

void StgCol_CollectZone(s32 idx, TraceWork *work) {
    StgColResult result;
    StgZone *zone = (StgZone *)&gStage->file[gStage->zone];
    s32 obj;

    StgCol_SetModeAll();
    if (StgCol_QueryZone(&result, &zone[idx], &work->box, work, (ColFunc)StgCol_CollectCb)) {
        obj = StgCol_FirstBit(result.objMask);
        if (obj >= 0 && !StageObj_IsBroken(obj)) {
            work->obj = obj;
        }
    }
}

s32 StgCol_TraceSegment(ColSeg *seg) {
    s32 first;
    s32 last;

    memset(&gStgTraceHit, 0, sizeof(gStgTraceHit));
    StageZone_ClearFlags();
    first = StageZone_FindNear(-1, seg->from);
    last = StageZone_FindNear(-1, seg->to);
    StgCol_InitSegWork(&gStgTraceWork, seg);
    gStgColMisses = 0;
    gStgColVisits = 0;
    StgCol_TraceZone(first, first, last, &gStgTraceWork);
    if (gStgTraceWork.isHit) {
        gStgTraceHit.isHit = 1;
        sceVu0CopyVector(gStgTraceHit.pos, gStgTraceWork.pos);
        memcpy(&gStgTraceHit.poly, &gStgTraceWork.poly, sizeof(ColPoly));
        gStgTraceHit.obj = gStgTraceWork.obj;
        return 1;
    }
    return 0;
}

s32 StgCol_GetHitPos(f32 *pos) {
    if (gStgTraceWork.isHit) {
        sceVu0CopyVector(pos, gStgTraceWork.pos);
        return 1;
    }
    return 0;
}

StgColHit *StgCol_GetHit(void) {
    return &gStgTraceHit;
}

s32 StgCol_CollectSphere(ColSphere *sphere, StgColList *list) {
    s32 zone;

    memset(&gStgTraceHit, 0, sizeof(gStgTraceHit));
    StageZone_ClearFlags();
    zone = StageZone_FindNear(-1, sphere->pos);
    StgCol_InitSphereWork(&gStgTraceWork, sphere, list);
    gStgColMisses = 0;
    gStgColVisits = 0;
    StgCol_CollectZone(zone, &gStgTraceWork);
    return gStgTraceWork.isHit != 0;
}

s32 StgShadow_AddTri(ShadowWork *work, ColTri *tri, u32 flags) {
    StgShadowOut *out;
    f32 y;

    if (work->shadow->out->num >= 0x80) {
        return 0;
    }
    y = (tri->normal[3] - tri->normal[0] * work->center[0] - tri->normal[2] * work->center[2]) / tri->normal[1];
    tri->vert[0][3] = CharaShadow_GetFar(y - (work->bottom - 5.0f));
    if (tri->vert[0][3] <= 0.0001f || ((flags & 0x1000000) && tri->normal[1] >= -0.999f)) {
        return 0;
    }
    out = work->shadow->out;
    *(out->tri + out->num++) = *tri;
    return 1;
}

s32 StgShadow_Cb(ColNode *node, ShadowWork *work) {
    ColTri tri;
    ColPoly *poly = ColMesh_GetPoly(gStgColMesh, node->poly);

    if (!(sceVu0InnerProduct(gVecUp, poly->normal) < 0.0f)) {
        return 0;
    }
    ColMesh_GetVerts(gStgColMesh, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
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
        ColBox_GetCenter(&shadow->box, work.center);
        ColBox_GetHalf(&shadow->box, half);
        work.center[1] -= half[1] * 0.5f;
        z = StageZone_Get(StageZone_FindNear(zone, work.center));
        StgCol_SetModeAll();
        StgCol_QueryZone(&result, z, &shadow->area, &work, (ColFunc)StgShadow_Cb);
    }
}
