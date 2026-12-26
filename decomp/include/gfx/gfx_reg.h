#ifndef GFX_GFX_REG_H
#define GFX_GFX_REG_H

#include "types.h"

/* Single settings of the graphics chip, each sent as a packet of its own. */
void GsReg_ShowBuffer(s32 field, s32 isOn); /* shows the finished buffer */
void GsReg_FlushTex(void); /* the next texture is read anew */
void GsReg_SetFrame(s32 addr, s32 width, s32 mask); /* where is drawn to */
void GsReg_SetClamp(s32 modeU, s32 modeV, s32 minU, s32 maxU, s32 minV, s32 maxV);
void GsReg_SetScissor(s32 left, s32 right, s32 top, s32 bottom); /* the part of the picture that is drawn to */
void GsReg_SetOffset(s32 x, s32 y);
void GsReg_SetZbuf(s32 addr, s32 isLocked); /* the depth buffer; 1: it is not written */
void GsReg_SetTex0(u64 value);
void GsReg_SetTex1(u64 value);
void GsReg_SetFba(s32 isOn);
void GsReg_SetColclamp(u64 value); /* colours are cut off at 255 (1) or go round (0) */
void GsReg_SetAlpha(u64 value);
u64 GsReg_GetDither(u32 idx);
void GsReg_FillRect(s32 x, s32 y, s32 w, s32 h, u8 isBlended, u64 color);
void GsReg_FillPicture(s32 addr, s32 w, s32 h, s32 mask, u64 alpha, u64 color);
void GsReg_DrawVeil(void);

#endif
