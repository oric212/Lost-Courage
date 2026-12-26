#include "common.h"
#include "gfx/movie_parts.h"

/* A movie or clip and its frames. The tags are those of an SWF file, with other contents. */

s32 sprintf(char *out, const char *format, ...); /* sprintf */

#define TAG_END 0
#define TAG_SHOW_FRAME 1
#define TAG_PLACE 4
#define TAG_REMOVE 5
#define TAG_ACTIONS 12
#define TAG_PLACE2 26
#define TAG_REMOVE2 28

/* What a tag places. */
#define KIND_SHAPE 1
#define KIND_BUTTON 2
#define KIND_CLIP 3

/* The first byte of TAG_PLACE2. */
#define PLACE_NEW 2 /* else what is there already is moved */
#define PLACE_MTX 4
#define PLACE_COLOR 8
#define PLACE_NAME 0x20

void MovieSprite_Place(MovieSprite *sprite, u8 *data, s32 *pos) {
    MovieMtx mtx;
    MovieColor color;
    struct {
        u16 depth;
        u8 kind;
        u16 id;
    } place;

    MovieMtx_Init(&mtx);
    MovieColor_Init(&color);
    MOVIE_READ(place.depth, data, *pos, 2);
    MOVIE_READ_BYTE(place.kind, data, *pos);
    MOVIE_READ(place.id, data, *pos, 2);
    switch (place.kind) {
    case KIND_SHAPE:
        MovieData_ReadMtx(&mtx, data, pos);
        MovieData_ReadColor(&color, data, pos);
        MovieLayer_SetShape(&sprite->layer[place.depth - 1], place.id, &mtx, &color, sprite->movie);
        break;
    case KIND_BUTTON:
        MovieLayer_SetButton(&sprite->layer[place.depth - 1], place.id, sprite->movie);
        break;
    case KIND_CLIP:
        MovieData_ReadMtx(&mtx, data, pos);
        MovieData_ReadColor(&color, data, pos);
        MovieLayer_SetClip(&sprite->layer[place.depth - 1], place.id, "", &mtx, &color, sprite->movie);
        break;
    }
}

void MovieSprite_Place2(MovieSprite *sprite, u8 *data, s32 *pos) {
    MovieMtx mtx;
    MovieColor color;
    char name[0x40];
    struct {
        u8 flags;
        u16 depth;
        u8 kind;
        u16 id;
    } place;

    MovieMtx_Init(&mtx);
    MovieColor_Init(&color);
    memset(name, 0, sizeof(name));
    MOVIE_READ_BYTE(place.flags, data, *pos);
    MOVIE_READ(place.depth, data, *pos, 2);
    if (place.flags & PLACE_NEW) {
        MOVIE_READ_BYTE(place.kind, data, *pos);
        MOVIE_READ(place.id, data, *pos, 2);
        if (place.flags & PLACE_MTX) {
            MovieData_ReadMtx(&mtx, data, pos);
        }
        if (place.flags & PLACE_COLOR) {
            MovieData_ReadColor(&color, data, pos);
        }
        if (place.flags & PLACE_NAME) {
            s32 i = 0;

            while ((name[i] = data[(*pos)++]) != 0) {
                i++;
            }
        }
        switch (place.kind) {
        case KIND_SHAPE:
            MovieLayer_SetShape(&sprite->layer[place.depth - 1], place.id, &mtx, &color, sprite->movie);
            break;
        case KIND_BUTTON:
            MovieLayer_SetButton(&sprite->layer[place.depth - 1], place.id, sprite->movie);
            break;
        case KIND_CLIP:
            MovieLayer_SetClip(&sprite->layer[place.depth - 1], place.id, name, &mtx, &color, sprite->movie);
            break;
        }
    } else {
        MovieMtx *newMtx = NULL;
        MovieColor *newColor = NULL;

        if (place.flags & PLACE_MTX) {
            MovieData_ReadMtx(&mtx, data, pos);
            newMtx = &mtx;
        }
        if (place.flags & PLACE_COLOR) {
            MovieData_ReadColor(&color, data, pos);
            newColor = &color;
        }
        MovieLayer_Move(&sprite->layer[place.depth - 1], newMtx, newColor);
    }
}

