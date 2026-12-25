#include "common.h"
#include "gfx/movie_parts.h"

/*
 * Reads a movie's file. Nothing in it is aligned.
 * 0x4: how many parts there are of each kind, 0x9: a list of blocks, each with its kind (counted from 1) and its size.
 */

u8 MovieData_GetNum(u8 *data, s32 kind) {
    return data[4 + kind];
}

u8 *MovieData_GetPart(u8 *data, s32 kind) {
    s32 size;
    s32 pos = 9;
    u8 *found = NULL;
    u8 cur;

    for (;;) {
        cur = data[pos++];
        if (cur == 0) {
            break;
        }
        MOVIE_READ(size, data, pos, 4);
        if (cur - 1 == kind) {
            found = data + pos;
            break;
        }
        pos += size;
    }
    return found;
}

u8 *MovieData_GetPicture(u8 *data, u32 idx) {
    u16 size;
    s32 pos = 0;
    u8 *part = MovieData_GetPart(data, MOVIE_DATA_PICTURES);
    u32 i;

    MovieData_GetNum(data, MOVIE_DATA_PICTURES);
    for (i = 0; i < idx; i++) {
        MOVIE_READ(size, part, pos, 2);
        pos += size;
    }
    return part + pos;
}

u8 *MovieData_GetShape(u8 *data, u32 idx) {
    u16 size;
    s32 pos = 0;
    u8 *part = MovieData_GetPart(data, MOVIE_DATA_SHAPES);
    u32 i;

    MovieData_GetNum(data, MOVIE_DATA_SHAPES);
    for (i = 0; i < idx; i++) {
        MOVIE_READ(size, part, pos, 2);
        pos += size;
    }
    return part + pos;
}

u8 *MovieData_GetButton(u8 *data, u32 idx) {
    u8 letter;
    u16 size;
    s32 pos = 0;
    u8 *part = MovieData_GetPart(data, MOVIE_DATA_BUTTONS);
    u32 i;

    MovieData_GetNum(data, MOVIE_DATA_BUTTONS);
    for (i = 0; i < idx; i++) {
        do {
            MOVIE_READ_BYTE(letter, part, pos);
        } while (letter != 0);
        MOVIE_READ(size, part, pos, 2);
        pos += size;
    }
    return part + pos;
}

u8 *MovieData_GetClip(u8 *data, u32 idx) {
    u16 size;
    s32 pos = 0;
    u8 *part = MovieData_GetPart(data, MOVIE_DATA_CLIPS);
    u32 i;

    MovieData_GetNum(data, MOVIE_DATA_CLIPS);
    for (i = 0; i < idx; i++) {
        MOVIE_READ(size, part, pos, 2);
        pos += size;
    }
    pos += 2;
    return part + pos;
}

/* A frame: its label, its size, its tags. NULL behind the last one. */
u8 *MovieData_GetFrame(u8 *frames, u32 idx, u8 withLabel) {
    u16 size;
    u32 i;
    u8 c;
    s32 pos = 0;

    for (i = 0; i < idx; i++) {
        do {
            c = frames[pos++];
        } while (c != 0);
        MOVIE_READ(size, frames, pos, 2);
        pos += size;
        if (size == 0) {
            return NULL;
        }
    }
    if (!withLabel) {
        do {
            c = frames[pos++];
        } while (c != 0);
    }
    return frames + pos;
}


/* The number of the frame with this label, or -1. */
s32 MovieData_FindLabel(u8 *frames, char *label) {
    char name[0x100];
    u16 size;
    u16 tag;
    s32 pos = 0;
    s32 frame = 0;

    for (;;) {
        s32 i;

        memset(name, 0, 0xFF);
        i = 0;
        name[0] = frames[pos++];
        while (name[i] != 0) {
            i++;
            name[i] = frames[pos++];
        }
        if (func_00325B74(name, label) == 0) {
            return frame;
        }
        MOVIE_READ(size, frames, pos, 2);
        if (size == 0) {
            break;
        }
        memcpy(&tag, frames + pos, 2);
        if (tag == 0) {
            break;
        }
        frame++;
        pos += size;
    }
    return -1;
}

void MovieData_ReadString(char *out, u8 *data, s32 *pos) {
    s32 i = 0;

    out[0] = data[*pos];
    (*pos)++;
    while (out[i] != 0) {
        i++;
        out[i] = data[*pos];
        (*pos)++;
    }
}

s32 MovieData_GetPictureWidth(u8 *data, u32 idx) {
    s32 width = 0;

    memcpy(&width, MovieData_GetPicture(data, idx) + 2, 2);
    return width;
}

s32 MovieData_GetPictureHeight(u8 *data, u32 idx) {
    s32 height = 0;

    memcpy(&height, MovieData_GetPicture(data, idx) + 4, 2);
    return height;
}

/* Only the numbers whose bits are set are in the file. */
void MovieData_ReadMtx(MovieMtx *mtx, u8 *data, s32 *pos) {
    s32 bit = 0;
    s32 i;
    s32 j;
    u8 bits = data[*pos];

    (*pos)++;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 3; j++) {
            if ((bits >> bit++) & 1) {
                MOVIE_READ(mtx->m[i][j], data, *pos, 4);
            }
        }
    }
}

void MovieData_ReadColor(MovieColor *color, u8 *data, s32 *pos) {
    s32 bit = 0;
    s32 i;
    u8 bits = data[*pos];

    (*pos)++;
    for (i = 0; i < 4; i++) {
        if ((bits >> bit++) & 1) {
            MOVIE_READ(color->mul[i], data, *pos, 4);
        }
    }
    for (i = 0; i < 4; i++) {
        if ((bits >> bit++) & 1) {
            MOVIE_READ(color->add[i], data, *pos, 2);
        }
    }
}
