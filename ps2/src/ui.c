#include "ui.h"

#include <stdio.h>
#include <string.h>

#include <dmaKit.h>
#include <gsKit.h>
#include <gsToolkit.h>

/* Layout: compact DualShock above READINGS (clear gap). */
#define UI_COL_W   320.0f
#define UI_PAD_CX  110.0f
#define UI_PAD_OX  ((UI_COL_W * 0.5f) - UI_PAD_CX)
#define UI_PAD_OY  58.0f
#define UI_READ_Y  250.0f
#define UI_ROW     11.0f
#define UI_FS      0.28f
#define UI_FS_SM   0.26f


static GSGLOBAL *gsGlobal;
static GSFONTM *gsFontM;

static u64 COL_BG;
static u64 COL_PANEL;
static u64 COL_PANEL2;
static u64 COL_ACCENT;
static u64 COL_TRACK;
static u64 COL_WHITE;
static u64 COL_DIM;
static u64 COL_SHELL;
static u64 COL_SHELL2;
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
static u64 COL_WARN;
static u64 COL_EMPTY;
static u64 COL_GLYPH;

static u64 press_color(u64 idle, u8 pressure)
{
    if (pressure <= 8)
        return idle;
    if (pressure < 64)
        return GS_SETREG_RGBAQ(0x1a, 0x5c, 0x58, 0x00, 0x00);
    if (pressure < 128)
        return GS_SETREG_RGBAQ(0x22, 0x8a, 0x7e, 0x00, 0x00);
    if (pressure < 200)
        return GS_SETREG_RGBAQ(0x2a, 0xb8, 0xa4, 0x00, 0x00);
    return COL_HOT;
}

static void fill_rect(float x0, float y0, float x1, float y1, int z, u64 c)
{
    gsKit_prim_sprite(gsGlobal, x0, y0, x1, y1, z, c);
}

/* Soft disc from axis-aligned slices (gsKit has no true circles). */
static void disc(float cx, float cy, float r, int z, u64 c)
{
    fill_rect(cx - r * 0.20f, cy - r,        cx + r * 0.20f, cy + r,        z, c);
    fill_rect(cx - r,        cy - r * 0.20f, cx + r,        cy + r * 0.20f, z, c);
    fill_rect(cx - r * 0.42f, cy - r * 0.95f, cx + r * 0.42f, cy + r * 0.95f, z, c);
    fill_rect(cx - r * 0.95f, cy - r * 0.42f, cx + r * 0.95f, cy + r * 0.42f, z, c);
    fill_rect(cx - r * 0.58f, cy - r * 0.88f, cx + r * 0.58f, cy + r * 0.88f, z, c);
    fill_rect(cx - r * 0.88f, cy - r * 0.58f, cx + r * 0.88f, cy + r * 0.58f, z, c);
    fill_rect(cx - r * 0.70f, cy - r * 0.78f, cx + r * 0.70f, cy + r * 0.78f, z, c);
    fill_rect(cx - r * 0.78f, cy - r * 0.70f, cx + r * 0.78f, cy + r * 0.70f, z, c);
    fill_rect(cx - r * 0.82f, cy - r * 0.74f, cx + r * 0.82f, cy + r * 0.74f, z, c);
}

static void rounded_box(float x0, float y0, float x1, float y1, float r, int z, u64 c)
{
    fill_rect(x0 + r, y0, x1 - r, y1, z, c);
    fill_rect(x0, y0 + r, x1, y1 - r, z, c);
    disc(x0 + r, y0 + r, r, z, c);
    disc(x1 - r, y0 + r, r, z, c);
    disc(x0 + r, y1 - r, r, z, c);
    disc(x1 - r, y1 - r, r, z, c);
}

static void outlined_box(float x0, float y0, float x1, float y1, float r,
                         float t, u64 fill, u64 outline)
{
    rounded_box(x0, y0, x1, y1, r, 1, outline);
    rounded_box(x0 + t, y0 + t, x1 - t, y1 - t, r > t ? r - t : 1, 2, fill);
}

