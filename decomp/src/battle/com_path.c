#include "battle/com.h"
#include "battle/battle_work.h"
#include "battle/stg_col.h"
#include "sys/vu0.h"
#include "gfx/collision.h"
#include "sys/lib.h"

f32 Stage_GetTop(void); /* the stage's highest place */
f32 Stage_GetBottom(void); /* its lowest */
void func_00295CC0(ColSeg *seg, f32 *from, f32 *to);

#define COL_OBJ 0x40000000

/* Distance between two places. */
f32 Com_GetDist(f32 *a, f32 *b) {
    f32 dist;

    __asm__ volatile("lqc2 $vf1, 0(%1)\n"
                     "lqc2 $vf2, 0(%2)\n"
                     "vsub.xyz $vf1, $vf1, $vf2\n"
                     "vmul.xyz $vf1, $vf1, $vf1\n"
                     "vaddy.x $vf1, $vf1, $vf1y\n"
                     "vaddz.x $vf1, $vf1, $vf1z\n"
                     "vsqrt $Q, $vf1x\n"
                     "vwaitq\n"
                     "vaddq.x $vf1, $vf0, $Q\n"
                     "qmfc2.ni $2, $vf1\n"
                     "mtc1 $2, %0"
                     : "=f"(dist)
                     : "r"(a), "r"(b)
                     : "$2");
    return dist;
}

/* Its square. */
f32 Com_GetDistSq(f32 *a, f32 *b) {
    f32 dist;

    __asm__ volatile("lqc2 $vf1, 0(%1)\n"
                     "lqc2 $vf2, 0(%2)\n"
                     "vsub.xyz $vf1, $vf1, $vf2\n"
                     "vmul.xyz $vf1, $vf1, $vf1\n"
                     "vaddy.x $vf1, $vf1, $vf1y\n"
                     "vaddz.x $vf1, $vf1, $vf1z\n"
                     "qmfc2.ni $2, $vf1\n"
                     "mtc1 $2, %0"
                     : "=f"(dist)
                     : "r"(a), "r"(b)
                     : "$2");
    return dist;
}

/* Finds the nodes closest to a place. */
void Com_FindNear(ComWork *com, f32 *pos) {
    ComNodes *nodes = gCom->nodes;
    ComFind *find = &com->find;
    f32 best[COM_NEAR_MAX];
    f32 dist;
    s32 i;
    s32 j;
    s32 k;

    for (j = 0; j < COM_NEAR_MAX; j++) {
        best[j] = 1e13f;
        find->nearNode[j] = -1;
    }
    for (i = 0; i < nodes->num; i++) {
        if (nodes->nodeObj[i] >= 0 && !StageObj_IsBroken(nodes->nodeObj[i])) {
            continue;
        }
        dist = Com_GetDistSq(pos, nodes->point[i]);
        for (j = 0; j < COM_NEAR_MAX; j++) {
            if (dist < best[j]) {
                for (k = COM_NEAR_MAX - 1; k > j; k--) {
                    best[k] = best[k - 1];
                    find->nearNode[k] = find->nearNode[k - 1];
                }
                best[j] = dist;
                find->nearNode[j] = i;
                break;
            }
        }
    }
}

s32 Com_IsQueueEmpty(ComWork *com) {
    return com->find.num == 0;
}

/* Where a node of this cost belongs in the queue. */
s32 Com_FindSlot(ComWork *com, f32 cost) {
    ComFind *find = &com->find;
    s32 i;

    for (i = 0; i < find->num; i++) {
        if (cost < find->node[find->queue[find->head + i]].cost) {
            return find->head + i;
        }
    }
    return find->head + find->num;
}

void Com_PushNode(ComWork *com, u8 node, u8 prev, s8 link, f32 cost) {
    ComFind *find = &com->find;
    s32 slot;
    s32 i;

    find->flags[node] |= 1;
    slot = Com_FindSlot(com, cost);
    for (i = find->head + find->num; i > slot; i--) {
        find->queue[i] = find->queue[i - 1];
    }
    find->queue[slot] = node;
    find->node[node].prev = prev;
    find->node[node].cost = cost;
    find->node[node].link = link;
    find->num++;
}

u8 Com_PopNode(ComWork *com) {
    ComFind *find = &com->find;
    u8 node;

    if (find->num <= 0) {
        return COM_NO_NODE;
    }
    node = find->queue[find->head];
    find->num--;
    find->head++;
    if (find->head >= COM_NODE_MAX) {
        find->head = 0;
    }
    return node;
}

