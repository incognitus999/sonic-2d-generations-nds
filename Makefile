# Makefile para NDS (devkitARM + libnds). Un solo juego con zoom 100% / 75% / 50% (SELECT).
ifeq ($(strip $(DEVKITARM)),)
$(error "Define DEVKITARM (instala devkitPro)")
endif
ifeq ($(strip $(DEVKITPRO)),)
$(error "Define DEVKITPRO (instala devkitPro)")
endif

TARGET  := sonic2d
BUILD   := build
SRC     := $(wildcard source/*.c) $(wildcard assets/*.c)
OBJ     := $(patsubst %.c,$(BUILD)/%.o,$(SRC))

CC      := $(DEVKITARM)/bin/arm-none-eabi-gcc
LIBNDS  := $(DEVKITPRO)/libnds
CALICO  := $(DEVKITPRO)/calico

ARCH    := -march=armv5te -mtune=arm946e-s
CFLAGS  := -g -Wall -O2 $(ARCH) -ffunction-sections -fdata-sections -DARM9 -D__NDS__ -D__ARM9__ \
           -Isource -Iassets -I$(LIBNDS)/include
LIBPATH := -L$(LIBNDS)/lib
LIBS    := -lnds9

ifneq ($(wildcard $(CALICO)/include),)
CFLAGS  += -I$(CALICO)/include
LIBPATH += -L$(CALICO)/lib
SPECS   := -specs=$(CALICO)/share/ds9.specs
ifneq ($(wildcard $(CALICO)/lib/libcalico_ds9.a),)
LIBS    += -lcalico_ds9
endif
else
SPECS   := -specs=ds_arm9.specs
endif

# Binario del ARM7: se busca solo (libnds 2.x ya no trae default.elf)
ARM7ELF := $(firstword $(shell find $(DEVKITPRO) -name 'ds7_maxmod.elf' 2>/dev/null) \
                       $(shell find $(DEVKITPRO) -name 'ds7_basic.elf' 2>/dev/null) \
                       $(shell find $(DEVKITPRO) -name 'ds7*.elf' 2>/dev/null))
ifneq ($(ARM7ELF),)
NDS7    := -7 $(ARM7ELF)
endif

all: $(TARGET).nds

$(TARGET).nds: $(TARGET).elf
	@echo "ARM7 usado: $(ARM7ELF)"
	ndstool -c $@ -9 $< $(NDS7)

$(TARGET).elf: $(OBJ)
	$(CC) $(SPECS) -g $(ARCH) -Wl,--gc-sections $(OBJ) $(LIBPATH) $(LIBS) -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SPECS) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build *.elf *.nds

.PHONY: all clean
