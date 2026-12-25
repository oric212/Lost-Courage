#include "common.h"
#include "gfx/movie_parts.h"

/* What stands at one depth of a movie or clip: a shape, a button or a clip. */

void MovieLayer_SetShape(MovieLayer *layer, s32 id, MovieMtx *mtx, MovieColor *color, Movie *movie) {
    if (layer->shape != NULL) {
        MovieShape_Free(layer->shape);
        layer->shape = NULL;
    }
    layer->shape = MovieShapeList_Add(movie->shapes, id, mtx, color);
}

void MovieLayer_SetButton(MovieLayer *layer, s32 id, Movie *movie) {
    MovieData_GetNum(movie->data, MOVIE_DATA_BUTTONS);
    if (layer->button != NULL) {
        MovieKeys_Remove(movie->keys, layer->button);
        layer->button = NULL;
    }
    layer->button = MovieData_GetButton(movie->data, id);
    MovieKeys_Add(movie->keys, layer->button);
}

void MovieLayer_SetClip(MovieLayer *layer, s32 id, char *name, MovieMtx *mtx, MovieColor *color, Movie *movie) {
    if (layer->clip != NULL) {
        MovieClip_Free(layer->clip);
        layer->clip = NULL;
    }
    layer->clip = MovieClipList_Add(movie->clips, id, name, mtx, color);
}

void MovieLayer_Clear(MovieLayer *layer, Movie *movie) {
    if (layer->shape != NULL) {
        MovieShape_Free(layer->shape);
        layer->shape = NULL;
    }
    if (layer->button != NULL) {
        MovieKeys_Remove(movie->keys, layer->button);
        layer->button = NULL;
    }
    if (layer->clip != NULL) {
        MovieClip_Free(layer->clip);
        layer->clip = NULL;
    }
}

void MovieLayer_Move(MovieLayer *layer, MovieMtx *mtx, MovieColor *color) {
    if (layer->shape != NULL) {
        MovieShape_Move(layer->shape, mtx, color);
    }
    if (layer->clip != NULL) {
        MovieClip_Move(layer->clip, mtx, color);
    }
}

void MovieLayer_Step(MovieLayer *layer, s32 num) {
    if (layer->clip != NULL) {
        MovieSprite_Step(&layer->clip->sprite, num, 1);
    }
}

/* A clip is drawn with its own look on top of its parent's. */
void MovieLayer_Draw(MovieLayer *layer, MovieLook *parent, Movie *movie) {
    if (layer->shape != NULL) {
        MovieShape_Draw(layer->shape, parent, movie);
    }
    if (layer->clip != NULL) {
        if (layer->clip->flags & CLIP_VISIBLE) {
            MovieLook look = layer->clip->look;

            if (parent != NULL) {
                s32 i;

                look.mtx.m[0][0] *= parent->mtx.m[0][0];
                look.mtx.m[1][0] *= parent->mtx.m[1][0];
                look.mtx.m[0][1] *= parent->mtx.m[0][1];
                look.mtx.m[1][1] *= parent->mtx.m[1][1];
                look.mtx.m[0][2] += parent->mtx.m[0][2];
                look.mtx.m[1][2] += parent->mtx.m[1][2];
                if (parent->flags & CLIP_POS) {
                    look.mtx.m[0][2] += parent->x;
                    look.mtx.m[1][2] += parent->y;
                }
                for (i = 0; i < 4; i++) {
                    look.color.mul[i] *= parent->color.mul[i];
                    if (parent->flags & CLIP_ALPHA) {
                        look.color.mul[i] *= parent->alpha;
                    }
                    if (look.color.mul[i] > 1.0f) {
                        look.color.mul[i] = 1.0f;
                    } else if (look.color.mul[i] < 0.0f) {
                        look.color.mul[i] = 0.0f;
                    }
                    look.color.add[i] = MOVIE_CLAMP_BYTE(look.color.add[i] + parent->color.add[i]);
                }
            }
            MovieSprite_Draw(&layer->clip->sprite, &look);
        }
    }
}
