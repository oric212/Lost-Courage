#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* What the fighters say: lines of their own voice files, and those of their special attacks. */

#define VOICE_NEAR 200.0f /* full volume */
#define VOICE_FAR 1500.0f
#define VOLUME_MAX 127
#define PAN_MIDDLE 64

#define VOICES 40
#define VOICES_SHORT 15 /* those before it are in the memory of the sound processor */
#define VOICE_NONE -1
#define VOICE_OTHER 22 /* guess: the file used when FighterGauge.unk2C is set */

#define ADX_PAN_MAX 15
#define ADX_VOLUME_MIN -960

#define PLAY_VOICE 3 /* and 4: one for each fighter */

#define NO_LIPS 0x600000 /* word 2: the mouth does not move (guess) */

/* Marks of a motion, CharaMotion_HasMark. */
#define MARK_VOICE 0x8000
#define MARK_VOICE2 0x8000000000
#define MARK_20000 0x20000
#define MARK_40000 0x40000

/* Something a fighter says, in one of several ways. */
typedef struct {
    u8 line;
    u8 num;
    f32 wait; /* seconds until it is said again */
} VoiceEntry; /* 8 */

/* Another view of Fighter. */
typedef struct {
    u8 unk0[0x1024];
    s32 last[VOICES]; /* the line that was used */
    s32 wait[VOICES]; /* pictures */
} FighterVoice;

#define VOICE(fighter) ((FighterVoice *)(fighter))

/* Another view of Chara. */
typedef struct {
    s32 idx;
    s32 id; /* of its voice file */
} VoiceChara;

#define CHARA_ID(fighter) (((VoiceChara *)(fighter)->chara)->id)

/* Matrix of the camera. */
extern VuMtx *gCamera;

f32 Vec_Length(f32 *v); /* length */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
void FighterModel_SetMouth(Fighter *fighter, s32 arg1);
s32 Fighter_GetOtherFlags38(Fighter *fighter);
s32 Large_GetHealthSteal(Fighter *fighter, s32 attack);
s32 CharaMotion_HasMark(Chara *chara, u64 mark);
void CharaFace_Set(Chara *chara, s32 arg1, s32 arg2); /* moves the mouth (guess) */
void Sound_Play(s32 kind, s32 id, s32 volume, s32 pan, s32 pitch); /* plays a sound */
void AdxSe_Play(s32 side, s32 chara, s32 line, s32 volume, s32 pan);
void AdxSe_Stop(s32 side);
s32 AdxSe_GetStat(s32 side);
void Voice_Play(s32 id, s32 volume);

/* The same volume and side as the player of the streams takes them. */
#define GET_ADX(adxVolume, adxPan, volume, pan) \
    adxVolume = ((f32)volume / 127.0f - 1.0f) * 200.0f; \
    adxPan = ((f32)pan / 64.0f - 1.0f) * 15.0f; \
    if (adxVolume > 0) { \
        adxVolume = 0; \
    } \
    if (adxVolume < ADX_VOLUME_MIN) { \
        adxVolume = ADX_VOLUME_MIN; \
    } \
    if (adxPan > ADX_PAN_MAX) { \
        adxPan = ADX_PAN_MAX; \
    } \
    if (adxPan < -ADX_PAN_MAX) { \
        adxPan = -ADX_PAN_MAX; \
    }

/* Volume and side of a voice at a place. */
void FighterVoice_GetPlace(f32 *pos, s32 *volume, s32 *pan) {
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
    left = (1.0f - (dist - VOICE_NEAR) / (VOICE_FAR - VOICE_NEAR)) * 127.0f;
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

VoiceEntry *FighterVoice_GetEntry(s32 num) {
    return &((VoiceEntry *)gFighterSys->unk18)[num];
}

/* Takes the table of what they say from the battle's archive. */
void FighterVoice_Init(void) {
    u32 *archive = gBattle->archive;

    gFighterSys->unk18 = (s32)(archive + (archive[3] >> 2));
}

/* Lets the fighter say something in this picture. */
void Fighter_Say(Fighter *fighter, s32 num) {
    fighter->input.unkB8 = num;
}

void Fighter_UpdateVoice(Fighter *fighter) {
    s32 num = fighter->input.unkB8;
    s32 volume;
    s32 pan;
    s32 ways;
    s32 line;
    s32 i;
    VoiceEntry *entry;

    for (i = 0; i < VOICES; i++) {
        if (VOICE(fighter)->wait[i] > 0) {
            VOICE(fighter)->wait[i]--;
        }
    }
    if (num == VOICE_NONE) {
        return;
    }
    FighterVoice_GetPlace(Fighter_GetBody(fighter)->pos, &volume, &pan);
    if (VOICE(fighter)->wait[num] > 0) {
        return;
    }
    entry = FighterVoice_GetEntry(num);
    ways = entry->num;
    if (ways >= 2) {
        line = entry->line + FightClock_Mod(ways - 1);
        if (line >= VOICE(fighter)->last[num]) {
            line++;
        }
    } else {
        line = entry->line;
    }
    if (num < VOICES_SHORT) {
        Sound_Play(fighter->side + PLAY_VOICE, line, volume, pan, 0);
        if (!Fighter_IsBit(fighter, 2, NO_LIPS)) {
            CharaFace_Set(fighter->chara, 6, 0);
        }
    } else {
        s32 adxVolume;
        s32 adxPan;
        s32 id;

        GET_ADX(adxVolume, adxPan, volume, pan)
        id = CHARA_ID(fighter);
        if (Fighter_GetGauge(fighter)->isBodyChanged) {
            id = VOICE_OTHER;
        }
        AdxSe_Play(fighter->side, id, line, adxVolume, adxPan);
        if (!Fighter_IsBit(fighter, 2, NO_LIPS)) {
            CharaFace_Set(fighter->chara, 2, line);
        }
    }
    VOICE(fighter)->last[num] = line;
    VOICE(fighter)->wait[num] = entry->wait * 30.0f;
}

void FighterVoice_Cut(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 9, 0x4000000)) {
        if (AdxSe_GetStat(fighter->side) == 3) {
            AdxSe_Stop(fighter->side);
        }
    }
}