/*
 * DualShock silhouette matching the line-art reference:
 * rounded body, L/R shoulder lobes, two long capsule grips, U crotch.
 * One shape per part — no disc stacks, no strip blob.
 */
static void draw_ds2_shell(float ox, float oy, u64 fill, u64 outline)
{
    float cx = ox + UI_PAD_CX;
    float t = 3.0f;

    /* Main face */
    outlined_box(cx - 68, oy + 18, cx + 68, oy + 86, 26, t, fill, outline);

    /* Shoulder lobes — overlap deep into the body so no gap */
    outlined_box(cx - 62, oy + 2, cx - 10, oy + 34, 12, t, fill, outline);
    outlined_box(cx + 10, oy + 2, cx + 62, oy + 34, 12, t, fill, outline);

    /* Top bridge */
    outlined_box(cx - 16, oy + 8, cx + 16, oy + 30, 8, t, fill, outline);

    /* Stick shelf */
    outlined_box(cx - 36, oy + 74, cx + 36, oy + 108, 14, t, fill, outline);

    /* Grips */
    outlined_box(cx - 80, oy + 70, cx - 34, oy + 140, 22, t, fill, outline);
    outlined_box(cx + 34, oy + 70, cx + 80, oy + 140, 22, t, fill, outline);

    /*
     * Wipe outline seams where shoulders meet the body.
     * Draw a solid fill band across the join so only the outer silhouette remains.
     */
    rounded_box(cx - 68 + t, oy + 18 + t, cx + 68 - t, oy + 86 - t, 22, 3, fill);
    rounded_box(cx - 36 + t, oy + 74 + t, cx + 36 - t, oy + 108 - t, 10, 3, fill);
    /* Critical: erase body top outline under the shoulders */
    fill_rect(cx - 64, oy + 16, cx + 64, oy + 36, 3, fill);
    fill_rect(cx - 58, oy + 4 + t, cx - 12, oy + 32, 3, fill);
    fill_rect(cx + 12, oy + 4 + t, cx + 58, oy + 32, 3, fill);
    fill_rect(cx - 14, oy + 10, cx + 14, oy + 28, 3, fill);
    fill_rect(cx - 70, oy + 76, cx - 36, oy + 104, 3, fill);
    fill_rect(cx + 36, oy + 76, cx + 70, oy + 104, 3, fill);
    fill_rect(cx - 64, oy + 96, cx - 40, oy + 128, 3, fill);
    fill_rect(cx + 40, oy + 96, cx + 64, oy + 128, 3, fill);
}

/* ---- glyphs drawn ON buttons (no cramped text) ---- */

static void glyph_triangle(float cx, float cy, float h, int z, u64 c)
{
    int i;
    int n = (int)h;
    if (n < 4)
        n = 4;
    for (i = 0; i < n; i++) {
        float w = 0.6f + (float)i * 0.85f;
        float y = cy - h * 0.45f + (float)i;
        fill_rect(cx - w, y, cx + w, y + 1.2f, z, c);
    }
}

static void glyph_circle_ring(float cx, float cy, float r, int z, u64 ring, u64 hole)
{
    disc(cx, cy, r, z, ring);
    disc(cx, cy, r - 2.2f, z + 1, hole);
}

static void glyph_cross(float cx, float cy, float s, int z, u64 c)
{
    int i;
    int n = (int)s;
    for (i = -n; i <= n; i++) {
        fill_rect(cx + i - 1.2f, cy + i - 1.2f, cx + i + 1.2f, cy + i + 1.2f, z, c);
        fill_rect(cx + i - 1.2f, cy - i - 1.2f, cx + i + 1.2f, cy - i + 1.2f, z, c);
    }
}

static void glyph_square(float cx, float cy, float s, int z, u64 ring, u64 hole)
{
    fill_rect(cx - s, cy - s, cx + s, cy + s, z, ring);
    fill_rect(cx - s + 2, cy - s + 2, cx + s - 2, cy + s - 2, z + 1, hole);
}

