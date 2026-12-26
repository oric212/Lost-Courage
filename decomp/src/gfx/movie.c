#include "common.h"
#include "gfx/movie_parts.h"
#ifdef BT2_PC
#include "sys/pad.h"
#endif

/* The functions for the screens that show a movie. */

/* The size of all memory taken is added up, but not used. */
void Movie_Open(Movie *movie, u8 *data, MoviePic **picture) {
    s32 size;

    memset(movie, 0, sizeof(Movie));
    movie->data = data;
    movie->picture = picture;
    movie->steps = 0;
    movie->x = 0;
    movie->y = 0;
    movie->root = Mem_Alloc(sizeof(MovieSprite));
    memset(movie->root, 0, sizeof(MovieSprite));
    size = sizeof(MovieSprite);
    size += MovieSprite_Init(movie, movie->root, MovieData_GetPart(movie->data, MOVIE_DATA_ROOT));
    movie->root->flags |= SPRITE_PLAYING;
    movie->clips = Mem_Alloc(sizeof(MovieClipList));
    memset(movie->clips, 0, sizeof(MovieClipList));
    size += sizeof(MovieClipList);
    size += MovieClipList_Init(movie->clips, movie);
    movie->shapes = Mem_Alloc(sizeof(MovieShapeList));
    memset(movie->shapes, 0, sizeof(MovieShapeList));
    size += sizeof(MovieShapeList);
    size += MovieShapeList_Init(movie->shapes, movie);
    movie->keys = Mem_Alloc(sizeof(MovieKeys));
    memset(movie->keys, 0, sizeof(MovieKeys));
    MovieKeys_Init(movie->keys, movie);
    size += sizeof(MovieKeys);
}

void Movie_Close(Movie *movie) {
    if (movie->keys != NULL) {
        MovieKeys_Clear(movie->keys);
        if (movie->keys != NULL) {
            Mem_Free(movie->keys);
            movie->keys = NULL;
        }
    }
    if (movie->shapes != NULL) {
        MovieShapeList_Term(movie->shapes);
        if (movie->shapes != NULL) {
            Mem_Free(movie->shapes);
            movie->shapes = NULL;
        }
    }
    if (movie->clips != NULL) {
        MovieClipList_Term(movie->clips);
        if (movie->clips != NULL) {
            Mem_Free(movie->clips);
            movie->clips = NULL;
        }
    }
    if (movie->root != NULL) {
        MovieSprite_Term(movie->root);
        if (movie->root != NULL) {
            Mem_Free(movie->root);
            movie->root = NULL;
        }
    }
    memset(movie, 0, sizeof(Movie));
}

#ifdef BT2_PC
#define BLOCKED_STEPS 3

/* PC: an animation during which the menu takes no buttons runs three times as fast; what it reports is kept. */
void Movie_Step(Movie *movie) {
    s32 steps = Pad_IsBlocked(movie) ? BLOCKED_STEPS : 1;
    s32 events = 0;

    do {
        movie->flags &= ~0x3F8;
        if (movie->flags & MOVIE_ON) {
            MovieKeys_Step(movie->keys);
            MovieSprite_Step(movie->root, movie->steps, 0);
        }
        events |= movie->flags & 0x3F8;
    } while (--steps > 0 && !(movie->flags & MOVIE_PAD));
    movie->flags |= events;
}
#else
void Movie_Step(Movie *movie) {
    if (movie->flags & 0x3F8) {
        movie->flags &= ~0x3F8;
    }
    if (movie->flags & MOVIE_ON) {
        MovieKeys_Step(movie->keys);
        MovieSprite_Step(movie->root, movie->steps, 0);
    }
}
#endif

void Movie_Draw(Movie *movie) {
    if (!(movie->flags & MOVIE_HIDDEN)) {
        MovieSprite_Draw(movie->root, NULL);
    }
}

void Movie_Reset(Movie *movie) {
    movie->flags = MOVIE_ON;
    MovieSprite_Reset(movie->root);
    movie->root->flags |= SPRITE_PLAYING;
    MovieClipList_Reset(movie->clips);
    MovieShapeList_Reset(movie->shapes);
    MovieKeys_Reset(movie->keys);
}

void Movie_SetRate(Movie *movie, u32 rate) {
    movie->flags |= MOVIE_ON;
    movie->steps = 60 / rate;
}

void Movie_Pause(Movie *movie) {
    movie->flags &= ~MOVIE_ON;
}

void Movie_SetPos(Movie *movie, s32 x, s32 y) {
    movie->x = x;
    movie->y = y;
}

void Movie_SetVisible(Movie *movie, u8 isVisible) {
    if (isVisible) {
        movie->flags &= ~MOVIE_HIDDEN;
    } else {
        movie->flags |= MOVIE_HIDDEN;
    }
}

s32 Movie_TakesPad(Movie *movie) {
#ifdef BT2_PC
    Pad_Keep(movie, (movie->flags & MOVIE_PAD) != 0);
#endif
    return (movie->flags & MOVIE_PAD) != 0;
}

s32 Movie_GetFlags(Movie *movie) {
    return movie->flags;
}

void Movie_GotoLabel(Movie *movie, char *label) {
    MovieSprite_GotoLabel(movie->root, label);
}

void Movie_SkipToLabel(Movie *movie, char *label) {
    MovieSprite_SkipToLabel(movie->root, label);
}

void Movie_StepBy(Movie *movie, s32 num) {
    MovieSprite_StepBy(movie->root, num);
}

void Movie_FindClip(Movie *movie, char *name, MovieRef *ref) {
    memset(ref, 0, sizeof(MovieRef));
    MovieClipList_Find(movie->clips, name, ref);
}

