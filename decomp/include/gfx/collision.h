#ifndef GFX_COLLISION_H
#define GFX_COLLISION_H

#include "sys/vu0.h"

/* Shapes of the collision library (0x28CEE8 .. 0x295E00). */
typedef struct {
    f32 min[3];
    f32 max[3];
} ColBox; /* 0x18 */

typedef struct {
    VuVec pos;
    f32 radius;
    f32 radiusSq;
} ColSphere; /* 0x20 */

typedef struct {
    VuVec from;
    VuVec to;
    f32 radius;
} ColCapsule; /* 0x30 */

typedef struct {
    VuVec from;
    VuVec to;
} ColSeg; /* 0x20 */

typedef struct {
    VuVec from;
    VuVec dir;
} ColRay; /* 0x20 */

/* A box that is turned. */
typedef struct {
    VuVec center;
    VuVec half;
    VuVec axis[3];
    u8 unk50[0x140];
} ColObb; /* 0x190 */

typedef struct {
    VuVec vert[3];
    VuVec normal;
} ColTri; /* 0x40 */

typedef struct {
    u32 flags;
    s32 unk4[3];
    VuVec normal;
} ColPoly;

/* A leaf of a mesh's box tree. */
typedef struct {
    ColBox box;
    s32 poly;
} ColNode;

/* A sphere that is moved along a segment. */
typedef struct {
    ColCapsule path;
    ColSphere start;
    VuVec move;
    VuVec dir;
    f32 length;
} ColSweep; /* 0x80 */

void ColBox_Clear(ColBox *box); /* empties it */
void ColBox_Set(ColBox *box, f32 *center, f32 *half);
void ColBox_AddPointW1(ColBox *box, f32 *point); /* adds a point */
void ColBox_AddPoint(ColBox *box, f32 *point); /* adds a point */
void ColBox_GetCenter(ColBox *box, f32 *center);
void ColBox_GetHalf(ColBox *box, f32 *half);
s32 ColBox_HasPoint(ColBox *box, f32 *point); /* the point is inside */
void ColObb_Set(ColObb *obb, f32 *center, f32 x, f32 y, f32 z);
void ColObb_Place(ColObb *obb, VuMtx mtx);
s32 ColBox_VsBox(ColBox *a, ColBox *b); /* they touch */
s32 ColBox_VsRay(ColBox *box, ColRay *ray, f32 *point);
s32 ColObb_VsObb(ColObb *a, ColObb *b);
s32 ColSeg_VsTri(ColSeg *seg, ColTri *tri, f32 *point, f32 *time);
s32 ColSphere_VsObb(ColSphere *sphere, ColObb *obb, f32 *normal, f32 *point, f32 *depth);
s32 ColSphere_VsSphere(ColSphere *a, ColSphere *b);
s32 ColSphere_VsMovingSphere(ColSphere *a, ColSphere *b, f32 *moveA, f32 *moveB, f32 *time);
s32 ColSphere_PushApart(ColSphere *a, ColSphere *b, f32 *posA, f32 *posB, f32 *normal);
s32 ColSweep_VsTri(ColSweep *sweep, ColTri *tri, f32 *point, f32 *time);
s32 ColSphere_VsTri(f32 *point, ColSphere *sphere, ColTri *tri);
void ColBox_FromCapsule(ColBox *box, ColCapsule *capsule);
void ColBox_FromSphere(ColBox *box, ColSphere *sphere);
void ColRay_FromSeg(ColRay *ray, ColSeg *seg);
void ColBox_FromObb(ColBox *box, ColObb *obb);
void ColBox_FromSeg(ColBox *box, ColSeg *seg);
void ColSeg_FromCapsuleDir(ColSeg *out, f32 *dir, ColCapsule *in); /* longer by the radius */
void ColCapsule_Set(ColCapsule *capsule, f32 *from, f32 *to, f32 radius);
void ColSweep_Set(ColSweep *sweep, ColCapsule *path);
void ColSphere_Set(ColSphere *sphere, f32 *pos, f32 radius);
f32 Vec_GetDistance(f32 *a, f32 *b); /* distance */


/* Returns not 0 when a triangle of the mesh is hit. */
typedef s32 (*ColFunc)(ColNode *node, void *work);
s32 ColTree_Visit(void *mesh, ColBox *box, void *work, ColFunc func);
ColPoly *ColMesh_GetPoly(void *mesh, s32 idx);
void ColMesh_GetVerts(void *mesh, ColPoly *poly, f32 *a, f32 *b, f32 *c);

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */
extern VuVec D_00344C60; /* 0, 1, 0, 1 */

#endif