static void glyph_arrow_up(float cx, float cy, float s, int z, u64 c)
{
    int i;
    int n = (int)s;
    for (i = 0; i < n; i++) {
        float w = 0.5f + (float)i * 0.7f;
        fill_rect(cx - w, cy - s + i, cx + w, cy - s + i + 1.1f, z, c);
    }
    fill_rect(cx - 1.2f, cy - 1, cx + 1.2f, cy + s * 0.6f, z, c);
}

static void glyph_arrow_down(float cx, float cy, float s, int z, u64 c)
{
    int i;
    int n = (int)s;
    for (i = 0; i < n; i++) {
        float w = 0.5f + (float)(n - 1 - i) * 0.7f;
        fill_rect(cx - w, cy - s * 0.2f + i, cx + w, cy - s * 0.2f + i + 1.1f, z, c);
    }
    fill_rect(cx - 1.2f, cy - s * 0.7f, cx + 1.2f, cy + 1, z, c);
}

static void glyph_arrow_left(float cx, float cy, float s, int z, u64 c)
{
    int i;
    int n = (int)s;
    for (i = 0; i < n; i++) {
        float h = 0.5f + (float)i * 0.7f;
        fill_rect(cx - s + i, cy - h, cx - s + i + 1.1f, cy + h, z, c);
    }
    fill_rect(cx - 1, cy - 1.2f, cx + s * 0.6f, cy + 1.2f, z, c);
}

