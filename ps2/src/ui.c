#include "ui.h"

#include <stdio.h>
#include <string.h>

#include <dmaKit.h>
#include <gsKit.h>
#include <gsToolkit.h>

static GSGLOBAL *gsGlobal;
static GSFONTM *gsFontM;

static u64 COL_BG;
static u64 COL_BAR;
static u64 COL_WHITE;
static u64 COL_DIM;
static u64 COL_SHELL;
static u64 COL_OUTLINE;
static u64 COL_BTN;
static u64 COL_HOT;
static u64 COL_TRI;
static u64 COL_CIR;
static u64 COL_CRO;
static u64 COL_SQU;
static u64 COL_LED;
static u64 COL_WELL;
static u64 COL_FONT;
static u64 COL_FONT_DIM;

static u64 press_color(u64 idle, u8 pressure)
{
    if (pressure > 8)
        return COL_HOT;
    return idle;
}

static void fill_rect(float x0, float y0, float x1, float y1, int z, u64 c)
{
    gsKit_prim_sprite(gsGlobal, x0, y0, x1, y1, z, c);
}

static void disc(float cx, float cy, float r, int z, u64 c)
{
    float x0 = cx - r * 0.4f, x1 = cx + r * 0.4f;
    float y0 = cy - r, y1 = cy + r;
    float xa = cx - r, xb = cx + r;
    float ya = cy - r * 0.4f, yb = cy + r * 0.4f;
    fill_rect(x0, y0, x1, y1, z, c);
    fill_rect(xa, ya, xb, yb, z, c);
    fill_rect(cx - r * 0.85f, cy - r * 0.85f, cx + r * 0.85f, cy + r * 0.85f, z, c);
}

static void draw_round_body(float ox, float oy, float scale, u64 fill, u64 outline)
{
    float w = 220.0f * scale;
    float h = 100.0f * scale;
    float gx = 50.0f * scale;
    float gy = 60.0f * scale;

    fill_rect(ox - 3, oy - 3, ox + w + 3, oy + h + 3, 1, outline);
    fill_rect(ox - gx - 3, oy + h * 0.35f - 3, ox + 3, oy + h + gy + 3, 1, outline);
    fill_rect(ox + w - 3, oy + h * 0.35f - 3, ox + w + gx + 3, oy + h + gy + 3, 1, outline);

    fill_rect(ox, oy, ox + w, oy + h, 2, fill);
    fill_rect(ox - gx, oy + h * 0.35f, ox + 8, oy + h + gy, 2, fill);
    fill_rect(ox + w - 8, oy + h * 0.35f, ox + w + gx, oy + h + gy, 2, fill);
}

static void btn_circle(float cx, float cy, float r, u8 p, u64 idle, int z)
{
    u64 c = press_color(idle, p);
    disc(cx, cy, r + 2, z, COL_OUTLINE);
    disc(cx, cy, r, z + 1, c);
}

static void btn_rect(float x0, float y0, float x1, float y1, u8 p, u64 idle, int z)
{
    u64 c = press_color(idle, p);
    fill_rect(x0 - 2, y0 - 2, x1 + 2, y1 + 2, z, COL_OUTLINE);
    fill_rect(x0, y0, x1, y1, z + 1, c);
}

