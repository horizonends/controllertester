#include "pad.h"

#include <kernel.h>
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>
#include <libpad.h>

static char padBuf[PADTEST_PORTS][256] __attribute__((aligned(64)));
static PadView views[PADTEST_PORTS];
static char act[PADTEST_PORTS][6];
static int opened[PADTEST_PORTS];
static int configured[PADTEST_PORTS];
static int exit_hold_frames;
static int strong_reduce_cooldown[PADTEST_PORTS];
static int dpad_latch_up[PADTEST_PORTS];
static int dpad_latch_down[PADTEST_PORTS];

static void load_modules(void)
{
    int ret;

    ret = SifLoadModule("rom0:SIO2MAN", 0, NULL);
    if (ret < 0) {
        printf("SIO2MAN load failed: %d\n", ret);
        SleepThread();
    }

    ret = SifLoadModule("rom0:PADMAN", 0, NULL);
    if (ret < 0) {
        printf("PADMAN load failed: %d\n", ret);
        SleepThread();
    }
}

static int wait_ready(int port, int slot)
{
    int state;
    int tries = 0;

    state = padGetState(port, slot);
    while ((state != PAD_STATE_STABLE) && (state != PAD_STATE_FINDCTP1)) {
        state = padGetState(port, slot);
        if (++tries > 600000)
            return 0;
    }
    return 1;
}

static void reset_view(PadView *v)
{
    memset(v, 0, sizeof(*v));
    v->lx = v->ly = v->rx = v->ry = 127;
    v->kind = PADKIND_NONE;
}

static PadKind classify_pad(int port, int slot, int press_ok)
{
    int modes;
    int i;
    int cur;
    int has_ds = 0;

    modes = padInfoMode(port, slot, PAD_MODETABLE, -1);
    cur = padInfoMode(port, slot, PAD_MODECURID, 0);

    if (modes <= 0) {
        if (cur == PAD_TYPE_DIGITAL || cur == 0)
            return PADKIND_DIGITAL;
        return PADKIND_DIGITAL;
    }

    for (i = 0; i < modes; i++) {
        if (padInfoMode(port, slot, PAD_MODETABLE, i) == PAD_TYPE_DUALSHOCK)
            has_ds = 1;
    }

    if (!has_ds && cur == PAD_TYPE_DIGITAL)
        return PADKIND_DIGITAL;

    if (press_ok)
        return PADKIND_DUALSHOCK2;

    /* Dual Analog reported as analog without dualshock actuators sometimes */
    if (padInfoMode(port, slot, PAD_MODECUREXID, 0) == 0 && has_ds == 0)
        return PADKIND_DUALANALOG;

    if (has_ds || cur == PAD_TYPE_DUALSHOCK)
        return PADKIND_DUALSHOCK;

    if (cur == PAD_TYPE_ANALOG || cur == 5)
        return PADKIND_DUALANALOG;

    return PADKIND_DIGITAL;
}