static void glyph_arrow_right(float cx, float cy, float s, int z, u64 c)
{
    int i;
    int n = (int)s;
    for (i = 0; i < n; i++) {
        float h = 0.5f + (float)(n - 1 - i) * 0.7f;
        fill_rect(cx - s * 0.2f + i, cy - h, cx - s * 0.2f + i + 1.1f, cy + h, z, c);
    }
    fill_rect(cx - s * 0.7f, cy - 1.2f, cx + 1, cy + 1.2f, z, c);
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

static void btn_pill(float x0, float y0, float x1, float y1, u8 p, u64 idle, int z)
{
    float r = (y1 - y0) * 0.5f;
    u64 c = press_color(idle, p);
    rounded_box(x0 - 2, y0 - 2, x1 + 2, y1 + 2, r + 1, z, COL_OUTLINE);
    rounded_box(x0, y0, x1, y1, r, z + 1, c);
}

static void btn_start(float x, float y, u8 p, u64 idle, int z)
{
    u64 c = press_color(idle, p);
    fill_rect(x, y + 2, x + 4, y + 12, z, COL_OUTLINE);
    fill_rect(x + 3, y + 4, x + 8, y + 10, z, COL_OUTLINE);
    fill_rect(x + 6, y + 6, x + 11, y + 8, z, COL_OUTLINE);
    fill_rect(x + 1, y + 3, x + 3, y + 11, z + 1, c);
    fill_rect(x + 4, y + 5, x + 7, y + 9, z + 1, c);
    fill_rect(x + 7, y + 6, x + 10, y + 8, z + 1, c);
}

static void draw_stick_well(float cx, float cy, float lx, float ly, u64 btn)
{
    disc(cx, cy, 14, 3, COL_OUTLINE);
    disc(cx, cy, 11.5f, 4, COL_WELL);
    disc(cx, cy, 8.5f, 5, COL_OUTLINE);
    disc(cx, cy, 7, 6, COL_WELL);

    disc(cx + lx, cy + ly, 5.5f, 7, COL_OUTLINE);
    disc(cx + lx, cy + ly, 4, 8, btn);

    fill_rect(cx + lx - 1.8f, cy + ly - 0.7f, cx + lx + 1.8f, cy + ly + 0.7f, 9, COL_HOT);
    fill_rect(cx + lx - 0.7f, cy + ly - 1.8f, cx + lx + 0.7f, cy + ly + 1.8f, 9, COL_HOT);
}

static void draw_controller(float ox, float oy, const PadView *pad, int dim)
{
    u64 shell = dim ? COL_EMPTY : COL_SHELL;
    u64 outline = dim ? COL_DIM : COL_OUTLINE;
    u64 btn = dim ? COL_DIM : COL_BTN;
    const u8 *pr;
    float lx, ly, rx, ry;
    float lcx, lcy, rcx, rcy;
    float dx, dy, fx, fy;
    float cx = ox + UI_PAD_CX;
    u64 face;

    if (!pad)
        return;

    if (!pad->connected) {
        draw_ds2_shell(ox, oy, shell, outline);
        fill_rect(cx - 48, oy + 88, cx + 48, oy + 96, 8, COL_WARN);
        fill_rect(cx - 4, oy + 36, cx + 4, oy + 140, 8, COL_WARN);
        return;
    }

    pr = pad->pressure;
    draw_ds2_shell(ox, oy, shell, outline);

    /* Shoulders — inside lobes, below badge */
    btn_pill(cx - 56, oy + 6, cx - 28, oy + 14, pr[P_L2], btn, 4);
    btn_pill(cx - 58, oy + 16, cx - 24, oy + 24, pr[P_L1], btn, 4);
    btn_pill(cx + 28, oy + 6, cx + 56, oy + 14, pr[P_R2], btn, 4);
    btn_pill(cx + 24, oy + 16, cx + 58, oy + 24, pr[P_R1], btn, 4);

    /* D-pad — smaller platform so it doesn't hit sticks */
    dx = cx - 40;
    dy = oy + 54;
    disc(dx, dy, 20, 3, COL_OUTLINE);
    disc(dx, dy, 17, 4, COL_SHELL2);
    btn_rect(dx - 5, dy - 14, dx + 5, dy - 3, pr[P_UP], btn, 5);
    btn_rect(dx - 5, dy + 3, dx + 5, dy + 14, pr[P_DOWN], btn, 5);
    btn_rect(dx - 14, dy - 5, dx - 3, dy + 5, pr[P_LEFT], btn, 5);
    btn_rect(dx + 3, dy - 5, dx + 14, dy + 5, pr[P_RIGHT], btn, 5);
    fill_rect(dx - 5, dy - 5, dx + 5, dy + 5, 6, press_color(btn, 0));
    glyph_arrow_up(dx, dy - 8, 3.2f, 8, COL_GLYPH);
    glyph_arrow_down(dx, dy + 8, 3.2f, 8, COL_GLYPH);
    glyph_arrow_left(dx - 8, dy, 3.2f, 8, COL_GLYPH);
    glyph_arrow_right(dx + 8, dy, 3.2f, 8, COL_GLYPH);

    /* Face — mirrored, same size */
    fx = cx + 40;
    fy = oy + 54;
    disc(fx, fy, 20, 3, COL_OUTLINE);
    disc(fx, fy, 17, 4, COL_SHELL2);

    face = press_color(dim ? COL_DIM : COL_TRI, pr[P_TRIANGLE]);
    btn_circle(fx, fy - 11, 7, pr[P_TRIANGLE], dim ? COL_DIM : COL_TRI, 5);
    glyph_triangle(fx, fy - 11, 4.5f, 8, COL_GLYPH);

    face = press_color(dim ? COL_DIM : COL_CIR, pr[P_CIRCLE]);
    btn_circle(fx + 11, fy, 7, pr[P_CIRCLE], dim ? COL_DIM : COL_CIR, 5);
    glyph_circle_ring(fx + 11, fy, 3.2f, 8, COL_GLYPH, face);

    face = press_color(dim ? COL_DIM : COL_CRO, pr[P_CROSS]);
    btn_circle(fx, fy + 11, 7, pr[P_CROSS], dim ? COL_DIM : COL_CRO, 5);
    glyph_cross(fx, fy + 11, 2.5f, 8, COL_GLYPH);

    face = press_color(dim ? COL_DIM : COL_SQU, pr[P_SQUARE]);
    btn_circle(fx - 11, fy, 7, pr[P_SQUARE], dim ? COL_DIM : COL_SQU, 5);
    glyph_square(fx - 11, fy, 2.5f, 8, COL_GLYPH, face);

    /* Sticks — below Select/Start gap, above grip tips */
    lcx = cx - 20;
    lcy = oy + 102;
    rcx = cx + 20;
    rcy = oy + 102;

    if (pad->has_sticks) {
        lx = ((int)pad->lx - 127) * (5.5f / 127.0f);
        ly = ((int)pad->ly - 127) * (5.5f / 127.0f);
        rx = ((int)pad->rx - 127) * (5.5f / 127.0f);
        ry = ((int)pad->ry - 127) * (5.5f / 127.0f);
    } else {
        lx = ly = rx = ry = 0;
    }

    if (pr[P_L3] > 8)
        disc(lcx, lcy, 16, 2, press_color(COL_HOT, pr[P_L3]));
    if (pr[P_R3] > 8)
        disc(rcx, rcy, 16, 2, press_color(COL_HOT, pr[P_R3]));

    draw_stick_well(lcx, lcy, lx, ly, btn);
    draw_stick_well(rcx, rcy, rx, ry, btn);

    /* Select / Start / Analog — center gap between platforms and sticks */
    btn_pill(cx - 18, oy + 76, cx - 4, oy + 82, pr[P_SELECT], btn, 10);
    btn_start(cx + 5, oy + 74, pr[P_START], btn, 10);
    {
        int analog_on = pad->has_sticks;
        disc(cx, oy + 79, 3.2f, 10, COL_OUTLINE);
        disc(cx, oy + 79, 2.0f, 11, analog_on ? COL_LED : btn);
    }
}

static void meter_bar(float x, float y, float w, float h, int value, int maxv, u64 fill)
{
    float fw;
    fill_rect(x, y, x + w, y + h, 7, COL_TRACK);
    if (maxv <= 0)
        return;
    fw = (w * (float)value) / (float)maxv;
    if (fw > 0.5f)
        fill_rect(x, y, x + fw, y + h, 8, fill);
}

static void readout_row_solid(float x, float y, u8 pressure)
{
    meter_bar(x + 58, y + 3, 48, 7, pressure, 255, COL_ACCENT);
}

static void readout_row_text(float x, float y, const char *name, u8 pressure)
{
    char line[8];
    u64 ncol = (pressure > 8) ? COL_HOT : COL_FONT;
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, x, y, 9, UI_FS, ncol, (char *)name);
    snprintf(line, sizeof(line), "%3d", (int)pressure);
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, x + 108, y, 9, UI_FS,
                             pressure ? COL_HOT : COL_WHITE, line);
}