/* Cost of a way over this link: what lies behind, the link, and the straight line to the goal. */
f32 Com_GetCost(ComWork *com, s32 node, s32 link, f32 cost) {
    ComNodes *nodes = gCom->nodes;
    ComFind *find = &com->find;
    f32 sum = 0.0f;

    sum += cost;
    sum += nodes->linkDist[node * nodes->linkMax + link];
    /* The first place is &nodes->point[...]; only this order of the sum gives the original code. */
    sum += Com_GetDist((f32 *)(nodes->link[node * nodes->linkMax + link] * sizeof(VuVec) + (s32)nodes->point),
                       nodes->point[find->last]);
    return sum;
}

/* Follows the search back from its last node. */
void Com_MakePath(ComWork *com, s32 node) {
    ComNodes *nodes = gCom->nodes;
    ComFind *find = &com->find;
    ComPath *path = &com->path;
    s32 obj;
    s32 link;
    s32 from;
    s32 i;

    i = 0;
    sceVu0CopyVector(path->point[i], find->to);
    path->floor[i] = path->point[i][1];
    path->ceil[i] = path->point[i][1];
    path->floorObj[i] = -1;
    path->ceilObj[i] = -1;
    path->dist[i] = 0.0f;
    path->midFloor[i] = 0;
    path->midObj[i] = -1;
    path->flags[i] = 0;
    path->step[i] = 0;
    i++;

    sceVu0CopyVector(path->point[i], nodes->point[node]);
    obj = nodes->obj[node];
    if (obj < 0) {
        path->floor[i] = nodes->floor[node];
        path->ceil[i] = nodes->ceil[node];
        path->floorObj[i] = -1;
        path->ceilObj[i] = -1;
    } else if (StageObj_IsBroken(obj)) {
        path->floor[i] = nodes->floorBroken[node];
        path->ceil[i] = nodes->ceilBroken[node];
        path->floorObj[i] = -1;
        path->ceilObj[i] = -1;
    } else {
        path->floor[i] = nodes->floor[node];
        path->ceil[i] = nodes->ceil[node];
        path->floorObj[i] = obj;
        path->ceilObj[i] = obj;
    }
    path->dist[i] = Com_GetDist(path->point[i - 1], path->point[i]);
    path->midFloor[i] = (path->floor[i - 1] + path->floor[i]) * 0.5f;
    path->midObj[i] = -1;
    path->flags[i] = 4;
    path->step[i] = 1;
    i++;

    link = find->node[node].link;
    from = find->node[node].prev;
    while (from != COM_NO_NODE && i < COM_PATH_MAX) {
        sceVu0CopyVector(path->point[i], nodes->point[from]);
        obj = nodes->obj[from];
        if (obj < 0) {
            path->floor[i] = nodes->floor[from];
            path->ceil[i] = nodes->ceil[from];
            path->floorObj[i] = -1;
            path->ceilObj[i] = -1;
        } else if (StageObj_IsBroken(obj)) {
            path->floor[i] = nodes->floorBroken[from];
            path->ceil[i] = nodes->ceilBroken[from];
            path->floorObj[i] = -1;
            path->ceilObj[i] = -1;
        } else {
            path->floor[i] = nodes->floor[from];
            path->ceil[i] = nodes->ceil[from];
            path->floorObj[i] = obj;
            path->ceilObj[i] = obj;
        }
        path->dist[i] = nodes->linkDist[from * nodes->linkMax + link];
        obj = nodes->linkObj[from * nodes->linkMax + link];
        if (obj < 0) {
            path->midFloor[i] = nodes->linkFloor[from * nodes->linkMax + link];
            path->midObj[i] = -1;
        } else if (StageObj_IsBroken(obj)) {
            path->midFloor[i] = nodes->linkFloorBroken[from * nodes->linkMax + link];
            path->midObj[i] = -1;
        } else {
            path->midFloor[i] = nodes->linkFloor[from * nodes->linkMax + link];
            path->midObj[i] = obj;
        }
        path->flags[i] = 0;
        path->step[i] = 1;
        i++;
        link = find->node[from].link;
        from = find->node[from].prev;
    }

    sceVu0CopyVector(path->point[i], find->from);
    path->floor[i] = Stage_GetBottom();
    path->ceil[i] = Stage_GetTop();
    path->floorObj[i] = -1;
    path->ceilObj[i] = -1;
    path->dist[i] = Com_GetDist(path->point[i - 1], path->point[i]);
    path->midFloor[i] = (path->floor[i - 1] + path->floor[i]) * 0.5f;
    path->midObj[i] = -1;
    path->flags[i] = 7;
    path->step[i] = 1;
    i++;

    path->num = i;
    path->cutFrom = i - 1;
    path->isDone = 0;
    path->cutTo = 0;
    path->isChecked = 0;
    path->id = (path->id + 1) & 0xFFFF;
}

