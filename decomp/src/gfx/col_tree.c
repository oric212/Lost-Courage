#include "common.h"
#include "gfx/col.h"

/* Walks the tree of boxes of a mesh: collects the triangles near a box, or calls a function for each. */

s32 gColTreeNum = 0; /* found; of ColTree_Visit: what the function returned */
s32 gColTreeMax = 0;
u16 *gColTreeOut = NULL;
ColBox *gColTreeBox = NULL;
ColFunc gColTreeFunc = NULL;
extern void *gColTreeWork;

s32 ColTree_TestNode(ColBox *node, ColBox *box) {
    return ColBox_VsBox(box, node) != 0;
}

void ColTree_CollectNode(ColTreeNode *nodes, ColBox *box, s32 idx) {
    ColTreeNode *node = &nodes[idx];

    if (!ColTree_TestNode(&node->box, box)) {
        return;
    }
    if (ColNode_IsLeaf(node)) {
        if (gColTreeOut != NULL) {
            if (gColTreeNum >= gColTreeMax) {
                return;
            }
            gColTreeOut[gColTreeNum] = node->poly;
        }
        gColTreeNum++;
    } else {
        ColTree_CollectNode(nodes, box, node->poly);
        ColTree_CollectNode(nodes, box, node->next);
    }
}

/* Returns the number of triangles; only counts when `out` is NULL. */
s32 ColTree_Collect(s32 max, u16 *out, ColMesh *mesh, ColBox *box) {
    ColTreeNode *nodes;

    if (mesh->nodeNum <= 0) {
        return 0;
    }
    nodes = (ColTreeNode *)(gColMeshData + mesh->nodes);
    gColTreeNum = 0;
    gColTreeMax = max;
    gColTreeOut = out;
    ColTree_CollectNode(nodes, box, 0);
    gColTreeOut = NULL;
    return gColTreeNum;
}

void ColTree_VisitNode(ColTreeNode *nodes, ColBox *box, s32 idx) {
    ColTreeNode *node = &nodes[idx];

    if (!ColTree_TestNode(&node->box, box)) {
        return;
    }
    if (ColNode_IsLeaf(node)) {
        gColTreeNum |= gColTreeFunc((ColNode *)node, gColTreeWork);
    } else {
        ColTree_VisitNode(nodes, box, node->poly);
        ColTree_VisitNode(nodes, box, node->next);
    }
}

/* Calls `func` for every triangle near the box; returns its results joined. */
s32 ColTree_Visit(void *mesh, ColBox *box, void *work, ColFunc func) {
    ColTreeNode *nodes;

    if (((ColMesh *)mesh)->nodeNum <= 0) {
        return 0;
    }
    if (func == NULL) {
        return 0;
    }
    nodes = (ColTreeNode *)(gColMeshData + ((ColMesh *)mesh)->nodes);
    gColTreeNum = 0;
    gColTreeBox = box;
    gColTreeFunc = func;
    gColTreeWork = work;
    ColTree_VisitNode(nodes, box, 0);
    return gColTreeNum;
}
