#include "common.h"
#include "battle/hud_env.h"
#include "sys/gs.h"

void func_0028B010(void *packet, s32 size);

void HudEnv_BeginDestAlpha(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(test1);
        GS_REG(frame2);
        GS_REG(alpha2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(4),
        GS_SET(GS_TEST_1, 0x3301B, 0),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0xFF000000),
        GS_SET(GS_ALPHA_2, 0x58, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_EndDestAlpha(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(test1);
        GS_REG(frame2);
        GS_REG(alpha2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(4),
        GS_SET(GS_TEST_1, 0x30000, 0),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
        GS_SET(GS_ALPHA_2, 0x44, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_BeginCutAlpha(s32 ref) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame2);
        GS_REG(fba1);
        GS_REG(fba2);
        GS_REG(test1);
        GS_REG(alpha2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(6),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0xFF000000),
        GS_SET(GS_FBA_1, 1, 0),
        GS_SET(GS_FBA_2, 1, 0),
        GS_SET64(GS_TEST_1, ((s64)ref << 4) | 0x33009),
        GS_SET(GS_ALPHA_2, 0x44, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_Unk10BCF8(void) {
}

void HudEnv_BeginMarked(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(alpha2);
        GS_REG(test2);
        GS_REG(test1);
        GS_REG(fba1);
        GS_REG(fba2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(6),
        GS_SET(GS_ALPHA_2, 0x48, 0),
        GS_SET(GS_TEST_2, 0x3C000, 0),
        GS_SET(GS_TEST_1, 0x30000, 0),
        GS_SET(GS_FBA_1, 1, 0),
        GS_SET(GS_FBA_2, 1, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_EndMarked(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame2);
        GS_REG(alpha2);
        GS_REG(fba1);
        GS_REG(fba2);
        GS_REG(test2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(6),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
        GS_SET(GS_ALPHA_2, 0x44, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_FBA_2, 0, 0),
        GS_SET(GS_TEST_2, 0x30000, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_BeginMark(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(test1);
        GS_REG(frame2);
        GS_REG(fba2);
        GS_REG(test2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(5),
        GS_SET(GS_TEST_1, 0x34000, 0),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0xFFFFFF),
        GS_SET(GS_FBA_2, 1, 0),
        GS_SET(GS_TEST_2, 0x3000F, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_EndMark(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(test1);
        GS_REG(frame2);
        GS_REG(fba2);
        GS_REG(test2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(5),
        GS_SET(GS_TEST_1, 0x30000, 0),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
        GS_SET(GS_FBA_2, 0, 0),
        GS_SET(GS_TEST_2, 0x30000, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_BeginAlphaOnly(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame1);
        GS_REG(test1);
        GS_REG(alpha2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(4),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0xFFFFFF),
        GS_SET(GS_TEST_1, 0x307FB, 0),
        GS_SET(GS_ALPHA_2, 0x54, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_EndAlphaOnly(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame1);
        GS_REG(test1);
        GS_REG(alpha2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(4),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_TEST_1, 0x30000, 0),
        GS_SET(GS_ALPHA_2, 0x44, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_SetTarget(s32 width, s32 height) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame1);
        GS_REG(xyoffset1);
        GS_REG(scissor1);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(4),
        GS_SET64(GS_FRAME_1, ((s64)(width / 64) << 16) | 0xE0),
        GS_SET64(GS_XYOFFSET_1, (s64)(((4096 - width) >> 1) << 4) | ((s64)(((4096 - height) >> 1) << 4) << 32)),
        GS_SET64(GS_SCISSOR_1, ((s64)(width - 1) << 16) | ((s64)(height - 1) << 48)),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_ResetTarget(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame1);
        GS_REG(xyoffset1);
        GS_REG(scissor1);
        GS_REG(alpha1);
        GS_REG(test1);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(6),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_XYOFFSET_1, 0x7000, 0x7200),
        GS_SET(GS_SCISSOR_1, 0x1FF0000, 0x1BF0000),
        GS_SET(GS_ALPHA_1, 0x44, 0),
        GS_SET(GS_TEST_1, 0x30000, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_SetTexture(u64 tex0) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(tex01);
        GS_REG(alpha1);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(3),
        GS_SET64(GS_TEX0_1, tex0),
        GS_SET(GS_ALPHA_1, 0x54, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_ResetBlend(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(alpha1);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(2),
        GS_SET(GS_ALPHA_1, 0x44, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_LockColor(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(2),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0xFFFFFF),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_UnlockColor(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(2),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_SetBlendAdd(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(alpha1);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(2),
        GS_SET(GS_ALPHA_1, 0x48, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_ResetBlendAdd(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(alpha1);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(2),
        GS_SET(GS_ALPHA_1, 0x44, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_BeginCutAdd(s32 ref) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame1);
        GS_REG(test1);
        GS_REG(alpha2);
        GS_REG(test2);
        GS_REG(fba1);
        GS_REG(fba2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(7),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0xFFFFFF),
        GS_SET64(GS_TEST_1, ((s64)ref << 4) | 0x33009),
        GS_SET(GS_ALPHA_2, 0x48, 0),
        GS_SET(GS_TEST_2, 0x3C000, 0),
        GS_SET(GS_FBA_1, 1, 0),
        GS_SET(GS_FBA_2, 1, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}

void HudEnv_EndCutAdd(void) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(frame1);
        GS_REG(test1);
        GS_REG(alpha2);
        GS_REG(test2);
        GS_REG(fba1);
        GS_REG(fba2);
    } packet;

    packet = (typeof(packet)){
        GS_HEAD(7),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_TEST_1, 0x30000, 0),
        GS_SET(GS_ALPHA_2, 0x44, 0),
        GS_SET(GS_TEST_2, 0x30000, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_FBA_2, 0, 0),
    };
    func_0028B010(&packet, sizeof(packet));
}
