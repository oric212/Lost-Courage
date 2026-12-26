#include "common.h"
#include "menu/sprite_anim.h"
#include "sys/lib.h"

/* Movements of the sprites of a menu (include/menu/sprite_anim.h). */

#define ANIM_PI 3.1415926f
#define ANIM_TWO_PI 6.2831852f

void SpriteAnim_InitOne(SpriteAnim *anim) {
    PicSprite *sprite = anim->sprite;
    AnimMove *move;
    AnimScale *scale;
    AnimFade *fade;
    AnimShow *show;
    AnimSwing *swing;

    anim->flags = 0;
    move = &anim->move;
    memset(move, 0, sizeof(AnimMove));
    move->pos[0] = sprite->x0;
    move->pos[1] = sprite->y0;
    move->from[0] = sprite->x0;
    move->from[1] = sprite->y0;
    move->to[0] = sprite->x0;
    move->to[1] = sprite->y0;
    scale = &anim->scale;
    memset(scale, 0, sizeof(AnimScale));
    scale->pos[0] = sprite->x0;
    scale->pos[1] = sprite->y0;
    scale->size[0] = sprite->x1 - sprite->x0;
    scale->size[1] = sprite->y1 - sprite->y0;
    scale->cur[0] = 1.0f;
    scale->cur[1] = 1.0f;
    scale->from[0] = 1.0f;
    scale->from[1] = 1.0f;
    scale->to[0] = 1.0f;
    scale->to[1] = 1.0f;
    fade = &anim->fade;
    memset(fade, 0, sizeof(AnimFade));
    fade->to = fade->from = fade->cur = sprite->color[3] / 255.0f;
    show = &anim->show;
    memset(show, 0, sizeof(AnimShow));
    show->cur = 1.0f;
    show->step = 0.0f;
    show->alpha = sprite->color[3];
    swing = &anim->swing;
    memset(swing, 0, sizeof(AnimSwing));
    swing->pos[0] = sprite->x0;
    swing->pos[1] = sprite->y0;
    swing->size[0] = 1.0f;
    swing->size[1] = 1.0f;
}

#define SCALE_FROM_START(axis, start, end)              \
    at = scale->pos[axis] + scale->size[axis] * 0.0f;   \
    size = scale->size[axis] * scale->cur[axis];        \
    sprite->start = at;                                 \
    sprite->end = at + size

#define SCALE_FROM_MIDDLE(axis, start, end)             \
    at = scale->pos[axis] + scale->size[axis] * 0.5f;   \
    size = scale->size[axis] * scale->cur[axis] * 0.5f; \
    sprite->start = at - size;                          \
    sprite->end = at + size

#define SCALE_FROM_END(axis, start, end)                \
    at = scale->pos[axis] + scale->size[axis];          \
    size = scale->size[axis] * scale->cur[axis];        \
    sprite->end = at;                                   \
    sprite->start = at - size

