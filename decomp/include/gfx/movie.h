#ifndef GFX_MOVIE_H
#define GFX_MOVIE_H

#include "types.h"

/*
 * Plays the menus' moving pictures: Flash movies, converted, with the tags and action codes of an SWF file.
 * A movie has clips, movies inside of it with names of their own. A screen looks a clip up by its name with
 * Movie_FindClip and changes the way it is drawn.
 */

typedef struct MoviePic MoviePic;
typedef struct MovieSprite MovieSprite;
typedef struct MovieClipList MovieClipList;
typedef struct MovieShapeList MovieShapeList;
typedef struct MovieKeys MovieKeys;

/* Movie.flags; those from MOVIE_SOUND on are only set for one step. */
#define MOVIE_ON 1
#define MOVIE_PAD 2 /* the movie says that it takes the buttons: "pad", "true" */
#define MOVIE_HIDDEN 4
#define MOVIE_SOUND 8 /* "trigger", "se" */
#define MOVIE_SOUND_N(n) (0x10 << (n)) /* "trigger", "se1" to "se5" */
#define MOVIE_END 0x200 /* "trigger", "end" */

typedef struct Movie {
    u8 *data;
    MoviePic **picture; /* the pictures by their numbers; without one nothing is drawn there */
    s32 steps; /* frames for each call of Movie_Step */
    s32 x;
    s32 y; /* 0x10 */
    s32 flags;
    MovieSprite *root;
    MovieClipList *clips;
    MovieShapeList *shapes; /* 0x20 */
    MovieKeys *keys;
} Movie; /* 0x28 */

/* The clips with one name; idx is negative if there is none. */
typedef struct {
    s32 idx; /* the first one */
    s32 others; /* how many more */
} MovieRef;

/* A part of a picture. */
typedef struct {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    s32 clut;
} MovieRect;

/* For Movie_ChangeClip. */
#define MOVIE_CLIP_PLAY 1
#define MOVIE_CLIP_STOP 2
#define MOVIE_CLIP_SHOW 4
#define MOVIE_CLIP_HIDE 8
#define MOVIE_CLIP_FLIP_X 0x10
#define MOVIE_CLIP_FLIP_Y 0x20
#define MOVIE_CLIP_FIXED 0x40 /* does not move with the movie */
#define MOVIE_CLIP_ADD 0x80
#define MOVIE_CLIP_SUB 0x100

void Movie_Open(Movie *movie, u8 *data, MoviePic **picture);
void Movie_Close(Movie *movie);
void Movie_Step(Movie *movie);
void Movie_Draw(Movie *movie);
void Movie_Reset(Movie *movie);
void Movie_SetRate(Movie *movie, u32 rate); /* frames in a second, starts the movie */
void Movie_Pause(Movie *movie);
void Movie_SetPos(Movie *movie, s32 x, s32 y);
void Movie_SetVisible(Movie *movie, u8 isVisible);
s32 Movie_TakesPad(Movie *movie);
s32 Movie_GetFlags(Movie *movie);
void Movie_GotoLabel(Movie *movie, char *label);
void Movie_SkipToLabel(Movie *movie, char *label);
void Movie_StepBy(Movie *movie, s32 num);
void Movie_FindClip(Movie *movie, char *name, MovieRef *ref);
void Movie_SetClipClut(Movie *movie, MovieRef *ref, s32 clut);
void Movie_SetClipRect(Movie *movie, MovieRef *ref, MovieRect *rect);
void Movie_StepClipRect(Movie *movie, MovieRef *ref, s32 *time, s32 *cell, MovieRect *rect, s32 columns, s32 rows,
                        s32 wait);
void Movie_ScrollClipRect(Movie *movie, MovieRef *ref, MovieRect *rect, f32 *x, f32 *y, f32 stepX, f32 stepY);
void Movie_SetClipPos(Movie *movie, MovieRef *ref, s32 x, s32 y);
void Movie_SetClipAlpha(Movie *movie, MovieRef *ref, f32 alpha);
void Movie_SetClipScale(Movie *movie, MovieRef *ref, f32 x, f32 y);
void Movie_SetClipBright(Movie *movie, MovieRef *ref, f32 bright);
void Movie_ChangeClip(Movie *movie, MovieRef *ref, s32 change);
void Movie_GotoClipLabel(Movie *movie, MovieRef *ref, char *label);
void Movie_GetClipPos(Movie *movie, MovieRef *ref, s32 *x, s32 *y);
f32 Movie_GetClipAlpha(Movie *movie, MovieRef *ref);

#endif
