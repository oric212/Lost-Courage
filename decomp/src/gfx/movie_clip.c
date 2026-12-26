#include "common.h"
#include "gfx/movie_parts.h"
#include "gfx/text.h"

/* The clips of a movie: movies inside of it, with names. */

u32 func_00325DCC(const char *text); /* strlen */
void *memcpy(void *dst, const void *src, u32 size); /* memcpy */

void MovieMtx_Init(MovieMtx *mtx) {
    mtx->m[1][1] = mtx->m[0][0] = 1.0f;
    mtx->m[0][1] = 0.0f;
    mtx->m[0][2] = 0.0f;
    mtx->m[1][0] = 0.0f;
    mtx->m[1][2] = 0.0f;
}

void MovieColor_Init(MovieColor *color) {
    s32 i;

    for (i = 0; i < 4; i++) {
        color->mul[i] = 1.0f;
        color->add[i] = 0;
    }
}

MovieClip *MovieClipList_GetFree(MovieClipList *list, u32 id) {
    MovieClip *clip = list->clip;
    u32 i;

    for (i = 0; i < list->num; i++, clip++) {
        if (!(clip->flags & CLIP_USED) && clip->id == id) {
            return clip;
        }
    }
    return NULL;
}

/* Gives the size of the memory it has taken. */
s32 MovieClipList_Init(MovieClipList *list, Movie *movie) {
    s32 i = 0;
    s32 layers = 0;
    s32 num = MovieData_GetNum(movie->data, MOVIE_DATA_CLIP_IDS);
    u8 *ids = MovieData_GetPart(movie->data, MOVIE_DATA_CLIP_IDS);

    list->clip = Mem_Alloc(num * sizeof(MovieClip));
    memset(list->clip, 0, num * sizeof(MovieClip));
    for (; i < num; i++) {
        MovieClip *clip = &list->clip[i];

        clip->id = ids[i * 2];
        clip->flags = 0;
        memset(&clip->look, 0, sizeof(MovieLook));
        MovieMtx_Init(&clip->look.mtx);
        MovieColor_Init(&clip->look.color);
        clip->look.alpha = 1.0f;
        layers += MovieSprite_Init(movie, &clip->sprite, MovieData_GetClip(movie->data, clip->id));
    }
    list->num = num;
    return layers + num * sizeof(MovieClip);
}

void MovieClipList_Term(MovieClipList *list) {
    u32 i;

    for (i = 0; i < list->num; i++) {
        MovieSprite_Term(&list->clip[i].sprite);
    }
    if (list->clip != NULL) {
        Mem_Free(list->clip);
        list->clip = NULL;
    }
}

void MovieClipList_Step(MovieClipList *list, s32 num) {
    u32 i;

    for (i = 0; i < list->num; i++) {
        MovieSprite_Step(&list->clip[i].sprite, num, 1);
    }
}

void MovieClipList_Reset(MovieClipList *list) {
    u32 i;

    for (i = 0; i < list->num; i++) {
        MovieClip *clip = &list->clip[i];

        memset(clip->name, 0, sizeof(clip->name));
        clip->flags = 0;
        memset(&clip->look, 0, sizeof(MovieLook));
        clip->look.alpha = 1.0f;
        MovieMtx_Init(&clip->look.mtx);
        MovieColor_Init(&clip->look.color);
        MovieSprite_Reset(&clip->sprite);
    }
}

s32 MovieClipList_CountLayers(MovieClipList *list) {
    s32 num = 0;
    u32 i;

    for (i = 0; i < list->num; i++) {
        num += list->clip[i].sprite.layerNum;
    }
    return num;
}

MovieClip *MovieClipList_Add(MovieClipList *list, u32 id, char *name, MovieMtx *mtx, MovieColor *color) {
    MovieClip *clip = MovieClipList_GetFree(list, id);

    if (clip != NULL) {
        memset(clip->name, 0, sizeof(clip->name));
        memcpy(clip->name, name, func_00325DCC(name));
        clip->flags |= CLIP_USED | CLIP_VISIBLE;
        memset(&clip->look, 0, sizeof(MovieLook));
        clip->look.alpha = 1.0f;
        if (mtx != NULL) {
            clip->look.mtx = *mtx;
        } else {
            MovieMtx_Init(&clip->look.mtx);
        }
        if (color != NULL) {
            clip->look.color = *color;
        } else {
            MovieColor_Init(&clip->look.color);
        }
        clip->sprite.flags |= SPRITE_PLAYING;
        return clip;
    }
    return NULL;
}

