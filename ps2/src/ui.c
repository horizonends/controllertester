#include "ui.h"

#include <stdio.h>
#include <string.h>

#include <dmaKit.h>
#include <gsKit.h>

#include "assets/assets.h"

/*
 * Display: 480i at 60 Hz.
 *
 * GS_MODE_NTSC + GS_INTERLACED + GS_FIELD is a true 480i / 59.94 Hz signal
 * on any console region: in FIELD mode the GS reads every other line of the
 * framebuffer per field, so a full-height buffer is woven across the two
 * fields. The mode is forced rather than taken from the console region so
 * PAL machines also run at 60 Hz.
 *
 * The framebuffer is the standard NTSC 640x448. The 480-line raster includes
 * 16 lines of overscan at the top and bottom that a CRT hides (and PCSX2
 * crops), so 448 is what is actually visible; a 640x480 buffer only moves UI
 * into that hidden area.
 *
 * Widescreen: the picture is composed for a 16:9 television. On a PS2 that
 * is anamorphic -- the signal and framebuffer are exactly the 480i ones
 * above, and the television (set to 16:9 / Wide / Full) stretches the picture
 * sideways. Each framebuffer pixel then shows about 40:33, wider than tall,
 * so the pad artwork and the fonts are drawn narrow by the same factor (see
 * tools/gen_assets.py) and come out with the right proportions on screen.
 * On a 4:3 television the same picture looks narrow.
 *
 * Rules the layout follows for interlaced televisions:
 *   - Text and controls stay inside the title-safe area (SAFE_* below).
 *   - Solid rectangles start on even lines and have even heights, so both
 *     fields carry the same amount of every shape.
 *   - Readouts use the 15 px bold body font, whose horizontal strokes are
 *     about 2 px. Smaller legends are baked into the antialiased pad art.
 *   - The pad and fonts are pre-rendered, anti-aliased textures, drawn 1:1
 *     so nothing is resampled at runtime.
 *
 * Alpha blending stays enabled for every primitive (gsKit ties the texture
 * alpha to PrimAlphaEnable), so all colours carry A = 0x80, the GS value
 * for opaque.
 */

#define SCREEN_W 640
#define SCREEN_H 448

#define SAFE_L 30
#define SAFE_R 610

/* Vertical layout. Rectangle edges are even; text values are baselines. */
#define HEADER_BASE   40
#define HEADER_RULE   44
#define PANEL_TOP     50
#define PORT_BASE     66
#define PAD_Y         72
#define ROW_BASE      308
#define ROW_PITCH     14
#define ROW_COUNT     6
#define PANEL_BOTTOM  384
#define FOOTER_RULE   388
#define HINT1_BASE    406
#define HINT2_BASE    422

#define COL_W    286
#define COL0_X   26
#define COL1_X   (SCREEN_W - COL0_X - COL_W)

#define SOLID(r, g, b) GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00)
/* Texture modulate: 0x80 means "times one". White glyphs take this tint. */
#define TINT(r, g, b)  GS_SETREG_RGBAQ((r) >> 1, (g) >> 1, (b) >> 1, 0x80, 0x00)
#define NEUTRAL        GS_SETREG_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x00)

#define C_BG      SOLID(8, 10, 14)
#define C_BAND    SOLID(20, 26, 34)
#define C_PANEL   SOLID(16, 20, 26)
#define C_TRACK   SOLID(36, 44, 56)
#define C_ACCENT  SOLID(60, 214, 195)
#define C_WARN    SOLID(255, 192, 80)

#define T_WHITE   TINT(240, 244, 248)
#define T_DIM     TINT(150, 160, 174)
#define T_ACCENT  TINT(60, 214, 195)
#define T_WARN    TINT(255, 192, 80)
/* Accent as a multiplier for the light-grey arrow icons. */
#define T_ACCENT_ICON GS_SETREG_RGBAQ(0x24, 0x7c, 0x70, 0x80, 0x00)
/* Disconnected pad: desaturated and mostly transparent. The stick caps are
 * blended a little more strongly so they still read against the dark wells. */
