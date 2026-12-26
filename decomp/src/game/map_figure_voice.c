#include "common.h"
#include "game/map_figure.h"
#include "sys/adx.h"

/* Voices of the figures on the map of the story. */

f32 Vec_Length(f32 *v);

#define WRAP_ANGLE(angle) \
    if ((angle) < -FIGURE_PI) { \
        (angle) += FIGURE_TWO_PI; \
    } \
    if ((angle) > FIGURE_PI) { \
        (angle) -= FIGURE_TWO_PI; \
    }

void FigureVoice_GetVolume(f32 *pos, s32 *volume, s32 *pan) {
    VuVec diff;
    VuVec camPos;
    VuVec camAngle;
    f32 dist;
    f32 angle;
    s32 volumeValue;
    s32 panValue;

    sceVu0CopyVector(camPos, MapFigure_Get(0)->cam.pos);
    sceVu0CopyVector(camAngle, MapFigure_Get(0)->cam.angle);
    sceVu0SubVector(diff, pos, camPos);
    dist = Vec_Length(diff);
    angle = atan2f(diff[0], diff[2]) - camAngle[1];
    WRAP_ANGLE(angle);
    volumeValue = (1.0f - (dist - 200.0f) / 1300.0f) * 127.0f;
    if (volumeValue < 0) {
        volumeValue = 0;
    }
    if (volumeValue > 127) {
        volumeValue = 127;
    }
    panValue = sinf(angle) * 64.0f + 64.0f;
    if (panValue < 0) {
        panValue = 0;
    }
    if (panValue > 127) {
        panValue = 127;
    }
    *volume = volumeValue;
    *pan = panValue;
}

void MapFigure_AddVoice(MapFigure *figure, s32 bits) {
    figure->voices |= bits;
}

/* Only the first player's figure speaks. */
void MapFigure_PlayVoices(MapFigure *figure) {
    s32 volume = 127;
    s32 pan = 64;
    s32 line = -1;
    s32 voices = figure->voices;
    s32 chara = ((u8 *)figure->model->files.unk93C)[0x3D];

    if (figure->idx == 0) {
        s32 volumeDb;
        s32 panAngle;

        FigureVoice_GetVolume(figure->pos, &volume, &pan);
        volumeDb = (volume / 127.0f - 1.0f) * 200.0f;
        panAngle = (pan / 64.0f - 1.0f) * 15.0f;
        if (voices & 1) {
            line = (rand() & 1) + 0x4E;
        }
        if (voices & 2) {
            line = 0x52;
        }
        if (line >= 0) {
            AdxSe_Play(figure->idx, chara, line, volumeDb, panAngle);
        }
    }
}
