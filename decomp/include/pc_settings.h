#ifndef PC_SETTINGS_H
#define PC_SETTINGS_H

/*
 * What the player of the PC version chose, for the game's code. The PC version writes it to memory of the PS2's system,
 * which nothing uses there (BT2-Native, runtime/host/live_settings.cpp); it may change at any picture.
 */
#ifdef BT2_PC
typedef struct {
    s32 useStruggleButton; /* two fighters struggle: Square in place of turning the sticks */
    s32 onlineSide; /* an online battle: 1 or 2, the player at this machine; else 0 */
    s32 fightPictures; /* the game counts the pictures of fights here */
    s32 isWide; /* the picture is shown 16:9 */
    s32 isBlurLight; /* fights: the background blurs a quarter as much */
} PcSettings;

#define PC_SETTINGS ((volatile PcSettings *)0x000FFF00)
#define WIDE_OR(wide, normal) (PC_SETTINGS->isWide ? (wide) : (normal))
#else
#define WIDE_OR(wide, normal) normal
#endif

#endif
