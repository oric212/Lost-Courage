#ifndef SCREEN_VOICE_TEXT_H
#define SCREEN_VOICE_TEXT_H

#include "types.h"

void VoiceText_Start(void *data);
void VoiceText_Update(void);
s32 VoiceText_IsOpen(void);
void VoiceText_Stop(void);

#endif
