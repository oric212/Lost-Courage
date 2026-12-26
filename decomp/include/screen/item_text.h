#ifndef SCREEN_ITEM_TEXT_H
#define SCREEN_ITEM_TEXT_H

#include "types.h"

/* The window that tells what an item does. */

void ItemText_Init(u32 *file);
void ItemText_Term(void);
void ItemText_Draw(s32 item);
void ItemText_Open(s32 rate);
void ItemText_Close(void);
void ItemText_Step(void);

#endif
