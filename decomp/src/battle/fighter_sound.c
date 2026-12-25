#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "battle/stg_col.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The sounds of the fighters: they are asked for with one bit each and played once in every picture. */

#define SOUND_NEAR 200.0f /* full volume */
#define SOUND_FAR 1500.0f
#define VOLUME_MAX 127
#define PAN_MIDDLE 64

/* The voice lines that both players hear (guess): one bit for each. */
#define LINE_FIRST 0x3C1B
#define LINE_NUM 32
#define LINE_BYTES (LINE_NUM / 8)
#define LINE_NEAR 200.0f
#define LINE_FAR 1500.0f
#define VOLUME_MIN -960

#define SOUND_BYTES 16
#define CRY_BYTES 4

/* First argument of func_00297FE0: where it plays, and how. */
#define PLAY_SOUND 1
#define PLAY_CRY 2 /* guess */
#define PLAY_VOICE 3 /* and 4: one for each fighter */
#define PLAY_STOP 0x40
#define PLAY_LOOP 0x80 /* guess */

/* A sound of the battle's archive. */
typedef struct {
    s16 pitchMin;
    s16 pitchMax;
    u8 steps; /* from one to the other */
    u8 flags; /* 2: only for the fighter that is shown (guess); 4: PLAY_LOOP */
} SoundEntry; /* 6 */

#define SOUNDS ((SoundEntry *)gBattle->unkB0)
#define CRIES ((SoundEntry *)gBattle->unkB4)

/* Another view of Fighter: one bit for each sound. */
typedef struct {
    u8 unk0[0x340];
    u8 asked[SOUND_BYTES];
    u8 playing[SOUND_BYTES]; /* the lasting ones */
    u8 cry[CRY_BYTES];
    u8 unk364[0x16C];
    u8 oldAsked[SOUND_BYTES]; /* 0x4D0: two pictures ago */
    u8 unk4E0[0x10];
    u8 oldCry[CRY_BYTES];
} FighterSound;

/* Another view of BattleWork. */
typedef struct {
    u8 unk0[0x90];
    u8 lasting[SOUND_BYTES]; /* the sounds that go on until they are stopped */
} SoundWork;

#define SOUND(fighter) ((FighterSound *)(fighter))

#define HAS_BIT(bits, num) (((bits)[(num) / 8] >> ((num) % 8)) & 1)

/* Another view of FighterInput. */
typedef struct {
    u8 unk0[0xB4];
    u8 line[LINE_BYTES];
} LineInput;

#define LINES(input) ((LineInput *)&(input))

/* Matrix of the camera. */
extern VuMtx *gCamera;

void Voice_Play(s32 id, s32 volume);
void func_00297FE0(s32 kind, s32 id, s32 volume, s32 pan, s32 pitch); /* plays a sound */
s32 func_002127C0(Fighter *fighter); /* the camera is that of the fighter (guess) */
s32 func_00210D98(Fighter *fighter);
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
s32 Large_GetFlags(Fighter *fighter, s32 attack);
s32 CharaMotion_HasMark(Chara *chara, s64 mark);
f32 Vec_Length(f32 *v); /* length */

/* Volume and side of a sound at a place. */
void Sound_GetVolumePan(f32 *pos, s32 *volume, s32 *pan, f32 near, f32 far) {
    VuVec way;
    VuVec dir;
    VuMtx view;
    f32 dist;
    f32 yaw;
    f32 angle;
    s32 left;
    s32 right;

    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        *volume = VOLUME_MAX;
        *pan = PAN_MIDDLE;
        return;
    }
    sceVu0InversMatrix(view, *gCamera);
    sceVu0SubVector(way, pos, view[3]);
    dist = Vec_Length(way);
    sceVu0CopyVector(dir, view[2]);
    yaw = atan2f(way[0], way[2]);
    angle = Angle_Wrap(yaw - atan2f(dir[0], dir[2]));
    left = (1.0f - (dist - near) / (far - near)) * 127.0f;
    if (left < 0) {
        left = 0;
    }
    if (left > VOLUME_MAX) {
        left = VOLUME_MAX;
    }
    right = sinf(angle) * 64.0f + 64.0f;
    if (right < 0) {
        right = 0;
    }
    if (right > VOLUME_MAX) {
        right = VOLUME_MAX;
    }
    *volume = left;
    *pan = right;
}

/* Asks for a sound. */
void Fighter_AskSound(Fighter *fighter, s32 num) {
    if ((u32)num < SOUND_BYTES * 8) {
        SOUND(fighter)->asked[num / 8] |= 1 << (num % 8);
    }
}

void func_0020FC88(s32 id) {
    func_00297FE0(PLAY_SOUND | PLAY_STOP, id, 0, 0, 0);
}

