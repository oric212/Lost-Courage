#include "common.h"
#include "game/save_data.h"
#include "sys/file.h"

/*
 * Streamed sound: background music, stage sounds and voices, each on its own ADXT player. Volumes are in tenths of a
 * decibel, from 0 down to ADX_SILENT.
 */

#define ADX_SILENT (-960)
#define ADX_FADE_STEP 125
#define VOLUME_MAX 9

/* A file id as the two arguments CRI wants: archive number and index in it. */
#define FILE_ARG(id) gFilePartId[(id) < FILE_PART1_FIRST ? 0 : 1], (id) < FILE_PART1_FIRST ? (id) : (id) - FILE_PART1_FIRST

void Adx_ResumeVoices(void);

/* Stops every player and waits until all are idle. */
void Adx_StopAll(void) {
    s32 i;

    Adx_ResumeVoices();
    ADXT_Stop(gAdxBgm);
    ADXT_Stop(gAdxMap);
    ADXT_Stop(gAdxVoice);
    for (i = 0; i < 2; i++) {
        ADXT_Stop(gAdxSe[i]);
    }
    for (;;) {
        if (ADXT_GetStat(gAdxBgm) == 0 && ADXT_GetStat(gAdxMap) == 0 && ADXT_GetStat(gAdxVoice) == 0) {
            for (i = 0; i < 2; i++) {
                if (ADXT_GetStat(gAdxSe[i]) != 0) {
                    break;
                }
            }
            if (i == 2) {
                break;
            }
        }
        ADXM_ExecMain();
    }
}

/* The music volume option as an ADXT volume; full volume is -8 dB. */
s32 Adx_BgmVolume(void) {
    s32 option;
    f32 volume;

    option = gSaveData->bgmVolume;
    if (option == 0) {
        return ADX_SILENT;
    }
    if (option == VOLUME_MAX) {
        volume = -80.0f;
    } else {
        volume = (f32)(option - VOLUME_MAX) * 24.0f + -80.0f;
    }
    return (s32)volume;
}

void Bgm_UpdateVolume(void) {
    ADXT_SetOutVol(gAdxBgm, Adx_BgmVolume());
}

void Bgm_Play(s32 id) {
    ADXT_SetOutVol(gAdxBgm, Adx_BgmVolume());
    ADXT_StartAfs(gAdxBgm, FILE_ARG(id));
    ADXT_SetOutputMono(gSaveData->mono);
}

/* One step of fading out. */
void Bgm_FadeOut(void) {
    s32 volume;

    volume = ADXT_GetOutVol(gAdxBgm);
    if (volume - ADX_FADE_STEP < ADX_SILENT) {
        volume = ADX_SILENT;
    }
    ADXT_SetOutVol(gAdxBgm, volume - ADX_FADE_STEP);
}

s32 Bgm_GetStat(void) {
    return ADXT_GetStat(gAdxBgm);
}

void Map_SetVolume(s32 volume) {
    ADXT_SetOutVol(gAdxMap, volume);
}

/* Starts silent; the caller sets the volume. */
void Map_Play(s32 id) {
    ADXT_SetOutVol(gAdxMap, ADX_SILENT);
    ADXT_StartAfs(gAdxMap, FILE_ARG(id));
    ADXT_SetOutputMono(gSaveData->mono);
}

void Map_Stop(void) {
    ADXT_Stop(gAdxMap);
}

/* A volume reduced by one of the two voice options. */
s32 Adx_VoiceVolume(s32 volume, s32 useVoiceOption) {
    s32 option;
    s32 result;
    f32 v;

    if (useVoiceOption) {
        option = gSaveData->voiceVolume;
    } else {
        option = gSaveData->seVolume;
    }
    if (option == 0) {
        return ADX_SILENT;
    }
    if (option == VOLUME_MAX) {
        v = (f32)volume;
    } else {
        v = (f32)volume - (f32)(VOLUME_MAX - option) / 10.0f * 128.0f;
    }
    result = (s32)v;
    if (result > 0) {
        result = 0;
    }
    if (result < ADX_SILENT) {
        result = ADX_SILENT;
    }
    return result;
}