/* Geometry only — no FONTM (texturing would break solid sprites) */
static void draw_controller(float ox, float oy, const PadView *pad, int dim)
{
    u64 shell = dim ? COL_DIM : COL_SHELL;
    u64 btn = dim ? COL_DIM : COL_BTN;
    const u8 *pr;
    float lx, ly, rx, ry;
    float lcx, lcy, rcx, rcy;

    if (!pad)
        return;

    pr = pad->pressure;
    draw_round_body(ox, oy, 1.0f, shell, COL_OUTLINE);

    btn_rect(ox + 20, oy - 16, ox + 70, oy - 4, pr[P_L2], btn, 3);
    btn_rect(ox + 20, oy - 4, ox + 70, oy + 8, pr[P_L1], btn, 3);
    btn_rect(ox + 150, oy - 16, ox + 200, oy - 4, pr[P_R2], btn, 3);
    btn_rect(ox + 150, oy - 4, ox + 200, oy + 8, pr[P_R1], btn, 3);

    btn_rect(ox + 78, oy + 40, ox + 100, oy + 50, pr[P_SELECT], btn, 4);
    btn_rect(ox + 120, oy + 40, ox + 142, oy + 50, pr[P_START], btn, 4);
    {
        int analog_on = pad->has_sticks && pad->connected &&
                        (pad->lx < 110 || pad->lx > 144 || pad->ly < 110 || pad->ly > 144 ||
                         pad->rx < 110 || pad->rx > 144 || pad->ry < 110 || pad->ry > 144 ||
                         pr[P_L3] || pr[P_R3]);
        disc(ox + 110, oy + 26, 7, 4, COL_OUTLINE);
        disc(ox + 110, oy + 26, 5, 5, analog_on ? COL_LED : btn);
    }

    {
        float dx = ox + 48;
        float dy = oy + 52;
        btn_rect(dx - 8, dy - 26, dx + 8, dy - 4, pr[P_UP], btn, 4);
        btn_rect(dx - 8, dy + 4, dx + 8, dy + 26, pr[P_DOWN], btn, 4);
        btn_rect(dx - 26, dy - 8, dx - 4, dy + 8, pr[P_LEFT], btn, 4);
        btn_rect(dx + 4, dy - 8, dx + 26, dy + 8, pr[P_RIGHT], btn, 4);
    }

    {
        float fx = ox + 172;
        float fy = oy + 52;
        btn_circle(fx, fy - 20, 11, pr[P_TRIANGLE], dim ? COL_DIM : COL_TRI, 4);
        btn_circle(fx + 20, fy, 11, pr[P_CIRCLE], dim ? COL_DIM : COL_CIR, 4);
        btn_circle(fx, fy + 20, 11, pr[P_CROSS], dim ? COL_DIM : COL_CRO, 4);
        btn_circle(fx - 20, fy, 11, pr[P_SQUARE], dim ? COL_DIM : COL_SQU, 4);
    }

    lcx = ox + 88;
    lcy = oy + 112;
    rcx = ox + 132;
    rcy = oy + 112;

    fill_rect(lcx - 26, lcy - 26, lcx + 26, lcy + 26, 3, COL_OUTLINE);
    fill_rect(lcx - 24, lcy - 24, lcx + 24, lcy + 24, 4, COL_WELL);
    fill_rect(rcx - 26, rcy - 26, rcx + 26, rcy + 26, 3, COL_OUTLINE);
    fill_rect(rcx - 24, rcy - 24, rcx + 24, rcy + 24, 4, COL_WELL);

    if (pad->has_sticks && pad->connected) {
        lx = ((int)pad->lx - 127) * (16.0f / 127.0f);
        ly = ((int)pad->ly - 127) * (16.0f / 127.0f);
        rx = ((int)pad->rx - 127) * (16.0f / 127.0f);
        ry = ((int)pad->ry - 127) * (16.0f / 127.0f);
    } else {
        lx = ly = rx = ry = 0;
    }

    btn_circle(lcx + lx, lcy + ly, 11, pr[P_L3], btn, 5);
    btn_circle(rcx + rx, rcy + ry, 11, pr[P_R3], btn, 5);

    fill_rect(lcx + lx - 4, lcy + ly - 1, lcx + lx + 4, lcy + ly + 1, 7, COL_HOT);
    fill_rect(lcx + lx - 1, lcy + ly - 4, lcx + lx + 1, lcy + ly + 4, 7, COL_HOT);
    fill_rect(rcx + rx - 4, rcy + ry - 1, rcx + rx + 4, rcy + ry + 1, 7, COL_HOT);
    fill_rect(rcx + rx - 1, rcy + ry - 4, rcx + rx + 1, rcy + ry + 4, 7, COL_HOT);
}

static void draw_port_text(int port, float x, const PadView *pad)
{
    char line[80];
    const char *slot = (port == 0) ? "1A" : "2A";

    if (pad->connected) {
        snprintf(line, sizeof(line), "%s: %s", slot, padtest_pad_kind_name(pad->kind));
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, x, 48, 8, 0.35f, COL_FONT, line);
        snprintf(line, sizeof(line), "(Size:%x Terminal:%x)", pad->size_id, pad->terminal_id);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, x, 66, 8, 0.3f, COL_FONT_DIM, line);
    } else {
        snprintf(line, sizeof(line), "%s: Not connected", slot);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, x, 48, 8, 0.35f, COL_FONT_DIM, line);
    }

    if (pad->connected) {
        float ox = x + 20;
        if (pad->has_pressure) {
            snprintf(line, sizeof(line), "%d", pad->pressure[P_L2]);
            gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 2, 72, 8, 0.28f, COL_FONT_DIM, line);
            snprintf(line, sizeof(line), "%d", pad->pressure[P_R2]);
            gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 200, 72, 8, 0.28f, COL_FONT_DIM, line);
        }
        if (pad->has_sticks) {
            snprintf(line, sizeof(line), "LX %3d LY %3d", pad->lx, pad->ly);
            gsKit_fontm_print_scaled(gsGlobal, gsFontM, x + 24, 300, 8, 0.32f, COL_FONT, line);
            snprintf(line, sizeof(line), "RX %3d RY %3d", pad->rx, pad->ry);
            gsKit_fontm_print_scaled(gsGlobal, gsFontM, x + 24, 316, 8, 0.32f, COL_FONT, line);
        }
        if (pad->has_rumble) {
            snprintf(line, sizeof(line), "Strong %d/95  Weak %d/1", pad->strong, pad->weak);
            gsKit_fontm_print_scaled(gsGlobal, gsFontM, x + 24, 336, 8, 0.32f, COL_HOT, line);
        }
    }
}

