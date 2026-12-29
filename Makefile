ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment.")
endif

DEVKITPPC := $(DEVKITPRO)/devkitPPC
PATH := $(DEVKITPPC)/bin:$(DEVKITPRO)/tools/bin:$(PATH)

PREFIX   := powerpc-eabi-
CC       := $(PREFIX)gcc
CXX      := $(PREFIX)g++
LD       := $(PREFIX)g++
ELF2RPL  := $(DEVKITPRO)/tools/bin/elf2rpl
WUHBTOOL := $(DEVKITPRO)/tools/bin/wuhbtool

TARGET   := LoaderThemes
BUILD    := build

SOURCES  := src/main.cpp src/theme_manager.cpp src/ui.cpp src/audio.cpp
OBJS     := $(patsubst src/%.cpp,$(BUILD)/%.o,$(SOURCES))

WUT_INC  := $(DEVKITPRO)/wut/include
PORT_WIIU_INC := $(DEVKITPRO)/portlibs/wiiu/include
PORT_PPC_INC  := $(DEVKITPRO)/portlibs/ppc/include

INCLUDES := -Isrc \
            -I$(WUT_INC) \
            -I$(PORT_WIIU_INC) \
            -I$(PORT_WIIU_INC)/SDL2 \
            -I$(PORT_PPC_INC) \
            -I$(PORT_PPC_INC)/freetype2 \
            -I$(PORT_PPC_INC)/harfbuzz \
            -I$(PORT_PPC_INC)/libpng16 \
            -I$(PORT_PPC_INC)/webp

ARCH     := -DESPRESSO -mcpu=750 -meabi -mhard-float
CFLAGS   := -O2 -Wall -Wextra -ffunction-sections -fdata-sections $(ARCH) -D__WIIU__ -D__WUT__ $(INCLUDES)
CXXFLAGS := $(CFLAGS) -std=gnu++17 -fno-rtti

SPECS    := $(DEVKITPRO)/wut/share/wut.specs
LDFLAGS  := $(ARCH) -specs=$(SPECS) -Wl,--gc-sections \
            -L$(DEVKITPRO)/wut/lib \
            -L$(DEVKITPRO)/portlibs/wiiu/lib \
            -L$(DEVKITPRO)/portlibs/ppc/lib

LIBS     := -lSDL2_ttf -lSDL2_image -lSDL2_gfx -lSDL2 \
            -lharfbuzz -lfreetype -lbz2 -lpng16 -lz -lbrotlidec -lbrotlicommon \
            -lwebp -lsharpyuv -ljpeg \
            -lwut -lm

.PHONY: all clean

all: $(TARGET).wuhb

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(LD) $(OBJS) $(LDFLAGS) $(LIBS) -o $@

$(TARGET).rpx: $(TARGET).elf
	$(ELF2RPL) $< $@

$(TARGET).wuhb: $(TARGET).rpx meta/icon.png
	$(WUHBTOOL) $< $@ \
		--name="LoaderThemes" \
		--short-name="LoaderThemes" \
		--author="Google DeepMind & FAKERH0G" \
		--icon=meta/icon.png \
		--content=romfs

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).rpx $(TARGET).wuhb
