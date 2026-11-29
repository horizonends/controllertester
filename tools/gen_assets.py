#!/usr/bin/env python3
"""
Generate the Controller Tester artwork: DualShock 2 pad texture, lit-button
overlay sprites, UI font atlas, and the C tables that describe them.

    python3 tools/gen_assets.py            (run from the repo root)

Needs Python 3 with numpy + Pillow, and the DejaVu fonts. Outputs go to
ps2/src/assets/ and are committed, so a normal `make` does not need Python.

Why artwork instead of drawing the pad from rectangles at runtime:
the pad is built here from signed-distance shapes measured off a front-view
photo of a real DualShock 2 (SCPH-10010), supersampled, and anti-aliased.
Soft, anti-aliased edges are also what an interlaced (480i) display wants:
a hard 1-pixel edge exists in only one field and flickers at 30 Hz.

Pixel aspect: the PS2's 640-wide NTSC modes use a 13.5 MHz pixel clock, the
same as Rec.601, so pixels are about 10:11 (narrower than tall) on a 4:3 TV.
Widescreen on a PS2 is anamorphic: the signal and the 640x448 framebuffer
are identical and the television stretches the picture to 16:9, which makes
each pixel 4/3 wider again (about 40:33, wider than tall).
All shapes and glyphs are therefore pre-scaled horizontally by PAR so they
come out with the right proportions on the television.

ASPECT below selects the target display. The screen layout in ps2/src/ui.c
is designed for 16:9; changing ASPECT alone does not re-flow it.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "ps2", "src", "assets")
PREVIEW = os.path.join(ROOT, "tools", "preview")

ASPECT = "16:9"     # display the artwork is drawn for: "16:9" or "4:3"
# horizontal pre-scale of everything drawn (see module docstring)
PAR = 1.09 * (0.75 if ASPECT == "16:9" else 1.0)
SS = 4              # supersampling factor per axis

# ---- pad placement: design units are pixels of the reference photo --------
PAD_W = 262                                   # pad width in screen pixels
DX0, DX1, DY0, DY1 = 60.0, 964.0, 60.0, 668.0  # design bounding box
SX = PAD_W / (DX1 - DX0)
SY = SX / PAR
PAD_H = int(math.ceil((DY1 - DY0) * SY))
CX = 512.0                                     # mirror axis

# P_* order from pad.h
BTN = ["SELECT", "L3", "R3", "START", "UP", "RIGHT", "DOWN", "LEFT",
       "L2", "R2", "L1", "R1", "TRIANGLE", "CIRCLE", "CROSS", "SQUARE"]

# ---- palette --------------------------------------------------------------
UI_BG = (16, 20, 26)
BODY_T, BODY_B, BODY_RIM = (58, 62, 72), (32, 35, 42), (164, 176, 194)
PLATE_T, PLATE_B = (64, 68, 79), (39, 42, 50)
SHO_T, SHO_B, SHO_RIM = (66, 70, 80), (38, 41, 48), (150, 160, 176)
SHO2_T, SHO2_B = (50, 53, 61), (30, 32, 38)
KEY_T, KEY_B, KEY_RIM = (104, 109, 119), (66, 70, 78), (188, 196, 208)
CAP_T, CAP_B, CAP_RIM = (40, 43, 50), (14, 15, 19), (132, 142, 158)
RUB_T, RUB_B, RUB_RIM = (84, 88, 97), (48, 51, 58), (160, 168, 180)
WELL = (9, 10, 13)
TEAL_T, TEAL_B, TEAL_RIM = (128, 250, 232), (34, 176, 158), (232, 255, 251)
TEAL_GLOW = (60, 214, 195)
SYM = {
    "TRIANGLE": (72, 220, 172),
    "CIRCLE": (245, 92, 92),
    "CROSS": (124, 166, 240),
    "SQUARE": (240, 150, 208),
}


# ---- signed-distance helpers ---------------------------------------------
def sstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def sd_circle(X, Y, cx, cy, r):
    return np.hypot(X - cx, Y - cy) - r


def sd_rbox(X, Y, cx, cy, hx, hy, r):
    qx = np.abs(X - cx) - hx + r
    qy = np.abs(Y - cy) - hy + r
    return (np.hypot(np.maximum(qx, 0), np.maximum(qy, 0))
            + np.minimum(np.maximum(qx, qy), 0) - r)


def sd_seg(X, Y, ax, ay, bx, by):
    px, py, ex, ey = X - ax, Y - ay, bx - ax, by - ay
    t = np.clip((px * ex + py * ey) / (ex * ex + ey * ey), 0, 1)
    return np.hypot(px - ex * t, py - ey * t)


def sd_ucapsule(X, Y, ax, ay, ra, bx, by, rb):
    """Capsule whose radius tapers from ra at A to rb at B."""
    ex, ey = bx - ax, by - ay
    h = math.hypot(ex, ey)
    ux, uy = ex / h, ey / h
    px, py = X - ax, Y - ay
    q_y = px * ux + py * uy
    q_x = np.abs(px * uy - py * ux)
    b = (ra - rb) / h
    a = math.sqrt(1.0 - b * b)
    k = q_x * -b + q_y * a
    d_a = np.hypot(q_x, q_y) - ra
    d_b = np.hypot(q_x, q_y - h) - rb
    d_m = q_x * a + q_y * b - ra
    return np.where(k < 0, d_a, np.where(k > a * h, d_b, d_m))


def sd_poly(X, Y, pts):
    n = len(pts)
    d = np.full(X.shape, 1e18)
    s = np.ones(X.shape)
    for i in range(n):
        vix, viy = pts[i]
        vjx, vjy = pts[i - 1]
        ex, ey = vjx - vix, vjy - viy
        wx, wy = X - vix, Y - viy
        t = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1)
        bx, by = wx - ex * t, wy - ey * t
        d = np.minimum(d, bx * bx + by * by)
        c1, c2, c3 = Y >= viy, Y < vjy, ex * wy > ey * wx
        s = np.where((c1 & c2 & c3) | (~c1 & ~c2 & ~c3), -s, s)
    return s * np.sqrt(d)


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


# ---- canvas ---------------------------------------------------------------
class Canvas:
    """Supersampled premultiplied-RGBA canvas over a window of design space."""

    def __init__(self, px, py, w, h, x0=DX0, y0=DY0, sx=SX, sy=SY):
        self.px, self.py, self.w, self.h = px, py, w, h
        xs = (np.arange(w * SS) + 0.5) / SS + px
        ys = (np.arange(h * SS) + 0.5) / SS + py
        self.X = np.repeat((x0 + xs / sx)[None, :], h * SS, 0)
        self.Y = np.repeat((y0 + ys / sy)[:, None], w * SS, 1)
        self.ux, self.uy = 1.0 / (sx * SS), 1.0 / (sy * SS)
        self.p = np.zeros((h * SS, w * SS, 3))
        self.a = np.zeros((h * SS, w * SS))

    @staticmethod
    def around(x0, y0, x1, y1):
        px = int(math.floor((x0 - DX0) * SX))
        py = int(math.floor((y0 - DY0) * SY))
        qx = int(math.ceil((x1 - DX0) * SX))
        qy = int(math.ceil((y1 - DY0) * SY))
        return Canvas(px, py, qx - px, qy - py)

    def cov(self, d):
        return np.clip(0.5 - d / max(self.ux, self.uy), 0.0, 1.0)

    def paint(self, col, a):
        col = np.asarray(col, float)
        if col.ndim == 1:
            col = col[None, None, :]
        a3 = a[..., None]
        self.p = col * a3 + self.p * (1 - a3)
        self.a = a + self.a * (1 - a)

    def normal(self, d):
        gy, gx = np.gradient(d)
        gx, gy = gx / self.ux, gy / self.uy
        ln = np.sqrt(gx * gx + gy * gy) + 1e-9
        return gx / ln, gy / ln

    def image(self):
        h, w = self.h, self.w
        p = self.p.reshape(h, SS, w, SS, 3).mean(axis=(1, 3))
        a = self.a.reshape(h, SS, w, SS).mean(axis=(1, 3))
        rgb = p / np.maximum(a[..., None], 1e-6)
        rgb = np.where(a[..., None] > 1e-4, rgb, 0)
        out = np.dstack([np.clip(rgb, 0, 255), np.clip(a, 0, 1) * 255])
        return Image.fromarray(out.round().astype(np.uint8), "RGBA")


def plastic(c, d, top, bot, rim, y0, y1, rim_w=6.0, rim_gain=1.0,
            bevel=0.28, alpha=1.0, invert=False, lo=0.30):
    """Moulded-plastic look: vertical gradient, edge light from top-left."""
    t = np.clip((c.Y - y0) / (y1 - y0), 0, 1)[..., None]
    base = np.asarray(top, float) * (1 - t) + np.asarray(bot, float) * t
    nx, ny = c.normal(d)
    if invert:
        nx, ny = -nx, -ny
    e = -d
    edge = 1.0 - sstep(0.0, rim_w, e)
    light = np.clip(0.62 - 0.46 * ny - 0.12 * nx, lo, 1.0)
    k = (edge * light * rim_gain)[..., None]
    col = base + (np.asarray(rim, float) - base) * k
    shade = (1.0 - sstep(0.0, 24.0, e)) * np.clip(ny, 0, 1) * bevel
    col = col * (1.0 - shade[..., None])
    c.paint(col, c.cov(d) * alpha)


def contact(c, d, grow=3.0, strength=0.55):
    """Soft dark seam under a part so it separates from what is behind it."""
    c.paint((4, 5, 7), strength * (1.0 - sstep(0.0, grow, d)))


def glow(c, d, col, reach=13.0, strength=0.6, mask=None):
    a = strength * np.exp(-np.maximum(d, 0) / (reach / 3.0)) * (d > 0)
    if mask is not None:
        a = a * mask
    c.paint(col, a)


# ---- pad geometry (left side defined; right side is the mirror) -----------
def fold(X):
    return CX - np.abs(X - CX)


def side_x(c, side):
    return c.X if side < 0 else 2 * CX - c.X


def d_body(c):
    Xf, Y = fold(c.X), c.Y
    lobe = sd_circle(Xf, Y, 237, 265, 143)
    grip = sd_ucapsule(Xf, Y, 237, 265, 143, 160, 571, 91)
    bridge = sd_rbox(c.X, Y, CX, 306, 214, 134, 22)
    return smin(smin(lobe, grip, 30), bridge, 28)


def d_l2(c, s):
    return sd_rbox(side_x(c, s), c.Y, 258, 124, 71, 56, 28)


def d_l1(c, s):
    return sd_rbox(side_x(c, s), c.Y, 258, 154, 80, 56, 30)


STICK = (370.0, 376.0)
HOUSING_R, RECESS_R, CAPR, TRAVEL = 95.0, 80.0, 64.0, 17.0


def d_housing(c, s):
    return sd_circle(side_x(c, s), c.Y, STICK[0], STICK[1], HOUSING_R)


DPAD = (237.0, 265.0)
FACE = (2 * CX - 237.0, 265.0)
FACE_OFF = 72.0
FACE_R = 34.0
FACE_POS = {
    "TRIANGLE": (FACE[0], FACE[1] - FACE_OFF),
    "CIRCLE": (FACE[0] + FACE_OFF, FACE[1]),
    "CROSS": (FACE[0], FACE[1] + FACE_OFF),
    "SQUARE": (FACE[0] - FACE_OFF, FACE[1]),
}
DIRS = {"UP": (0, -1), "DOWN": (0, 1), "LEFT": (-1, 0), "RIGHT": (1, 0)}


def d_arm(c, name):
    """One D-pad key: a bar with its inner end pointed at the pivot."""
    dx, dy = DIRS[name]
    lx, ly = c.X - DPAD[0], c.Y - DPAD[1]
    u = lx * dx + ly * dy            # along the arm, outward
    v = lx * -dy + ly * dx           # across the arm
    pts = [(-22, 93), (22, 93), (22, 47), (0, 23), (-22, 47)]
    return sd_poly(v, u, pts) - 5.0


def d_symbol(c, name, cx, cy, w=3.6):
    X, Y = c.X, c.Y
    if name == "TRIANGLE":
        r, oy = 19.5, 4.0
        pts = [(cx + r * math.cos(a), cy + oy + r * math.sin(a))
               for a in (-math.pi / 2, math.pi / 6, 5 * math.pi / 6)]
        return np.abs(sd_poly(X, Y, pts)) - w
    if name == "CIRCLE":
        return np.abs(sd_circle(X, Y, cx, cy, 15.5)) - w
    if name == "CROSS":
        k = 13.5
        return np.minimum(sd_seg(X, Y, cx - k, cy - k, cx + k, cy + k),
                          sd_seg(X, Y, cx - k, cy + k, cx + k, cy - k)) - w
    return np.abs(sd_rbox(X, Y, cx, cy, 14.0, 14.0, 1.0)) - w


def d_select(c):
    return sd_rbox(c.X, c.Y, 426, 264, 22, 13, 5)


def d_start(c):
    return sd_poly(c.X, c.Y, [(578, 254), (578, 274), (602, 264)]) - 6.0


def d_analog(c):
    return sd_rbox(c.X, c.Y, CX, 344, 22, 13, 5)


def d_led(c):
    return sd_rbox(c.X, c.Y, CX, 381, 19, 6.5, 3)


# ---- drawing --------------------------------------------------------------
def draw_key(c, d, lit, y0, y1, occl=None):
    """D-pad arm / shoulder / SELECT / START in idle or lit (teal) state."""
    if lit:
        glow(c, d, TEAL_GLOW, mask=occl)
        a = 1.0 if occl is None else occl
        plastic(c, d, TEAL_T, TEAL_B, TEAL_RIM, y0, y1, rim_w=5, alpha=a,
                lo=0.6)
    else:
        contact(c, d)
        plastic(c, d, KEY_T, KEY_B, KEY_RIM, y0, y1, rim_w=5)


def draw_face(c, name, lit):
    cx, cy = FACE_POS[name]
    d = sd_circle(c.X, c.Y, cx, cy, FACE_R)
    col = np.asarray(SYM[name], float)
    if lit:
        glow(c, d, col, strength=0.7)
        plastic(c, d, np.minimum(col * 1.12, 255), col * 0.62,
                (255, 255, 255), cy - FACE_R, cy + FACE_R, rim_w=5,
                rim_gain=0.75, lo=0.55)
        sym = (255, 255, 255)
    else:
        contact(c, d, grow=3.5, strength=0.6)
        plastic(c, d, CAP_T, CAP_B, CAP_RIM, cy - FACE_R, cy + FACE_R,
                rim_w=5, rim_gain=0.95)
        # glossy cap: soft highlight across the upper half
        hl = sd_rbox(c.X, c.Y, cx, cy - 15, 19, 8, 8)
        c.paint((255, 255, 255), 0.10 * c.cov(hl) * c.cov(d + 4))
        sym = col
    c.paint(sym, c.cov(d_symbol(c, name, cx, cy)))


def draw_shoulder(c, name, lit):
    s = -1 if name[0] == "L" else 1
    body = c.cov(d_body(c))
    if name[1] == "2":
        d = d_l2(c, s)
        occl = (1 - c.cov(d_l1(c, s))) * (1 - body)
        top, bot = SHO2_T, SHO2_B
        y0, y1 = 68, 150
    else:
        d = d_l1(c, s)
        occl = 1 - body
        top, bot = SHO_T, SHO_B
        y0, y1 = 98, 190
    if lit:
        glow(c, d, TEAL_GLOW, mask=occl * (1 - c.cov(d_l2(c, s)))
             if name[1] == "1" else occl)
        plastic(c, d, TEAL_T, TEAL_B, TEAL_RIM, y0, y1, rim_w=6, alpha=occl,
                lo=0.6)
    else:
        contact(c, d)
        plastic(c, d, top, bot, SHO_RIM, y0, y1, rim_w=6, rim_gain=0.9)


def draw_cap(c, cx, cy, lit):
    """Analog stick cap (drawn at runtime, displaced by the stick value)."""
    d = sd_circle(c.X, c.Y, cx, cy, CAPR)
    sh = sd_circle(c.X, c.Y, cx + 2, cy + 7, CAPR)
    c.paint((0, 0, 0), 0.5 * (1.0 - sstep(-6.0, 9.0, sh)))
    dish = sd_circle(c.X, c.Y, cx, cy, 39)
    if lit:
        plastic(c, d, TEAL_T, TEAL_B, TEAL_RIM, cy - CAPR, cy + CAPR,
                rim_w=7, lo=0.6)
        plastic(c, dish, (30, 150, 134), (52, 200, 180), (190, 255, 245),
                cy - 39, cy + 39, rim_w=7, rim_gain=0.7, invert=True,
                bevel=0)
    else:
        plastic(c, d, RUB_T, RUB_B, RUB_RIM, cy - CAPR, cy + CAPR, rim_w=7,
                rim_gain=0.75)
        plastic(c, dish, (46, 49, 56), (62, 66, 74), (132, 140, 152),
                cy - 39, cy + 39, rim_w=8, rim_gain=0.6, invert=True,
                bevel=0)


def draw_led(c, on):
    d = d_led(c)
    if on:
        glow(c, d, (255, 60, 60), reach=16, strength=0.75)
        plastic(c, d, (255, 150, 140), (240, 50, 50), (255, 225, 220),
                374, 388, rim_w=3, lo=0.7, bevel=0)
    else:
        contact(c, d, grow=2.5, strength=0.5)
        plastic(c, d, (58, 24, 26), (40, 16, 18), (96, 52, 54), 374, 388,
                rim_w=3, rim_gain=0.6, bevel=0)


def draw_base(c):
    X, Y = c.X, c.Y
    # cable + strain relief, fading out at the top of the artwork
    d = np.minimum(sd_rbox(X, Y, CX, 124, 9, 70, 4),
                   sd_rbox(X, Y, CX, 170, 21, 14, 6))
    plastic(c, d, (46, 49, 57), (30, 32, 38), (120, 130, 146), 60, 190,
            rim_w=4, rim_gain=0.7, alpha=sstep(DY0 + 2, DY0 + 34, Y))
    for n in ("L2", "R2", "L1", "R1"):
        draw_shoulder(c, n, False)

    body = d_body(c)
    contact(c, body, grow=3.5, strength=0.6)
    plastic(c, body, BODY_T, BODY_B, BODY_RIM, 110, 665, rim_w=7, bevel=0.32)

    # circular face plates the D-pad and action buttons sit on
    for s in (-1, 1):
        plate = sd_circle(side_x(c, s), Y, DPAD[0], DPAD[1], 123)
        plastic(c, plate, PLATE_T, PLATE_B, (118, 128, 144), 142, 388,
                rim_w=4, rim_gain=0.5, bevel=0.18)
        c.paint((7, 8, 10), 0.75 * c.cov(np.abs(plate) - 1.3))

    # stick housings: raised ring around a dark well
    for s in (-1, 1):
        h = d_housing(c, s)
        contact(c, h, grow=4.0, strength=0.6)
        plastic(c, h, (62, 66, 76), (30, 32, 38), BODY_RIM,
                STICK[1] - HOUSING_R, STICK[1] + HOUSING_R, rim_w=6,
                rim_gain=0.95)
        well = sd_circle(side_x(c, s), Y, STICK[0], STICK[1], RECESS_R)
        plastic(c, well, WELL, (16, 17, 21), (86, 94, 108),
                STICK[1] - RECESS_R, STICK[1] + RECESS_R, rim_w=6,
                rim_gain=0.7, invert=True, bevel=0)

    # D-pad: cross-shaped well, four separate keys, direction marks
    well = np.minimum(sd_rbox(X, Y, DPAD[0], DPAD[1], 32, 103, 10),
                      sd_rbox(X, Y, DPAD[0], DPAD[1], 103, 32, 10))
    plastic(c, well, WELL, (15, 16, 20), (84, 92, 106), 160, 370, rim_w=5,
            rim_gain=0.6, invert=True, bevel=0)
    for n in DIRS:
        draw_key(c, d_arm(c, n), False, DPAD[1] - 95, DPAD[1] + 95)
    for dx, dy in DIRS.values():
        lx, ly = X - DPAD[0], Y - DPAD[1]
        u, v = lx * dx + ly * dy, lx * -dy + ly * dx
        tri = sd_poly(v, u, [(-8, 108), (8, 108), (0, 119)]) - 1.0
        c.paint((92, 99, 112), 0.9 * c.cov(tri))

    for n in FACE_POS:
        draw_face(c, n, False)

    draw_key(c, d_select(c), False, 250, 278)
    draw_key(c, d_start(c), False, 248, 280)
    a = d_analog(c)
    contact(c, a)
    plastic(c, a, (78, 82, 91), (50, 53, 60), (156, 164, 178), 330, 358,
            rim_w=5, rim_gain=0.85)
    draw_led(c, False)


def lit_sprite(name):
    if name in DIRS:
        dx, dy = DIRS[name]
        cx, cy = DPAD[0] + dx * 58, DPAD[1] + dy * 58
        c = Canvas.around(cx - 52, cy - 52, cx + 52, cy + 52)
        draw_key(c, d_arm(c, name), True, DPAD[1] - 95, DPAD[1] + 95)
    elif name in FACE_POS:
        cx, cy = FACE_POS[name]
        m = FACE_R + 16
        c = Canvas.around(cx - m, cy - m, cx + m, cy + m)
        draw_face(c, name, True)
    elif name in ("L1", "L2", "R1", "R2"):
        x0, x1 = (160, 356) if name[0] == "L" else (2 * CX - 356, 2 * CX - 160)
        c = Canvas.around(x0, DY0, x1, 226)
        draw_shoulder(c, name, True)
    elif name == "SELECT":
        c = Canvas.around(388, 236, 464, 292)
        draw_key(c, d_select(c), True, 250, 278)
    elif name == "START":
        c = Canvas.around(556, 232, 626, 296)
        draw_key(c, d_start(c), True, 248, 280)
    else:
        return None
    return c


# ---- font / icon atlas ----------------------------------------------------
FONT_DIR = "/usr/share/fonts/dejavu/"
FONTS = [  # name, file, pixel size
    ("font_body", "DejaVuSansCondensed-Bold.ttf", 15),
    ("font_title", "DejaVuSans-Bold.ttf", 19),
]
ICONS = ["TRIANGLE", "CIRCLE", "CROSS", "SQUARE", "UP", "DOWN", "LEFT",
         "RIGHT"]
ICON_H = 13
ICON_W = int(round(ICON_H * PAR))

# Glyphs are drawn FONT_SS times larger and reduced, so they can be scaled
# horizontally by FONT_X on the way down. On 4:3 they stay at their natural
# pixel proportions; on 16:9 they are narrowed to undo the TV's stretch.
FONT_SS = 4
FONT_X = PAR if ASPECT == "16:9" else 1.0


def big_font(path, size):
    """Font at about size * FONT_SS whose capitals reduce to whole pixels.

    A capital height that is a multiple of FONT_SS keeps the top and bottom
    edges of capitals and digits on pixel boundaries after the reduction.
    """
    best = None
    for big in range(size * FONT_SS - 2, size * FONT_SS + 3):
        f = ImageFont.truetype(path, big)
        x0, y0, x1, y1 = f.getbbox("H", anchor="ls")
        err = (abs((y1 - y0) % FONT_SS - FONT_SS / 2.0),
               -abs(big - size * FONT_SS))
        if best is None or err > best[0]:
            best = (err, f)
    return best[1]


def icon_image(name):
    # 40-unit-high local design space, centred on (0,0)
    sy = ICON_H / 40.0
    c = Canvas(0, 0, ICON_W, ICON_H, x0=-20.0 * ICON_W / ICON_H / PAR * 1.0,
               y0=-20.0, sx=sy * PAR, sy=sy)
    if name in SYM:
        c.paint(SYM[name], c.cov(d_symbol(c, name, 0.0, 0.0, w=2.9)))
    else:
        dx, dy = DIRS[name]
        u = c.X * dx + c.Y * dy
        v = c.X * -dy + c.Y * dx
        head = sd_poly(v, u, [(-13, 0), (13, 0), (0, 15)]) - 1.5
        stem = sd_rbox(v, u, 0, -7, 4.2, 8.5, 1.0)
        c.paint((222, 228, 236), c.cov(np.minimum(head, stem)))
    return c.image()


class Packer:
    """Shelf packer over a list of free rectangles (x, y, w, h)."""

    def __init__(self, regions):
        self.regions = [list(r) + [0, 0, 0] for r in regions]

    def place(self, w, h):
        w, h = w + 1, h + 1                      # 1 px gutter
        for r in self.regions:
            x, y, rw, rh, cx, cy, row = r
            if cx + w > rw:
                cx, cy, row = 0, cy + row, 0
            if cx + w <= rw and cy + h <= rh:
                r[4], r[5], r[6] = cx + w, cy, max(row, h)
                return x + cx, y + cy
        raise SystemExit("atlas full")


def to_ps2(img):
    """RGBA bytes with alpha rescaled to the GS convention (0x80 = opaque)."""
    a = np.asarray(img, np.uint8).copy()
    alpha = (a[..., 3].astype(np.uint16) * 128 + 127) // 255
    a[..., 3] = alpha.astype(np.uint8)
    a[alpha == 0] = 0
    return a.tobytes()


def main():
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(PREVIEW, exist_ok=True)

    # ---------------- pad atlas ----------------
    base = Canvas(0, 0, PAD_W, PAD_H)
    draw_base(base)
    base_img = base.image()

    sprites = {}                       # name -> (image, dx, dy)
    for n in BTN:
        c = lit_sprite(n)
        if c is not None:
            sprites["LIT_" + n] = (c.image(), c.px, c.py)
    m = CAPR + 12
    for nm, lit in (("CAP", False), ("CAP_LIT", True)):
        c = Canvas.around(STICK[0] - m, STICK[1] - m, STICK[0] + m,
                          STICK[1] + m + 6)
        draw_cap(c, STICK[0], STICK[1], lit)
        sprites[nm] = (c.image(), c.px, c.py)
    c = Canvas.around(CX - 42, 358, CX + 42, 404)
    draw_led(c, True)
    sprites["LED_ON"] = (c.image(), c.px, c.py)

    AT_W, AT_H = 512, 256
    atlas = Image.new("RGBA", (AT_W, AT_H), (0, 0, 0, 0))
    atlas.paste(base_img, (0, 0))
    pk = Packer([(PAD_W + 1, 0, AT_W - PAD_W - 1, AT_H),
                 (0, PAD_H + 1, PAD_W, AT_H - PAD_H - 1)])
    table = {"BASE": (0, 0, PAD_W, PAD_H, 0, 0)}
    for n, (im, dx, dy) in sorted(sprites.items(),
                                  key=lambda kv: -kv[1][0].size[1]):
        x, y = pk.place(*im.size)
        atlas.paste(im, (x, y))
        table[n] = (x, y, im.size[0], im.size[1], dx, dy)

    # ---------------- font atlas ----------------
    FT_W, FT_H = 256, 256
    fatlas = Image.new("RGBA", (FT_W, FT_H), (0, 0, 0, 0))
    fpk = Packer([(0, 0, FT_W, FT_H)])
    fonts = []
    for fname, ffile, size in FONTS:
        font = big_font(FONT_DIR + ffile, size)
        asc, desc = [int(math.ceil(v / FONT_SS)) for v in font.getmetrics()]
        glyphs = []
        for code in range(32, 127):
            ch = chr(code)
            adv = int(round(font.getlength(ch) * FONT_X / FONT_SS))
            bx0, by0, bx1, by1 = font.getbbox(ch, anchor="ls")
            if bx1 <= bx0 or by1 <= by0:
                glyphs.append((0, 0, 0, 0, 0, 0, adv))
                continue
            # glyph cell in screen pixels, relative to the pen on the baseline
            x0 = int(math.floor(bx0 * FONT_X / FONT_SS))
            x1 = int(math.ceil(bx1 * FONT_X / FONT_SS))
            y0 = int(math.floor(by0 / FONT_SS))
            y1 = int(math.ceil(by1 / FONT_SS))
            w, h = x1 - x0, y1 - y0
            bw = int(round(w * FONT_SS / FONT_X))
            g = Image.new("L", (bw, h * FONT_SS), 0)
            ImageDraw.Draw(g).text((int(round(-x0 * FONT_SS / FONT_X)),
                                    -y0 * FONT_SS), ch, font=font, fill=255,
                                   anchor="ls")
            g = g.resize((w, h), Image.BOX)
            x, y = fpk.place(w, h)
            white = Image.new("RGBA", (w, h), (255, 255, 255, 0))
            white.putalpha(g)
            fatlas.paste(white, (x, y))
            glyphs.append((x, y, w, h, x0, y0, adv))
        fonts.append((fname, size, asc, desc, glyphs))
    icons = []
    for n in ICONS:
        im = icon_image(n)
        x, y = fpk.place(*im.size)
        fatlas.paste(im, (x, y))
        icons.append((n, x, y, im.size[0], im.size[1]))

    # ---------------- write outputs ----------------
    with open(os.path.join(OUT, "pad_tex.raw"), "wb") as f:
        f.write(to_ps2(atlas))
    with open(os.path.join(OUT, "font_tex.raw"), "wb") as f:
        f.write(to_ps2(fatlas))

    cap = table["CAP"]
    stick_lx = cap[4] + cap[2] / 2.0
    with open(os.path.join(OUT, "assets.h"), "w") as f:
        f.write("/* Generated by tools/gen_assets.py -- do not edit. */\n")
        f.write("#ifndef CTRLTEST_ASSETS_H\n#define CTRLTEST_ASSETS_H\n\n")
        f.write("#define PAD_TEX_W %d\n#define PAD_TEX_H %d\n" % (AT_W, AT_H))
        f.write("#define FONT_TEX_W %d\n#define FONT_TEX_H %d\n" % (FT_W, FT_H))
        f.write("#define PAD_W %d\n#define PAD_H %d\n" % (PAD_W, PAD_H))
        f.write("/* max stick-cap travel in pixels at full deflection */\n")
        f.write("#define STICK_TRAVEL_X %.2ff\n" % (TRAVEL * SX))
        f.write("#define STICK_TRAVEL_Y %.2ff\n" % (TRAVEL * SY))
        f.write("/* left stick centre and bottom of its housing, pad pixels */\n")
        f.write("#define PAD_STICK_CX %d\n" % int(round(stick_lx)))
        f.write("#define PAD_HOUSING_BOTTOM %d\n\n"
                % int(math.ceil((STICK[1] + HOUSING_R - DY0) * SY)))
        f.write("typedef struct { short u, v, w, h, dx, dy; } PadSprite;\n")
        f.write("typedef struct { unsigned short u, v; unsigned char w, h;"
                " signed char xo, yo; unsigned char adv; } Glyph;\n")
        f.write("typedef struct { int size, ascent, descent;"
                " Glyph g[95]; } Font;\n\n")
        f.write("enum { SPR_BASE, SPR_CAP, SPR_CAP_LIT, SPR_LED_ON,"
                " SPR_COUNT };\n")
        f.write("enum { %s, ICON_COUNT };\n\n"
                % ", ".join("ICON_" + n for n in ICONS))
        f.write("extern const PadSprite pad_sprites[SPR_COUNT];\n")
        f.write("/* lit overlay per button, indexed by P_* (w == 0: none) */\n")
        f.write("extern const PadSprite pad_lit[16];\n")
        f.write("extern const PadSprite ui_icons[ICON_COUNT];\n")
        for fname, *_ in fonts:
            f.write("extern const Font %s;\n" % fname)
        f.write("extern unsigned char pad_tex_data[];\n")
        f.write("extern unsigned char font_tex_data[];\n\n#endif\n")

    def spr(t):
        return "{ %d, %d, %d, %d, %d, %d }" % t

    with open(os.path.join(OUT, "assets.c"), "w") as f:
        f.write("/* Generated by tools/gen_assets.py -- do not edit. */\n")
        f.write('#include "assets.h"\n\n')
        f.write("const PadSprite pad_sprites[SPR_COUNT] = {\n")
        for n in ("BASE", "CAP", "CAP_LIT", "LED_ON"):
            f.write("    %s, /* %s */\n" % (spr(table[n]), n))
        f.write("};\n\nconst PadSprite pad_lit[16] = {\n")
        for n in BTN:
            t = table.get("LIT_" + n, (0, 0, 0, 0, 0, 0))
            f.write("    %s, /* %s */\n" % (spr(t), n))
        f.write("};\n\nconst PadSprite ui_icons[ICON_COUNT] = {\n")
        for n, x, y, w, h in icons:
            f.write("    { %d, %d, %d, %d, 0, 0 }, /* %s */\n" % (x, y, w, h, n))
        f.write("};\n")
        for fname, size, asc, desc, glyphs in fonts:
            f.write("\nconst Font %s = { %d, %d, %d, {\n"
                    % (fname, size, asc, desc))
            for i, g in enumerate(glyphs):
                f.write("    { %d, %d, %d, %d, %d, %d, %d }, /* %s */\n"
                        % (g + (repr(chr(32 + i)),)))
            f.write("} };\n")

    with open(os.path.join(OUT, "assets_data.S"), "w") as f:
        f.write("/* Generated by tools/gen_assets.py -- do not edit. */\n")
        for sym, fn in (("pad_tex_data", "pad_tex.raw"),
                        ("font_tex_data", "font_tex.raw")):
            f.write("\t.section .data\n\t.balign 64\n\t.globl %s\n" % sym)
            f.write('%s:\n\t.incbin "src/assets/%s"\n' % (sym, fn))

    # ---------------- previews (not used by the build) ----------------
    atlas.save(os.path.join(PREVIEW, "pad_atlas.png"))
    fatlas.save(os.path.join(PREVIEW, "font_atlas.png"))

    def compose(lit):
        im = Image.new("RGBA", (PAD_W + 24, PAD_H + 24), UI_BG + (255,))
        im.alpha_composite(base_img, (12, 12))
        for n in BTN:
            if lit and ("LIT_" + n) in sprites:
                s, dx, dy = sprites["LIT_" + n]
                im.alpha_composite(s, (12 + dx, 12 + dy))
        if lit:
            s, dx, dy = sprites["LED_ON"]
            im.alpha_composite(s, (12 + dx, 12 + dy))
        s, dx, dy = sprites["CAP_LIT" if lit else "CAP"]
        im.alpha_composite(s, (12 + dx, 12 + dy))
        im.alpha_composite(s, (12 + PAD_W - dx - s.size[0], 12 + dy))
        k = 4
        return im.resize((im.size[0] * k, int(round(im.size[1] * k * PAR))),
                         Image.LANCZOS)

    compose(False).save(os.path.join(PREVIEW, "pad_idle.png"))
    compose(True).save(os.path.join(PREVIEW, "pad_lit.png"))
    one = Image.new("RGBA", (PAD_W + 24, PAD_H + 24), UI_BG + (255,))
    one.alpha_composite(base_img, (12, 12))
    one.save(os.path.join(PREVIEW, "pad_1x.png"))
    print("%s  pad %dx%d  stick centre x %.1f  sprites %d"
          % (ASPECT, PAD_W, PAD_H, stick_lx, len(table)))
    body = fonts[0][4]
    print("body text widths: " + "  ".join(
        "%s=%d" % (t, sum(body[ord(ch) - 32][6] for ch in t))
        for t in ("SELECT", "START", "Strong", "L2", "255", "255,255")))


if __name__ == "__main__":
    main()