/* The voices of a special attack, at the marks of its motion. */
void Fighter_UpdateAttackVoice(Fighter *fighter) {
    s32 line = VOICE_NONE;
    s32 attack = 0;
    s32 flags = Motion_GetFlags(Fighter_GetMotion(fighter));
    s32 volume;
    s32 pan;
    s32 adxVolume;
    s32 adxPan;

    if (flags & 0x20000000) {
        line = 0x53;
    }
    if (flags & 0x40000000) {
        line = 0x55;
        attack = 1;
    }
    if (flags & 0x4000000) {
        line = 0x57;
        attack = 2;
    }
    if (flags & 0x8000000) {
        line = 0x59;
        attack = 3;
    }
    if (flags & 0x10000000) {
        line = 0x5B;
        attack = 4;
    }
    if (line < 0) {
        return;
    }
    FighterVoice_GetPlace(Fighter_GetBody(fighter)->pos, &volume, &pan);
    GET_ADX(adxVolume, adxPan, volume, pan)
    if (CharaMotion_HasMark(fighter->chara, MARK_VOICE)) {
        AdxSe_Play(fighter->side, CHARA_ID(fighter), line, adxVolume, adxPan);
        if (!Fighter_IsBit(fighter, 2, NO_LIPS)) {
            CharaFace_Set(fighter->chara, 2, line);
        }
    }
    if (CharaMotion_HasMark(fighter->chara, MARK_VOICE2)) {
        s32 isOn = 1;

        switch (attack) {
        case 2:
        case 3:
        case 4:
            if (Large_GetHealthSteal(fighter, attack) > 0) {
                if (Fighter_GetOtherFlags38(fighter) & 0x80) {
                    isOn = 0;
                } else {
                    isOn = 1;
                }
            }
            break;
        }
        if (isOn) {
            line++;
            AdxSe_Play(fighter->side, CHARA_ID(fighter), line, adxVolume, adxPan);
            if (!Fighter_IsBit(fighter, 2, NO_LIPS)) {
                CharaFace_Set(fighter->chara, 2, line);
            }
        }
    }
}

void FighterVoice_UpdateDance(Fighter *fighter) {
    s32 line = VOICE_NONE;
    s32 volume;
    s32 pan;
    s32 adxVolume;
    s32 adxPan;

    switch (Fighter_GetState(fighter)) {
    case 0x34:
    case 0x35:
    case 0x36:
        if (Fighter_GetMotion(fighter) == 0x1B5) {
            FighterVoice_GetPlace(Fighter_GetBody(fighter)->pos, &volume, &pan);
            GET_ADX(adxVolume, adxPan, volume, pan)
            if (CharaMotion_HasMark(fighter->chara, MARK_VOICE)) {
                line = 0x5F;
            }
            if (CharaMotion_HasMark(fighter->chara, MARK_VOICE2)) {
                line = 0x60;
            }
            if (CharaMotion_HasMark(fighter->chara, MARK_20000)) {
                line = 0x61;
            }
            if (line >= 0) {
                AdxSe_Play(fighter->side, CHARA_ID(fighter), line, adxVolume, adxPan);
                CharaFace_Set(fighter->chara, 2, line);
                if (fighter->hasModel) {
                    FighterModel_SetMouth(fighter, line);
                }
            }
            if (CharaMotion_HasMark(fighter->chara, MARK_40000)) {
                Voice_Play(0x3C20, adxVolume);
            }
        }
        break;
    }
}

void FighterVoice_UpdatePotara(Fighter *fighter) {
    s32 line = VOICE_NONE;
    s32 volume;
    s32 pan;
    s32 adxVolume;
    s32 adxPan;

    switch (Fighter_GetState(fighter)) {
    case 0x37:
    case 0x38:
    case 0x39:
        if (Fighter_GetMotion(fighter) == 0x1B6) {
            FighterVoice_GetPlace(Fighter_GetBody(fighter)->pos, &volume, &pan);
            GET_ADX(adxVolume, adxPan, volume, pan)
            if (CharaMotion_HasMark(fighter->chara, MARK_VOICE)) {
                line = 0x62;
            }
            if (CharaMotion_HasMark(fighter->chara, MARK_VOICE2)) {
                line = 0x63;
            }
            if (line >= 0) {
                AdxSe_Play(fighter->side, CHARA_ID(fighter), line, adxVolume, adxPan);
                CharaFace_Set(fighter->chara, 2, line);
            }
            if (CharaMotion_HasMark(fighter->chara, MARK_40000)) {
                Voice_Play(0x3C22, adxVolume);
            }
        }
        break;
    }
}