void padtest_ui_init(void)
{
    gsGlobal = gsKit_init_global();
    gsGlobal->Mode = GS_MODE_NTSC;
    gsGlobal->Interlace = GS_INTERLACED;
    gsGlobal->Field = GS_FIELD;
    gsGlobal->Width = 640;
    gsGlobal->Height = 448;
    gsGlobal->PSM = GS_PSM_CT32;
    gsGlobal->PSMZ = GS_PSMZ_16;
    gsGlobal->PrimAlphaEnable = GS_SETTING_OFF;
    gsGlobal->ZBuffering = GS_SETTING_OFF;

    gsFontM = gsKit_init_fontm();

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    COL_BG = GS_SETREG_RGBAQ(0x00, 0x00, 0x00, 0x00, 0x00);
    COL_BAR = GS_SETREG_RGBAQ(0x00, 0x4c, 0xa3, 0x00, 0x00);
    COL_WHITE = GS_SETREG_RGBAQ(0xff, 0xff, 0xff, 0x00, 0x00);
    COL_DIM = GS_SETREG_RGBAQ(0x3a, 0x3a, 0x3a, 0x00, 0x00);
    COL_SHELL = GS_SETREG_RGBAQ(0x58, 0x5e, 0x6a, 0x00, 0x00);
    COL_OUTLINE = GS_SETREG_RGBAQ(0xe0, 0xe0, 0xe0, 0x00, 0x00);
    COL_BTN = GS_SETREG_RGBAQ(0x2a, 0x2e, 0x38, 0x00, 0x00);
    COL_HOT = GS_SETREG_RGBAQ(0x6d, 0xc1, 0x61, 0x00, 0x00);
    COL_TRI = GS_SETREG_RGBAQ(0x40, 0xc0, 0x70, 0x00, 0x00);
    COL_CIR = GS_SETREG_RGBAQ(0xe0, 0x50, 0x50, 0x00, 0x00);
    COL_CRO = GS_SETREG_RGBAQ(0x70, 0xa8, 0xe0, 0x00, 0x00);
    COL_SQU = GS_SETREG_RGBAQ(0xd0, 0x80, 0xc0, 0x00, 0x00);
    COL_LED = GS_SETREG_RGBAQ(0xe0, 0x40, 0x40, 0x00, 0x00);
    COL_WELL = GS_SETREG_RGBAQ(0x18, 0x18, 0x1c, 0x00, 0x00);
    /* FONTM uses 0x80 grey scale convention */
    COL_FONT = GS_SETREG_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x00);
    COL_FONT_DIM = GS_SETREG_RGBAQ(0x50, 0x50, 0x50, 0x80, 0x00);

    gsKit_init_screen(gsGlobal);
    gsKit_fontm_upload(gsGlobal, gsFontM);
    gsFontM->Spacing = 0.85f;
    gsKit_mode_switch(gsGlobal, GS_ONESHOT);
}

void padtest_ui_frame(const PadView *p0, const PadView *p1)
{
    int dim0 = !p0->connected;
    int dim1 = !p1->connected;

    gsKit_clear(gsGlobal, COL_BG);

    /* All solid geometry first (no FONTM bound) */
    fill_rect(0, 0, 640, 36, 0, COL_BAR);
    draw_controller(30, 95, p0, dim0);
    draw_controller(350, 95, p1, dim1);

    /* Text last */
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, 12, 8, 10, 0.4f, COL_FONT, "PS2 Pad Tester");
    draw_port_text(0, 10, p0);
    draw_port_text(1, 330, p1);

    gsKit_queue_exec(gsGlobal);
    gsKit_sync_flip(gsGlobal);
}

void padtest_ui_shutdown(void)
{
}