f32 Com_GetNodeCeil(ComNodes *nodes, s32 node) {
    s32 obj = nodes->obj[node];
    f32 y;

    if (obj < 0) {
        y = nodes->ceil[node];
    } else if (StageObj_IsBroken(obj)) {
        y = nodes->ceilBroken[node];
    } else {
        y = nodes->ceil[node];
    }
    return y;
}

f32 Com_GetNodeFloor(ComNodes *nodes, s32 node) {
    s32 obj = nodes->obj[node];
    f32 y;

    if (obj < 0) {
        y = nodes->floor[node];
    } else if (StageObj_IsBroken(obj)) {
        y = nodes->floorBroken[node];
    } else {
        y = nodes->floor[node];
    }
    return y;
}

f32 Com_GetLinkFloor(ComNodes *nodes, s32 node, s32 link) {
    f32 floor = 0.0f;
    s32 obj;

    if (node == COM_NO_NODE) {
        return floor;
    }
    if (link < 0) {
        return floor;
    }
    obj = nodes->linkObj[node * nodes->linkMax + link];
    if (obj < 0) {
        floor = nodes->linkFloor[node * nodes->linkMax + link];
    } else if (StageObj_IsBroken(obj)) {
        floor = nodes->linkFloorBroken[node * nodes->linkMax + link];
    } else {
        floor = nodes->linkFloor[node * nodes->linkMax + link];
    }
    return floor;
}

f32 Com_GetLinkDist(ComNodes *nodes, s32 node, s32 link) {
    f32 dist = 0.0f;

    if (node != COM_NO_NODE && link >= 0) {
        dist = nodes->linkDist[node * nodes->linkMax + link];
    }
    return dist;
}

/* Turns the offsets in the stage's nodes into pointers. */
void Com_BindNodes(void) {
    u32 *archive = gBattle->unk4;
    ComNodes *nodes;

    if (archive[17] != archive[16]) {
        nodes = (ComNodes *)&archive[archive[16] / 4];
        gCom->nodes = nodes;
        if (nodes->version == 1000 && nodes->stage == gBattle->setup.stageLoaded) {
            nodes->point = (VuVec *)((u8 *)nodes + nodes->offset[0]);
            nodes->unk4C = (u8 *)nodes + nodes->offset[1];
            nodes->nodeObj = (s8 *)nodes + nodes->offset[2];
            nodes->ceil = (s16 *)((u8 *)nodes + nodes->offset[3]);
            nodes->ceilBroken = (s16 *)((u8 *)nodes + nodes->offset[4]);
            nodes->floor = (s16 *)((u8 *)nodes + nodes->offset[5]);
            nodes->floorBroken = (s16 *)((u8 *)nodes + nodes->offset[6]);
            nodes->obj = (s8 *)nodes + nodes->offset[7];
            nodes->linkDist = (f32 *)((u8 *)nodes + nodes->offset[8]);
            nodes->link = (u8 *)nodes + nodes->offset[9];
            nodes->linkWall = (s8 *)nodes + nodes->offset[10];
            nodes->linkFloor = (s16 *)((u8 *)nodes + nodes->offset[11]);
            nodes->linkFloorBroken = (s16 *)((u8 *)nodes + nodes->offset[12]);
            nodes->linkObj = (s8 *)nodes + nodes->offset[13];
        }
    }
}

void Com_StartFind(ComWork *com, f32 *from, f32 *to) {
    ComFind *find = &com->find;
    ComPath *path = &com->path;

    sceVu0CopyVector(find->from, from);
    sceVu0CopyVector(find->to, to);
    find->head = 0;
    find->num = 0;
    memset(find->flags, 0, sizeof(find->flags));
    path->num = 0;
    find->state = 0;
    find->isBusy = 1;
}

static inline u8 IsQueued(ComFind *find, s32 node) {
    return find->flags[node] & 1;
}