static void draw_port_panels(int port, float ox, const PadView *pad)
{
    float panel_x0 = (port == 0) ? 0.0f : UI_COL_W;
    float badge_x = ox + UI_PAD_CX - 48;
    float left = ox + 2;
    float right = ox + 152;
    float y = UI_READ_Y;

    fill_rect(panel_x0 + 6, 36, panel_x0 + UI_COL_W - 6, 392, 0, COL_PANEL);
    fill_rect(panel_x0 + 6, 36, panel_x0 + UI_COL_W - 6, 38, 1, COL_ACCENT);

    fill_rect(badge_x, 42, badge_x + (pad->connected ? 110.0f : 96.0f), 58, 2, COL_PANEL2);
    fill_rect(badge_x, 42, badge_x + 3, 58, 3, pad->connected ? COL_ACCENT : COL_WARN);

    if (!pad->connected)
        return;

    fill_rect(ox + 2, UI_READ_Y - 18, ox + 288, 392, 1, COL_PANEL2);

    readout_row_solid(left, y + 0 * UI_ROW, pad->pressure[P_L2]);
    readout_row_solid(left, y + 1 * UI_ROW, pad->pressure[P_L1]);
    readout_row_solid(left, y + 2 * UI_ROW, pad->pressure[P_UP]);
    readout_row_solid(left, y + 3 * UI_ROW, pad->pressure[P_DOWN]);
    readout_row_solid(left, y + 4 * UI_ROW, pad->pressure[P_LEFT]);
    readout_row_solid(left, y + 5 * UI_ROW, pad->pressure[P_RIGHT]);
    readout_row_solid(left, y + 6 * UI_ROW, pad->pressure[P_SELECT]);
    readout_row_solid(left, y + 7 * UI_ROW, pad->pressure[P_L3]);

    readout_row_solid(right, y + 0 * UI_ROW, pad->pressure[P_R2]);
    readout_row_solid(right, y + 1 * UI_ROW, pad->pressure[P_R1]);
    readout_row_solid(right, y + 2 * UI_ROW, pad->pressure[P_TRIANGLE]);
    readout_row_solid(right, y + 3 * UI_ROW, pad->pressure[P_CIRCLE]);
    readout_row_solid(right, y + 4 * UI_ROW, pad->pressure[P_CROSS]);
    readout_row_solid(right, y + 5 * UI_ROW, pad->pressure[P_SQUARE]);
    readout_row_solid(right, y + 6 * UI_ROW, pad->pressure[P_START]);
    readout_row_solid(right, y + 7 * UI_ROW, pad->pressure[P_R3]);

    if (pad->has_rumble) {
        meter_bar(ox + 58, 364, 110, 7, pad->strong, 95, COL_HOT);
        meter_bar(ox + 58, 380, 110, 7, pad->weak, 1, COL_ACCENT);
    }
}

