# Settlers II Gold recompilation.
#
#   make GAME=/path/to/settlers2    recompile S2.EXE from that directory and build
#   make run GAME=/path/to/settlers2
#
# GAME must contain S2.EXE and the game data (DATA/, GFX/, ...). Nothing
# from the game is part of this repository.
#
# The binary holds the code of one S2.EXE. To keep builds of two game
# versions side by side, give the second its own directories:
#   make GAME=orig-en GEN=gen/en BUILD=build/en

GAME ?= orig
GEN ?= gen
BUILD ?= build
BIN := $(BUILD)/resettlered

CC ?= cc
OPT ?= -O2
CFLAGS ?= $(OPT) -g
CFLAGS += -std=gnu11 -fno-strict-aliasing -fwrapv -MMD -MP -Iruntime
WARN := -Wall -Wextra -Wno-unused-parameter
# Generated code: labels and temporaries are emitted generously.
GEN_WARN := -w

# SDL3: pkg-config when available, else the bundled headers plus the
# system library.
SDL_CFLAGS := $(shell pkg-config --cflags sdl3 2>/dev/null)
SDL_LIBS := $(shell pkg-config --libs sdl3 2>/dev/null)
ifeq ($(strip $(SDL_LIBS)),)
SDL_CFLAGS := -Ithird_party/SDL3/include
SDL_LIBS := $(firstword $(wildcard /usr/lib64/libSDL3.so.0 /usr/lib/x86_64-linux-gnu/libSDL3.so.0 /usr/lib/libSDL3.so.0) -lSDL3)
endif

