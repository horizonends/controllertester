#include "pad.h"

#include <kernel.h>
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>
#include <libpad.h>

static char padBuf[CTRLTEST_PORTS][256] __attribute__((aligned(64)));
static PadView views[CTRLTEST_PORTS];
static char act[CTRLTEST_PORTS][6];
static int opened[CTRLTEST_PORTS];
static int configured[CTRLTEST_PORTS];
static int exit_hold_frames;
static int dpad_latch_down[CTRLTEST_PORTS];
static int stick_down_latch[CTRLTEST_PORTS];
static int strong_stick_armed[CTRLTEST_PORTS];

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

    /* Start in analog mode but leave the controller's ANALOG button usable. */
    for (i = 0; i < modes; i++) {
        if (padInfoMode(port, slot, PAD_MODETABLE, i) == PAD_TYPE_DUALSHOCK) {
            padSetMainMode(port, slot, PAD_MMODE_DUALSHOCK, PAD_MMODE_UNLOCK);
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
    views[port].has_rumble = actuators > 0;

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
    int ly = views[port].ly;
    int ddown = (btns & PAD_DOWN) != 0;
    int stick_down = (ly > 140);

    if (!views[port].has_rumble) {
        views[port].strong = 0;
        views[port].weak = 0;
        strong_stick_armed[port] = 0;
        return;
    }

    if (triangle) {
        /*
         * Same controls turn motors off:
         * - Left stick down: set strong (0–95) while held; push down again
         *   after releasing to center to turn strong off.
         * - D-pad down: toggle weak on/off.
         */
        if (stick_down && !stick_down_latch[port]) {
            if (views[port].strong > 0) {
                views[port].strong = 0;
                strong_stick_armed[port] = 0;
            } else {
                strong_stick_armed[port] = 1;
            }
        }

        if (stick_down && strong_stick_armed[port]) {
            int t = ly - 140;
            if (t > 115)
                t = 115;
            views[port].strong = (t * STRONG_MOTOR_MAX) / 115;
        }

        if (!stick_down)
            strong_stick_armed[port] = 0;

        if (ddown && !dpad_latch_down[port])
            views[port].weak = !views[port].weak;
    } else {
        strong_stick_armed[port] = 0;
    }

    stick_down_latch[port] = stick_down;
    dpad_latch_down[port] = ddown;

    /* act[0]=weak 0/1, act[1]=strong 0-255; map 0-95 -> ~0-255 */
    act[port][0] = views[port].weak ? 1 : 0;
    act[port][1] = (char)((views[port].strong * 255) / STRONG_MOTOR_MAX);
    padSetActDirect(port, 0, act[port]);
}

static void read_port(int port)
{
    int state;
    struct padButtonStatus buttons = {0};
    int type, sticks, restore_pressure;
    int ret;
    int use_p;
    u16 raw;

    state = padGetState(port, 0);
    if (state == PAD_STATE_DISCONN || state == PAD_STATE_ERROR) {
        if (views[port].connected || configured[port]) {
            reset_view(&views[port]);
            configured[port] = 0;
            dpad_latch_down[port] = 0;
            stick_down_latch[port] = 0;
            strong_stick_armed[port] = 0;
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
    if (ret < 4 || buttons.ok != 0)
        return;

    /* Keep the detected controller model, but follow each report's mode.
     * ROM PADMAN can return a padded 32 bytes even for a digital report. */
    type = buttons.mode >> 4;
    sticks = ret >= 8 && (type == PAD_TYPE_DUALSHOCK || type == PAD_TYPE_ANALOG);
    use_p = views[port].kind == PADKIND_DUALSHOCK2 &&
            buttons.mode == 0x79 && ret >= 20;
    restore_pressure = views[port].connected && !views[port].has_sticks &&
                       sticks && !use_p && views[port].kind == PADKIND_DUALSHOCK2;
    if (!sticks && views[port].has_sticks) {
        /* The strong motor needs the left stick to turn it back off. */
        views[port].strong = 0;
        strong_stick_armed[port] = stick_down_latch[port] = 0;
    }
    views[port].connected = 1;
    views[port].has_sticks = sticks;
    views[port].has_pressure = use_p;
    raw = 0xffff ^ buttons.btns;
    if (!sticks)
        raw &= ~(PAD_L3 | PAD_R3);
    views[port].btns = raw;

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

    /* A DS2 can switch back as 0x73 (sticks only). Request pressure once,
     * after the last pad command this frame. The normal state check above
     * skips busy reports without stalling the drawing loop or other port. */
    if (restore_pressure)
        padEnterPressMode(port, 0);
}

void ctrltest_pad_init(void)
{
    int p;

    SifInitRpc(0);
    load_modules();
    padInit(0);

    for (p = 0; p < CTRLTEST_PORTS; p++) {
        reset_view(&views[p]);
        opened[p] = 0;
        configured[p] = 0;
        if (padPortOpen(p, 0, padBuf[p]) != 0)
            opened[p] = 1;
    }
    exit_hold_frames = 0;
}

void ctrltest_pad_update(void)
{
    int p;
    int holding = 0;

    for (p = 0; p < CTRLTEST_PORTS; p++) {
        if (!opened[p])
            continue;
        read_port(p);
        if (views[p].connected &&
            (views[p].btns & PAD_SELECT) &&
            (views[p].btns & PAD_START))
            holding = 1;
    }

    /* Either port: hold SELECT+START ~1s */
    if (holding)
        exit_hold_frames++;
    else
        exit_hold_frames = 0;
}

const PadView *ctrltest_pad_get(int port)
{
    if (port < 0 || port >= CTRLTEST_PORTS)
        return &views[0];
    return &views[port];
}

const char *ctrltest_pad_kind_name(PadKind kind)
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

#define EXIT_HOLD_NEED 60

int ctrltest_want_exit(void)
{
    return exit_hold_frames >= EXIT_HOLD_NEED;
}

int ctrltest_exit_progress(void)
{
    if (exit_hold_frames <= 0)
        return 0;
    if (exit_hold_frames >= EXIT_HOLD_NEED)
        return 100;
    return (exit_hold_frames * 100) / EXIT_HOLD_NEED;
}

void ctrltest_pad_shutdown(void)
{
    int p;
    for (p = 0; p < CTRLTEST_PORTS; p++) {
        if (opened[p]) {
            padPortClose(p, 0);
            opened[p] = 0;
        }
    }
    padEnd();
}