static void draw_readout_text(float ox, const PadView *pad)
{
    char line[48];
    float left = ox + 2;
    float right = ox + 152;
    float y = UI_READ_Y;

    if (!pad || !pad->connected)
        return;

    gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 4, y - 16, 9, UI_FS, COL_ACCENT, "READINGS");

    readout_row_text(left, y + 0 * UI_ROW, "L2", pad->pressure[P_L2]);
    readout_row_text(left, y + 1 * UI_ROW, "L1", pad->pressure[P_L1]);
    readout_row_text(left, y + 2 * UI_ROW, "UP", pad->pressure[P_UP]);
    readout_row_text(left, y + 3 * UI_ROW, "DOWN", pad->pressure[P_DOWN]);
    readout_row_text(left, y + 4 * UI_ROW, "LEFT", pad->pressure[P_LEFT]);
    readout_row_text(left, y + 5 * UI_ROW, "RIGHT", pad->pressure[P_RIGHT]);
    readout_row_text(left, y + 6 * UI_ROW, "SEL", pad->pressure[P_SELECT]);
    readout_row_text(left, y + 7 * UI_ROW, "L3", pad->pressure[P_L3]);

    readout_row_text(right, y + 0 * UI_ROW, "R2", pad->pressure[P_R2]);
    readout_row_text(right, y + 1 * UI_ROW, "R1", pad->pressure[P_R1]);
    readout_row_text(right, y + 2 * UI_ROW, "TRI", pad->pressure[P_TRIANGLE]);
    readout_row_text(right, y + 3 * UI_ROW, "CIR", pad->pressure[P_CIRCLE]);
    readout_row_text(right, y + 4 * UI_ROW, "X", pad->pressure[P_CROSS]);
    readout_row_text(right, y + 5 * UI_ROW, "SQR", pad->pressure[P_SQUARE]);
    readout_row_text(right, y + 6 * UI_ROW, "START", pad->pressure[P_START]);
    readout_row_text(right, y + 7 * UI_ROW, "R3", pad->pressure[P_R3]);

    if (pad->has_sticks) {
        snprintf(line, sizeof(line), "LS %3d,%3d", pad->lx, pad->ly);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 4, y + 8 * UI_ROW, 9, UI_FS, COL_WHITE, line);
        snprintf(line, sizeof(line), "RS %3d,%3d", pad->rx, pad->ry);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 118, y + 8 * UI_ROW, 9, UI_FS, COL_WHITE, line);
    }

    if (pad->has_rumble) {
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 4, 362, 8, UI_FS_SM, COL_WHITE, "STRONG");
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 4, 378, 8, UI_FS_SM, COL_WHITE, "WEAK");
        snprintf(line, sizeof(line), "%d", pad->strong);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 172, 362, 8, UI_FS_SM, COL_HOT, line);
        snprintf(line, sizeof(line), "%d", pad->weak);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, ox + 172, 378, 8, UI_FS_SM, COL_HOT, line);
    }
}