void MovieSprite_Remove(MovieSprite *sprite, u8 *data, s32 *pos) {
    struct {
        u16 depth;
        u8 kind;
        u16 id;
    } place;
    MovieLayer *layer;

    MOVIE_READ(place.depth, data, *pos, 2);
    MOVIE_READ_BYTE(place.kind, data, *pos);
    MOVIE_READ(place.id, data, *pos, 2);
    layer = &sprite->layer[place.depth - 1];
    switch (place.kind) {
    case KIND_SHAPE:
        if (layer->shape != NULL) {
            MovieShape_Free(layer->shape);
            layer->shape = NULL;
        }
        break;
    case KIND_BUTTON:
        if (layer->button != NULL) {
            MovieKeys_Remove(sprite->movie->keys, layer->button);
            layer->button = NULL;
        }
        break;
    case KIND_CLIP:
        if (layer->clip != NULL) {
            MovieClip_Free(layer->clip);
            layer->clip = NULL;
        }
        break;
    }
}

void MovieSprite_Remove2(MovieSprite *sprite, u8 *data, s32 *pos) {
    u16 depth;

    MOVIE_READ(depth, data, *pos, 2);
    MovieLayer_Clear(&sprite->layer[depth - 1], sprite->movie);
}

/* Runs the actions of a frame. While frames are skipped only the "pad" ones count. */
void MovieSprite_RunActions(MovieSprite *sprite, u8 *data, s32 *pos) {
    u8 code;
    MovieSprite *cur = sprite;

    MOVIE_READ_BYTE(code, data, *pos);
    while (code != 0) {
        if (sprite->flags & SPRITE_SKIPPING) {
            switch (code) {
            case 0x81: /* go to a frame */
                *pos += 2;
                break;
            case 0x83: { /* URL */
                char url[0x40];
                char target[0x40];

                memset(url, 0, sizeof(url));
                memset(target, 0, sizeof(target));
                MovieData_ReadString(url, data, pos);
                MovieData_ReadString(target, data, pos);
                if (func_00325B74(url, "pad") == 0) {
                    if (func_00325B74(target, "true") == 0) {
                        sprite->movie->flags |= MOVIE_PAD;
                    } else if (func_00325B74(target, "false") == 0) {
                        sprite->movie->flags &= ~MOVIE_PAD;
                    }
                }
                break;
            }
            case 0x8A: /* wait for a frame */
                *pos += 3;
                break;
            case 0x8B: /* set the target */
                while (data[*pos] != 0) {
                    *pos += 1;
                }
                break;
            case 0x8C: /* go to a label */
                while (data[*pos] != 0) {
                    *pos += 1;
                }
                break;
            }
        } else {
            switch (code) {
            case 4: /* next frame */
                cur->frame++;
                cur->flags &= ~SPRITE_PREV;
                cur->flags |= SPRITE_NEXT;
                break;
            case 5: /* previous frame */
                cur->frame--;
                cur->flags &= ~SPRITE_NEXT;
                cur->flags |= SPRITE_PREV;
                break;
            case 6: /* play */
                cur->flags &= ~SPRITE_STOPPED;
                cur->flags |= SPRITE_PLAYING;
                break;
            case 7: /* stop */
                cur->flags &= ~SPRITE_PLAYING;
                cur->flags |= SPRITE_STOPPED;
                break;
            case 0x81: /* go to a frame */
                MOVIE_READ(cur->frame, data, *pos, 2);
                cur->flags |= SPRITE_GOTO;
                break;
            case 0x83: { /* URL: a message for the game */
                char url[0x40];
                char target[0x40];

                memset(url, 0, sizeof(url));
                memset(target, 0, sizeof(target));
                MovieData_ReadString(url, data, pos);
                MovieData_ReadString(target, data, pos);
                if (func_00325B74(url, "pad") == 0) {
                    if (func_00325B74(target, "true") == 0) {
                        sprite->movie->flags |= MOVIE_PAD;
                    } else if (func_00325B74(target, "false") == 0) {
                        sprite->movie->flags &= ~MOVIE_PAD;
                    }
                } else if (func_00325B74(url, "trigger") == 0) {
                    if (func_00325B74(target, "se") == 0) {
                        sprite->movie->flags |= MOVIE_SOUND;
                    } else if (func_00325B74(target, "end") == 0) {
                        sprite->movie->flags |= MOVIE_END;
                    } else {
                        char sound[0x40];
                        s32 i;

                        memset(sound, 0, sizeof(sound));
                        for (i = 0; i < 5; i++) {
                            sprintf(sound, "se%d", i + 1);
                            if (func_00325B74(target, sound) == 0) {
                                sprite->movie->flags |= MOVIE_SOUND_N(i);
                            }
                        }
                    }
                }
                break;
            }
            case 0x8A: { /* wait for a frame */
                u16 frame;
                u8 skip;

                MOVIE_READ(frame, data, *pos, 2);
                MOVIE_READ_BYTE(skip, data, *pos);
                break;
            }
            case 0x8B: { /* set the target */
                char target[0x40];

                memset(target, 0, sizeof(target));
                MovieData_ReadString(target, data, pos);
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
                MovieData_ReadString(label, data, pos);
                frame = MovieData_FindLabel(cur->frames, label);
                if (frame >= 0) {
                    cur->frame = frame;
                }
                cur->flags |= SPRITE_GOTO;
                break;
            }
            }
        }
        MOVIE_READ_BYTE(code, data, *pos);
    }
}