void SpriteAnim_StepOne(SpriteAnim *anim) {
    PicSprite *sprite;
    s32 width;
    s32 height;
    f32 rate;
    f32 way;
    s32 i;

    if (anim->flags == 0) {
        return;
    }
    sprite = anim->sprite;
    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    width = sprite->x1 - sprite->x0;
    height = sprite->y1 - sprite->y0;
    if (anim->flags & ANIM_MOVES) {
        AnimMove *move = &anim->move;

        move->time += 1.0f;
        if (move->time < move->total) {
            rate = move->time / move->total;
            for (i = 0; i < 2; i++) {
                way = move->to[i] - move->from[i];

                move->pos[i] = move->from[i] + way * rate;
                if (move->flags & 2) {
                    f32 bend = way * (move->curve / 100.0f);

                    move->pos[i] += sinf(rate * ANIM_PI) * bend;
                }
            }
        } else {
            move->time = 0.0f;
            move->total = 0.0f;
            move->flags = 0;
            move->pos[0] = move->to[0];
            move->pos[1] = move->to[1];
        }
        if (move->flags == 0) {
            anim->flags &= ~ANIM_MOVES;
        }
        sprite->x0 = move->pos[0];
        sprite->x1 = sprite->x0 + width;
        sprite->y0 = move->pos[1];
        sprite->y1 = sprite->y0 + height;
    }
    if (anim->flags & ANIM_SCALES) {
        AnimScale *scale = &anim->scale;
        f32 at;
        f32 size;

        scale->time += 1.0f;
        rate = scale->time / scale->total;
        if (scale->time < scale->total) {
            for (i = 0; i < 2; i++) {
                scale->cur[i] = scale->from[i] + (scale->to[i] - scale->from[i]) * rate;
            }
        } else {
            for (i = 0; i < 2; i++) {
                scale->cur[i] = scale->to[i];
            }
            scale->flags |= 1;
        }
        if (scale->flags & 2) {
            SCALE_FROM_START(0, x0, x1);
        } else if (scale->flags & 4) {
            SCALE_FROM_MIDDLE(0, x0, x1);
        } else if (scale->flags & 8) {
            SCALE_FROM_END(0, x0, x1);
        }
        if (scale->flags & 0x10) {
            SCALE_FROM_START(1, y0, y1);
        } else if (scale->flags & 0x20) {
            SCALE_FROM_MIDDLE(1, y0, y1);
        } else if (scale->flags & 0x40) {
            SCALE_FROM_END(1, y0, y1);
        }
        if (scale->flags & 1) {
            scale->flags = 0;
        }
        if (scale->flags == 0) {
            anim->flags &= ~ANIM_SCALES;
        }
    }
    if (anim->flags & ANIM_FADES) {
        AnimFade *fade = &anim->fade;

        if (fade->flags & 4) {
            fade->time += 1.0f;
            if (fade->time >= fade->total) {
                fade->flags = 0;
            }
        } else if (fade->flags & 1) {
            fade->time += 1.0f;
            if (fade->time >= fade->total) {
                fade->time = fade->total;
                fade->flags = (fade->flags & ~1) | 2;
            }
        } else if (fade->flags & 2) {
            fade->time -= 1.0f;
            if (fade->time <= 0.0f) {
                fade->time = 0.0f;
                fade->flags = (fade->flags & ~2) | 1;
            }
        }
        if (fade->flags == 0) {
            anim->flags &= ~ANIM_FADES;
        }
        rate = fade->time / fade->total;
        way = fade->to - fade->from;
        fade->cur = fade->from + way * rate;
        sprite->color[3] = fade->cur * 255.0f;
    }
    if (anim->flags & ANIM_SHOWS) {
        AnimShow *show = &anim->show;

        show->time += 1.0f;
        show->cur += show->step;
        if (show->time >= show->total) {
            if (show->flags & 1) {
                show->cur = 1.0f;
            } else if (show->flags & 2) {
                show->cur = 0.0f;
            }
            show->flags = 0;
        } else if (show->cur >= 1.0f) {
            show->cur = 1.0f;
            show->flags = 0;
        } else if (show->cur <= 0.0f) {
            show->cur = 0.0f;
            show->flags = 0;
        }
        if (show->flags == 0) {
            anim->flags &= ~ANIM_SHOWS;
        }
        sprite->color[3] = show->alpha * show->cur;
    }
    if (anim->flags & ANIM_SWINGS) {
        AnimSwing *swing = &anim->swing;

        for (i = 0; i < 2; i++) {
            swing->angle[i] += swing->speed[i];
            if (swing->angle[i] >= ANIM_PI) {
                swing->angle[i] -= ANIM_TWO_PI;
            }
            swing->shift[i] = sinf(swing->angle[i]) * swing->size[i];
        }
        sprite->x0 = swing->pos[0] + swing->shift[0];
        sprite->x1 = sprite->x0 + width;
        sprite->y0 = swing->pos[1] + swing->shift[1];
        sprite->y1 = sprite->y0 + height;
    }
}

void SpriteAnim_Open(SpriteAnimList *list, PicSprite *sprite, s32 num) {
    s32 i;

    memset(list, 0, sizeof(SpriteAnimList));
    list->anim = Mem_Alloc(num * sizeof(SpriteAnim));
    memset(list->anim, 0, num * sizeof(SpriteAnim));
    list->num = num;
    for (i = 0; i < num; i++) {
        list->anim[i].sprite = &sprite[i];
        SpriteAnim_InitOne(&list->anim[i]);
    }
}

