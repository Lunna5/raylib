PLATFORM   ?= PLATFORM_WII
DEVKITPRO  ?= /opt/devkitpro
DEVKITPPC  ?= $(DEVKITPRO)/devkitPPC

CC         := $(DEVKITPPC)/bin/powerpc-eabi-gcc
ELF2DOL    := $(DEVKITPRO)/tools/bin/elf2dol

RAYLIB_SRC := ../../src

ifeq ($(PLATFORM),PLATFORM_GAMECUBE)
    TARGET   := ogc_mvp_gc
    MACHDEP  := -DGEKKO -DHW_DOL -mogc -mcpu=750 -meabi -mhard-float
    LIBPATHS := -L$(RAYLIB_SRC) -L$(DEVKITPRO)/libogc/lib/cube
else
    TARGET   := ogc_mvp_wii
    MACHDEP  := -DGEKKO -DHW_RVL -mrvl -mcpu=750 -meabi -mhard-float
    LIBPATHS := -L$(RAYLIB_SRC) -L$(DEVKITPRO)/libogc/lib/wii
endif

CFLAGS  := -Wall -Wextra -std=gnu99 -O2 $(MACHDEP) -D$(PLATFORM) -DGRAPHICS_API_GX -I$(RAYLIB_SRC) -I$(DEVKITPRO)/libogc/include
LDFLAGS := $(MACHDEP) -Wl,--gc-sections $(LIBPATHS)
LDLIBS  := -lraylib -logc -lm

.PHONY: all clean raylib run

all: $(TARGET).dol

raylib:
	$(MAKE) -C $(RAYLIB_SRC) PLATFORM=$(PLATFORM)

$(RAYLIB_SRC)/libraylib.a: raylib ;

$(TARGET).elf: main.c $(RAYLIB_SRC)/libraylib.a
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS) $(LDLIBS)

$(TARGET).dol: $(TARGET).elf
	$(ELF2DOL) $< $@
	@echo "Generated $@ successfully!"

run: $(TARGET).dol
	dolphin-emu -d -e $(CURDIR)/$(TARGET).dol

clean:
	rm -f *.o *.elf *.dol
