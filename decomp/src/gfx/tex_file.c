#include "common.h"
#include "gfx/screen_fx.h"
#include "gfx/tex_file.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* Files with pictures: their addresses, sending them to the graphics chip, and the packet of a palette. */

#define DMA_REF 0x30000000
#define DMA_END 0x70000000
#define GS_BITBLTBUF 0x50
#define ALIGN_64(x)             \
    if ((x) & 0x3F) {           \
        x = (x) / 64 * 64 + 64; \
    }

/* What stands in front of each part of a packet file. */
typedef struct {
    u64 vif;
    s32 size; /* 0: the last part */
    s32 lastSize;
} TexPartHead; /* 0x10 */

void TexParts_MakeList(TexParts parts) {
    u32 i;
    s32 n = 0;

    for (i = 0; i < parts.num; i++) {
        parts.tag[n++] = parts.part[i].size / 16 + DMA_REF;
        parts.tag[n++] = (u32)parts.part[i].data;
        parts.tag[n++] = 0;
        parts.tag[n++] = 0;
    }
    parts.tag[n++] = DMA_END;
    parts.tag[n++] = 0;
    parts.tag[n++] = 0;
    parts.tag[n++] = 0;
}

TexParts TexParts_Read(u8 *file);
TexParts TexParts_ReadPair(u8 *file, s32 idx);

#ifdef NON_MATCHING
/* 3 of 96 instructions differ: the first turn of the loop adds lastSize to 16 (`addiu`), the original to `pos` (`addu`),
   and the first test for 64 uses v0 where the original has v1. */
/* The lists are written behind the file. */
TexParts TexParts_Read(u8 *file) {
    TexParts parts;
    TexPartHead *head;
    s32 pos;
    s32 num;
    s32 size;

    pos = 0;
    num = 1;
    while (1) {
        s32 n;

        head = (TexPartHead *)(file + pos);
        pos += 0x10;
        n = head->size;
        if (n == 0) {
            pos += head->lastSize;
            break;
        }
        pos += n;
        num++;
    }
    ALIGN_64(pos);
    memset(&parts, 0, sizeof(parts));
    parts.file = file;
    parts.part = (TexPart *)(file + pos);
    size = num * 16;
    ALIGN_64(size);
    pos += size;
    parts.tag = (u32 *)(file + pos);
    num = 0;
    pos = 0;
    do {
        head = (TexPartHead *)(file + pos);
        pos += 0x10;
        parts.part[num].vif = head->vif;
        if (head->size == 0) {
            parts.part[num].size = head->lastSize;
        } else {
            parts.part[num].size = head->size;
        }
        parts.part[num].data = file + pos;
        num++;
        pos += head->size;
    } while (head->size != 0);
    parts.num = num;
    TexParts_MakeList(parts);
    return parts;
}
#else
INCLUDE_ASM("asm/nonmatchings/gfx/tex_file", TexParts_Read);
#endif

/* All parts go to `block`. */
void TexParts_Move(TexParts parts, s32 block);

TexParts TexParts_ReadTo(u8 *file, s32 unused, s32 block) {
    TexParts parts = TexParts_Read(file);

    TexParts_Move(parts, block);
    return parts;
}

#ifdef NON_MATCHING
/* 16 of 124 instructions differ: the three of TexParts_Read, and at the end the constant 2 comes before the address of
   `parts`, with it the registers of the copy that is returned. */
/* Only the two parts of picture `idx`. */
TexParts TexParts_ReadPair(u8 *file, s32 idx) {
    TexParts parts;
    TexPartHead *head;
    s32 pos;
    s32 num;
    s32 size;
    s32 i;

    pos = 0;
    num = 1;
    while (1) {
        s32 n;

        head = (TexPartHead *)(file + pos);
        pos += 0x10;
        n = head->size;
        if (n == 0) {
            pos += head->lastSize;
            break;
        }
        pos += n;
        num++;
    }
    ALIGN_64(pos);
    memset(&parts, 0, sizeof(parts));
    parts.file = file;
    parts.part = (TexPart *)(file + pos + idx * 0x20);
    size = num * 16;
    ALIGN_64(size);
    pos += size;
    parts.tag = (u32 *)(file + pos + idx * 0x40);
    pos = 0;
    for (i = 0; i < idx * 2; i++) {
        head = (TexPartHead *)(file + pos);
        pos += 0x10;
        if (head->size == 0) {
            break;
        }
        pos += head->size;
    }
    for (i = 0; i < 2;) {
        head = (TexPartHead *)(file + pos);
        pos += 0x10;
        parts.part[i].vif = head->vif;
        if (head->size == 0) {
            parts.part[i].size = head->lastSize;
        } else {
            parts.part[i].size = head->size;
        }
        parts.part[i].data = file + pos;
        i++;
        if (head->size == 0) {
            break;
        }
        pos += head->size;
    }
    parts.num = 2;
    TexParts_MakeList(parts);
    return parts;
}
#else
INCLUDE_ASM("asm/nonmatchings/gfx/tex_file", TexParts_ReadPair);
#endif