void SpriteAnim_Close(SpriteAnimList *list) {
    Mem_Free(list->anim);
    memset(list, 0, sizeof(SpriteAnimList));
}

void SpriteAnim_Step(SpriteAnimList *list) {
    s32 i;

    for (i = 0; i < list->num; i++) {
        SpriteAnim_StepOne(&list->anim[i]);
    }
}

u16 SpriteAnim_GetFlags(SpriteAnimList *list, s32 idx) {
    return list->anim[idx].flags;
}

void SpriteAnim_Move(SpriteAnimList *list, s32 idx, s32 x, s32 y, s32 time) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimMove *move = &anim->move;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    anim->flags |= ANIM_MOVES;
    move->flags |= 1;
    move->time = 0.0f;
    move->total = time;
    move->curve = 0.0f;
    move->pos[0] = sprite->x0;
    move->pos[1] = sprite->y0;
    move->from[0] = sprite->x0;
    move->from[1] = sprite->y0;
    move->to[0] = x;
    move->to[1] = y;
}

void SpriteAnim_MoveCurved(SpriteAnimList *list, s32 idx, s32 x, s32 y, s32 time, f32 curve) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimMove *move = &anim->move;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    anim->flags |= ANIM_MOVES;
    move->flags |= 1;
    if (curve != 0.0f) {
        move->flags |= 2;
    }
    move->time = 0.0f;
    move->total = time;
    move->curve = curve;
    move->pos[0] = sprite->x0;
    move->pos[1] = sprite->y0;
    move->from[0] = sprite->x0;
    move->from[1] = sprite->y0;
    move->to[0] = x;
    move->to[1] = y;
}

void SpriteAnim_Swing(SpriteAnimList *list, s32 idx, f32 angleX, f32 angleY, f32 speedX, f32 speedY, f32 sizeX,
                      f32 sizeY) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimSwing *swing = &anim->swing;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    anim->flags |= ANIM_SWINGS;
    swing->pos[0] = sprite->x0;
    swing->pos[1] = sprite->y0;
    swing->shift[0] = 0.0f;
    swing->shift[1] = 0.0f;
    swing->size[0] = sizeX;
    swing->size[1] = sizeY;
    swing->angle[0] = angleX;
    swing->angle[1] = angleY;
    swing->speed[0] = speedX;
    swing->speed[1] = speedY;
}

void SpriteAnim_Scale(SpriteAnimList *list, s32 idx, s32 fixed, f32 x, f32 y, s32 time) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimScale *scale;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    scale = &anim->scale;
    anim->flags |= ANIM_SCALES;
    if (fixed & ANIM_SCALE_LEFT) {
        scale->flags |= 2;
    } else if (fixed & ANIM_SCALE_MIDDLE_X) {
        scale->flags |= 4;
    } else if (fixed & ANIM_SCALE_RIGHT) {
        scale->flags |= 8;
    }
    if (fixed & ANIM_SCALE_TOP) {
        scale->flags |= 0x10;
    } else if (fixed & ANIM_SCALE_MIDDLE_Y) {
        scale->flags |= 0x20;
    } else if (fixed & ANIM_SCALE_BOTTOM) {
        scale->flags |= 0x40;
    }
    scale->time = 0.0f;
    scale->total = time;
    scale->from[0] = scale->cur[0];
    scale->from[1] = scale->cur[1];
    scale->to[0] = x;
    scale->to[1] = y;
}

void SpriteAnim_Fade(SpriteAnimList *list, s32 idx, s32 from, s32 to, s32 time) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimFade *fade;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    fade = &anim->fade;
    anim->flags |= ANIM_FADES;
    fade->flags |= 1;
    fade->time = 0.0f;
    fade->total = time;
    fade->from = fade->cur = from / 255.0f;
    fade->to = to / 255.0f;
}

void SpriteAnim_StopFade(SpriteAnimList *list, s32 idx) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimFade *fade = &anim->fade;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    if (anim->flags & ANIM_FADES) {
        fade->flags |= 4;
    }
}

