#include "common.h"
#include "gfx/col.h"

/* Meshes for the collision tests: points, triangles, and a tree of boxes over the triangles. */

u32 *gColMeshData = NULL; /* the file that the meshes lie in; their places in it are counted in words */

s32 ColNode_IsLeaf(ColTreeNode *node) {
    return node->next == -1;
}

s32 ColNode_IsEmpty(ColTreeNode *node) {
    return node->next == -1 && node->poly == -1;
}

void ColMesh_GetVerts(void *mesh, ColPoly *poly, f32 *a, f32 *b, f32 *c) {
    VuVec *point = (VuVec *)(gColMeshData + ((ColMesh *)mesh)->points);

    sceVu0CopyVector(a, point[poly->unk4[0]]);
    sceVu0CopyVector(b, point[poly->unk4[1]]);
    sceVu0CopyVector(c, point[poly->unk4[2]]);
}

ColPoly *ColMesh_GetPoly(void *mesh, s32 idx) {
    ColPoly *poly = (ColPoly *)(gColMeshData + ((ColMesh *)mesh)->polys);

    return &poly[idx];
}

void ColMesh_SetData(u32 *data) {
    gColMeshData = data;
}