void MovieClip_Move(MovieClip *clip, MovieMtx *mtx, MovieColor *color) {
    if (mtx != NULL) {
        clip->look.mtx = *mtx;
    }
    if (color != NULL) {
        clip->look.color = *color;
    }
}

void MovieClip_Free(MovieClip *clip) {
    memset(clip->name, 0, sizeof(clip->name));
    clip->flags = 0;
    memset(&clip->look, 0, sizeof(MovieLook));
    MovieMtx_Init(&clip->look.mtx);
    MovieColor_Init(&clip->look.color);
    MovieSprite_Reset(&clip->sprite);
}

MovieClip *MovieClipList_FindName(MovieClipList *list, char *name) {
    MovieClip *clip = list->clip;
    u32 i;

    for (i = 0; i < list->num; i++, clip++) {
        if (func_00325B74(clip->name, name) == 0) {
            return clip;
        }
    }
    return NULL;
}

void MovieClipList_Find(MovieClipList *list, char *name, MovieRef *ref) {
    u32 i = 0;
    s32 isFound = 0;
    MovieClip *clip;

    memset(ref, 0, sizeof(MovieRef));
    clip = list->clip;
    for (; i < list->num; i++, clip++) {
        if (func_00325B74(clip->name, name) == 0) {
            if (isFound) {
                ref->others++;
            } else {
                ref->idx = i;
                isFound = 1;
            }
        }
    }
    if (!isFound) {
        ref->idx = -1;
        ref->others = 0;
    }
}

/* What follows is done to the clip of a reference and to the others with its name behind it. */
#define FOR_OTHERS(body) \
    num = ref->others; \
    if (num != 0) { \
        for (i = 1; i < list->num - ref->idx; i++) { \
            if (func_00325B74(clip[i].name, clip->name) == 0) { \
                body; \
                num--; \
                if (num == 0) { \
                    break; \
                } \
            } \
        } \
    }

void MovieClipList_SetClut(MovieClipList *list, MovieRef *ref, s32 clut) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.flags |= CLIP_CLUT;
    clip->look.rect.clut = clut;
    FOR_OTHERS({
        clip[i].look.flags |= CLIP_CLUT;
        clip[i].look.rect.clut = clut;
    })
}

void MovieClipList_SetRect(MovieClipList *list, MovieRef *ref, MovieRect *rect) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.rect.left = rect->left;
    clip->look.rect.top = rect->top;
    clip->look.rect.right = rect->right;
    clip->look.rect.bottom = rect->bottom;
    clip->look.flags |= CLIP_RECT;
    FOR_OTHERS({
        clip[i].look.rect.left = rect->left;
        clip[i].look.rect.top = rect->top;
        clip[i].look.rect.right = rect->right;
        clip[i].look.rect.bottom = rect->bottom;
        clip[i].look.flags |= CLIP_RECT;
    })
}

void MovieClipList_SetPos(MovieClipList *list, MovieRef *ref, s32 x, s32 y) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.flags |= CLIP_POS;
    clip->look.x = x;
    clip->look.y = y;
    FOR_OTHERS({
        clip[i].look.flags |= CLIP_POS;
        clip[i].look.x = x;
        clip[i].look.y = y;
    })
}

void MovieClipList_SetAlpha(MovieClipList *list, MovieRef *ref, f32 alpha) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.alpha = alpha > 1.0f ? 1.0f : (alpha < 0.0f ? 0.0f : alpha);
    clip->look.flags |= CLIP_ALPHA;
    FOR_OTHERS({
        clip[i].look.alpha = alpha > 1.0f ? 1.0f : (alpha < 0.0f ? 0.0f : alpha);
        clip[i].look.flags |= CLIP_ALPHA;
    })
}

void MovieClipList_SetScale(MovieClipList *list, MovieRef *ref, f32 x, f32 y) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.flags |= CLIP_SCALE;
    clip->look.scaleX = x;
    clip->look.scaleY = y;
    FOR_OTHERS({
        clip[i].look.flags |= CLIP_SCALE;
        clip[i].look.scaleX = x;
        clip[i].look.scaleY = y;
    })
}

void MovieClipList_SetBright(MovieClipList *list, MovieRef *ref, f32 bright) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.bright = bright > 1.0f ? 1.0f : (bright < 0.0f ? 0.0f : bright);
    clip->look.flags |= CLIP_BRIGHT;
    FOR_OTHERS({
        clip[i].look.bright = bright > 1.0f ? 1.0f : (bright < 0.0f ? 0.0f : bright);
        clip[i].look.flags |= CLIP_BRIGHT;
    })
}