void SpriteAnim_Show(SpriteAnimList *list, s32 idx, u8 isIn, s32 time) {
    SpriteAnim *anim = &list->anim[idx];
    PicSprite *sprite = anim->sprite;
    AnimShow *show = &anim->show;

    if (sprite->flags & PIC_SPRITE_END) {
        return;
    }
    anim->flags |= ANIM_SHOWS;
    show->time = 0.0f;
    show->total = time;
    if (isIn) {
        show->flags |= 1;
        show->step = 1.0f / show->total;
    } else {
        show->flags |= 2;
        show->step = -1.0f / show->total;
    }
}

void SpriteAnim_ShowRange(SpriteAnimList *list, s32 first, u8 isIn, s32 time, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        SpriteAnim_Show(list, first + i, isIn, time);
    }
}

void AnimTable_Init(AnimTable *table, SpriteAnimList *list) {
    memset(table, 0, sizeof(AnimTable));
    table->list = list;
}

void AnimTable_Clear(AnimTable *table) {
    memset(table, 0, sizeof(AnimTable));
}

#define IS_DONE(i) ((table->done >> (i)) & 1)

/* Starts what is due. */
void AnimTable_Step(AnimTable *table) {
    s32 isOver;
    AnimEntry *entry;
    s32 i;

    if (!(table->flags & 1)) {
        return;
    }
    if (table->table == NULL) {
        return;
    }
    isOver = 1;
    for (i = 0; i < ANIM_ENTRY_MAX; i++) {
        entry = &table->table[i];

        if (entry->sprite < 0) {
            if (isOver) {
                table->flags = 0;
            }
            break;
        }
        if (!IS_DONE(i) && entry->start <= table->time) {
            table->done |= (u64)1 << i;
            switch (entry->kind) {
            case ANIM_CMD_MOVE:
                if (entry->arg[3] != 0.0f) {
                    SpriteAnim_MoveCurved(table->list, entry->sprite, entry->arg[0], entry->arg[1], entry->arg[2],
                                          entry->arg[3]);
                } else {
                    SpriteAnim_Move(table->list, entry->sprite, entry->arg[0], entry->arg[1], entry->arg[2]);
                }
                break;
            case ANIM_CMD_SWING:
                SpriteAnim_Swing(table->list, entry->sprite, entry->arg[0], entry->arg[1], entry->arg[2],
                                 entry->arg[3], entry->arg[4], entry->arg[5]);
                break;
            case ANIM_CMD_SCALE:
                SpriteAnim_Scale(table->list, entry->sprite, entry->arg[0], entry->arg[1], entry->arg[2],
                                 entry->arg[3]);
                break;
            case ANIM_CMD_FADE:
                SpriteAnim_Fade(table->list, entry->sprite, entry->arg[0], entry->arg[1], entry->arg[2]);
                break;
            case ANIM_CMD_STOP_FADE:
                SpriteAnim_StopFade(table->list, entry->sprite);
                break;
            case ANIM_CMD_SHOW:
                if (entry->arg[2] != 0.0f) {
                    SpriteAnim_ShowRange(table->list, entry->sprite, entry->arg[0], entry->arg[1], entry->arg[2]);
                } else {
                    SpriteAnim_Show(table->list, entry->sprite, entry->arg[0], entry->arg[1]);
                }
                break;
            case ANIM_CMD_NONE:
                break;
            }
        }
        if (!IS_DONE(i)) {
            isOver = 0;
        }
    }
    table->time += 1.0f;
}

void AnimTable_Start(AnimTable *table, AnimEntry *entry) {
    table->done = 0;
    table->flags = 1;
    table->time = 0.0f;
    table->table = entry;
}

s32 AnimTable_IsRunning(AnimTable *table) {
    return table->flags & 1;
}

/* Puts sprites of a list to their places; `place` is sorted by their numbers. */
void SpritePlace_Copy(SpritePlace *place, PicSprite *sprite, s32 num) {
    s32 i;
    s32 n = 0;

    for (i = 0; i < num; i++) {
        if (sprite[i].flags == PIC_SPRITE_END || i != place[n].sprite) {
            continue;
        }
        sprite[i].x0 = place[n].x;
        sprite[i].y0 = place[n].y;
        sprite[i].x1 = place[n].x + place[n].width;
        sprite[i].y1 = place[n].y + place[n].height;
        sprite[i].color[3] = place[n].alpha;
        n++;
        if (place[n].sprite < 0) {
            break;
        }
    }
}
