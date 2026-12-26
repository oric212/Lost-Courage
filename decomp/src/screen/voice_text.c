#include "common.h"
#include "screen/voice_text.h"
#include "sys/file.h"

/* When the mouth is open while a voice is heard: a list of times that belongs to the voice (guess). */

#define VOICE_STAT_PLAYING 3

typedef struct {
    u16 time;
    u16 isOpen;
} VoiceCue;

typedef struct {
    u8 unk0[8];
    u16 num;
    u8 unkA[6];
    VoiceCue cue[1];
} VoiceCueList;

typedef struct {
    u8 isActive;
    VoiceCue *cue;
    u16 cur;
    u16 num;
    f32 time;
    f32 end;
} VoiceText; /* 0x14 */

extern VoiceText gVoiceText;

s32 gVoiceTextOpen = 0;
s32 gVoiceTextWait = 0; /* until the voice begins */

s32 Voice_GetStat(void);

void VoiceText_Start(void *data) {
    VoiceCueList *list = data;

    memset(&gVoiceText, 0, sizeof(VoiceText));
    gVoiceText.isActive = 1;
    gVoiceText.cur = 0;
    gVoiceText.num = list->num;
    gVoiceText.cue = list->cue;
    gVoiceText.time = 0.0f;
    gVoiceText.end = gVoiceText.cue[gVoiceText.num - 1].time;
    gVoiceTextWait = 1;
    gVoiceTextOpen = 0;
}

void VoiceText_Update(void) {
    s32 found;
    u16 i;

    gVoiceTextOpen = 0;
    if (gVoiceTextWait) {
        if (Voice_GetStat() != VOICE_STAT_PLAYING) {
            return;
        }
        gVoiceTextWait = 0;
    }
    if (!gVoiceText.isActive) {
        return;
    }
    found = -1;
    for (i = gVoiceText.cur; i < gVoiceText.num - 1; i++) {
        if (gVoiceText.cue[i].time <= gVoiceText.time && gVoiceText.time < gVoiceText.cue[i + 1].time) {
            found = i;
            gVoiceText.cur = found;
            break;
        }
    }
    if (gVoiceText.time > gVoiceText.end || found == -1) {
        memset(&gVoiceText, 0, sizeof(VoiceText));
        return;
    }
    if (gVoiceText.cue[found].isOpen) {
        gVoiceTextOpen = 1;
    }
    gVoiceText.time += 1.0f;
}

s32 VoiceText_IsOpen(void) {
    return gVoiceTextOpen;
}

void VoiceText_Stop(void) {
    memset(&gVoiceText, 0, sizeof(VoiceText));
}