#define C_GHOST       GS_SETREG_RGBAQ(0x58, 0x60, 0x6c, 0x34, 0x00)
#define C_GHOST_CAP   GS_SETREG_RGBAQ(0x58, 0x60, 0x6c, 0x50, 0x00)

/* Inline icon escapes for draw_text(): "\x01" is ICON_TRIANGLE, and so on. */
#define ICON_ESC(i) ((char)((i) + 1))

static GSGLOBAL *gs;
static GSTEXTURE tex_pad;
static GSTEXTURE tex_font;

static void rect(int x0, int y0, int x1, int y1, u64 c)
{
    gsKit_prim_sprite(gs, (float)x0, (float)y0, (float)x1, (float)y1, 0, c);
}

/*
 * 1:1 blit of a texture region. Sampling at texel centres (+0.5) makes the
 * result exact with either nearest or bilinear filtering.
 */
static void blit(const GSTEXTURE *t, int x, int y, int u, int v, int w, int h,
                 u64 col)
{
    gsKit_prim_sprite_texture(gs, t,
                              (float)x, (float)y, u + 0.5f, v + 0.5f,
                              (float)(x + w), (float)(y + h),
                              u + w + 0.5f, v + h + 0.5f, 0, col);
}

static void load_texture(GSTEXTURE *t, void *mem, int w, int h)
{
    memset(t, 0, sizeof(*t));
    t->Width = w;
    t->Height = h;
    t->PSM = GS_PSM_CT32;
    t->Mem = (u32 *)mem;
    t->Filter = GS_FILTER_NEAREST;
    t->Vram = gsKit_vram_alloc(gs, gsKit_texture_size(w, h, GS_PSM_CT32),
                               GSKIT_ALLOC_USERBUFFER);
    if (t->Vram == GSKIT_ALLOC_ERROR) {
        printf("Controller Tester: out of VRAM for %dx%d texture\n", w, h);
        return;
    }
    gsKit_texture_upload(gs, t);
}

/* ---- text ---- */

static int icon_index(char ch)
{
    int i = (int)(unsigned char)ch - 1;
    return (i >= 0 && i < ICON_COUNT) ? i : -1;
}

static int text_width(const Font *f, const char *s)
{
    int w = 0;
    for (; *s; s++) {
        int ic = icon_index(*s);
        if (ic >= 0)
            w += ui_icons[ic].w + 1;
        else if (*s >= 32 && *s < 127)
            w += f->g[*s - 32].adv;
    }
    return w;
}

static void draw_icon(int icon, int x, int base, u64 tint)
{
    const PadSprite *ic = &ui_icons[icon];
    blit(&tex_font, x, base - ic->h + 1, ic->u, ic->v, ic->w, ic->h, tint);
}

/* Draws at pen position x on baseline y; returns the new pen position. */
static int draw_text(const Font *f, int x, int base, u64 tint, const char *s)
{
    for (; *s; s++) {
        int ic = icon_index(*s);
        if (ic >= 0) {
            draw_icon(ic, x, base, NEUTRAL);
            x += ui_icons[ic].w + 1;
        } else if (*s >= 32 && *s < 127) {
            const Glyph *g = &f->g[*s - 32];
            if (g->w)
                blit(&tex_font, x + g->xo, base + g->yo, g->u, g->v,
                     g->w, g->h, tint);
            x += g->adv;
        }
    }
    return x;
}

static void draw_text_right(const Font *f, int right, int base, u64 tint,
                            const char *s)
{
    draw_text(f, right - text_width(f, s), base, tint, s);
}

static void draw_text_centre(const Font *f, int cx, int base, u64 tint,
                             const char *s)
{
    draw_text(f, cx - text_width(f, s) / 2, base, tint, s);
}

/* ---- controller ---- */

static int stick_offset(u8 v, float travel)
{
    float o = ((float)v - 127.5f) * (travel / 127.5f);
    return (int)(o < 0 ? o - 0.5f : o + 0.5f);
}

static void draw_sprite(const PadSprite *s, int x, int y, u64 col)
{
    blit(&tex_pad, x + s->dx, y + s->dy, s->u, s->v, s->w, s->h, col);
}

