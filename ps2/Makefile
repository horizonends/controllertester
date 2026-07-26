EE_BIN  = controllertester.elf
EE_OBJS = src/main.o src/pad.o src/ui.o

EE_LIBS = -L$(PS2DEV)/gsKit/lib -lgskit_toolkit -lgskit -ldmakit -lpad -lc -lkernel

EE_CFLAGS   += -Isrc -I$(PS2DEV)/gsKit/include
EE_CXXFLAGS += -Isrc -I$(PS2DEV)/gsKit/include

all: $(EE_BIN)

clean:
	rm -f $(EE_BIN) $(EE_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
