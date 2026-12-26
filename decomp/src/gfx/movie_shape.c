#include "common.h"
#include "gfx/movie_parts.h"

/* The shapes of a movie that are shown: one or more pictures each. */

MoviePic *Movie_GetPic(Movie *movie, s32 id) {
    return movie->picture[id];
}

MovieShape *MovieShapeList_GetFree(MovieShapeList *list) {
    MovieShape *shape = list->shape;
    u32 i;

    for (i = 0; i < list->num; i++, shape++) {
        if (!shape->isUsed) {
            memset(shape, 0, sizeof(MovieShape));
            return shape;
        }
    }
    return NULL;
}

/* Puts the shape's place and colour on the picture, then those of the clip it stands in. */
void MovieQuad_Transform(MovieQuad *quad, MovieMtx *mtx, MovieColor *color, MovieLook *parent, s32 x, s32 y) {
    f32 oldX;
    f32 oldY;
    s32 i;

    for (i = 0; i < 3; i++) {
        oldX = quad->corner[i].x;
        oldY = quad->corner[i].y;
        quad->corner[i].x = oldX * mtx->m[0][0] + oldY * mtx->m[1][0] + mtx->m[0][2];
        quad->corner[i].y = oldX * mtx->m[0][1] + oldY * mtx->m[1][1] + mtx->m[1][2];
        if (parent == NULL) {
            quad->corner[i].x += x;
            quad->corner[i].y += y;
        }
    }
    quad->corner[3].x = quad->corner[1].x + quad->corner[2].x - quad->corner[0].x;
    quad->corner[3].y = quad->corner[1].y + quad->corner[2].y - quad->corner[0].y;
    quad->color[0] = MOVIE_CLAMP_BYTE((s32)(quad->color[0] * color->mul[0]) + color->add[0]);
    quad->color[1] = MOVIE_CLAMP_BYTE((s32)(quad->color[1] * color->mul[1]) + color->add[1]);
    quad->color[2] = MOVIE_CLAMP_BYTE((s32)(quad->color[2] * color->mul[2]) + color->add[2]);
    quad->color[3] = MOVIE_CLAMP_BYTE((s32)(quad->color[3] * color->mul[3]) + color->add[3]);
    if (parent != NULL) {
        f32 scaleX = parent->mtx.m[0][0];
        f32 scaleY = parent->mtx.m[1][1];

        if (parent->flags & CLIP_SCALE) {
            scaleX *= parent->scaleX;
            scaleY *= parent->scaleY;
        }
        for (i = 0; i < 3; i++) {
            oldX = quad->corner[i].x;
            oldY = quad->corner[i].y;
            quad->corner[i].x = oldX * scaleX + oldY * parent->mtx.m[1][0] + parent->mtx.m[0][2];
            quad->corner[i].y = oldX * parent->mtx.m[0][1] + oldY * scaleY + parent->mtx.m[1][2];
            if (parent->flags & CLIP_POS) {
                quad->corner[i].x += parent->x;
                quad->corner[i].y += parent->y;
            }
            if (!(parent->flags & CLIP_FIXED)) {
                quad->corner[i].x += x;
                quad->corner[i].y += y;
            }
        }
        quad->corner[3].x = quad->corner[1].x + quad->corner[2].x - quad->corner[0].x;
        quad->corner[3].y = quad->corner[1].y + quad->corner[2].y - quad->corner[0].y;
        quad->color[0] = MOVIE_CLAMP_BYTE((s32)(quad->color[0] * parent->color.mul[0]) + parent->color.add[0]);
        quad->color[1] = MOVIE_CLAMP_BYTE((s32)(quad->color[1] * parent->color.mul[1]) + parent->color.add[1]);
        quad->color[2] = MOVIE_CLAMP_BYTE((s32)(quad->color[2] * parent->color.mul[2]) + parent->color.add[2]);
        quad->color[3] = MOVIE_CLAMP_BYTE((s32)(quad->color[3] * parent->color.mul[3]) + parent->color.add[3]);
        if (parent->flags & CLIP_BRIGHT) {
            quad->color[0] = quad->color[0] * parent->bright;
            quad->color[1] = quad->color[1] * parent->bright;
            quad->color[2] = quad->color[2] * parent->bright;
        }
        if (parent->flags & CLIP_ALPHA) {
            quad->color[3] = quad->color[3] * parent->alpha;
        }
    }
}

/* There can be no more shapes than depths. */
s32 MovieShapeList_Init(MovieShapeList *list, Movie *movie) {
    s32 num;
    s32 size;

    num = movie->root->layerNum;
    num += MovieClipList_CountLayers(movie->clips);
    size = num * sizeof(MovieShape);
    list->shape = Mem_Alloc(size);
    memset(list->shape, 0, size);
    list->num = num;
    return size;
}