static void draw_pad(int x, int y, const PadView *p)
{
    const PadSprite *cap;
    int i, ox, oy;

    if (!p->connected) {
        /* Ghost of a whole pad, sticks included, where one would be. */
        cap = &pad_sprites[SPR_CAP];
        draw_sprite(&pad_sprites[SPR_BASE], x, y, C_GHOST);
        blit(&tex_pad, x + cap->dx, y + cap->dy,
             cap->u, cap->v, cap->w, cap->h, C_GHOST_CAP);
        blit(&tex_pad, x + PAD_W - cap->dx - cap->w, y + cap->dy,
             cap->u, cap->v, cap->w, cap->h, C_GHOST_CAP);
        return;
    }

    draw_sprite(&pad_sprites[SPR_BASE], x, y, NEUTRAL);

    /* Lit overlays fade in with pressure; any press is clearly visible. */
    for (i = 0; i < 16; i++) {
        int pr = p->pressure[i];
        if (pad_lit[i].w && pr > 0) {
            int a = 0x30 + (pr * (0x80 - 0x30)) / 255;
            draw_sprite(&pad_lit[i], x, y,
                        GS_SETREG_RGBAQ(0x80, 0x80, 0x80, a, 0x00));
        }
    }

    /* The mode LED is lit while the pad is in analog mode. */
    if (p->has_sticks)
        draw_sprite(&pad_sprites[SPR_LED_ON], x, y, NEUTRAL);

    /* Stick caps follow the live stick position; L3 / R3 light them. */
    ox = oy = 0;
    if (p->has_sticks) {
        ox = stick_offset(p->lx, STICK_TRAVEL_X);
        oy = stick_offset(p->ly, STICK_TRAVEL_Y);
    }
    cap = &pad_sprites[p->pressure[P_L3] ? SPR_CAP_LIT : SPR_CAP];
    blit(&tex_pad, x + cap->dx + ox, y + cap->dy + oy,
         cap->u, cap->v, cap->w, cap->h, NEUTRAL);

    ox = oy = 0;
    if (p->has_sticks) {
        ox = stick_offset(p->rx, STICK_TRAVEL_X);
        oy = stick_offset(p->ry, STICK_TRAVEL_Y);
    }
    cap = &pad_sprites[p->pressure[P_R3] ? SPR_CAP_LIT : SPR_CAP];
    blit(&tex_pad, x + PAD_W - cap->dx - cap->w + ox, y + cap->dy + oy,
         cap->u, cap->v, cap->w, cap->h, NEUTRAL);
}

/* ---- readouts ---- */

typedef struct {
    int btn;            /* P_* index */
    int icon;           /* ICON_* or -1 */
    const char *name;   /* used when icon < 0 */
} Row;

/*
 * Three readout groups under the pad: left hand, right hand, and the middle
 * of the pad plus the rumble motors. Each row is label, meter, value.
 */
static const Row ROWS_LEFT[ROW_COUNT] = {
    { P_L2, -1, "L2" },          { P_L1, -1, "L1" },
    { P_UP, ICON_UP, NULL },     { P_DOWN, ICON_DOWN, NULL },
    { P_LEFT, ICON_LEFT, NULL }, { P_RIGHT, ICON_RIGHT, NULL },
};

static const Row ROWS_RIGHT[ROW_COUNT] = {
    { P_R2, -1, "R2" },                  { P_R1, -1, "R1" },
    { P_TRIANGLE, ICON_TRIANGLE, NULL }, { P_CIRCLE, ICON_CIRCLE, NULL },
    { P_CROSS, ICON_CROSS, NULL },       { P_SQUARE, ICON_SQUARE, NULL },
};

static const Row ROWS_MID[4] = {
    { P_SELECT, -1, "SELECT" }, { P_START, -1, "START" },
    { P_L3, -1, "L3" },         { P_R3, -1, "R3" },
};

#define GROUP_GAP    14
#define HAND_W       76   /* left / right hand groups */
#define HAND_LABEL   20
#define MID_W        98   /* SELECT, START, L3, R3, rumble */
#define MID_LABEL    51
#define VALUE_W      27   /* room for "255" plus a gap after the meter */

