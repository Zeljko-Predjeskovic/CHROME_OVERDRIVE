TARGET = chrome
OBJS   = src/main.o src/core/log.o src/core/log_file.o src/core/arena.o src/core/budget.o src/core/sleep_save.o src/core/framerate.o src/audio/synth.o src/audio/audio_psp.o \
         src/combat/combat.o src/combat/movesets.o src/combat/ai.o src/combat/hack.o src/combat/status.o src/combat/weapons.o src/combat/rules.o src/input.o \
         src/gfx.o src/game/game.o src/game/draw.o src/game/bot.o src/game/bot_build.o src/game/stats.o \
         src/progress/progress.o src/progress/loot.o src/progress/cyberware.o src/progress/apply.o \
         src/run/runmap.o src/run/meta.o src/game/run_flow.o src/game/draw_run.o src/game/draw_rules.o src/game/progress_flow.o src/game/ui_progress.o src/core/meta_file.o

CFLAGS   = -Isrc -MMD -MP -O2 -G0 -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter -std=gnu11 $(CFLAGS_EXTRA)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS  = $(CFLAGS)
LIBS     = -lpspgu -lpsppower -lpspaudiolib -lpspaudio -lm

# test build: scripted play with frame dumps (make clean first when switching)
ifeq ($(AUTOTEST),1)
CFLAGS += -DAUTOTEST
OBJS   += src/autotest.o
endif

EXTRA_TARGETS   = EBOOT.PBP
PSP_EBOOT_TITLE = CHROME//OVERDRIVE
PSP_LARGE_MEMORY = 1

# The PSP build needs the PSPSDK; `make test` does not (CI runners, any Mac or Linux).
ifeq ($(filter test,$(MAKECMDGOALS)),)
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
-include $(OBJS:.o=.d)
EXTRA_CLEAN += $(OBJS:.o=.d)
endif

# ---- native unit tests: everything under test is pure C (combat rules, core utilities)
HOSTCC ?= cc
TEST_SRC = $(wildcard tests/*.c) $(wildcard src/combat/*.c) $(wildcard src/progress/*.c) $(wildcard src/run/*.c) src/game/run_flow.c src/game/progress_flow.c src/input.c src/game/game.c src/game/bot.c src/game/bot_build.c src/game/stats.c src/core/log.c src/core/arena.c src/core/budget.c src/core/sleep_save.c src/core/framerate.c src/audio/synth.c src/core/pak.c src/game/anim.c
.PHONY: test sounds
test:
	@mkdir -p build
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -Wdouble-promotion -Wimplicit-fallthrough -Isrc -Itests $(TEST_SRC) -lm -o build/unit_tests
	@./build/unit_tests

# Python tools (pixgen, sprite_pack): unit tests on the Mac
test-tools:
	python3 -m unittest discover -s tools -p "test_*.py" -t . -q

# every placeholder effect as a WAV in build/sfx, to listen on the Mac
sounds:
	@mkdir -p build/sfx
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -Wdouble-promotion -Isrc tools/sfx_wav.c src/audio/synth.c -lm -o build/sfx_wav
	@./build/sfx_wav
