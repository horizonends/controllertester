#ifndef CTRLTEST_PAD_H
#define CTRLTEST_PAD_H

#include <tamtypes.h>

#define CTRLTEST_PORTS 2
#define STRONG_MOTOR_MAX 95

typedef enum {
    PADKIND_NONE = 0,
    PADKIND_DIGITAL,
    PADKIND_DUALANALOG,
    PADKIND_DUALSHOCK,
    PADKIND_DUALSHOCK2
} PadKind;

typedef struct {
    int connected;
    PadKind kind;       /* detected model, retained when ANALOG is toggled */
    int has_sticks;     /* active report includes sticks and L3/R3 */
    int has_rumble;
    int has_pressure;   /* active report includes pressure bytes */
    int size_id;     /* display nibble-ish meta */
    int terminal_id;
    u16 btns;        /* active-high pressed mask */
    u8 lx, ly, rx, ry;
    u8 pressure[16]; /* indices match button order below */
    int strong;      /* 0-95 */
    int weak;        /* 0-1 */
} PadView;

enum {
    P_SELECT = 0,
    P_L3,
    P_R3,
    P_START,
    P_UP,
    P_RIGHT,
    P_DOWN,
    P_LEFT,
    P_L2,
    P_R2,
    P_L1,
    P_R1,
    P_TRIANGLE,
    P_CIRCLE,
    P_CROSS,
    P_SQUARE
};

void ctrltest_pad_init(void);
void ctrltest_pad_update(void);
const PadView *ctrltest_pad_get(int port);
const char *ctrltest_pad_kind_name(PadKind kind);
int ctrltest_want_exit(void);
/* 0–100 while holding SELECT+START on any connected port */
int ctrltest_exit_progress(void);
void ctrltest_pad_shutdown(void);

#endif