static void meter(int x, int base, int w, int value, int maxv)
{
    int fill = (maxv > 0) ? (w * value) / maxv : 0;
    if (value > 0 && fill < 2)
        fill = 2;
    rect(x, base - 8, x + w, base - 2, C_TRACK);
    if (fill > 0)
        rect(x, base - 8, x + fill, base - 2, C_ACCENT);
}

/* Meter and right-aligned value of one row; the caller draws the label. */
static void draw_value(int x, int base, int w, int label_w, int value,
                       int maxv, const char *text)
{
    meter(x + label_w, base, w - label_w - VALUE_W, value, maxv);
    draw_text_right(&font_body, x + w, base, value ? T_ACCENT : T_DIM, text);
}

static void draw_row(int x, int base, int w, int label_w, const Row *r,
                     const PadView *p)
{
    char num[8];
    int pr = p->pressure[r->btn];

    /* An unavailable stick click should not look like a measured zero. */
    if (!p->has_sticks && (r->btn == P_L3 || r->btn == P_R3)) {
        draw_text(&font_body, x, base, T_DIM, r->name);
        draw_text_right(&font_body, x + w, base, T_DIM, "--");
        return;
    }

    if (r->icon >= 0)
        /* Arrow icons are neutral grey and take the accent tint when held;
         * the action symbols keep their own PlayStation colours. */
        draw_icon(r->icon, x, base,
                  (pr && r->icon >= ICON_UP) ? T_ACCENT_ICON : NEUTRAL);
    else
        draw_text(&font_body, x, base, pr ? T_ACCENT : T_WHITE, r->name);

    snprintf(num, sizeof(num), "%d", pr);
    draw_value(x, base, w, label_w, pr, 255, num);
}

static void draw_port(int port, int cx0, const PadView *p)
{
    char line[64];
    const char *slot = (port == 0) ? "1A" : "2A";
    int pad_x = cx0 + (COL_W - PAD_W) / 2;
    int left = cx0 + 4;
    int mid = cx0 + COL_W / 2;
    int xl = left;
    int xr = xl + HAND_W + GROUP_GAP;
    int xm = xr + HAND_W + GROUP_GAP;
    int x, i;

    rect(cx0 - 4, PANEL_TOP, cx0 + COL_W + 4, PANEL_BOTTOM, C_PANEL);

    snprintf(line, sizeof(line), "PORT %s", slot);
    x = draw_text(&font_body, left, PORT_BASE,
                  p->connected ? T_ACCENT : T_WARN, line);
    draw_text(&font_body, x + 10, PORT_BASE,
              p->connected ? T_WHITE : T_DIM,
              p->connected ? ctrltest_pad_kind_name(p->kind) : "No controller");
    if (p->connected && p->kind != PADKIND_DIGITAL)
        draw_text_right(&font_body, cx0 + COL_W - 4, PORT_BASE,
                        p->has_sticks ? T_ACCENT : T_DIM,
                        p->has_sticks ? "ANALOG ON" : "ANALOG OFF");

    draw_pad(pad_x, PAD_Y, p);

    if (!p->connected) {
        snprintf(line, sizeof(line), "Connect a controller to port %s", slot);
        draw_text_centre(&font_body, mid, ROW_BASE + 3 * ROW_PITCH - 6, T_DIM,
                         line);
        return;
    }

    /* Stick positions sit under each stick, between the grips. */
    if (p->has_sticks) {
        int sy = PAD_Y + PAD_HOUSING_BOTTOM + 18;
        snprintf(line, sizeof(line), "%d,%d", p->lx, p->ly);
        draw_text_centre(&font_body, pad_x + PAD_STICK_CX, sy,
                         T_WHITE, line);
        snprintf(line, sizeof(line), "%d,%d", p->rx, p->ry);
        draw_text_centre(&font_body, pad_x + PAD_W - PAD_STICK_CX, sy,
                         T_WHITE, line);
    }

    for (i = 0; i < ROW_COUNT; i++) {
        int base = ROW_BASE + i * ROW_PITCH;
        draw_row(xl, base, HAND_W, HAND_LABEL, &ROWS_LEFT[i], p);
        draw_row(xr, base, HAND_W, HAND_LABEL, &ROWS_RIGHT[i], p);
        if (i < 4)
            draw_row(xm, base, MID_W, MID_LABEL, &ROWS_MID[i], p);
    }

    if (p->has_rumble) {
        int base = ROW_BASE + 4 * ROW_PITCH;
        draw_text(&font_body, xm, base, T_DIM, "Strong");
        snprintf(line, sizeof(line), "%d", p->strong);
        draw_value(xm, base, MID_W, MID_LABEL, p->strong, STRONG_MOTOR_MAX,
                   line);

        base += ROW_PITCH;
        draw_text(&font_body, xm, base, T_DIM, "Weak");
        draw_value(xm, base, MID_W, MID_LABEL, p->weak, 1,
                   p->weak ? "On" : "Off");
    }
}

