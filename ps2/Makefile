# Single source: repo root VERSION (fallback when only ps2/ is mounted).
VERSION ?= $(shell cat $(CURDIR)/../VERSION 2>/dev/null || echo 1.0.0)
EE_BIN  = controllertester-$(VERSION).elf
EE_OBJS = src/main.o src/pad.o src/ui.o

EE_LIBS = -L$(PS2DEV)/gsKit/lib -lgskit_toolkit -lgskit -ldmakit -lpad -lc -lkernel

EE_CFLAGS   += -Isrc -I$(PS2DEV)/gsKit/include -DCTRLTEST_VERSION=\"$(VERSION)\"
EE_CXXFLAGS += -Isrc -I$(PS2DEV)/gsKit/include

all: $(EE_BIN)

clean:
	rm -f controllertester*.elf $(EE_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