/* Carries out the tags of a frame; without one the movie stands still. */
void MovieSprite_ShowFrame(MovieSprite *sprite, u8 *data) {
    s32 pos = 0;
    u16 tag = 0;
    u16 size = 0;

    if (data != NULL) {
        MOVIE_READ(size, data, pos, 2);
        if (size != 0) {
            goto found;
        }
    }
    sprite->flags |= SPRITE_STOPPED;
    sprite->frame--;
    return;
found:
    MOVIE_READ(tag, data, pos, 2);
    if (tag == TAG_SHOW_FRAME) {
        return;
    }
    if (tag == TAG_END) {
        sprite->flags |= SPRITE_STOPPED;
        return;
    }
    for (;;) {
        switch (tag) {
        case TAG_PLACE:
            MovieSprite_Place(sprite, data, &pos);
            break;
        case TAG_PLACE2:
            MovieSprite_Place2(sprite, data, &pos);
            break;
        case TAG_REMOVE:
            MovieSprite_Remove(sprite, data, &pos);
            break;
        case TAG_REMOVE2:
            MovieSprite_Remove2(sprite, data, &pos);
            break;
        case TAG_ACTIONS:
            MovieSprite_RunActions(sprite, data, &pos);
            break;
        }
        MOVIE_READ(tag, data, pos, 2);
        if (tag == TAG_SHOW_FRAME) {
            return;
        }
        if (tag == TAG_END) {
            sprite->flags |= SPRITE_STOPPED;
            return;
        }
    }
}

/* The data: the number of depths, then the frames. Gives the size of the memory it has taken. */
s32 MovieSprite_Init(Movie *movie, MovieSprite *sprite, u8 *data) {
    memset(sprite, 0, sizeof(MovieSprite));
    sprite->movie = movie;
    sprite->frames = data + 2;
    memcpy(&sprite->layerNum, data, 2);
    sprite->layer = Mem_Alloc(sprite->layerNum * sizeof(MovieLayer));
    memset(sprite->layer, 0, sprite->layerNum * sizeof(MovieLayer));
    return sprite->layerNum * sizeof(MovieLayer);
}

void MovieSprite_Term(MovieSprite *sprite) {
    if (sprite->layer != NULL) {
        Mem_Free(sprite->layer);
        sprite->layer = NULL;
    }
}

void MovieSprite_Reset(MovieSprite *sprite) {
    s32 i;

    sprite->frame = 0;
    sprite->flags = 0;
    for (i = 0; i < sprite->layerNum; i++) {
        MovieLayer_Clear(&sprite->layer[i], sprite->movie);
    }
}

static inline u8 MovieSprite_IsStopped(MovieSprite *sprite) {
    return sprite->flags & SPRITE_STOPPED;
}

#ifdef BT2_PC
static u32 Pose_Add(u32 sum, void *data, u32 size) {
    u32 *word = data;
    u32 i;

    for (i = 0; i < size / 4; i++) {
        sum = (sum ^ word[i]) * 0x01000193;
    }
    return sum;
}

/* PC: a number for what the sprite's depths show and where. */
static u32 MovieSprite_GetPose(MovieSprite *sprite) {
    u32 sum = 0x811C9DC5;
    s32 i;

    for (i = 0; i < sprite->layerNum; i++) {
        MovieLayer *layer = &sprite->layer[i];

        sum = Pose_Add(sum, &i, sizeof(i));
        if (layer->shape != NULL) {
            u32 id = layer->shape->id;

            sum = Pose_Add(sum, &id, sizeof(id));
            sum = Pose_Add(sum, &layer->shape->mtx, sizeof(MovieMtx));
            sum = Pose_Add(sum, &layer->shape->color, sizeof(MovieColor));
        }
        if (layer->clip != NULL) {
            u32 id = layer->clip->id;

            sum = Pose_Add(sum, &id, sizeof(id));
            sum = Pose_Add(sum, &layer->clip->look.mtx, sizeof(MovieMtx));
            sum = Pose_Add(sum, &layer->clip->look.color, sizeof(MovieColor));
        }
    }
    return sum;
}
#endif