void ctrltest_ui_init(void)
{
    gs = gsKit_init_global();

    /* 480i / 60 Hz on every console region; see the note at the top. */
    gs->Mode = GS_MODE_NTSC;
    gs->Interlace = GS_INTERLACED;
    gs->Field = GS_FIELD;
    gs->Width = SCREEN_W;
    gs->Height = SCREEN_H;
    gs->PSM = GS_PSM_CT32;
    gs->PSMZ = GS_PSMZ_16;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->PrimAlphaEnable = GS_SETTING_ON;
    gs->PrimAAEnable = GS_SETTING_OFF;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gs);

    load_texture(&tex_pad, pad_tex_data, PAD_TEX_W, PAD_TEX_H);
    load_texture(&tex_font, font_tex_data, FONT_TEX_W, FONT_TEX_H);

    gsKit_mode_switch(gs, GS_ONESHOT);
}

void ctrltest_ui_frame(const PadView *p0, const PadView *p1)
{
    char hint[96];
    int exiting = ctrltest_exit_progress();
    int x;

    /* Source-over blending for every primitive this frame. */
    gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);
    gsKit_clear(gs, C_BG);

    /* Header */
    rect(0, 0, SCREEN_W, HEADER_RULE, C_BAND);
    rect(0, HEADER_RULE, SCREEN_W, HEADER_RULE + 2, C_ACCENT);
    x = draw_text(&font_title, SAFE_L, HEADER_BASE, T_WHITE, "Controller Tester");
    draw_text(&font_body, x + 10, HEADER_BASE, T_ACCENT, "v" CTRLTEST_VERSION);
    draw_text_right(&font_body, SAFE_R, HEADER_BASE, T_DIM, "ashorizonends.com");

    draw_port(0, COL0_X, p0);
    draw_port(1, COL1_X, p1);

    /* Footer. The rule doubles as the SELECT+START exit progress bar. */
    rect(0, FOOTER_RULE, SCREEN_W, SCREEN_H, C_BAND);
    rect(0, FOOTER_RULE, SCREEN_W, FOOTER_RULE + 2, C_ACCENT);
    if (exiting > 0)
        rect(0, FOOTER_RULE - 2, (SCREEN_W * exiting) / 100, FOOTER_RULE + 4,
             C_WARN);

    snprintf(hint, sizeof(hint),
             "Rumble: hold %c + left stick down (strong) or D-pad down (weak)",
             ICON_ESC(ICON_TRIANGLE));
    draw_text(&font_body, SAFE_L, HINT1_BASE, T_WHITE, hint);

    if (exiting > 0)
        draw_text(&font_body, SAFE_L, HINT2_BASE, T_WARN,
                  "Keep holding to exit...");
    else
        draw_text(&font_body, SAFE_L, HINT2_BASE, T_WHITE,
                  "Exit: hold SELECT + START for 1 second");
    draw_text_right(&font_body, SAFE_R, HINT2_BASE, T_DIM,
                    "Credits: jbit + ShendoXT");

    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
}

void ctrltest_ui_shutdown(void)
{
}