/* Plays the sounds asked for and stops the lasting ones that are no longer asked for. */
void func_0020FCB0(Fighter *fighter) {
    s32 volume;
    s32 pan;
    u32 i;
    s32 j;

    Sound_GetVolumePan(Fighter_GetBody(fighter)->pos, &volume, &pan, SOUND_NEAR, SOUND_FAR);
    for (i = 0; i < SOUND_BYTES; i++) {
        if (SOUND(fighter)->asked[i] || SOUND(fighter)->oldAsked[i]) {
            for (j = 0; j < 8; j++) {
                s32 bit = 1 << j;
                s32 id = i * 8 + j;
                SoundEntry *entry = &SOUNDS[id];

                if (SOUND(fighter)->asked[i] & bit) {
                    s32 steps;
                    s32 range;
                    s32 pitch;

                    if ((entry->flags & 2) && !func_002127C0(fighter)) {
                        continue;
                    }
                    steps = entry->steps;
                    if (steps == 0) {
                        steps = 1;
                    }
                    range = entry->pitchMax - entry->pitchMin;
                    range = range * FightClock_Mod(steps) / (steps - 1);
                    pitch = entry->pitchMin + range;
                    if (HAS_BIT(((SoundWork *)gBattle)->lasting, id)) {
                        if (!((SOUND(fighter)->playing[i] >> j) & 1)) {
                            func_00297FE0(PLAY_SOUND | PLAY_LOOP, id, volume, pan, pitch);
                            SOUND(fighter)->playing[i] |= bit;
                        }
                    } else if (entry->flags & 4) {
                        func_00297FE0(PLAY_SOUND | PLAY_LOOP, id, volume, pan, pitch);
                    } else {
                        func_00297FE0(PLAY_SOUND, id, volume, pan, pitch);
                    }
                } else if ((SOUND(fighter)->playing[i] >> j) & 1) {
                    func_00297FE0(PLAY_SOUND | PLAY_STOP, id, 0, 0, 0);
                    SOUND(fighter)->playing[i] &= ~bit;
                }
            }
        }
    }
}

/* Stops all lasting sounds of the fighter. */
void func_0020FF28(Fighter *fighter) {
    u32 i;
    s32 j;

    for (i = 0; i < SOUND_BYTES; i++) {
        if (SOUND(fighter)->asked[i] || SOUND(fighter)->oldAsked[i]) {
            for (j = 0; j < 8; j++) {
                u8 *playing = &SOUND(fighter)->playing[i];
                s32 bit = 1 << j;

                if (*playing & bit) {
                    func_00297FE0(PLAY_SOUND | PLAY_STOP, i * 8 + j, 0, 0, 0);
                    *playing &= ~bit;
                }
            }
        }
    }
}

/* Plays a sound at a place. */
void Sound_PlayAt(f32 *pos, s32 id) {
    SoundEntry *entry = &SOUNDS[id];
    s32 volume;
    s32 pan;
    s32 steps;
    s32 range;

    Sound_GetVolumePan(pos, &volume, &pan, SOUND_NEAR, SOUND_FAR);
    steps = entry->steps;
    if (steps == 0) {
        steps = 1;
    }
    range = entry->pitchMax - entry->pitchMin;
    func_00297FE0(PLAY_SOUND, id, volume, pan, entry->pitchMin + range * FightClock_Mod(steps) / (steps - 1));
}

/* Asks for a sound of the second kind. */
void func_002100C0(Fighter *fighter, s32 num) {
    if ((u32)num < CRY_BYTES * 8) {
        SOUND(fighter)->cry[num / 8] |= 1 << (num % 8);
    }
}

void func_00210110(Fighter *fighter) {
    s32 volume;
    s32 pan;
    u32 i;
    s32 j;

    Sound_GetVolumePan(Fighter_GetBody(fighter)->pos, &volume, &pan, SOUND_NEAR, SOUND_FAR);
    for (i = 0; i < CRY_BYTES; i++) {
        if (SOUND(fighter)->cry[i] || SOUND(fighter)->oldCry[i]) {
            for (j = 0; j < 8; j++) {
                s32 bit = 1 << j;

                if (SOUND(fighter)->cry[i] & bit) {
                    s32 id = i * 8 + j;
                    SoundEntry *entry = &CRIES[id];
                    s32 steps;
                    s32 range;

                    if ((entry->flags & 2) && !func_002127C0(fighter)) {
                        continue;
                    }
                    steps = entry->steps;
                    if (steps == 0) {
                        steps = 1;
                    }
                    range = entry->pitchMax - entry->pitchMin;
                    func_00297FE0(PLAY_CRY, id, volume, pan,
                                  entry->pitchMin + range * FightClock_Mod(steps) / (steps - 1));
                }
            }
        }
    }
}

