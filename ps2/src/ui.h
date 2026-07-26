#ifndef CTRLTEST_UI_H
#define CTRLTEST_UI_H

#include "pad.h"

#ifndef CTRLTEST_VERSION
#define CTRLTEST_VERSION "0.0.0-dev"
#endif

void ctrltest_ui_init(void);
void ctrltest_ui_frame(const PadView *p0, const PadView *p1);
void ctrltest_ui_shutdown(void);

#endif
