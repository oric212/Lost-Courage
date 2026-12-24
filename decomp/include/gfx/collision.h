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

void func_0028CEE8(ColBox *box); /* empties it */
void func_0028CF10(ColBox *box, f32 *center, f32 *half);
void func_0028CF78(ColBox *box, f32 *point); /* adds a point */
void func_0028D010(ColBox *box, f32 *point); /* adds a point */
void func_0028D0A0(ColBox *box, f32 *center);
void func_0028D0F8(ColBox *box, f32 *half);
s32 func_0028D1E8(ColBox *box, f32 *point); /* the point is inside */
void func_0028D348(ColObb *obb, f32 *center, f32 x, f32 y, f32 z);
void func_0028D410(ColObb *obb, VuMtx mtx);
s32 func_0028D520(ColBox *a, ColBox *b); /* they touch */
s32 func_0028D5A0(ColBox *box, ColRay *ray, f32 *point);
s32 func_0028DD28(ColObb *a, ColObb *b);
s32 func_00292E88(ColSeg *seg, ColTri *tri, f32 *point, f32 *time);
s32 func_002930D0(ColSphere *sphere, ColObb *obb, f32 *normal, f32 *point, f32 *depth);
s32 func_00293C00(ColSphere *a, ColSphere *b);
s32 func_00293DD8(ColSphere *a, ColSphere *b, f32 *moveA, f32 *moveB, f32 *time);
s32 func_00293F38(ColSphere *a, ColSphere *b, f32 *posA, f32 *posB, f32 *normal);
s32 func_002927E8(ColSweep *sweep, ColTri *tri, f32 *point, f32 *time);
s32 func_002946D8(f32 *point, ColSphere *sphere, ColTri *tri);
void func_00294788(ColBox *box, ColCapsule *capsule);
void func_00294890(ColBox *box, ColSphere *sphere);
void func_00294940(ColRay *ray, ColSeg *seg);
void func_00294A38(ColBox *box, ColObb *obb);
void func_00294A98(ColBox *box, ColSeg *seg);
void func_00294BE0(ColSeg *out, f32 *dir, ColCapsule *in); /* longer by the radius */
void func_00295988(ColCapsule *capsule, f32 *from, f32 *to, f32 radius);
void func_00295A20(ColSweep *sweep, ColCapsule *path);
void func_00295D70(ColSphere *sphere, f32 *pos, f32 radius);
f32 func_0029E000(f32 *a, f32 *b); /* distance */

void func_00312638(f32 *out, f32 *a, f32 *b); /* a + b */
void func_00312680(f32 *out, f32 *in, f32 scale);
void func_00312FB0(f32 *out, f32 *in, f32 scale);

/* Returns not 0 when a triangle of the mesh is hit. */
typedef s32 (*ColFunc)(ColNode *node, void *work);
s32 func_0028DB40(void *mesh, ColBox *box, void *work, ColFunc func);
ColPoly *func_0028D320(void *mesh, s32 idx);
void func_0028D298(void *mesh, ColPoly *poly, f32 *a, f32 *b, f32 *c);

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */
extern VuVec D_00344C60; /* 0, 1, 0, 1 */

#endif
