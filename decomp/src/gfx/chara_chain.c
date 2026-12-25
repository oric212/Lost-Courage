#include "common.h"

/*
 * The chains of a character model: parts that hang down and swing, such as hair and tails. Each chain is a row of nodes
 * of the model, each node following the one above it. Where the row starts, func_0026B068 takes the model's own matrix.
 */

#define CHAIN_LINKS 12
#define NODE_FIRST 0x47 /* the nodes before it never swing */

/* A node of the model's tree. */
typedef struct {
    s32 next; /* from here to the next one */
    u16 up; /* how many levels the next one is higher */
    u16 hasNext;
    u8 unk8[2];
    u16 id;
} ModelNode;

typedef struct ChainLink {
    f32 vec[4];
    f32 unk10[4];
    s8 part; /* place in the settings, -1: unused */
    s8 node;
    s8 depth;
    struct ChainLink *parent; /* 0x24 */
    u8 unk28[0x18];
} ChainLink; /* 0x40 */

typedef struct {
    ChainLink link[CHAIN_LINKS];
    s32 num; /* 0x300 */
} Chain;

typedef struct {
    u8 node[CHAIN_LINKS]; /* the nodes that swing */
} ChainSet;

typedef f32 Matrix[4][4];

typedef struct {
    u8 unk0[0x40];
    Matrix mtx; /* 0x40 */
} NodeWork;

typedef struct {
    u8 unk0[0x48];
    ModelNode *nodes; /* 0x48 */
    u8 unk4C[0x910];
    ChainSet *chainSet; /* 0x95C */
    u8 unk960[0x670];
    Chain chain; /* 0xFD0 */
} CharaModel;

NodeWork *func_00269A40(CharaModel *model, s32 node);
void func_0026B068(CharaModel *model, ChainLink *link, Matrix parent, Matrix out);

void Chain_Init(CharaModel *model) {
    ChainLink *parent[CHAIN_LINKS];
    ModelNode *node = model->nodes;
    Chain *chain = &model->chain;
    s32 depth = 0;
    s32 part;
    s32 i;

    chain->num = 0;
    for (i = 0; i < CHAIN_LINKS; i++) {
        chain->link[i].part = -1;
        chain->link[i].vec[0] = 0.0f;
        chain->link[i].vec[1] = 0.0f;
        chain->link[i].vec[2] = 0.0f;
        chain->link[i].vec[3] = 1.0f;
    }
    for (;;) {
        func_00269A40(model, node->id);
        part = -1;
        if (node->id >= NODE_FIRST) {
            for (i = 0; i < CHAIN_LINKS; i++) {
                if (model->chainSet->node[i] == node->id) {
                    part = i;
                    break;
                }
            }
        }
        if (part >= 0) {
            ChainLink *link = &chain->link[chain->num];

            link->part = part;
            link->node = node->id;
            parent[depth] = link;
            link->depth = depth;
            if (depth > 0) {
                link->parent = parent[depth - 1];
            } else {
                link->parent = NULL;
            }
            chain->num++;
            depth++;
            if (node->up != 0) {
                depth -= node->up;
                if (depth < 0) {
                    depth = 0;
                }
            }
        }
        if (node->hasNext) {
            break;
        }
        node = (ModelNode *)((u8 *)node + node->next);
    }
}

void Chain_Step(CharaModel *model) {
    Matrix mtx[CHAIN_LINKS];
    NodeWork *root;
    s32 i;

    for (i = 0; i < model->chain.num; i++) {
        s32 part = model->chain.link[i].part;
        s32 node = model->chain.link[i].node;
        s32 depth = model->chain.link[i].depth;

        if (part < 0) {
            continue;
        }
        if (depth <= 0) {
            root = func_00269A40(model, node);
            if (root != NULL) {
                func_0026B068(model, &model->chain.link[i], root->mtx, mtx[0]);
            }
        } else {
            func_0026B068(model, &model->chain.link[i], mtx[depth - 1], mtx[depth]);
        }
    }
}
