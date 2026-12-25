#ifndef GFX_GFX_FRAME_H
#define GFX_GFX_FRAME_H

#include "types.h"

/* Start-up of the graphics chip and the change of its two frame buffers. */

void Gfx_InitQueue(void);
void Gfx_InitBuffers(void);
void Gfx_InitField(void);
void Gfx_ShowFrame(void);
void Gfx_WaitFrame(void);
void Gfx_WaitVsync(void);

#endif