/* One step of the search. */
void Com_UpdateFind(ComWork *com) {
    ComNodes *nodes = gCom->nodes;
    ComFind *find = &com->find;
    ColSeg seg;
    ComFindNode *from;
    u8 node;
    u8 next;
    s32 i;

    if (!find->isBusy) {
        return;
    }
    switch (find->state) {
    case 0:
        Com_FindNear(com, find->from);
        find->near = 0;
        find->first = -1;
        find->state++;
    case 1: {
        s32 near;

        for (i = 0; i < 4; i++, find->near++) {
            near = find->nearNode[find->near];
            func_00295CC0(&seg, find->from, nodes->point[near]);
            if (!StgCol_TraceSegment(&seg)) {
                find->first = near;
                break;
            }
        }
        if (find->near >= COM_NEAR_MAX) {
            find->first = find->nearNode[0];
        }
        if (find->first >= 0) {
            find->state++;
        }
        break;
    }
    case 2:
        Com_FindNear(com, find->to);
        find->near = 0;
        find->last = -1;
        find->state++;
    case 3: {
        s32 near;

        for (i = 0; i < 4; i++, find->near++) {
            near = find->nearNode[find->near];
            func_00295CC0(&seg, find->to, nodes->point[near]);
            if (!StgCol_TraceSegment(&seg)) {
                find->last = near;
                break;
            }
        }
        if (find->near >= COM_NEAR_MAX) {
            find->last = find->nearNode[0];
        }
        if (find->last >= 0) {
            find->state++;
        }
        break;
    }
    case 4:
        Com_PushNode(com, find->first, COM_NO_NODE, -1, 0.0f);
        for (;;) {
            if (Com_IsQueueEmpty(com)) {
                return;
            }
            node = Com_PopNode(com);
            if (node == COM_NO_NODE) {
                return;
            }
            from = &find->node[node];
            if (node == find->last) {
                break;
            }
            find->flags[node] |= 2;
            for (i = 0; i < nodes->linkMax; i++) {
                next = nodes->link[node * nodes->linkMax + i];
                if (next == COM_NO_NODE) {
                    continue;
                }
                if (IsQueued(find, next) || (find->flags[next] & 2)) {
                    continue;
                }
                if (nodes->linkWall[node * nodes->linkMax + i] >= 0 &&
                    !StageObj_IsBroken(nodes->linkWall[node * nodes->linkMax + i])) {
                    continue;
                }
                Com_PushNode(com, next, node, i, Com_GetCost(com, node, i, from->cost));
            }
        }
        find->isBusy = 0;
        Com_MakePath(com, node);
        break;
    }
}

void Com_ResetFind(ComWork *com) {
    ComFind *find = &com->find;
    ComPath *path = &com->path;

    find->head = 0;
    find->num = 0;
    memset(find->flags, 0, sizeof(find->flags));
    path->num = 0;
    find->state = 0;
    find->isBusy = 0;
}

