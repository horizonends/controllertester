#include "pad.h"
#include "ui.h"

#include <kernel.h>
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>

/* Return to Free McBoot / OSD browser (FMCB hooks rom0:OSDSYS). */
static void return_to_browser(void)
{
    sceSifExitRpc();
    LoadExecPS2("rom0:OSDSYS", 0, NULL);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    ctrltest_ui_init();
    ctrltest_pad_init();

    for (;;) {
        ctrltest_pad_update();
        ctrltest_ui_frame(ctrltest_pad_get(0), ctrltest_pad_get(1));

        if (ctrltest_want_exit())
            break;
    }

    ctrltest_ui_shutdown();
    ctrltest_pad_shutdown();
    printf("Controller Tester exit -> FMCB\n");
    return_to_browser();
    return 0;
}
