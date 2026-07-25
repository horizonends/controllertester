#ifndef PADTEST_UI_H
#define PADTEST_UI_H

#include "pad.h"

void padtest_ui_init(void);
void padtest_ui_frame(const PadView *p0, const PadView *p1);
void padtest_ui_shutdown(void);

#endif