/* The same as Sound_PlayAt for the second kind. */
void func_002102B0(f32 *pos, s32 id, f32 near, f32 far) {
    SoundEntry *entry = &CRIES[id];
    s32 volume;
    s32 pan;
    s32 steps;
    s32 range;

    Sound_GetVolumePan(pos, &volume, &pan, near, far);
    steps = entry->steps;
    if (steps == 0) {
        steps = 1;
    }
    range = entry->pitchMax - entry->pitchMin;
    func_00297FE0(PLAY_CRY, id, volume, pan, entry->pitchMin + range * FightClock_Mod(steps) / (steps - 1));
}

/* The voice at the start of a special attack (guess). */
void func_00210360(Fighter *fighter) {
    s32 voice = -1;
    s32 flags = Motion_GetFlags(Fighter_GetMotion(fighter));
    s32 volume;
    s32 pan;

    if (flags & 0x20000000) {
        voice = 0x25;
    }
    if (flags & 0x40000000) {
        voice = 0x29;
    }
    if (voice >= 0) {
        s32 side = fighter->side;
        s32 kind;

        Sound_GetVolumePan(Fighter_GetBody(fighter)->pos, &volume, &pan, SOUND_NEAR, SOUND_FAR);
        kind = side + PLAY_VOICE;
        if (fighter->input.unkBC >= 0) {
            func_00297FE0(kind, voice + fighter->input.unkBC, volume, pan, 0);
        }
    }
}

/* The voices during it, at the marks of the motion. */
void func_00210410(Fighter *fighter) {
    s32 voice = -1;
    s32 attack = 2;
    s32 flags = Motion_GetFlags(Fighter_GetMotion(fighter));
    s32 volume;
    s32 pan;

    if (flags & 0x4000000) {
        voice = 0x2D;
    }
    if (flags & 0x8000000) {
        voice = 0x31;
        attack = 3;
    }
    if (flags & 0x10000000) {
        voice = 0x35;
        attack = 4;
    }
    if (voice >= 0) {
        s32 side = fighter->side;
        s32 kind;

        if (flags & 0x10) {
            side = Fighter_GetOtherSide(fighter);
        }
        kind = side + PLAY_VOICE;
        Sound_GetVolumePan(Fighter_GetBody(fighter)->pos, &volume, &pan, SOUND_NEAR, SOUND_FAR);
        if (CharaMotion_HasMark(fighter->chara, 0x10000)) {
            func_00297FE0(kind, voice, volume, pan, 0);
        }
        if (CharaMotion_HasMark(fighter->chara, 0x20000)) {
            if (Large_GetFlags(fighter, attack) & 0x100) {
                if (!(func_00210D98(fighter) & 0x80)) {
                    func_00297FE0(kind, voice + 1, volume, pan, 0);
                }
            } else {
                func_00297FE0(kind, voice + 1, volume, pan, 0);
            }
        }
        if (CharaMotion_HasMark(fighter->chara, 0x40000)) {
            if (Large_GetFlags(fighter, attack) & 0x200) {
                if (!(func_00210D98(fighter) & 0x80)) {
                    func_00297FE0(kind, voice + 2, volume, pan, 0);
                }
            } else {
                func_00297FE0(kind, voice + 2, volume, pan, 0);
            }
        }
        if (CharaMotion_HasMark(fighter->chara, 0x80000)) {
            func_00297FE0(kind, voice + 3, volume, pan, 0);
        }
    }
}

/* Marks a line. */
void func_00210618(Fighter *fighter, s32 id) {
    s32 idx = id - LINE_FIRST;

    if (idx < 0) {
        idx = 0;
    }
    if (idx >= 0 && idx < LINE_NUM) {
        LINES(fighter->input)->line[idx / 8] |= 1 << (idx % 8);
    }
}

/* Not matching yet: the original steps through the older marks, here one pointer serves both tests. */
#ifdef NON_MATCHING
static __inline__ s32 IsMarked(Fighter *fighter, s32 byte, s32 bit) {
    return LINES(fighter->input)->line[byte] & (1 << bit);
}

/* Plays the marked ones, as loud as the fighter is near. */
void func_00210670(Fighter *fighter) {
    s32 volume;
    s32 pan;
    s32 level;
    u32 i;
    s32 j;

    Sound_GetVolumePan(Fighter_GetBody(fighter)->pos, &volume, &pan, LINE_NEAR, LINE_FAR);
    level = (volume / 127.0f - 1.0f) * 200.0f;
    if (level > 0) {
        level = 0;
    }
    if (level < VOLUME_MIN) {
        level = VOLUME_MIN;
    }
    for (i = 0; i < LINE_BYTES; i++) {
        if (((u8 *)&fighter->input.unkB4)[i] || ((u8 *)&fighter->oldInput.unkB4)[i]) {
            for (j = 0; j < 8; j++) {
                if (IsMarked(fighter, i, j)) {
                    Voice_Play(i * 8 + LINE_FIRST + j, level);
                }
            }
        }
    }
}
#else
__asm__(".section .lit4\n"
        ".globl D_00385A0C\nD_00385A0C: .word 0x44BB8000\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_sound", func_00210670);
#endif