/* Measures one height of the path that is new, or whose object was broken. */
void Com_MeasurePath(ComWork *com) {
    ComPath *path = &com->path;
    ColSeg seg;
    f32 top;
    f32 bottom;
    s32 flags;
    s32 old;
    s32 i;

    if (com->path.num <= 0) {
        return;
    }
    for (i = 0; i < path->num; i++) {
        if (path->floorObj[i] >= 0 && StageObj_IsBroken(path->floorObj[i])) {
            path->floorObj[i] = -1;
            path->flags[i] |= 1;
            path->isChecked = 0;
        }
        if (path->ceilObj[i] >= 0 && StageObj_IsBroken(path->ceilObj[i])) {
            path->ceilObj[i] = -1;
            path->flags[i] |= 2;
            path->isChecked = 0;
        }
        if (path->midObj[i] >= 0 && StageObj_IsBroken(path->midObj[i])) {
            path->midObj[i] = -1;
            path->flags[i] |= 4;
            path->isChecked = 0;
        }
    }
    if (path->isChecked) {
        return;
    }
    path->isChecked = 1;
    top = Stage_GetTop();
    bottom = Stage_GetBottom();
    for (i = 0; i < path->num; i++) {
        old = path->flags[i];
        if (old & 1) {
            func_00295CC0(&seg, path->point[i], path->point[i]);
            seg.to[1] = bottom;
            if (StgCol_TraceSegment(&seg)) {
                path->floor[i] = StgCol_GetHit()->pos[1];
                if (StgCol_GetHit()->poly.flags & COL_OBJ) {
                    path->floorObj[i] = StgCol_GetHit()->obj;
                } else {
                    path->floorObj[i] = -1;
                }
            } else {
                path->floor[i] = bottom;
                path->floorObj[i] = -1;
            }
            flags = path->flags[i] & ~1;
            path->flags[i] = flags;
            path->isChecked = 0;
            break;
        } else if ((path->flags[i] & 4) && i > 0) {
            sceVu0InterVector(seg.from, path->point[i], path->point[i - 1], 0.5f);
            sceVu0CopyVector(seg.to, seg.from);
            seg.to[1] = bottom;
            seg.from[3] = 1.0f;
            seg.to[3] = 1.0f;
            if (StgCol_TraceSegment(&seg)) {
                path->midFloor[i] = StgCol_GetHit()->pos[1];
                if (StgCol_GetHit()->poly.flags & COL_OBJ) {
                    path->midObj[i] = StgCol_GetHit()->obj;
                } else {
                    path->midObj[i] = -1;
                }
            } else {
                path->midFloor[i] = bottom;
                path->midObj[i] = -1;
            }
            flags = path->flags[i] & ~4;
            path->flags[i] = flags;
            path->isChecked = 0;
            break;
        } else if (path->flags[i] & 2) {
            func_00295CC0(&seg, path->point[i], path->point[i]);
            seg.to[1] = top;
            if (StgCol_TraceSegment(&seg)) {
                path->ceil[i] = StgCol_GetHit()->pos[1];
                if (StgCol_GetHit()->poly.flags & COL_OBJ) {
                    path->ceilObj[i] = StgCol_GetHit()->obj;
                } else {
                    path->ceilObj[i] = -1;
                }
            } else {
                path->ceil[i] = top;
                path->ceilObj[i] = -1;
            }
            flags = path->flags[i] & ~2;
            path->flags[i] = flags;
            path->isChecked = 0;
            break;
        }
    }
}

void Com_MeasurePathDist(ComWork *com) {
    ComPath *path = &com->path;
    s32 i;
    s32 flags;

    if (com->path.num <= 0) {
        return;
    }
    for (i = 1; i < path->num; i++) {
        if (path->flags[i] & 8) {
            path->dist[i] = Com_GetDist(path->point[i], path->point[i - 1]);
            flags = path->flags[i] & ~8;
            path->flags[i] = flags;
        }
    }
}

/* Tries one straight line between two points of the path and moves those between them onto it. */
void Com_CutPath(ComWork *com) {
    ComPath *path = &com->path;
    ColSeg seg;
    VuVec diff;
    VuVec move;
    s32 num;
    s32 i;
    s32 j;

    if (com->path.num <= 0) {
        return;
    }
    if (path->num < 3) {
        return;
    }
    if (path->cutFrom < 2) {
        path->isDone = 1;
        return;
    }
    func_00295CC0(&seg, path->point[path->cutFrom], path->point[path->cutTo]);
    if (StgCol_TraceSegment(&seg)) {
        path->cutTo++;
        if (path->cutTo + path->step[path->cutFrom] >= path->cutFrom) {
            path->cutTo = 0;
            path->cutFrom = path->cutFrom - 1 < 0 ? 0 : path->cutFrom - 1;
        }
    } else {
        num = path->cutFrom - path->cutTo;
        if (path->step[path->cutFrom] >= num) {
            path->cutTo = 0;
            path->cutFrom = path->cutFrom - 1 < 0 ? 0 : path->cutFrom - 1;
        } else {
            sceVu0SubVector(diff, seg.to, seg.from);
            for (i = 1; i < num; i++) {
                j = path->cutFrom - i;
                sceVu0ScaleVector(move, diff, i / (f32)num);
                sceVu0AddVector(path->point[j], seg.from, move);
                path->flags[j] |= 0xF;
            }
            path->flags[path->cutFrom] |= 0xC;
            for (i = 0; i < num; i++) {
                j = path->cutFrom - i;
                path->step[j] = num - i;
            }
            for (i = path->num - 1; i > path->cutFrom; i--) {
                if (i - path->cutFrom < path->step[i]) {
                    path->step[i] = i - path->cutFrom;
                }
            }
            path->cutFrom = path->num - 1;
            path->cutTo = 0;
            path->isChecked = 0;
        }
    }
}