void MovieClipList_ChangeFlags(MovieClipList *list, MovieRef *ref, s32 flags, u8 isOn) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    if (isOn) {
        clip->flags |= flags;
    } else {
        clip->flags &= ~flags;
    }
    FOR_OTHERS({
        if (isOn) {
            clip[i].flags |= flags;
        } else {
            clip[i].flags &= ~flags;
        }
    })
}

#ifdef BT2_PC
/* PC: how far the picture has scrolled between two of its pixels, in sixteenths. */
void MovieClipList_SetScroll(MovieClipList *list, MovieRef *ref, s32 x, s32 y) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 bits = SCROLL_FRACTION(x, y);
    s32 num;
    u32 i;

    clip->look.flags = (clip->look.flags & ~SCROLL_FRACTION(15, 15)) | bits;
    FOR_OTHERS({
        clip[i].look.flags = (clip[i].look.flags & ~SCROLL_FRACTION(15, 15)) | bits;
    })
}
#endif

/* Bug: the others are found, but the flags are set for the first one again. */
void MovieClipList_AddLookFlags(MovieClipList *list, MovieRef *ref, s32 flags) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->look.flags |= flags;
    num = ref->others;
    if (num != 0) {
        i = 1;
        while (1) {
            if (i >= list->num - ref->idx) {
                break;
            }
            if (func_00325B74(clip[i].name, clip->name) == 0) {
                clip->look.flags |= flags;
                num--;
                if (num == 0) {
                    break;
                }
            }
            i++;
        }
    }
}

void MovieClipList_Play(MovieClipList *list, MovieRef *ref) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->sprite.flags &= ~SPRITE_STOPPED;
    clip->sprite.flags |= SPRITE_PLAYING;
    FOR_OTHERS({
        clip[i].sprite.flags &= ~SPRITE_STOPPED;
        clip[i].sprite.flags |= SPRITE_PLAYING;
    })
}

void MovieClipList_Stop(MovieClipList *list, MovieRef *ref) {
    MovieClip *clip = &list->clip[ref->idx];
    s32 num;
    u32 i;

    clip->sprite.flags &= ~SPRITE_PLAYING;
    clip->sprite.flags |= SPRITE_STOPPED;
    FOR_OTHERS({
        clip[i].sprite.flags &= ~SPRITE_PLAYING;
        clip[i].sprite.flags |= SPRITE_STOPPED;
    })
}

void MovieClipList_GotoLabel(MovieClipList *list, MovieRef *ref, char *label) {
    MovieClip *clip = &list->clip[ref->idx];
    MovieClip *other;
    s32 num;
    u32 i;

    MovieSprite_GotoLabel(&clip->sprite, label);
    num = ref->others;
    if (num != 0) {
        i = 1;
        for (other = &clip[i];; other++) {
            if (i >= list->num - ref->idx) {
                break;
            }
            i++;
            if (func_00325B74(other->name, clip->name) == 0) {
                MovieSprite_GotoLabel(&other->sprite, label);
                num--;
                if (num == 0) {
                    break;
                }
            }
        }
    }
}

void MovieClipList_GetPos(MovieClipList *list, MovieRef *ref, s32 *x, s32 *y) {
    MovieClip *clip = &list->clip[ref->idx];
    MovieMtx *mtx = &clip->look.mtx;
    MovieLook *look = &clip->look;

    *x = mtx->m[0][2];
    *y = mtx->m[1][2];
    if (look->flags & CLIP_POS) {
        *x += look->x;
        *y += look->y;
    }
#ifdef BT2_PC
    {
        s32 isMoved = (look->flags & CLIP_POS) != 0;

        Text_SetFraction((s32)((mtx->m[0][2] + (isMoved ? look->x : 0.0f)) * 16.0f) - *x * 16,
                         (s32)((mtx->m[1][2] + (isMoved ? look->y : 0.0f)) * 16.0f) - *y * 16);
    }
#endif
}

f32 MovieClipList_GetAlpha(MovieClipList *list, MovieRef *ref) {
    MovieClip *clip = &list->clip[ref->idx];
    MovieColor *color = &clip->look.color;
    MovieLook *look = &clip->look;
    s32 alpha = MOVIE_CLAMP_BYTE((s32)(color->mul[3] * 128.0f) + color->add[3]);

    if (look->flags & CLIP_ALPHA) {
        return alpha * look->alpha / 128.0f;
    }
    return alpha / 128.0f;
}
