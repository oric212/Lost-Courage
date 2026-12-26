#ifndef GFX_EDGE_WALL_H
#define GFX_EDGE_WALL_H

#include "battle/eft_task.h"

extern EftClass gEdgeWallSetClass;

s32 EdgeWall_Create(s32 side);
void EdgeWall_Show(void);
void EdgeWall_Hide(void);

#endif
