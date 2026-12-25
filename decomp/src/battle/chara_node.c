#include "common.h"
#include "battle/chara_draw.h"

/*
 * The parts of a model: finding one by its number, whether it is seen, and the place of its pictures in the graphics
 * chip's memory.
 */

#define TAG_TEX 0x6C058000 /* the packet word in front of a picture's registers (guess) */
#define TAG_END 0x70000000

DrawNode *CharaModel_GetNode(DrawChara *chara, s32 id);

s32 CharaModel_CountUsed(void) {
    s32 num = 0;
    s32 i;

    for (i = 0; i < 16; i++) {
        if (gCharaModels->model[i].isUsed) {
            num++;
        }
    }
    return num;
}

DrawPart *CharaModel_FindPart(DrawChara *chara, s32 id) {
    DrawPart *part = chara->files.mesh;

    while (1) {
        if (part->id == id) {
            return part;
        }
        if (part->isLast) {
            break;
        }
        part = NEXT_DRAW_PART(part);
    }
    return NULL;
}

/* Goes on from the part that was found last. */
DrawNode *CharaModel_GetNode(DrawChara *chara, s32 id) {
    DrawNodeList *list = &chara->nodes;
    DrawNode *node;

    if (id >= 0x37 && id < 0x47) {
        for (node = list->first; node != NULL; node = node->next) {
            if (node->id == id) {
                return node;
            }
        }
    } else if (id >= 0x47) {
        for (node = list->first; node != NULL; node = node->next) {
            if (node->id == id) {
                return node;
            }
        }
    } else {
        if (id == list->cur->id) {
            return list->cur;
        }
        if ((u32)list->cur->id < id) {
            for (node = list->cur->next; node != NULL; node = node->next) {
                if (node->id == id) {
                    list->cur = node;
                    return node;
                }
            }
        } else {
            node = list->cur->prev;
            if (node != NULL) {
                DrawNode *prev;

                do {
                    if (node->id == id) {
                        list->cur = node;
                        return node;
                    }
                    prev = node->prev;
                    node = prev;
                } while (prev != NULL);
            }
        }
    }
    return NULL;
}

DrawNode *CharaModel_GetHitNode(DrawChara *chara, s32 idx) {
    switch (idx) {
        case 0:
            return CharaModel_GetNode(chara, 3);
        case 1:
            return CharaModel_GetNode(chara, 7);
        case 2:
            return CharaModel_GetNode(chara, 0xA);
        case 3:
            return CharaModel_GetNode(chara, 0xB);
        case 4:
            return CharaModel_GetNode(chara, 0xE);
        case 5:
            return CharaModel_GetNode(chara, 0xF);
        case 6:
            return CharaModel_GetNode(chara, 0x13);
        case 7:
            return CharaModel_GetNode(chara, 0x14);
        case 8:
            return CharaModel_GetNode(chara, 0x15);
        case 9:
            return CharaModel_GetNode(chara, 0x21);
        case 10:
            return CharaModel_GetNode(chara, 0x22);
        case 11:
            return CharaModel_GetNode(chara, 0x23);
        case 12:
            return CharaModel_GetNode(chara, 0x2E);
        case 13:
            return CharaModel_GetNode(chara, 0x40);
        case 14:
            return CharaModel_GetNode(chara, 0x41);
        case 15:
            return CharaModel_GetNode(chara, 0);
        case 16:
            return CharaModel_GetNode(chara, 0x1F);
        case 17:
            return CharaModel_GetNode(chara, 0x2D);
    }
    return NULL;
}

#define FLAG(bit) (chara->draw.flags.b.bit)

/* Some models hide the parts of one side, by bits of their flags. */
s32 CharaModel_IsNodeShown(DrawChara *chara, s32 id) {
    s32 isShown = 1;
    s32 flags = chara->files.data->flags;

    if (flags & 0x10000) {
        if (FLAG(bit1) && FLAG(bit8)) {
            if (id >= 0x23 && id < 0x2D) {
                isShown = 0;
            } else if (id == 0x40) {
                isShown = 0;
            } else if (id == 0x41) {
                isShown = 0;
            } else if (id == 0x42) {
                isShown = 0;
            } else if (id == 0x43) {
                isShown = 0;
            }
        } else if (id >= 0x15 && id < 0x1F) {
            if (FLAG(bit1) && FLAG(bit6)) {
                isShown = 0;
            }
        } else if (id >= 0x23 && id < 0x2D) {
            if (FLAG(bit1) && FLAG(bit5)) {
                isShown = 0;
            }
        } else if (id == 0x42) {
            if (!(FLAG(bit1) && FLAG(bit5))) {
                isShown = 0;
            }
        } else if (id == 0x43) {
            if (!(FLAG(bit1) && FLAG(bit6))) {
                isShown = 0;
            }
        }
    } else if (flags & 0x20000) {
        if (id >= 0x23 && id < 0x2D) {
            if (FLAG(bit1) && FLAG(bit5)) {
                isShown = 0;
            }
        } else if (id == 0x40) {
            if (!(FLAG(bit1) && FLAG(bit5))) {
                isShown = 0;
            }
        }
    } else if (flags & 0x40000) {
        if (id >= 0x23 && id < 0x2D) {
            if (FLAG(bit1) && FLAG(bit6)) {
                isShown = 0;
            }
        } else if (id >= 0x15 && id < 0x1F) {
            if (FLAG(bit1) && FLAG(bit5)) {
                isShown = 0;
            }
        } else if (id == 0x40) {
            if (!(FLAG(bit1) && FLAG(bit5))) {
                isShown = 0;
            }
        } else if (id == 0x41) {
            if (!(FLAG(bit1) && FLAG(bit6))) {
                isShown = 0;
            }
        } else if (id == 0x42) {
            if (FLAG(bit1) && FLAG(bit5)) {
                isShown = 0;
            }
        } else if (id == 0x43) {
            if (FLAG(bit1) && FLAG(bit6)) {
                isShown = 0;
            }
        }
    } else {
        if (id == 0x40) {
            if (!(FLAG(bit1) && FLAG(bit5))) {
                isShown = 0;
            }
        } else if (id == 0x41) {
            if (!(FLAG(bit1) && FLAG(bit6))) {
                isShown = 0;
            }
        } else if (id == 0x42) {
            if (FLAG(bit1) && FLAG(bit5)) {
                isShown = 0;
            }
        } else if (id == 0x43) {
            if (FLAG(bit1) && FLAG(bit6)) {
                isShown = 0;
            }
        } else if (id == 0x6F) {
            if (!FLAG(bit1) || !FLAG(bit7)) {
                isShown = 0;
            }
        }
    }
    return isShown;
}