static void draw_port_text(int port, float ox, const PadView *pad)
{
    char line[64];
    const char *slot = (port == 0) ? "1A" : "2A";
    float badge_x = ox + UI_PAD_CX - 48;
    float cx = ox + UI_PAD_CX;

    if (!pad->connected) {
        snprintf(line, sizeof(line), "%s  OFFLINE", slot);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, badge_x + 8, 44, 8, 0.32f, COL_WARN, line);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, cx - 30, 118, 9, 0.42f, COL_WARN, "NOT");
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, cx - 55, 146, 9, 0.42f, COL_WARN, "CONNECTED");
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, cx - 48, 198, 8, 0.30f, COL_WHITE, "Plug in a pad");
        return;
    }

    snprintf(line, sizeof(line), "%s  %s", slot, ctrltest_pad_kind_name(pad->kind));
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, badge_x + 8, 44, 8, 0.32f, COL_WHITE, line);

    draw_readout_text(ox, pad);
}

void ctrltest_ui_init(void)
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

    COL_BG = GS_SETREG_RGBAQ(0x08, 0x0a, 0x0e, 0x00, 0x00);
    COL_PANEL = GS_SETREG_RGBAQ(0x10, 0x14, 0x1a, 0x00, 0x00);
    COL_PANEL2 = GS_SETREG_RGBAQ(0x18, 0x1e, 0x28, 0x00, 0x00);
    COL_ACCENT = GS_SETREG_RGBAQ(0x3c, 0xd6, 0xc3, 0x80, 0x00);
    COL_TRACK = GS_SETREG_RGBAQ(0x22, 0x28, 0x32, 0x00, 0x00);
    COL_WHITE = GS_SETREG_RGBAQ(0xff, 0xff, 0xff, 0x80, 0x00);
    COL_DIM = GS_SETREG_RGBAQ(0x3a, 0x42, 0x4c, 0x00, 0x00);
    COL_SHELL = GS_SETREG_RGBAQ(0x14, 0x18, 0x20, 0x00, 0x00);
    COL_SHELL2 = GS_SETREG_RGBAQ(0x24, 0x2a, 0x34, 0x00, 0x00);
    COL_OUTLINE = GS_SETREG_RGBAQ(0xb8, 0xc8, 0xd4, 0x00, 0x00);
    COL_BTN = GS_SETREG_RGBAQ(0x1a, 0x20, 0x28, 0x00, 0x00);
    COL_HOT = GS_SETREG_RGBAQ(0x3c, 0xd6, 0xc3, 0x80, 0x00);
    COL_TRI = GS_SETREG_RGBAQ(0x2e, 0xb8, 0x6a, 0x00, 0x00);
    COL_CIR = GS_SETREG_RGBAQ(0xd8, 0x44, 0x44, 0x00, 0x00);
    COL_CRO = GS_SETREG_RGBAQ(0x5a, 0x9e, 0xe0, 0x00, 0x00);
    COL_SQU = GS_SETREG_RGBAQ(0xc8, 0x72, 0xb8, 0x00, 0x00);
    COL_LED = GS_SETREG_RGBAQ(0xe0, 0x48, 0x48, 0x00, 0x00);
    COL_WELL = GS_SETREG_RGBAQ(0x0a, 0x0c, 0x10, 0x00, 0x00);
    /* FONTM: A=0x80 = solid. Keep labels bright for CRT/TV. */
    COL_FONT = GS_SETREG_RGBAQ(0xf0, 0xf4, 0xf8, 0x80, 0x00);
    COL_FONT_DIM = GS_SETREG_RGBAQ(0xb8, 0xc0, 0xc8, 0x80, 0x00);
    COL_WARN = GS_SETREG_RGBAQ(0xff, 0xc0, 0x50, 0x80, 0x00);
    COL_EMPTY = GS_SETREG_RGBAQ(0x12, 0x14, 0x18, 0x00, 0x00);
    COL_GLYPH = GS_SETREG_RGBAQ(0xf4, 0xf6, 0xf8, 0x00, 0x00);

    gsKit_init_screen(gsGlobal);
    gsKit_fontm_upload(gsGlobal, gsFontM);
    gsFontM->Spacing = 0.95f;
    gsKit_mode_switch(gsGlobal, GS_ONESHOT);
}

