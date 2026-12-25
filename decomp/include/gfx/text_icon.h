#ifndef GFX_TEXT_ICON_H
#define GFX_TEXT_ICON_H

#include "gfx/tex_file.h"
#include "gfx/text.h"

/* Pictures of the controller's buttons inside of texts. The two functions go into the style (Text_SetBeginFunc, Text_SetStepFunc). */
void TextIcon_SetTex(TexFile *tex);
s32 TextIcon_Begin(s32 block);
void TextIcon_Step(struct TextEntry *entry, u64 **pkt, s32 *x, s32 *y, u16 **text, s32 block);

#endif
