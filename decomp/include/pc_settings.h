#ifndef PC_SETTINGS_H
#define PC_SETTINGS_H

/*
 * What the player of the PC version chose, for the game's code. The PC version writes it to memory of the PS2's system,
 * which nothing uses there (runtime/host/live_settings.cpp); it may change at any picture.
 */
#ifdef BT2_PC
typedef struct {
    s32 useStruggleButton; /* two fighters struggle: Square in place of turning the sticks */
    s32 onlineSide; /* an online battle: 1 or 2, the player at this machine; else 0 */
    s32 fightPictures; /* the game counts the pictures of fights here */
    s32 isWide; /* the picture is shown 16:9 */
    s32 blur; /* fights, how the background blurs: PC_BLUR_... */
    s32 isBloomNative; /* the PC version draws the bloom from its parameters (runtime/gs/gpu/native/bloom.cpp) */
    s32 namesParts; /* 60 fps: the packets of the fighters' parts say whose they are (runtime/vu/vif1_blend.h) */
    s32 shot; /* counted up when the camera may jump; not when it only turns fast */
    s32 shotCamera; /* the camera drawn last */
    s32 isDirect[2]; /* the camera of each side did not follow slowly in the last picture */
    s32 isEnergyLight; /* fights: blasts and beams light what is near them (src/gfx/look.c) */
    s32 hasContactShadows; /* fights: it is darker where things meet */
    s32 hasRichColors; /* fights: stronger colours */
    s32 fightsBegun; /* the game counts the fights whose loading is over here, before their first picture */
    s32 stepKind; /* the loop that runs: PC_STEP_..., for the pictures between its steps (Pc_WaitStep) */
    s32 debugAttack; /* tool runs: the state that side 0 is forced into, -1: several in turn, 0: none (src/battle/debug_attack.c) */
} PcSettings;

#define PC_BLUR_FULL 0 /* the game's */
#define PC_BLUR_LIGHT 1 /* a quarter as much */
#define PC_BLUR_OFF 2

#define PC_STEP_OTHER 0
#define PC_STEP_FIGHT 1
#define PC_STEP_SCENE 2 /* a scene of the story or its map */

#define PC_SETTINGS ((volatile PcSettings *)0x000FFF00)
#define WIDE_OR(wide, normal) (PC_SETTINGS->isWide ? (wide) : (normal))

/*
 * The colour for a copy of the picture that is only bent, not blurred: the new renderer keeps it as sharp as the picture
 * (runtime/scene/scene_reader.cpp). Its Q, 2.0 in the place of 1.0, has no use where texture coordinates are in pixels.
 */
#define PC_SHARP_COPY 0x4000000080808080
#else
#define WIDE_OR(wide, normal) normal
#endif

#endif
