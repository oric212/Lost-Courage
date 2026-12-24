#ifndef BATTLE_MENU_TEXT_H
#define BATTLE_MENU_TEXT_H

#include "types.h"

u64 *Menu_DrawPart(u64 *pkt, s32 x, s32 y, s32 width, s32 height, s32 idx, s32 row, s32 isCentered); /* battle_menu.c */
void *Menu_DrawPicture4(void *pkt, s32 x0, s32 x1, s32 y, s32 unused);
void *Menu_DrawPicture5(void *pkt, s32 x0, s32 x1, s32 y, s32 unused);
s32 MenuText_IsLineEnd(u16 c);
u16 *MenuText_SkipLine(u16 *text);
u64 Menu_GetPictureTex(s32 idx);
u64 *Menu_DrawPicture(u64 *pkt, s32 x, s32 y, s32 width, s32 height, s32 idx);
u64 *Menu_DrawPower(u64 *pkt, s32 x, s32 y, u16 kind);
u64 *Menu_DrawButtons(u64 *pkt, s32 x, s32 y, u16 *text, s32 unused);
s32 Menu_IsSkillLocked(s32 kind, s32 num, s32 fighter);
u64 *Menu_DrawSkills(u64 *pkt, s32 x0, s32 x1, s32 y0, s32 y1, s32 scroll, s32 fighter);
u64 *Menu_DrawScrollBar(u64 *pkt, s32 unused, s32 x, s32 y0, s32 y1, s32 scroll);
s32 Menu_GetScrollMax(void);
u16 *Menu_FindName(s32 idx);
void Menu_DrawName(s32 x, s32 y, s32 idx, f32 alpha, s32 align);

#endif
