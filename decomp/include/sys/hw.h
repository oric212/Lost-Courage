#ifndef SYS_HW_H
#define SYS_HW_H

#include "common.h"

/*
 * The PS2's hardware registers, by address. On the PC nothing lies there: the PC version's model of the hardware answers
 * (runtime/native/game_block.cpp), the same one that the recompiled code uses.
 */
#ifdef BT2_PC
u32 Hw_Read32(u32 address);
void Hw_Write32(u32 address, u32 value);
u64 Hw_Read64(u32 address);
void Hw_Write64(u32 address, u64 value);
/* A step of the game is done and waits for its time: kind is PC_SETTINGS->stepKind, isSteered whether the player steers. */
void Pc_WaitStep(s32 kind, s32 isSteered);
#define HW_READ32(address) Hw_Read32(address)
#define HW_WRITE32(address, value) Hw_Write32(address, value)
#define HW_READ64(address) Hw_Read64(address)
#define HW_WRITE64(address, value) Hw_Write64(address, value)
#else
#define HW_READ32(address) (*(volatile u32 *)(address))
#define HW_WRITE32(address, value) (*(volatile u32 *)(address) = (value))
#define HW_READ64(address) (*(volatile u64 *)(address))
#define HW_WRITE64(address, value) (*(volatile u64 *)(address) = (value))
#endif

#endif
