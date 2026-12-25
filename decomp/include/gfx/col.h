#ifndef GFX_COL_H
#define GFX_COL_H

#include "gfx/collision.h"

/*
 * The collision library: shapes (src/gfx/col_*.c) and tests between them. The shapes stand in
 * gfx/collision.h, with the functions that other modules use.
 */

/* ColObb with all of its fields. */
typedef struct {
    VuVec center;
    VuVec half;
    VuVec axis[3];
    VuMtx mtx;       /* 0x50 */
    VuVec corner[8]; /* 0x90: around the middle */
    VuVec placed[8]; /* 0x110: in the scene */
} ColObbFull; /* 0x190 */

/* ColNode with both fields: a node of a mesh's tree of boxes. */
typedef struct {
    ColBox box;
    s32 poly; /* of a leaf; otherwise the first of the two nodes under it */
    s32 next; /* the second node, -1: a leaf */
} ColTreeNode; /* 0x20 */

/* Places are counted in words from gColMeshData. */
typedef struct {
    s32 nodeNum; /* guess */
    u8 unk4[8];
    s32 nodes; /* 0xC */
    s32 polys; /* 0x10 */
    s32 points;
} ColMesh;

/* col_box.c */
void ColBox_GetSize(ColBox *box, f32 *size);
s32 ColBox_IsValid(ColBox *box);

/* col_mesh.c */
extern u32 *gColMeshData;
s32 ColNode_IsLeaf(ColTreeNode *node);
s32 ColNode_IsEmpty(ColTreeNode *node);
void ColMesh_SetData(u32 *data);

/* col_box_test.c */
s32 ColBox_VsSeg(ColBox *box, ColSeg *seg);

/* col_tree.c */
s32 ColTree_Collect(s32 max, u16 *out, ColMesh *mesh, ColBox *box);

/* col_obb_test.c */
void ColLine_GetNearestTimes(f32 *timeA, f32 *timeB, f32 *pointA, f32 *dirA, f32 *pointB, f32 *dirB);
s32 ColObb_VsObb(ColObb *a, ColObb *b); /* they touch */
s32 ColObb_GetContact(ColObb *a, ColObb *b, f32 *normal, f32 *point, f32 *depth);

/* col_sweep.c */
s32 ColLine2_Cross(f32 *p, f32 *q, f32 *a, f32 *b, f32 *time);
s32 ColSphere_VsRay(ColSphere *sphere, ColRay *ray, f32 *time, f32 *point);
s32 ColSphere_VsLine(ColSphere *sphere, f32 *from, f32 *to, s32 *num, f32 *time0, f32 *time1);

/* col_sphere.c */
s32 ColSphere_VsSphereHit(ColSphere *a, ColSphere *b, f32 *normal, f32 *point, f32 *depth);
f32 ColTri_GetDistSq(f32 *point, ColTri *tri, f32 *u, f32 *v);
void ColTri_GetPoint(f32 *out, ColTri *tri, f32 u, f32 v);
f32 Vec_GetDist(f32 *a, f32 *b);

/* col_shape.c */
void ColBox_AddSphere(ColBox *box, ColSphere *sphere);
void ColSeg_FromCapsule(ColSeg *out, ColCapsule *in);
void ColSphere_FromCapsule(ColSphere *sphere, ColCapsule *capsule);
s32 ColSeg_GetNearest(ColSeg *a, ColSeg *b, f32 *outA, f32 *outB); /* 1: they touch */
f32 ColLine_GetDistSq(f32 *point, f32 *a, f32 *b, f32 *near);
f32 ColLine_GetDist(f32 *point, f32 *a, f32 *b, f32 *near);
void ColLine_NearestToPoint(f32 *from, f32 *dir, f32 *point, s32 isLine, f32 small, f32 *out, f32 *time);
void ColSeg_NearestParallel(VuVec *a, f32 *dirA, VuVec *b, f32 *dirB, s32 isLine, f32 small, f32 *outA, f32 *outB);
void ColSeg_NearestClamp(f32 *a, f32 *dirA, f32 *b, f32 *dirB, f32 small, f32 timeA, f32 timeB, f32 *outA, f32 *outB);
s32 ColSeg_Nearest(ColSeg *a, ColSeg *b, f32 *outA, f32 *outB);
void ColSeg_GetMiddleXYZ(f32 *out, ColSeg *seg);
void ColPlane_Set(f32 *plane, f32 *a, f32 *b, f32 *c);
void ColPlane_Project(f32 *out, f32 *plane, f32 *point);
void ColRay_Set(ColRay *ray, f32 *from, f32 *dir);
void ColSeg_Set(ColSeg *seg, f32 *from, f32 *to);
void ColSeg_GetMiddle(ColSeg *seg, f32 *out);
void ColTri_Set(ColTri *tri, f32 *a, f32 *b, f32 *c, f32 *normal);
s32 ColTri_HasPoint(ColTri *tri, f32 *point);

#endif
