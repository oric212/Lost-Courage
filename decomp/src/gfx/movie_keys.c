#include "common.h"
#include "gfx/movie_parts.h"
#include "sys/pad.h"

/* A movie's buttons: runs the actions of the ones with the names of the pad's buttons ("btnUp"). */

/* Runs the actions; the codes are those of an SWF file, version 3. */
void MovieKeys_Run(MovieSprite *sprite, u8 *data) {
    u8 code;
    s32 pos;
    MovieSprite *cur = sprite;

    pos = 1;
    MOVIE_READ_BYTE(code, data, pos);
    while (code != 0) {
        switch (code) {
        case 4: /* next frame */
            cur->frame++;
            break;
        case 5: /* previous frame */
            cur->frame--;
            break;
        case 6: /* play */
            cur->flags &= ~SPRITE_STOPPED;
            cur->flags |= SPRITE_PLAYING;
            break;
        case 7: /* stop */
            cur->flags |= SPRITE_STOPPED;
            break;
        case 0x81: /* go to a frame */
            MOVIE_READ(cur->frame, data, pos, 2);
            cur->flags |= SPRITE_GOTO;
            break;
        case 0x83: /* URL */
            while (data[pos] != 0) {
                pos++;
            }
            /* The original has something here that left no code, perhaps the same for the second string. */
            while (data[pos] != 0) {
                pos++;
            }
            break;
        case 0x8A: { /* wait for a frame */
            u16 frame;
            u8 skip;

            MOVIE_READ(frame, data, pos, 2);
            MOVIE_READ_BYTE(skip, data, pos);
            break;
        }
        case 0x8B: { /* set the target */
            char target[0x40];

            memset(target, 0, sizeof(target));
            MovieData_ReadString(target, data, &pos);
            if (target[0] == 0) {
                cur = sprite;
            } else {
                MovieClip *clip = MovieClipList_FindName(sprite->movie->clips, target);

                cur = clip != NULL ? &clip->sprite : sprite;
            }
            break;
        }
        case 0x8C: { /* go to a label */
            char label[0x100];
            s32 frame;

            memset(label, 0, 0xFF);
            MovieData_ReadString(label, data, &pos);
            frame = MovieData_FindLabel(cur->frames, label);
            if (frame >= 0) {
                cur->frame = frame;
            }
            cur->flags |= SPRITE_GOTO;
            break;
        }
        }
        MOVIE_READ_BYTE(code, data, pos);
    }
}

void MovieKeys_Init(MovieKeys *keys, Movie *movie) {
    keys->movie = movie;
}

void MovieKeys_Clear(MovieKeys *keys) {
    memset(keys, 0, sizeof(MovieKeys));
}

void MovieKeys_Step(MovieKeys *keys) {
    MovieSprite *root = keys->movie->root;

    if (((gPad[0].repeat & 0x80) || (gPad[0].pressed & 0x80)) && keys->left != NULL) {
        MovieKeys_Run(root, keys->left);
    }
    if (((gPad[0].repeat & 0x20) || (gPad[0].pressed & 0x20)) && keys->right != NULL) {
        MovieKeys_Run(root, keys->right);
    }
    if (((gPad[0].repeat & 0x10) || (gPad[0].pressed & 0x10)) && keys->up != NULL) {
        MovieKeys_Run(root, keys->up);
    }
    if (((gPad[0].repeat & 0x40) || (gPad[0].pressed & 0x40)) && keys->down != NULL) {
        MovieKeys_Run(root, keys->down);
    }
    if ((gPad[0].pressed & 0x4000) && keys->yes != NULL) {
        MovieKeys_Run(root, keys->yes);
    }
    if ((gPad[0].pressed & 0x1000) && keys->no != NULL) {
        MovieKeys_Run(root, keys->no);
    }
}

void MovieKeys_Reset(MovieKeys *keys) {
    Movie *movie = keys->movie;

    memset(keys, 0, sizeof(MovieKeys));
    keys->movie = movie;
}

/* The button's name, the size of its actions, the actions. */
void MovieKeys_Add(MovieKeys *keys, u8 *button) {
    char name[0x40];
    u16 size;
    s32 pos = 0;
    s32 i = 0;

    name[0] = button[pos++];
    while (name[i] != 0) {
        i++;
        name[i] = button[pos++];
    }
    MOVIE_READ(size, button, pos, 2);
    if (size == 0) {
        return;
    }
    if (func_00325B74(name, "btnLeft") == 0) {
        keys->left = button + pos;
    } else if (func_00325B74(name, "btnRight") == 0) {
        keys->right = button + pos;
    } else if (func_00325B74(name, "btnUp") == 0) {
        keys->up = button + pos;
    } else if (func_00325B74(name, "btnDown") == 0) {
        keys->down = button + pos;
    } else if (func_00325B74(name, "btnYes") == 0) {
        keys->yes = button + pos;
    } else if (func_00325B74(name, "btnNo") == 0) {
        keys->no = button + pos;
    } else if (func_00325B74(name, "btnOther1") == 0) {
        keys->other1 = NULL;
    } else if (func_00325B74(name, "btnOther2") == 0) {
        keys->other2 = NULL;
    }
}

void MovieKeys_Remove(MovieKeys *keys, u8 *button) {
    char name[0x40];
    u16 size;
    s32 pos = 0;
    s32 i = 0;

    name[0] = button[pos++];
    while (name[i] != 0) {
        i++;
        name[i] = button[pos++];
    }
    MOVIE_READ(size, button, pos, 2);
    if (size == 0) {
        return;
    }
    if (func_00325B74(name, "btnLeft") == 0) {
        keys->left = NULL;
    } else if (func_00325B74(name, "btnRight") == 0) {
        keys->right = NULL;
    } else if (func_00325B74(name, "btnUp") == 0) {
        keys->up = NULL;
    } else if (func_00325B74(name, "btnDown") == 0) {
        keys->down = NULL;
    } else if (func_00325B74(name, "btnYes") == 0) {
        keys->yes = NULL;
    } else if (func_00325B74(name, "btnNo") == 0) {
        keys->no = NULL;
    } else if (func_00325B74(name, "btnOther1") == 0) {
        keys->other1 = NULL;
    } else if (func_00325B74(name, "btnOther2") == 0) {
        keys->other2 = NULL;
    }
}