RT_SRCS := $(wildcard runtime/*.c)
ifneq ($(findstring mingw,$(shell $(CC) -dumpmachine 2>/dev/null)),)
# MSYS2 UCRT64 (docs/porting.md)
RT_SRCS := $(filter-out runtime/host_posix.c,$(RT_SRCS))
LIBS := $(SDL_LIBS)
# localtime_r
CFLAGS += -D_POSIX_THREAD_SAFE_FUNCTIONS
SDL_DLL := $(BUILD)/SDL3.dll
SDL_DLL_SRC := $(firstword $(wildcard $(shell pkg-config --variable=prefix sdl3 2>/dev/null)/bin/SDL3.dll))
BIN := $(BIN).exe
EXE := .exe
# the program's icon in Explorer (packaging/windows/resettlered.rc)
WINDRES ?= windres
RC_OBJ := $(BUILD)/resettlered-rc.o
# next to the program, where runtime/music.c looks
SOUNDFONT_DIR ?= $(BUILD)/soundfonts
else
RT_SRCS := $(filter-out runtime/host_win32.c,$(RT_SRCS))
LIBS := $(SDL_LIBS) -lm -lpthread
endif

# The game's folder may hold spaces ("GOG Games"), at which make splits
# words, so S2.EXE is looked up by the shell, as an absolute path, and
# escaped where it is a prerequisite. GEN and BUILD hold make's own
# targets and must not.
GAME_EXE := $(shell for f in S2.EXE s2.exe S2.exe; do \
    test -f "$(GAME)/$$f" && { echo "$$(cd "$(GAME)" && pwd)/$$f"; break; }; done)
space := $(subst ,, )
GAME_EXE_DEP := $(subst $(space),\$(space),$(GAME_EXE))

# module_static.c links gen/ in; module_tcc.c compiles it at start, and
# the launcher window (launcher.c and the files after it) copies the game
# into the data folder for it (install.c)
LAUNCHER_SRCS := runtime/module_tcc.c runtime/install.c runtime/launcher.c $(wildcard runtime/launcher_??.c) \
    runtime/lbm.c runtime/net.c runtime/recomplauncher.c runtime/soundfont.c runtime/update.c
RT_SRCS := $(filter-out $(LAUNCHER_SRCS),$(RT_SRCS))
RT_OBJS := $(RT_SRCS:runtime/%.c=$(BUILD)/rt/%.o)

RECOMP := $(BUILD)/recomp/recomp$(EXE)
RC_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(wildcard recomp/*.c))
CS_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(wildcard third_party/capstone/*.c third_party/capstone/arch/X86/*.c))
CS_FLAGS := -DCAPSTONE_HAS_X86 -DCAPSTONE_USE_SYS_DYN_MEM -Ithird_party/capstone/include

# The program that translates S2.EXE itself and compiles the game code with
# TinyCC when it starts (docs/launcher.md): no gen/ linked in, the recompiler
# is, and the files it and TinyCC read are in tcc/.
TCC_BIN := $(BUILD)/resettlered-tcc$(suffix $(BIN))
TCC_OBJS := $(filter-out $(BUILD)/rt/module_static.o,$(RT_OBJS)) $(LAUNCHER_SRCS:runtime/%.c=$(BUILD)/rt/%.o) \
    $(BUILD)/third_party/libtcc.o \
    $(filter-out $(BUILD)/recomp/main.o,$(RC_OBJS)) $(CS_OBJS)
TCC_DIR := $(BUILD)/tcc
TCC_STAMP := $(TCC_DIR)/.stamp
TCC_FILES := $(wildcard third_party/tinycc/include/*.h runtime/tcclibc/*.h runtime/*.h \
    third_party/tinycc/lib/*.c third_party/tinycc/lib/*.S config/*.json) $(shell find patches -name '*.[ch]')
# Nuked OPL3 (LGPL 2.1), the FM synthesizer
OPL_OBJ := $(BUILD)/third_party/opl3.o

# Mods: every directory in mods/, or the ones MODS names ("make MODS=" for
# none). mods.list changes with the selection so the game is relinked.
MODS ?= $(notdir $(patsubst %/.,%,$(wildcard mods/*/.)))
MOD_SRCS := $(foreach m,$(MODS),$(wildcard mods/$(m)/*.c))
MOD_OBJS := $(MOD_SRCS:mods/%.c=$(BUILD)/mods/%.o)
MOD_LIST := $(BUILD)/mods.list

# The git revision, shown on the main menu; "+" marks changes not committed.
# version.h is rewritten only when the text changes.
REV := $(shell git rev-parse --short HEAD 2>/dev/null)
REV := $(if $(REV),$(REV)$(if $(shell git status --porcelain --untracked-files=no 2>/dev/null),+),dev)
# the commit's time, which the launcher's update check compares (runtime/update.c)
REV_TIME := $(or $(shell git log -1 --format=%ct 2>/dev/null),0)
# A clean build of a release tag shows "v1.2.6 (c1188f8)", every other the
# revision alone. rt_revision stays the bare one: the update check compares it.
TAG := $(if $(findstring +,$(REV)),,$(shell git describe --tags --exact-match --match 'v[0-9]*' HEAD 2>/dev/null))
SHOWN := $(if $(TAG),$(TAG) ($(REV)),$(REV))
VERSION_H := $(BUILD)/version.h

# Targets that do not build the game's code skip the generated source list,
# so they work without a game directory.
NOBUILD_GOALS := clean distclean soundfont tcc dist
ifeq ($(filter-out $(NOBUILD_GOALS),$(or $(MAKECMDGOALS),all)),)
else
-include $(GEN)/files.mk
endif
GEN_OBJS := $(GEN_SRCS:$(GEN)/%.c=$(BUILD)/gen/%.o) $(GEN_ASM:$(GEN)/%.S=$(BUILD)/gen/%.o)
# Fixes for the recompiled executable (config "patches"), built like mods
PATCH_SRCS := $(if $(PATCH_DIR),$(wildcard $(PATCH_DIR)/*.c))
PATCH_OBJS := $(PATCH_SRCS:%.c=$(BUILD)/%.o)

SOUNDFONT_DIR ?= $(HOME)/.local/share/soundfonts
SOUNDFONT_URL := https://github.com/mrbumpy409/GeneralUser-GS/raw/main/GeneralUser-GS.sf2

# The window icon: the pictures tools/logo.py drew, as C data in the program
ICON_PNGS := $(wildcard assets/icon-*.png)
ICON_OBJ := $(BUILD)/icon.o
PNGTOC := $(BUILD)/pngtoc$(EXE)
# The launcher window's fonts, as C data in the program (runtime/ui.c)
FONTS := font_alegreya_regular third_party/alegreyasans/AlegreyaSans-Regular.ttf \
    font_alegreya_bold third_party/alegreyasans/AlegreyaSans-Bold.ttf \
    font_unifraktur third_party/unifrakturcook/UnifrakturCook-Bold.ttf \
    font_cinzel third_party/cinzel/Cinzel-Black.ttf
FONT_OBJ := $(BUILD)/fonts.o
BIN2C := $(BUILD)/bin2c$(EXE)

# Maps that come with ReSettlered II go next to the program (patches/s2/maps.c)
MAP_SRCS := $(wildcard maps/*.SWD)
MAP_OUT := $(MAP_SRCS:maps/%=$(BUILD)/maps/%)

.PHONY: all run clean distclean soundfont tcc dist FORCE
all: $(BIN) $(MAP_OUT) $(SDL_DLL)

# Windows looks for DLLs next to the program first
$(SDL_DLL): $(SDL_DLL_SRC)
	@test -n "$<" || { echo "SDL3.dll not found; install mingw-w64-ucrt-x86_64-sdl3"; exit 1; }
	@mkdir -p $(dir $@)
	cp $< $@

$(BUILD)/maps/%: maps/%
	@mkdir -p $(dir $@)
	cp $< $@

# Which S2.EXE gen/ was made from. An executable from another directory may
# be older than gen/, so its date alone would not trigger a new recompile.
GAME_STAMP := $(GEN)/game.path
$(GAME_STAMP): FORCE
	@mkdir -p "$(GEN)"
	@echo '$(GAME_EXE)' | cmp -s - $@ || echo '$(GAME_EXE)' > $@

# Rebuilding files.mk makes GNU make restart with the new source list.
$(GEN)/files.mk: $(RECOMP) $(wildcard config/*.json) $(GAME_EXE_DEP) $(GAME_STAMP)
	@test -n "$(GAME_EXE)" || { echo "No S2.EXE in GAME=$(GAME). Run: make GAME=/path/to/settlers2"; exit 1; }
	$(RECOMP) "$(GAME)" -o "$(GEN)"

# The recompiler (recomp/, with Capstone 5.0.9 for x86) runs on the build
# machine; the launcher will carry the same code.
$(RECOMP): $(RC_OBJS) $(CS_OBJS)
	$(CC) -o $@ $^

$(BUILD)/recomp/%.o: recomp/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) $(CS_FLAGS) -c -o $@ $<

$(BUILD)/third_party/capstone/%.o: third_party/capstone/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -w $(CS_FLAGS) -Ithird_party/capstone -c -o $@ $<

$(BIN): $(RT_OBJS) $(OPL_OBJ) $(ICON_OBJ) $(FONT_OBJ) $(RC_OBJ) $(GEN_OBJS) $(PATCH_OBJS) $(MOD_OBJS) $(MOD_LIST)
	$(CC) $(LDFLAGS) -o $@ $(filter %.o,$^) $(LIBS)

tcc: $(TCC_BIN) $(TCC_STAMP) $(MAP_OUT) $(SDL_DLL)

# The package for players of this system (tools/package.sh), in dist/
VERSION ?= $(REV)
dist: tcc
	tools/package.sh "$(VERSION)" dist

# The game module gcc builds on Linux (module_tcc.c) takes the runtime from
# the program, where dlopen finds it only in the dynamic symbol table; on
# Windows the program hands it over through a table of its own.
ifeq ($(shell uname -s 2>/dev/null),Linux)
TCC_LDFLAGS := -rdynamic
endif

$(TCC_BIN): $(TCC_OBJS) $(OPL_OBJ) $(ICON_OBJ) $(FONT_OBJ) $(RC_OBJ)
	$(CC) $(LDFLAGS) $(TCC_LDFLAGS) -o $@ $^ $(LIBS)

$(BUILD)/third_party/libtcc.o: third_party/tinycc/libtcc.c $(wildcard third_party/tinycc/*.[ch]) | $(BUILD)/third_party
	$(CC) $(CFLAGS) -w -Ithird_party/tinycc -c -o $@ $<

$(TCC_STAMP): $(TCC_FILES)
	rm -rf $(TCC_DIR)
	mkdir -p $(TCC_DIR)/include $(TCC_DIR)/runtime $(TCC_DIR)/lib $(TCC_DIR)/config
	cp config/*.json $(TCC_DIR)/config/
	cp third_party/tinycc/include/*.h runtime/tcclibc/*.h $(TCC_DIR)/include/
	cp runtime/*.h $(TCC_DIR)/runtime/
	cp third_party/tinycc/lib/*.c third_party/tinycc/lib/*.S $(TCC_DIR)/lib/
	cp -R patches $(TCC_DIR)/
	touch $@

$(MOD_LIST): FORCE
	@mkdir -p $(BUILD)
	@echo '$(strip $(MODS))' | cmp -s - $@ || echo '$(strip $(MODS))' > $@
	@$(foreach m,$(MODS),test -d mods/$(m) || { echo "MODS: no directory mods/$(m)"; exit 1; };)

$(VERSION_H): FORCE
	@mkdir -p $(BUILD)
	@printf '#define RESETTLERED_REV "%s"\n#define RESETTLERED_SHOWN "%s"\n#define RESETTLERED_TIME %sLL\n' '$(REV)' '$(SHOWN)' '$(REV_TIME)' | cmp -s - $@ || \
	    printf '#define RESETTLERED_REV "%s"\n#define RESETTLERED_SHOWN "%s"\n#define RESETTLERED_TIME %sLL\n' '$(REV)' '$(SHOWN)' '$(REV_TIME)' > $@

$(BUILD)/rt/version.o: $(VERSION_H)
$(BUILD)/rt/version.o: CFLAGS += -I$(BUILD)

# runs on the build machine, like the recompiler
$(PNGTOC): tools/pngtoc.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(WARN) -o $@ $<

$(BUILD)/icon.c: $(ICON_PNGS) $(PNGTOC)
	$(PNGTOC) $(ICON_PNGS) > $@.tmp && mv $@.tmp $@

$(ICON_OBJ): $(BUILD)/icon.c
	$(CC) $(CFLAGS) $(WARN) -c -o $@ $<

ifneq ($(RC_OBJ),)
$(RC_OBJ): packaging/windows/resettlered.rc packaging/windows/resettlered.manifest assets/icon.ico
	@mkdir -p $(BUILD)
	$(WINDRES) -O coff -o $@ $<
endif

$(BIN2C): tools/bin2c.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(WARN) -o $@ $<

$(BUILD)/fonts.c: $(filter %.ttf,$(FONTS)) $(BIN2C)
	$(BIN2C) $(FONTS) > $@.tmp && mv $@.tmp $@

$(FONT_OBJ): $(BUILD)/fonts.c
	$(CC) $(CFLAGS) -c -o $@ $<

# stb_truetype is built as it comes
$(BUILD)/rt/truetype.o: WARN := -w

$(BUILD)/rt/%.o: runtime/%.c | $(BUILD)/rt
	$(CC) $(CFLAGS) $(WARN) $(SDL_CFLAGS) -c -o $@ $<

# a text with other printf arguments than the English one stops the build
TEXTS_OK := $(BUILD)/texts.ok
$(TEXTS_OK): tools/check_texts.py $(wildcard runtime/launcher_??.c patches/s2/lang_??.c) runtime/overlay.c | $(BUILD)/rt
	python3 tools/check_texts.py
	@touch $@
$(BUILD)/rt/overlay.o: $(TEXTS_OK)

# so does a patch or a save folder that recomplauncher.json does not have
MANIFEST_OK := $(BUILD)/manifest.ok
$(MANIFEST_OK): tools/check_manifest.py recomplauncher.json runtime/patchlist.h $(wildcard config/*.json) | $(BUILD)/rt
	python3 tools/check_manifest.py
	@touch $@
$(BUILD)/rt/recomplauncher.o: $(MANIFEST_OK)

$(BUILD)/gen/%.o: $(GEN)/%.c | $(BUILD)/gen
	$(CC) $(CFLAGS) $(GEN_WARN) -c -o $@ $<

$(BUILD)/mods/%.o: mods/%.c $(GEN)/files.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) -I"$(GEN)" $(if $(PATCH_ADDR),-I"$(PATCH_ADDR)") -c -o $@ $<

$(BUILD)/patches/%.o: patches/%.c $(GEN)/files.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) -I"$(GEN)" $(if $(PATCH_ADDR),-I"$(PATCH_ADDR)") -c -o $@ $<

$(OPL_OBJ): third_party/nuked-opl3/opl3.c | $(BUILD)/third_party
	$(CC) $(CFLAGS) -w -c -o $@ $<

$(BUILD)/gen/imagedata.o: $(GEN)/imagedata.S $(GEN)/image.bin | $(BUILD)/gen
	$(CC) -c "-Wa,-I$(GEN)" -o $@ $<

$(BUILD)/rt $(BUILD)/gen $(BUILD)/third_party:
	mkdir -p $@

# Music needs a General MIDI SoundFont; this fetches GeneralUser GS
# (free, see its documentation/LICENSE.txt) to where the runtime looks.
soundfont:
	mkdir -p $(SOUNDFONT_DIR)
	curl -L -o $(SOUNDFONT_DIR)/GeneralUser-GS.sf2 $(SOUNDFONT_URL)

run: all
	./$(BIN) -g "$(GAME)"

clean:
	rm -rf $(BUILD)

distclean: clean
	rm -rf $(GEN)

-include $(RC_OBJS:.o=.d) $(RT_OBJS:.o=.d) $(TCC_OBJS:.o=.d) $(OPL_OBJ:.o=.d) $(GEN_OBJS:.o=.d) $(PATCH_OBJS:.o=.d) $(MOD_OBJS:.o=.d)