static int configure_pad(int port)
{
    int slot = 0;
    int modes;
    int i;
    int actuators;
    int press;
    char align[6];

    if (!wait_ready(port, slot))
        return 0;

    modes = padInfoMode(port, slot, PAD_MODETABLE, -1);

    /* Prefer DualShock lock when available */
    for (i = 0; i < modes; i++) {
        if (padInfoMode(port, slot, PAD_MODETABLE, i) == PAD_TYPE_DUALSHOCK) {
            padSetMainMode(port, slot, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
            wait_ready(port, slot);
            break;
        }
    }

    press = 0;
    if (padInfoPressMode(port, slot)) {
        padEnterPressMode(port, slot);
        wait_ready(port, slot);
        press = 1;
    }

    memset(align, 0xff, sizeof(align));
    actuators = padInfoAct(port, slot, -1, 0);
    if (actuators > 0) {
        align[0] = 0; /* weak */
        align[1] = 1; /* strong */
        padSetActAlign(port, slot, align);
        wait_ready(port, slot);
    }

    views[port].kind = classify_pad(port, slot, press);
    views[port].has_pressure = press && (views[port].kind == PADKIND_DUALSHOCK2);
    views[port].has_rumble = actuators > 0;
    views[port].has_sticks =
        (views[port].kind == PADKIND_DUALANALOG) ||
        (views[port].kind == PADKIND_DUALSHOCK) ||
        (views[port].kind == PADKIND_DUALSHOCK2);

    /* jbit-style Size/Terminal display values */
    switch (views[port].kind) {
    case PADKIND_DIGITAL:
        views[port].size_id = 0x4;
        views[port].terminal_id = 0x1;
        break;
    case PADKIND_DUALANALOG:
        views[port].size_id = 0x8;
        views[port].terminal_id = 0x5;
        break;
    case PADKIND_DUALSHOCK:
        views[port].size_id = 0x8;
        views[port].terminal_id = 0x7;
        break;
    case PADKIND_DUALSHOCK2:
        views[port].size_id = 0x9;
        views[port].terminal_id = 0x7;
        break;
    default:
        views[port].size_id = 0;
        views[port].terminal_id = 0;
        break;
    }

    views[port].strong = 0;
    views[port].weak = 0;
    memset(act[port], 0, sizeof(act[port]));
    configured[port] = 1;
    return 1;
}

static u8 dig_or_press(int digital_down, u8 press_val, int use_pressure)
{
    if (use_pressure)
        return press_val;
    return digital_down ? 255 : 0;
}

static void apply_rumble(int port, const struct padButtonStatus *b)
{
    u16 btns = 0xffff ^ b->btns;
    int triangle = (btns & PAD_TRIANGLE) != 0;
    int ly = b->ljoy_v;
    int dup = (btns & PAD_UP) != 0;
    int ddown = (btns & PAD_DOWN) != 0;

    if (!views[port].has_rumble) {
        views[port].strong = 0;
        views[port].weak = 0;
        return;
    }

    if (triangle) {
        /* Stick: 0 up .. 255 down. Center ~127 */
        if (ly > 140) {
            int t = ly - 140;
            if (t > 115)
                t = 115;
            views[port].strong = (t * STRONG_MOTOR_MAX) / 115;
        } else if (ly < 110) {
            if (strong_reduce_cooldown[port] <= 0) {
                int t = 110 - ly;
                int step = 1 + (t * 3) / 110;
                views[port].strong -= step;
                if (views[port].strong < 0)
                    views[port].strong = 0;
                strong_reduce_cooldown[port] = 2;
            }
        }

        if (ddown && !dpad_latch_down[port])
            views[port].weak = 1;
        if (dup && !dpad_latch_up[port])
            views[port].weak = 0;
    }

    if (strong_reduce_cooldown[port] > 0)
        strong_reduce_cooldown[port]--;

    dpad_latch_up[port] = dup;
    dpad_latch_down[port] = ddown;

    /* act[0]=weak 0/1, act[1]=strong 0-255; map 0-95 -> ~0-255 */
    act[port][0] = views[port].weak ? 1 : 0;
    act[port][1] = (char)((views[port].strong * 255) / STRONG_MOTOR_MAX);
    padSetActDirect(port, 0, act[port]);
}

static void read_port(int port)
{
    int state;
    struct padButtonStatus buttons;
    int ret;
    int use_p;
    u16 raw;

    state = padGetState(port, 0);
    if (state == PAD_STATE_DISCONN || state == PAD_STATE_ERROR) {
        if (views[port].connected || configured[port]) {
            reset_view(&views[port]);
            configured[port] = 0;
            dpad_latch_up[port] = dpad_latch_down[port] = 0;
        }
        return;
    }

    if ((state != PAD_STATE_STABLE) && (state != PAD_STATE_FINDCTP1))
        return;

    if (!configured[port]) {
        if (!configure_pad(port))
            return;
    }

    ret = padRead(port, 0, &buttons);
    if (ret == 0)
        return;

    views[port].connected = 1;
    raw = 0xffff ^ buttons.btns;
    views[port].btns = raw;
    use_p = views[port].has_pressure;

    if (views[port].has_sticks) {
        views[port].lx = buttons.ljoy_h;
        views[port].ly = buttons.ljoy_v;
        views[port].rx = buttons.rjoy_h;
        views[port].ry = buttons.rjoy_v;
    } else {
        views[port].lx = views[port].ly = views[port].rx = views[port].ry = 127;
    }

    views[port].pressure[P_SELECT] = dig_or_press(raw & PAD_SELECT, 0, 0);
    views[port].pressure[P_L3] = dig_or_press(raw & PAD_L3, 0, 0);
    views[port].pressure[P_R3] = dig_or_press(raw & PAD_R3, 0, 0);
    views[port].pressure[P_START] = dig_or_press(raw & PAD_START, 0, 0);
    views[port].pressure[P_UP] = dig_or_press(raw & PAD_UP, buttons.up_p, use_p);
    views[port].pressure[P_RIGHT] = dig_or_press(raw & PAD_RIGHT, buttons.right_p, use_p);
    views[port].pressure[P_DOWN] = dig_or_press(raw & PAD_DOWN, buttons.down_p, use_p);
    views[port].pressure[P_LEFT] = dig_or_press(raw & PAD_LEFT, buttons.left_p, use_p);
    views[port].pressure[P_L2] = dig_or_press(raw & PAD_L2, buttons.l2_p, use_p);
    views[port].pressure[P_R2] = dig_or_press(raw & PAD_R2, buttons.r2_p, use_p);
    views[port].pressure[P_L1] = dig_or_press(raw & PAD_L1, buttons.l1_p, use_p);
    views[port].pressure[P_R1] = dig_or_press(raw & PAD_R1, buttons.r1_p, use_p);
    views[port].pressure[P_TRIANGLE] = dig_or_press(raw & PAD_TRIANGLE, buttons.triangle_p, use_p);
    views[port].pressure[P_CIRCLE] = dig_or_press(raw & PAD_CIRCLE, buttons.circle_p, use_p);
    views[port].pressure[P_CROSS] = dig_or_press(raw & PAD_CROSS, buttons.cross_p, use_p);
    views[port].pressure[P_SQUARE] = dig_or_press(raw & PAD_SQUARE, buttons.square_p, use_p);

    apply_rumble(port, &buttons);

    /* Exit: SELECT+START held ~1.5s @ 60Hz */
    if (port == 0) {
        if ((raw & PAD_SELECT) && (raw & PAD_START)) {
            if (++exit_hold_frames > 90)
                ; /* flagged via padtest_want_exit */
        } else {
            exit_hold_frames = 0;
        }
    }
}

void padtest_pad_init(void)
{
    int p;

    sceSifInitRpc(0);
    load_modules();
    padInit(0);

    for (p = 0; p < PADTEST_PORTS; p++) {
        reset_view(&views[p]);
        opened[p] = 0;
        configured[p] = 0;
        if (padPortOpen(p, 0, padBuf[p]) != 0)
            opened[p] = 1;
    }
    exit_hold_frames = 0;
}

void padtest_pad_update(void)
{
    int p;
    for (p = 0; p < PADTEST_PORTS; p++) {
        if (!opened[p])
            continue;
        read_port(p);
    }
}

const PadView *padtest_pad_get(int port)
{
    if (port < 0 || port >= PADTEST_PORTS)
        return &views[0];
    return &views[port];
}

const char *padtest_pad_kind_name(PadKind kind)
{
    switch (kind) {
    case PADKIND_DIGITAL:
        return "Digital";
    case PADKIND_DUALANALOG:
        return "Dual Analog";
    case PADKIND_DUALSHOCK:
        return "DualShock";
    case PADKIND_DUALSHOCK2:
        return "DualShock 2";
    default:
        return "Not connected";
    }
}

int padtest_want_exit(void)
{
    return exit_hold_frames > 90;
}