void TexParts_ReadPairs(TexParts *out, u8 *file, s32 block, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        out[i] = TexParts_ReadPair(file, i);
        TexParts_Move(out[i], block);
    }
}

/* Adds to the place in the chip's memory that each part is sent to. */
void TexParts_Move(TexParts parts, s32 block) {
    u32 i;

    for (i = 0; i < parts.num; i++) {
        ((s32 *)parts.part[i].data)[9] = block + ((s32 *)parts.part[i].data)[9];
    }
}

u64 TexSize_GetLog2(s32 size) {
    u64 log;

    switch (size) {
    case 2:
        log = 1;
        break;
    case 4:
        log = 2;
        break;
    case 8:
        log = 3;
        break;
    case 16:
        log = 4;
        break;
    case 32:
        log = 5;
        break;
    case 64:
        log = 6;
        break;
    case 112:
        log = 7;
        break;
    case 128:
        log = 7;
        break;
    case 224:
        log = 8;
        break;
    case 256:
        log = 8;
        break;
    case 448:
        log = 9;
        break;
    case 512:
        log = 9;
        break;
    case 640:
        log = 10;
        break;
    default:
        log = 1;
        break;
    }
    return log;
}

void TexFile_Fix(void *out, void *file, void *base) {
    TexFile **tex = out;
    u32 i;

    *tex = base;
    (*tex)->entry = (TexFileEntry *)((u32 *)file + (*tex)->entryOffset);
    for (i = 0; i < (*tex)->num; i++) {
        (*tex)->entry[i].image = (u32 *)file + (*tex)->entry[i].imageOffset;
        (*tex)->entry[i].clut = (u32 *)file + (*tex)->entry[i].clutOffset;
    }
}

/* The type is made anew in every function: with a common one the compiler would keep one template instead of seven. */
#define TRANSFER_PACKET(name)   \
    struct {                    \
        GS_PACKET_HEAD;         \
        GS_REG(bitbltbuf);      \
    } name = { GS_HEAD_VIF0(2, 0), GS_SET(GS_BITBLTBUF, 0, 0) }

#define SEND(place, format, data, size)                                    \
    {                                                                      \
        u64 value = (u64)(place) << 32;                                    \
        packet.bitbltbufLo = value;                                        \
        packet.bitbltbufHi = (value | ((u64)(format) << 48)) >> 32;        \
        VifList_Add(&packet, sizeof(packet));                              \
        VifList_AddRef(data, size);                                        \
    }

void TexFile_SendAll(TexFile *file, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);
    u32 i;

    for (i = 0; i < file->num; i++) {
        SEND(block, file->entry[i].format, file->entry[i].image, file->entry[i].imageSize);
        SEND(clutBlock, file->entry[i].clutFormat, file->entry[i].clut, file->entry[i].clutSize);
        block += file->entry[i].blocks;
        clutBlock += file->entry[i].clutBlocks;
    }
}

void TexFile_SendOne(TexFile *file, s32 idx, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);

    if (block >= 0) {
        SEND(block, file->entry[idx].format, file->entry[idx].image, file->entry[idx].imageSize);
    }
    if (clutBlock >= 0) {
        SEND(clutBlock, file->entry[idx].clutFormat, file->entry[idx].clut, file->entry[idx].clutSize);
    }
}

void TexEntry_Send(TexFileEntry *entry, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);

    if (block >= 0) {
        SEND(block, entry->format, entry->image, entry->imageSize);
    }
    if (clutBlock >= 0) {
        SEND(clutBlock, entry->clutFormat, entry->clut, entry->clutSize);
    }
}

void TexFile_SendSome(TexFile *file, s32 first, s32 num, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);
    s32 i;

    for (i = 0; i < file->num; i++) {
        if (i >= first && i < first + num) {
            SEND(block, file->entry[i].format, file->entry[i].image, file->entry[i].imageSize);
            SEND(clutBlock, file->entry[i].clutFormat, file->entry[i].clut, file->entry[i].clutSize);
        }
        block += file->entry[i].blocks;
        clutBlock += file->entry[i].clutBlocks;
    }
}

