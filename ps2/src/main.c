#include "pad.h"
#include "ui.h"

#include <kernel.h>
#include <stdio.h>

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    padtest_ui_init();
    padtest_pad_init();

    for (;;) {
        padtest_pad_update();
        padtest_ui_frame(padtest_pad_get(0), padtest_pad_get(1));

        if (padtest_want_exit())
            break;
    }

    padtest_ui_shutdown();
    printf("Pad Tester exit\n");
    SleepThread();
    return 0;
}
