#ifndef SYS_PAD_VIB_H
#define SYS_PAD_VIB_H

#include "types.h"

void PadVib_Init(void);
void PadVib_Add(s32 player, s32 big, s32 small); /* big: 0 to 127 */
void PadVib_Update(void);

#endif
