TARGET = chrome
OBJS   = src/main.o src/core/log.o src/core/log_file.o src/core/arena.o src/core/budget.o src/core/sleep_save.o src/core/save_queue.o src/core/framerate.o src/audio/synth.o src/audio/audio_psp.o src/audio/music_engine.o src/audio/music_tracks.o \
         src/combat/combat.o src/combat/movesets.o src/combat/ai.o src/combat/hack.o src/combat/status.o src/combat/weapons.o src/combat/rules.o src/input.o \
         src/gfx.o src/game/game.o src/game/draw.o src/game/bot.o src/game/bot_build.o src/game/stats.o \
         src/progress/progress.o src/progress/loot.o src/progress/cyberware.o src/progress/apply.o src/progress/vendor.o \
         src/run/runmap.o src/run/meta.o src/game/run_flow.o src/game/draw_run.o src/game/draw_rules.o src/game/progress_flow.o src/game/ui_progress.o src/core/meta_file.o \
         src/core/pak.o src/core/pak_file.o src/game/anim.o src/game/draw_sprites.o src/game/decor.o src/game/hud_names.o src/game/hud_art.o src/game/title.o \
         src/game/stealth_flow.o src/game/draw_stealth.o src/game/music_pick.o src/game/boss.o src/stealth/stealth_map.o src/stealth/stealth.o \
         src/game/hub.o src/game/draw_hub.o src/run/meta_store.o \
         src/game/city_view.o src/game/draw_city.o

CFLAGS   = -Isrc -MMD -MP -O2 -G0 -ffp-contract=off -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter -std=gnu11 $(CFLAGS_EXTRA)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS  = $(CFLAGS)
LIBS     = -lpspgu -lpsppower -lpspaudiolib -lpspaudio -lm

# test build: scripted play with frame dumps (make clean first when switching)
# the Alpha release: no debug menu, no tester switch, no timing line (make RELEASE=1)
ifeq ($(RELEASE),1)
CFLAGS += -DRELEASE
endif
ifeq ($(SHOTS),1)
AUTOTEST = 1
CFLAGS += -DSHOTS
endif
ifeq ($(AUTOTEST),1)
CFLAGS += -DAUTOTEST
OBJS   += src/autotest.o
endif

# Editor (docs/EDITOR_SPEC.md D6): generated content tables, committed
OBJS += $(patsubst %.c,%.o,$(wildcard src/gen/*.c))
# B23 open city (docs/CITY_SPEC.md)
OBJS += $(patsubst %.c,%.o,$(wildcard src/city/*.c))
OBJS += $(patsubst %.c,%.o,$(wildcard src/time/*.c))   # TIME_SPEC Z0/Z1
OBJS += src/game/city_flow.o
OBJS += src/game/draw_talk.o

# B18: the art archive next to the EBOOT; dist/PSP/GAME/CHROME/ is the folder to copy to ms0:/PSP/GAME/
PAK      = assets/build/chrome.pak
DIST     = dist/PSP/GAME/CHROME
EXTRA_TARGETS   = EBOOT.PBP $(if $(wildcard $(PAK)),$(DIST)/chrome.pak)
PSP_EBOOT_TITLE = CHROME//OVERDRIVE
PSP_LARGE_MEMORY = 1
# XMB images (made by `make assets` from assets/fix/xmb at 144x80, 310x180, 480x272)
ifneq ($(wildcard assets/build/xmb/ICON0.PNG),)
PSP_EBOOT_ICON = assets/build/xmb/ICON0.PNG
endif
ifneq ($(wildcard assets/build/xmb/PIC0.PNG),)
PSP_EBOOT_PIC0 = assets/build/xmb/PIC0.PNG
endif
ifneq ($(wildcard assets/build/xmb/PIC1.PNG),)
PSP_EBOOT_PIC1 = assets/build/xmb/PIC1.PNG
endif

# The PSP build needs the PSPSDK; the host targets do not (CI runners, any Mac or Linux).
ifeq ($(filter test test-tools test-editor assets sounds music data editor infil-export,$(MAKECMDGOALS)),)
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
-include $(OBJS:.o=.d)
EXTRA_CLEAN += $(OBJS:.o=.d)
endif

# ---- native unit tests: everything under test is pure C (combat rules, core utilities)
HOSTCC ?= cc
TEST_SRC = $(wildcard tests/*.c) $(wildcard src/combat/*.c) $(wildcard src/progress/*.c) $(wildcard src/run/*.c) src/game/run_flow.c src/game/progress_flow.c src/input.c src/game/game.c src/game/bot.c src/game/bot_build.c src/game/stats.c src/core/log.c src/core/arena.c src/core/budget.c src/core/sleep_save.c src/core/save_queue.c src/core/framerate.c src/audio/synth.c src/audio/music_engine.c src/audio/music_tracks.c src/game/music_pick.c src/core/pak.c src/game/anim.c src/game/decor.c src/game/hud_names.c src/game/stealth_flow.c src/game/hub.c src/game/boss.c src/game/city_view.c $(wildcard src/stealth/*.c) $(wildcard src/gen/*.c) $(wildcard src/city/*.c) src/game/city_flow.c src/time/determinism.c src/time/recorder.c src/time/selftest.c src/time/room.c
.PHONY: test sounds music test-tools test-editor assets data editor infil-export
test:
	@mkdir -p build
	$(HOSTCC) -std=c11 -O1 -ffp-contract=off -Wall -Wextra -Werror -Wdouble-promotion -Wimplicit-fallthrough -Isrc -Itests $(TEST_SRC) -lm -o build/unit_tests
	@./build/unit_tests

# Python tools (pixgen, sprite_pack): unit tests on the Mac
test-tools:
	python3 -m unittest discover -s tools -p "test_*.py" -t . -q

# Editor (docs/EDITOR_SPEC.md): data/*.json -> src/gen/*.c; the local editor; its JS unit tests
data:
	python3 -m tools.mapgen

editor:
	python3 -m tools.editor

test-editor:
	node --test tools/editor/test/*.test.mjs

# Editor (EDITOR_SPEC D46): st_generate's maze (never a template) as format-1 levels to start from,
# data/maps/infil/gen_<seed>_<level>.json. Example: make infil-export SEEDS="1234:0 99:2"
SEEDS ?= 1:0
infil-export:
	@mkdir -p build
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -Wdouble-promotion -Isrc tools/infil_export.c src/stealth/stealth_map.c src/gen/infil_gen.c -lm -o build/infil_export
	./build/infil_export $(SEEDS)

# B18 sprite pipeline: assets/fix (+ assets/src) -> assets/build/chrome.pak and assets/build/xmb/*.PNG
assets:
	python3 -m tools.sprite_pack

$(DIST)/chrome.pak: $(PAK)
	@mkdir -p $(DIST)
	cp $(PAK) $@

# every placeholder effect as a WAV in build/sfx, to listen on the Mac
sounds:
	@mkdir -p build/sfx
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -Wdouble-promotion -Isrc tools/sfx_wav.c src/audio/synth.c src/audio/music_engine.c src/audio/music_tracks.c -lm -o build/sfx_wav
	@./build/sfx_wav

# B21: every music track as a WAV, to listen on the Mac: 44.1 kHz full loops in build/music,
# and the 22 kHz mono 30 s excerpts that are committed in docs/audio_previews
music:
	@mkdir -p build/music docs/audio_previews
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Isrc tools/music_wav.c src/audio/synth.c src/audio/music_engine.c src/audio/music_tracks.c -lm -o build/music_wav
	@./build/music_wav