void ctrltest_ui_frame(const PadView *p0, const PadView *p1)
{
    int dim0 = !p0->connected;
    int dim1 = !p1->connected;
    float ox0 = UI_PAD_OX;
    float ox1 = UI_COL_W + UI_PAD_OX;

    gsKit_clear(gsGlobal, COL_BG);

    /* Slim header / footer with accent hairlines */
    fill_rect(0, 0, 640, 28, 0, COL_PANEL2);
    fill_rect(0, 28, 640, 30, 1, COL_ACCENT);
    fill_rect(0, 402, 640, 448, 0, COL_PANEL2);
    fill_rect(0, 400, 640, 402, 1, COL_ACCENT);

    /* All untextured solids first (FONTM breaks later sprites) */
    draw_port_panels(0, ox0, p0);
    draw_port_panels(1, ox1, p1);
    draw_controller(ox0, UI_PAD_OY, p0, dim0);
    draw_controller(ox1, UI_PAD_OY, p1, dim1);
    fill_rect(UI_COL_W - 1, 36, UI_COL_W + 1, 392, 2, COL_SHELL2);

    /* Exit hold progress (solids) */
    {
        int ep = ctrltest_exit_progress();
        if (ep > 0) {
            fill_rect(180, 380, 460, 392, 3, COL_PANEL2);
            fill_rect(180, 380, 180 + (280.0f * ep) / 100.0f, 392, 4, COL_WARN);
        }
    }

    /* Text last */
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, 12, 5, 10, 0.34f, COL_WHITE,
                             "ashorizonends.com");
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, 248, 5, 10, 0.34f, COL_ACCENT,
                             "Controller Tester v" CTRLTEST_VERSION);
    gsKit_fontm_print_scaled(gsGlobal, gsFontM, 455, 5, 10, 0.26f, COL_FONT,
                             "Credits: jbit + ShendoXT");

    draw_port_text(0, ox0, p0);
    draw_port_text(1, ox1, p1);

    if (ctrltest_exit_progress() > 0)
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, 220, 382, 9, 0.30f, COL_WHITE, "Exiting...");

    /* Centered footer hints */
    {
        const char *h1 = "Hold Triangle, then press LS down: strong";
        const char *h2 = "Hold Triangle, then press D-pad down: weak";
        const char *h3 = "Hold SELECT+START to exit to Free McBoot";
        float scale = 0.28f;
        float cw = 26.0f * scale * gsFontM->Spacing;
        float x1 = (640.0f - (float)strlen(h1) * cw) * 0.5f;
        float x2 = (640.0f - (float)strlen(h2) * cw) * 0.5f;
        float x3 = (640.0f - (float)strlen(h3) * cw) * 0.5f;

        gsKit_fontm_print_scaled(gsGlobal, gsFontM, x1, 404, 10, scale, COL_WHITE, (char *)h1);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, x2, 418, 10, scale, COL_WHITE, (char *)h2);
        gsKit_fontm_print_scaled(gsGlobal, gsFontM, x3, 432, 10, scale, COL_FONT, (char *)h3);
    }

    gsKit_queue_exec(gsGlobal);
    gsKit_sync_flip(gsGlobal);
}

void ctrltest_ui_shutdown(void)
{
}