/* The words of a TEX0 value: where the picture and its palette lie. */
#define TEX_ADDR(lo) ((lo) & 0x3FFF)
#define CLUT_ADDR(hi) (((hi) >> 5) & 0x3FFF)

#define FIND_LOWEST(p)                  \
    while (*p != TAG_END) {             \
        if (*p == TAG_TEX) {            \
            u32 addr = TEX_ADDR(p[5]);  \
            u32 clut = CLUT_ADDR(p[6]); \
                                        \
            if (addr < lowAddr) {       \
                lowAddr = addr;         \
            }                           \
            if (clut < lowClut) {       \
                lowClut = clut;         \
            }                           \
        }                               \
        p++;                            \
    }

#define MOVE_ALL(p)                                     \
    while (*p != TAG_END) {                             \
        if (*p == TAG_TEX) {                            \
            u32 lo = p[5];                              \
            u32 hi = p[6];                              \
            u32 lo2 = p[9];                             \
            u32 hi2 = p[10];                            \
            u32 clut;                                   \
                                                        \
            addr = TEX_ADDR(lo) - lowAddr + addrA;      \
            lo &= ~0x3FFF;                              \
            lo |= addr;                                 \
            addr = CLUT_ADDR(hi) - lowClut + clutA;     \
            hi &= 0xFFF8001F;                           \
            hi |= addr << 5;                            \
            lo2 &= ~0x3FFF;                             \
            lo2 |= addrB;                               \
            clut = hi2 >> 5;                            \
            clut &= 0x3FFF;                             \
            addr = clut + clutB;                        \
            hi2 &= 0xFFF8001F;                          \
            hi2 |= addr << 5;                           \
            p[5] = lo;                                  \
            p[6] = hi;                                  \
            p[9] = lo2;                                 \
            p[10] = hi2;                                \
        }                                               \
        p++;                                            \
    }

/*
 * Puts the place of the pictures into the packets. `isPacket`: `data` is one packet, else the parts of a model. The
 * pictures move so that the lowest one lies at `addrA`, those of the second layer add theirs (guess).
 */
#ifdef NON_MATCHING
/* 10 of 176 instructions differ: only the order of a few loads and masks. */
void CharaModel_MoveTex(u8 isPacket, void *data, s32 addrA, s32 clutA, s32 addrB, s32 clutB, u32 lowAddr, u32 lowClut) {
    DrawPart *part;
    u32 *p;
    u32 addr;

    if (isPacket) {
        p = data;
        FIND_LOWEST(p)
        p = data;
        MOVE_ALL(p)
    } else {
        part = data;
        for (;;) {
            if (part->hasMesh) {
                p = part->mesh;
                FIND_LOWEST(p)
            }
            if (part->isLast) {
                break;
            }
            part = NEXT_DRAW_PART(part);
        }
        part = data;
        for (;;) {
            if (part->hasMesh) {
                p = part->mesh;
                MOVE_ALL(p)
            }
            if (part->isLast) {
                break;
            }
            part = NEXT_DRAW_PART(part);
        }
    }
}
#else
void CharaModel_MoveTex(u8 isPacket, void *data, s32 addrA, s32 clutA, s32 addrB, s32 clutB, u32 lowAddr, u32 lowClut);
INCLUDE_ASM("asm/nonmatchings/battle/chara_node", CharaModel_MoveTex);
#endif

/* Groups of parts (guess: which of them move together with the trunk, the head, the arms, the legs). */
s32 CharaModel_GetNodeKind(s32 id) {
    if (id < 8) {
        return 2;
    }
    if (id < 0xC) {
        return 1;
    }
    if (id < 0x10) {
        return 0;
    }
    if (id < 0x12) {
        return 2;
    }
    if (id < 0x20) {
        return 1;
    }
    if (id < 0x2E) {
        return 0;
    }
    if (id < 0x35) {
        return 2;
    }
    return 3;
}