void TexFile_PlaceSome(TexFile *file, s32 first, s32 num, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);
    s32 i;

    for (i = 0; i < file->num; i++) {
        if (i >= first && i < first + num) {
            if (block >= 0) {
                SEND(file->entry[i].block + block, file->entry[i].format, file->entry[i].image, file->entry[i].imageSize);
            }
            if (clutBlock >= 0) {
                SEND(file->entry[i].clutBlock + clutBlock, file->entry[i].clutFormat, file->entry[i].clut,
                     file->entry[i].clutSize);
            }
        }
    }
}

void TexFile_PlaceAll(TexFile *file, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);
    u32 i;

    for (i = 0; i < file->num; i++) {
        if (file->entry[i].imageSize != 0) {
            SEND(file->entry[i].block + block, file->entry[i].format, file->entry[i].image, file->entry[i].imageSize);
        }
        if (file->entry[i].clutSize != 0) {
            SEND(file->entry[i].clutBlock + clutBlock, file->entry[i].clutFormat, file->entry[i].clut,
                 file->entry[i].clutSize);
        }
    }
}

void TexFile_PlaceOne(TexFile *file, s32 idx, s32 block, s32 clutBlock) {
    TRANSFER_PACKET(packet);

    if (file->entry[idx].imageSize != 0) {
        SEND(file->entry[idx].block + block, file->entry[idx].format, file->entry[idx].image,
             file->entry[idx].imageSize);
    }
    if (file->entry[idx].clutSize != 0) {
        SEND(file->entry[idx].clutBlock + clutBlock, file->entry[idx].clutFormat, file->entry[idx].clut,
             file->entry[idx].clutSize);
    }
}

typedef struct {
    u32 dmaTag, dmaAddr, vif0, vif1;
    u32 setTag[4];
    GS_REG(bitbltbuf);
    GS_REG(trxpos);
    GS_REG(trxreg);
    GS_REG(trxdir);
    u32 imageTag[4];
    u8 color[0x400];
    u32 endTag[4]; /* 0x470 */
    GS_REG(texflush);
    u32 *colorPtr; /* 0x490 */
    u32 call[8];
    u16 block; /* 0x4B4 */
} PalettePacket;

#define GS_TRXPOS 0x51
#define GS_TRXREG 0x52
#define GS_TRXDIR 0x53

/* The packet that sends a palette of 16 by 16 colours to `block`. */
void DepthPalette_Init(DepthPalette *palette, u16 block) {
    PalettePacket *pkt = (PalettePacket *)palette;
    pkt->block = block;
    pkt->dmaTag = 0;
    pkt->dmaAddr = 0;
    pkt->vif0 = 0;
    pkt->vif1 = 0x50000048;
    pkt->setTag[0] = 0x8004;
    pkt->setTag[1] = 0x10000000;
    pkt->setTag[2] = 0xE;
    pkt->setTag[3] = 0;
pkt->bitbltbufLo = 0;
pkt->bitbltbufHi = ((u64)block << 32) >> 32;
    pkt->bitbltbufReg = GS_BITBLTBUF;
    pkt->bitbltbufPad = 0;
    pkt->trxposLo = 0;
    pkt->trxposHi = 0;
    pkt->trxposReg = GS_TRXPOS;
    pkt->trxposPad = 0;
    pkt->trxregLo = 16;
    pkt->trxregHi = 16;
    pkt->trxregReg = GS_TRXREG;
    pkt->trxregPad = 0;
    pkt->trxdirLo = 0;
    pkt->trxdirHi = 0;
    pkt->trxdirReg = GS_TRXDIR;
    pkt->trxdirPad = 0;
    pkt->imageTag[0] = 0x8040;
    pkt->imageTag[1] = 0x8000000;
    pkt->imageTag[2] = 0;
    pkt->imageTag[3] = 0;
    pkt->endTag[0] = 0x8001;
    pkt->endTag[1] = 0x10000000;
    pkt->endTag[2] = 0xE;
    pkt->endTag[3] = 0;
    pkt->texflushLo = 0;
    pkt->texflushHi = 0;
    pkt->texflushReg = GS_TEXFLUSH;
    pkt->texflushPad = 0;
    pkt->call[0] = 0x30000049;
    pkt->call[1] = (u32)pkt;
    pkt->call[2] = 0;
    pkt->call[3] = 0;
    pkt->call[4] = 0x70000000;
    pkt->call[5] = 0;
    pkt->call[6] = 0;
    pkt->call[7] = 0;
    pkt->colorPtr = (u32 *)pkt->color;
}