/* A character's voice line in battle: 100 files for each character, once per language. */
void AdxSe_Play(s32 side, s32 chara, s32 line, s32 volume, s32 pan) {
    s32 id;
    s32 first;

    ADXT_SetOutPan(gAdxSe[side], 0, pan);
    ADXT_SetOutPan(gAdxSe[side], 1, pan);
    ADXT_SetOutVol(gAdxSe[side], Adx_VoiceVolume(volume, 1));
    first = chara * 100;
#ifdef BT2_PC
    /* The English disc holds the win lines of Super Saiyan 2 Goku two files early (docs/original_bugs.md). */
    if ((gSaveData->flags & 1) && chara == 2 && line >= 30 && line <= 37) {
        line -= 2;
    }
#endif
    if (gSaveData->flags & 1) {
        id = first + line + 0x74F3;
    } else {
        id = first + line + 0x3E43;
    }
    ADXT_StartAfs(gAdxSe[side], FILE_ARG(id));
}

void AdxSe_Stop(s32 side) {
    ADXT_Stop(gAdxSe[side]);
}

s32 AdxSe_GetStat(s32 side) {
    return ADXT_GetStat(gAdxSe[side]);
}

void Adx_PauseVoices(void) {
    s32 i;

    ADXT_Pause(gAdxVoice, 1);
    for (i = 0; i < 2; i++) {
        ADXT_Pause(gAdxSe[i], 1);
    }
}

void Adx_ResumeVoices(void) {
    s32 i;

    ADXT_Pause(gAdxVoice, 0);
    for (i = 0; i < 2; i++) {
        ADXT_Pause(gAdxSe[i], 0);
    }
}

/* Files 0x3C1B to 0x3C26 follow the sound effect option, all others the voice option. */
void Voice_Play(s32 id, s32 volume) {
    if (id >= 0xBDE && id < 0x33CA) {
        ADXT_SetOutVol(gAdxVoice, Adx_VoiceVolume(volume, 1));
    } else if (id >= 0x3C1B && id < 0x3C27) {
        ADXT_SetOutVol(gAdxVoice, Adx_VoiceVolume(volume, 0));
    } else {
        ADXT_SetOutVol(gAdxVoice, Adx_VoiceVolume(volume, 1));
    }
    ADXT_StartAfs(gAdxVoice, FILE_ARG(id));
}

void Voice_FadeOut(void) {
    s32 volume;

    volume = ADXT_GetOutVol(gAdxVoice);
    ADXT_SetOutVol(gAdxVoice, volume - ADX_FADE_STEP);
}

s32 Voice_GetStat(void) {
    return ADXT_GetStat(gAdxVoice);
}

void Voice_Stop(void) {
    ADXT_Stop(gAdxVoice);
}

/* The same on the second battle voice player; here files 0x76A to 0x859 follow the sound effect option as well. */
void Voice2_Play(s32 id, s32 volume) {
    if ((id >= 0x76A && id < 0x85A) || (id >= 0x3C1B && id < 0x3C27)) {
        ADXT_SetOutVol(gAdxSe[1], Adx_VoiceVolume(volume, 0));
    } else {
        ADXT_SetOutVol(gAdxSe[1], Adx_VoiceVolume(volume, 1));
    }
    ADXT_StartAfs(gAdxSe[1], FILE_ARG(id));
}

/* Reads the volume of the other voice player, as the original does. */
void Voice2_FadeOut(void) {
    s32 volume;

    volume = ADXT_GetOutVol(gAdxVoice);
    ADXT_SetOutVol(gAdxSe[1], volume - ADX_FADE_STEP);
}

s32 Voice2_GetStat(void) {
    return ADXT_GetStat(gAdxSe[1]);
}

void Voice2_Stop(void) {
    ADXT_Stop(gAdxSe[1]);
}

void Adx_UpdateOutputMode(void) {
    ADXT_SetOutputMono(gSaveData->mono);
}