/* A frame that is not the next one is reached by carrying out all of them from the start, or from a given one. */
void MovieSprite_Step(MovieSprite *sprite, s32 num, u8 isClip) {
    s32 step;
    s32 i;

    for (step = 0; step < num; step++) {
#ifdef BT2_PC
        s32 isJump = (sprite->flags & SPRITE_GOTO) != 0;
        u32 pose = 0;
#endif
        if (!(sprite->flags & SPRITE_PLAYING) && !(sprite->flags & SPRITE_GOTO)) {
            continue;
        }
#ifdef BT2_PC
        if (isJump) {
            pose = MovieSprite_GetPose(sprite);
        }
    again:
#endif
        if (sprite->flags & SPRITE_GOTO) {
            if (!isClip) {
                s32 to = sprite->frame;
                s32 from;

                if (sprite->flags & SPRITE_FROM) {
                    from = sprite->from;
                } else {
                    Movie_Reset(sprite->movie);
                    from = 0;
                }
                sprite->flags |= SPRITE_SKIPPING | SPRITE_PLAYING;
                for (i = from; i < to; i++) {
                    MovieSprite_ShowFrame(sprite, MovieData_GetFrame(sprite->frames, i, 0));
                }
                sprite->frame = to;
                sprite->flags &= ~SPRITE_SKIPPING;
            }
            sprite->flags &= ~(SPRITE_GOTO | SPRITE_FROM);
        }
        MovieSprite_ShowFrame(sprite, MovieData_GetFrame(sprite->frames, sprite->frame, 0));
        if (!(sprite->flags & SPRITE_GOTO)) {
            if (sprite->flags & SPRITE_NEXT) {
                sprite->flags &= ~SPRITE_NEXT;
            } else if (sprite->flags & SPRITE_PREV) {
                sprite->flags &= ~SPRITE_PREV;
            } else if (MovieSprite_IsStopped(sprite)) {
                sprite->flags &= ~(SPRITE_STOPPED | SPRITE_PLAYING);
            } else {
                sprite->frame++;
            }
        }
#ifdef BT2_PC
        /* A loop's first frame shows what its last one did: the movement stood still for a picture at each round. */
        if (isJump && (sprite->flags & SPRITE_PLAYING) && !(sprite->flags & SPRITE_GOTO)
            && MovieSprite_GetPose(sprite) == pose) {
            isJump = 0;
            goto again;
        }
#endif
        if (isClip) {
            for (i = 0; i < sprite->layerNum; i++) {
                MovieLayer_Step(&sprite->layer[i], num);
            }
        }
    }
    if (!isClip) {
        for (i = 0; i < sprite->layerNum; i++) {
            MovieLayer_Step(&sprite->layer[i], num);
        }
    }
}

void MovieSprite_Draw(MovieSprite *sprite, MovieLook *parent) {
    s32 i;

    for (i = 0; i < sprite->layerNum; i++) {
        MovieLayer_Draw(&sprite->layer[i], parent, sprite->movie);
    }
}

void MovieSprite_GotoLabel(MovieSprite *sprite, char *label) {
    s32 frame = MovieData_FindLabel(sprite->frames, label);

    if (frame >= 0) {
        sprite->frame = frame;
        sprite->flags |= SPRITE_GOTO;
    }
}

/* The frames before the current one have been carried out already. */
void MovieSprite_SkipToLabel(MovieSprite *sprite, char *label) {
    s32 frame = MovieData_FindLabel(sprite->frames, label);

    if (frame >= 0) {
        sprite->from = sprite->frame;
        sprite->frame = frame;
        sprite->flags |= SPRITE_GOTO | SPRITE_FROM;
    }
}

void MovieSprite_StepBy(MovieSprite *sprite, s32 num) {
    s32 frame = sprite->frame + num;

    if (frame >= 0 && MovieData_GetFrame(sprite->frames, frame, 0) != NULL && !(sprite->flags & SPRITE_PLAYING)) {
        sprite->frame = frame;
        if (num == 1) {
            sprite->flags |= SPRITE_PLAYING;
        } else {
            sprite->flags |= SPRITE_GOTO;
        }
    }
}
