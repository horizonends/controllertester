#include "pad.h"
#include "ui.h"

#include <kernel.h>
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>

/* Return to Free McBoot / OSD browser (FMCB hooks rom0:OSDSYS). */
static void return_to_browser(void)
{
    SifExitRpc();
    LoadExecPS2("rom0:OSDSYS", 0, NULL);
}

#ifdef CTRLTEST_DEMO
/*
 * Build-time demo (make DEMO=1 through DEMO=4): replaces the live pad state with
 * fixed, synthetic input so every lit state can be checked and screenshotted
 * in an emulator without a controller. Never enabled in a normal build.
 */
static void demo_views(PadView *a, PadView *b)
{
    int i;

    memset(a, 0, sizeof(*a));
    memset(b, 0, sizeof(*b));

    a->connected = 1;
    a->kind = PADKIND_DUALSHOCK2;
    a->has_sticks = a->has_rumble = a->has_pressure = 1;

    if (CTRLTEST_DEMO == 1) {
        /* Everything held: port 1 at full pressure, port 2 a digital pad. */
        for (i = 0; i < 16; i++)
            a->pressure[i] = 255;
        a->lx = 20;  a->ly = 40;
        a->rx = 235; a->ry = 215;
        a->strong = 60;
        a->weak = 1;

        b->connected = 1;
        b->kind = PADKIND_DIGITAL;
        b->lx = b->ly = b->rx = b->ry = 127;
        b->pressure[P_UP] = b->pressure[P_CROSS] = 255;
        b->pressure[P_R1] = b->pressure[P_START] = 255;
    } else if (CTRLTEST_DEMO == 3 || CTRLTEST_DEMO == 4) {
        /* Compare the same DS2 in analog and digital modes, sticks centred.
         * DEMO=3 releases every button. DEMO=4 holds every available button. */
        a->lx = a->ly = a->rx = a->ry = 127;
        if (CTRLTEST_DEMO == 4)
            memset(a->pressure, 255, sizeof(a->pressure));
        *b = *a;
        b->has_sticks = b->has_pressure = 0;
        b->pressure[P_L3] = b->pressure[P_R3] = 0;
    } else {
        /* A spread of partial pressures; port 2 empty. */
        a->pressure[P_L2] = 40;
        a->pressure[P_R1] = 128;
        a->pressure[P_LEFT] = 255;
        a->pressure[P_TRIANGLE] = 64;
        a->pressure[P_CIRCLE] = 128;
        a->pressure[P_CROSS] = 200;
        a->pressure[P_SQUARE] = 255;
        a->lx = 127; a->ly = 127;
        a->rx = 255; a->ry = 127;
    }
}
#endif

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    ctrltest_ui_init();
    ctrltest_pad_init();

    for (;;) {
        ctrltest_pad_update();
#ifdef CTRLTEST_DEMO
        {
            PadView a, b;
            demo_views(&a, &b);
            ctrltest_ui_frame(&a, &b);
        }
#else
        ctrltest_ui_frame(ctrltest_pad_get(0), ctrltest_pad_get(1));
#endif

        if (ctrltest_want_exit())
            break;
    }

    ctrltest_ui_shutdown();
    ctrltest_pad_shutdown();
    printf("Controller Tester exit -> FMCB\n");
    return_to_browser();
    return 0;
}
