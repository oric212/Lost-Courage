#include "common.h"
#include "battle/battle_work.h"
#include "gfx/screen_fx.h"
#include "gfx/text.h"
#include "sys/vif_list.h"

/* The message that a controller is missing. */

#define ARCHIVE_PART(archive, idx) ((archive) + ((archive)[(idx) - 1] >> 2))

s32 Pad_GetMissing(void); /* 0: none */

void PadMissing_Draw(void) {
    s32 missing = Pad_GetMissing();
    u32 *archive;
    u32 *text;
    u64 *pkt;
    s32 first;
    s32 height;
    s32 part;

    if (missing != 0) {
        archive = gBattle->files.unk0;
        first = Text_GetNum();
        part = missing + 11;
        text = ARCHIVE_PART(archive, part);
        height = Text_GetHeight(text);
        /* the picture behind it becomes darker */
        pkt = VifList_Begin();
        PUT(0x1000000000008001, 0xE);
        PUT(0x44, 0x42);
        PUT(0x4400000000008001, 0x5510);
        PUT(0x46, 0x3F80000060000000);
        PUT(0xFFFFFF72007000, 0xFFFFFF8E009000);
        VifList_End(pkt);
        Text_PushStyle();
        Text_SetAlign(TEXT_CENTER);
        Text_SetEdge(TEXT_EDGE_SHADOW);
        Text_SetColorRgba(255, 255, 255, 0x80);
        Text_SetEdgeColorRgba(0, 0, 0, 0x80);
        Text_PrintAt(256, 224 - height / 2, text);
        Text_PopStyle();
        Text_DrawFrom(first);
    }
}