void MovieShapeList_Term(MovieShapeList *list) {
    if (list->shape != NULL) {
        Mem_Free(list->shape);
        list->shape = NULL;
    }
}

void MovieShapeList_Reset(MovieShapeList *list) {
    memset(list->shape, 0, list->num * sizeof(MovieShape));
}

MovieShape *MovieShapeList_Add(MovieShapeList *list, u32 id, MovieMtx *mtx, MovieColor *color) {
    MovieShape *shape = MovieShapeList_GetFree(list);

    if (shape == NULL) {
        return NULL;
    }
    shape->isUsed = 1;
    shape->id = id;
    if (mtx != NULL) {
        shape->mtx = *mtx;
    } else {
        MovieMtx_Init(&shape->mtx);
    }
    if (color != NULL) {
        shape->color = *color;
    } else {
        MovieColor_Init(&shape->color);
    }
    return shape;
}

void MovieShape_Free(MovieShape *shape) {
    memset(shape, 0, sizeof(MovieShape));
    shape->isUsed = 0;
}

void MovieShape_Move(MovieShape *shape, MovieMtx *mtx, MovieColor *color) {
    if (mtx != NULL) {
        shape->mtx = *mtx;
    }
    if (color != NULL) {
        shape->color = *color;
    }
}

/* A shape's data: size, number of pictures; each one's number, left, right, top, bottom. */
void MovieShape_Draw(MovieShape *shape, MovieLook *parent, Movie *movie) {
    struct {
        s32 left;
        s32 top;
        s32 right;
        s32 bottom;
    } box;
    MovieQuad quad;
    u8 num;
    u16 id;
    s32 pos = 0;
    MoviePic *pic;
    s32 i;
    u8 *data = MovieData_GetShape(movie->data, shape->id);

    pos += 2;
    MOVIE_READ_BYTE(num, data, pos);
    for (i = 0; i < num; i++) {
        memset(&quad, 0, sizeof(quad));
        MOVIE_READ(id, data, pos, 2);
        memcpy(&box.left, data + pos, 4);
        memcpy(&box.right, data + pos + 4, 4);
        memcpy(&box.top, data + pos + 8, 4);
        memcpy(&box.bottom, data + pos + 12, 4);
        pos += 16;
        pic = Movie_GetPic(movie, id);
        if (pic == NULL) {
            continue;
        }
        quad.corner[0].x = box.left;
        quad.corner[0].y = box.top;
        quad.corner[1].x = box.right;
        quad.corner[1].y = box.top;
        quad.corner[2].x = box.left;
        quad.corner[2].y = box.bottom;
        quad.corner[3].x = box.right;
        quad.corner[3].y = box.bottom;
        quad.rect.left = 0;
        quad.rect.right = MovieData_GetPictureWidth(movie->data, id);
        quad.rect.top = 0;
        quad.rect.bottom = MovieData_GetPictureHeight(movie->data, id);
        quad.rect.clut = 0;
        quad.color[0] = quad.color[1] = quad.color[2] = quad.color[3] = 0x80;
        MovieQuad_Transform(&quad, &shape->mtx, &shape->color, parent, movie->x, movie->y);
        if (parent != NULL) {
            if (parent->flags & CLIP_RECT) {
                quad.rect.left = parent->rect.left;
                quad.rect.right = parent->rect.right;
                quad.rect.top = parent->rect.top;
                quad.rect.bottom = parent->rect.bottom;
                quad.rect.clut = 0;
            }
            if (parent->flags & CLIP_CLUT) {
                quad.rect.clut = parent->rect.clut;
            }
            if (parent->flags & CLIP_FLIP_X) {
                quad.flags |= DRAW_FLIP_X;
            }
            if (parent->flags & CLIP_FLIP_Y) {
                quad.flags |= DRAW_FLIP_Y;
            }
            if (parent->flags & CLIP_SCROLL) {
                quad.flags |= DRAW_REPEAT;
#ifdef BT2_PC
                quad.flags |= parent->flags & SCROLL_FRACTION(15, 15);
#endif
            }
            if (parent->flags & CLIP_ADD) {
                quad.flags |= DRAW_ADD;
            }
            if (parent->flags & CLIP_SUB) {
                quad.flags |= DRAW_SUB;
            }
            MovieQuad_Draw(pic, &quad);
        } else {
            MovieQuad_Draw(pic, &quad);
        }
    }
}