void Movie_SetClipClut(Movie *movie, MovieRef *ref, s32 clut) {
    if (ref->idx >= 0) {
        MovieClipList_SetClut(movie->clips, ref, clut);
    }
}

void Movie_SetClipRect(Movie *movie, MovieRef *ref, MovieRect *rect) {
    if (ref->idx >= 0) {
        MovieClipList_SetRect(movie->clips, ref, rect);
    }
}

/* Shows the cells of a picture one after the other, each for `wait` calls. */
void Movie_StepClipRect(Movie *movie, MovieRef *ref, s32 *time, s32 *cell, MovieRect *rect, s32 columns, s32 rows,
                        s32 wait) {
    MovieRect now;
    s32 num = columns * rows;
    s32 column;
    s32 row;

    if (ref->idx < 0) {
        return;
    }
    *time += 1;
    if (*time % wait == 0) {
        *time = 0;
        *cell += 1;
        if (*cell >= num) {
            *cell = 0;
        }
    }
    if (*cell != 0) {
        column = *cell % columns;
        row = *cell / columns;
    } else {
        row = 0;
        column = 0;
    }
    now.left = rect->left + rect->right * column;
    now.top = rect->top + rect->bottom * row;
    now.right = rect->right + rect->right * column;
    now.bottom = rect->bottom + rect->bottom * row;
    now.clut = 0;
    MovieClipList_SetRect(movie->clips, ref, &now);
}

/* Moves the part of the picture that is seen; x and y keep how far. */
void Movie_ScrollClipRect(Movie *movie, MovieRef *ref, MovieRect *rect, f32 *x, f32 *y, f32 stepX, f32 stepY) {
    MovieRect now;

    if (ref->idx < 0) {
        return;
    }
    now = *rect;
    if (x != NULL) {
        now.left += (s32)*x;
        now.right += (s32)*x;
        *x += stepX;
        if (stepX < 0.0f) {
            if (*x < 0.0f) {
                *x += rect->right;
            }
        } else if (*x >= rect->right) {
            *x -= rect->right;
        }
    }
    if (y != NULL) {
        now.top += (s32)*y;
        now.bottom += (s32)*y;
        *y += stepY;
        if (stepY < 0.0f) {
            if (*y < 0.0f) {
                *y += rect->bottom;
            }
        } else if (*y >= rect->bottom) {
            *y -= rect->bottom;
        }
    }
    MovieClipList_AddLookFlags(movie->clips, ref, CLIP_SCROLL);
    MovieClipList_SetRect(movie->clips, ref, &now);
}

void Movie_SetClipPos(Movie *movie, MovieRef *ref, s32 x, s32 y) {
    if (ref->idx >= 0) {
        MovieClipList_SetPos(movie->clips, ref, x, y);
    }
}

void Movie_SetClipAlpha(Movie *movie, MovieRef *ref, f32 alpha) {
    if (ref->idx >= 0 && !(alpha < 0.0f)) {
        MovieClipList_SetAlpha(movie->clips, ref, alpha);
    }
}

void Movie_SetClipScale(Movie *movie, MovieRef *ref, f32 x, f32 y) {
    if (ref->idx >= 0 && !(x < 0.0f) && !(y < 0.0f)) {
        MovieClipList_SetScale(movie->clips, ref, x, y);
    }
}

void Movie_SetClipBright(Movie *movie, MovieRef *ref, f32 bright) {
    if (ref->idx >= 0 && !(bright < 0.0f)) {
        MovieClipList_SetBright(movie->clips, ref, bright);
    }
}

void Movie_ChangeClip(Movie *movie, MovieRef *ref, s32 change) {
    if (ref->idx < 0) {
        return;
    }
    if (change & MOVIE_CLIP_PLAY) {
        MovieClipList_Play(movie->clips, ref);
    }
    if (change & MOVIE_CLIP_STOP) {
        MovieClipList_Stop(movie->clips, ref);
    }
    if (change & MOVIE_CLIP_SHOW) {
        MovieClipList_ChangeFlags(movie->clips, ref, CLIP_VISIBLE, 1);
    }
    if (change & MOVIE_CLIP_HIDE) {
        MovieClipList_ChangeFlags(movie->clips, ref, CLIP_VISIBLE, 0);
    }
    if (change & MOVIE_CLIP_FLIP_X) {
        MovieClipList_AddLookFlags(movie->clips, ref, CLIP_FLIP_X);
    }
    if (change & MOVIE_CLIP_FLIP_Y) {
        MovieClipList_AddLookFlags(movie->clips, ref, CLIP_FLIP_Y);
    }
    if (change & MOVIE_CLIP_FIXED) {
        MovieClipList_AddLookFlags(movie->clips, ref, CLIP_FIXED);
    }
    if (change & MOVIE_CLIP_ADD) {
        MovieClipList_AddLookFlags(movie->clips, ref, CLIP_ADD);
    }
    if (change & MOVIE_CLIP_SUB) {
        MovieClipList_AddLookFlags(movie->clips, ref, CLIP_SUB);
    }
}

void Movie_GotoClipLabel(Movie *movie, MovieRef *ref, char *label) {
    if (ref->idx >= 0) {
        MovieClipList_GotoLabel(movie->clips, ref, label);
    }
}

void Movie_GetClipPos(Movie *movie, MovieRef *ref, s32 *x, s32 *y) {
    if (ref->idx >= 0) {
        MovieClipList_GetPos(movie->clips, ref, x, y);
    }
}

f32 Movie_GetClipAlpha(Movie *movie, MovieRef *ref) {
    if (ref->idx < 0) {
        return 0.0f;
    }
    return MovieClipList_GetAlpha(movie->clips, ref);
}
