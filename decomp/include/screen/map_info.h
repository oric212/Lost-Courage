#ifndef SCREEN_MAP_INFO_H
#define SCREEN_MAP_INFO_H

#include "types.h"

void MapInfo_Init(void *file, u32 *archive);
void MapInfo_Term(void);
void MapInfo_Draw(void);
void MapInfo_Reset(void);
/* The frame with money, dragon balls and buttons. */
void MapInfo_Open(void);
void MapInfo_Close(void);
/* The name of the place under the cursor. */
void MapInfo_OpenPoint(s32 point, s32 icon);
void MapInfo_ClosePoint(void);
void MapInfo_SetPoint(s32 point, s32 icon);
void MapInfo_ShowHelp(s32 help);
void MapInfo_HideHelp(void);
void MapInfo_SetHelp(s32 help);
void MapInfo_ShowMapButton(void);
void MapInfo_HideMapButton(void);
/* Something found: an item, or money. */
void MapInfo_OpenGift(s32 item, s32 zeni);
void MapInfo_CloseGift(void);

#endif
