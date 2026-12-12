# RETRO GRIDIRON 32 - build system
#
#   make            same as 'make release'
#   make release    TI-Nspire CX II build (Ndless SDK) -> dist/RetroGridiron32.tns
#   make debug      unoptimised Ndless build with symbols -> build/debug/RetroGridiron32.tns
#   make test       builds and runs the unit tests in tests/ on this computer
#   make host       headless PC build of the game -> build/host/rg32
#                   (RG_SDL2=1 for a window; needs the SDL2 development package)
#   make tour       PC end-to-end run of every screen, screenshots -> build/tour/
#   make bench      PC benchmark with the real wall-clock timer (not a calculator result)
#   make test-arm   optional: the unit tests on an emulated ARM926 CPU (needs qemu-arm and the
#                   arm-linux-gnueabi cross compiler; checks ARM char/int/float behaviour)
#   make tour-arm   optional: the end-to-end tour on the emulated ARM926 (slow, ~5 minutes)
#   make assets     regenerates src/teams/teams_data.inc and src/platform/font_data.inc from
#                   assets/ (python3 tools/asset_converter.py build); run after editing assets
#   make check-assets  validates assets/ and fails if a generated file is out of date
#   make screenshots   runs the tour and saves its screens as PNGs in screenshots/
#   make zip        source archive -> dist/RetroGridiron32-src.zip
#   make clean      removes build/ output and dist/RetroGridiron32.tns
#
# The generated .inc files are committed, so building the game never needs Python;
# only 'make assets', 'make check-assets' and the converter's tests in 'make test' do.
#
# The Ndless SDK is expected in /opt/ndless/ndless-sdk; override with
#   make NDLESS_SDK=/path/to/ndless-sdk

EXE        := RetroGridiron32
NDLESS_SDK ?= /opt/ndless/ndless-sdk
export PATH := $(NDLESS_SDK)/bin:$(PATH)

SRC_DIRS   := src/platform src/engine src/entities src/animation src/teams src/gameplay src/system src/interface
LIB_SRCS   := $(foreach d,$(SRC_DIRS),$(wildcard $(d)/*.cpp))
GAME_SRCS  := $(LIB_SRCS) src/main.cpp
TEST_SRCS  := $(wildcard tests/*_tests.cpp)
TEST_HDRS  := $(wildcard tests/*.h)
TESTS      := $(patsubst tests/%.cpp,build/tests/%,$(TEST_SRCS))

# ---------------------------------------------------------------- calculator
NSPIRE_GXX := nspire-g++
GENZEHN    := genzehn
MAKE_PRG   := make-prg
ARM_COMMON := -std=c++11 -marm -Wall -Wextra -fno-exceptions -fno-rtti -Isrc -MMD -MP
ARM_REL    := $(ARM_COMMON) -O2
ARM_DBG    := $(ARM_COMMON) -O0 -g -DRG_DEBUG
ZEHNFLAGS  := --name "$(EXE)" --author "Retro Gridiron 32" --version 1 \
              --notice "Original football game for the TI-Nspire CX II" \
              --uses-lcd-blit true --240x320-support true

REL_OBJS   := $(patsubst src/%.cpp,build/arm/%.o,$(GAME_SRCS))
DBG_OBJS   := $(patsubst src/%.cpp,build/debug/%.o,$(GAME_SRCS))

# ---------------------------------------------------------------- host (PC)
HOST_CXX   ?= g++
HOST_FLAGS := -std=c++11 -O2 -g -Wall -Wextra -Isrc -MMD -MP
HOST_LIBS  := -lm
HOST_DIR   := build/host
ifeq ($(RG_SDL2),1)
HOST_FLAGS += -DRG_SDL2 $(shell sdl2-config --cflags)
HOST_LIBS  += $(shell sdl2-config --libs)
HOST_DIR   := build/host-sdl
endif
HOST_OBJS  := $(patsubst src/%.cpp,$(HOST_DIR)/obj/%.o,$(LIB_SRCS))

PYTHON     ?= python3

.PHONY: all release debug test host tour bench zip clean check-sdk test-arm tour-arm check-armv5 \
        assets check-assets test-tools screenshots

all: release

release: check-sdk dist/$(EXE).tns

debug: check-sdk build/debug/$(EXE).tns

check-sdk:
	@command -v $(NSPIRE_GXX) >/dev/null 2>&1 || { \
	  echo "nspire-g++ not found: install the Ndless SDK (see INSTALL.md) or set NDLESS_SDK=..."; exit 1; }
	@command -v $(GENZEHN) >/dev/null 2>&1 || { echo "genzehn not found in $(NDLESS_SDK)/bin"; exit 1; }

build/arm/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(NSPIRE_GXX) $(ARM_REL) -c $< -o $@

build/debug/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(NSPIRE_GXX) $(ARM_DBG) -c $< -o $@

build/arm/$(EXE).elf: $(REL_OBJS)
	$(NSPIRE_GXX) $^ -o $@

build/debug/$(EXE).elf: $(DBG_OBJS)
	$(NSPIRE_GXX) $^ -o $@

# .elf -> Zehn -> .tns with the Ndless resource loader in front (as the SDK template does)
dist/$(EXE).tns: build/arm/$(EXE).elf
	@mkdir -p dist
	$(GENZEHN) --input $< --output build/arm/$(EXE).tns.zehn $(ZEHNFLAGS)
	$(MAKE_PRG) build/arm/$(EXE).tns.zehn $@
	@rm -f build/arm/$(EXE).tns.zehn
	@ls -l $@

build/debug/$(EXE).tns: build/debug/$(EXE).elf
	$(GENZEHN) --input $< --output build/debug/$(EXE).tns.zehn $(ZEHNFLAGS)
	$(MAKE_PRG) build/debug/$(EXE).tns.zehn $@
	@rm -f build/debug/$(EXE).tns.zehn
	@ls -l $@

# ---------------------------------------------------------------- host rules
$(HOST_DIR)/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_FLAGS) -c $< -o $@

$(HOST_DIR)/rg32: $(HOST_OBJS) $(HOST_DIR)/obj/main.o
	$(HOST_CXX) $^ -o $@ $(HOST_LIBS)

host: $(HOST_DIR)/rg32

# unit tests always use the headless host build
build/tests/%: tests/%.cpp $(TEST_HDRS) $(patsubst src/%.cpp,build/host/obj/%.o,$(LIB_SRCS))
	@mkdir -p build/tests
	$(HOST_CXX) -std=c++11 -O2 -g -Wall -Wextra -Isrc $< $(filter %.o,$^) -o $@ -lm

build/host/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(HOST_CXX) -std=c++11 -O2 -g -Wall -Wextra -Isrc -MMD -MP -c $< -o $@

test: $(TESTS)
	@fail=0; for t in $(TESTS); do \
	  (cd build/tests && ./$$(basename $$t)) || fail=1; \
	done; \
	if command -v $(PYTHON) >/dev/null 2>&1; then \
	  $(PYTHON) tests/asset_converter_tests.py || fail=1; \
	  $(PYTHON) tools/asset_converter.py check >/dev/null || { echo "generated asset files are stale: run make assets"; fail=1; }; \
	else echo "($(PYTHON) not found: skipped the asset converter tests)"; fi; \
	if [ $$fail -ne 0 ]; then echo "SOME TESTS FAILED"; exit 1; else echo "ALL TEST SUITES PASSED"; fi

# ---------------------------------------------------------------- assets
assets:
	$(PYTHON) tools/asset_converter.py build

check-assets:
	$(PYTHON) tools/asset_converter.py check

test-tools:
	$(PYTHON) tests/asset_converter_tests.py

# the tour's 48 screens as 640x480 PNGs for the documentation
screenshots: tour
	$(PYTHON) tools/asset_converter.py screenshots build/tour screenshots --scale 2

build/tools/tour: tools/tour.cpp $(patsubst src/%.cpp,build/host/obj/%.o,$(LIB_SRCS))
	@mkdir -p build/tools
	$(HOST_CXX) -std=c++11 -O2 -g -Wall -Wextra -Isrc $< $(filter %.o,$^) -o $@ -lm

tour: build/tools/tour
	@mkdir -p build/tour
	cd build/tour && ../tools/tour .

bench: $(HOST_DIR)/rg32
	cd $(HOST_DIR) && ./rg32 --bench

# ---------------------------------------------------------------- ARM926 emulation (optional)
# Same CPU class as the CX II (ARMv5TE, no FPU), run under qemu user mode with Linux
# libc instead of the Nspire OS: it checks the game code, not the Ndless platform layer.
ARMV5_CXX   ?= arm-linux-gnueabi-g++
QEMU_ARM    ?= qemu-arm
QEMU_FLAGS  ?= -cpu arm926 -L /usr/arm-linux-gnueabi
ARMV5_FLAGS := -std=c++11 -O2 -march=armv5te -mtune=arm926ej-s -marm -mfloat-abi=soft \
               -Wall -Wextra -fno-exceptions -fno-rtti -Isrc -MMD -MP
ARMV5_OBJS  := $(patsubst src/%.cpp,build/armv5/obj/%.o,$(LIB_SRCS))
ARMV5_TESTS := $(patsubst tests/%.cpp,build/armv5/tests/%,$(TEST_SRCS))

check-armv5:
	@command -v $(ARMV5_CXX) >/dev/null 2>&1 && command -v $(QEMU_ARM) >/dev/null 2>&1 || { \
	  echo "needs $(ARMV5_CXX) and $(QEMU_ARM) (Debian/Ubuntu: g++-arm-linux-gnueabi qemu-user)"; exit 1; }

build/armv5/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(ARMV5_CXX) $(ARMV5_FLAGS) -c $< -o $@

build/armv5/tests/%: tests/%.cpp $(TEST_HDRS) $(ARMV5_OBJS)
	@mkdir -p build/armv5/tests
	$(ARMV5_CXX) $(ARMV5_FLAGS) $< $(ARMV5_OBJS) -o $@ -lm

build/armv5/tour: tools/tour.cpp $(ARMV5_OBJS)
	$(ARMV5_CXX) $(ARMV5_FLAGS) $< $(ARMV5_OBJS) -o $@ -lm

test-arm: check-armv5 $(ARMV5_TESTS)
	@fail=0; for t in $(ARMV5_TESTS); do \
	  (cd build/armv5/tests && $(QEMU_ARM) $(QEMU_FLAGS) ./$$(basename $$t)) || fail=1; \
	done; \
	if [ $$fail -ne 0 ]; then echo "SOME ARM TESTS FAILED"; exit 1; else echo "ALL TEST SUITES PASSED ON ARM926"; fi

tour-arm: check-armv5 build/armv5/tour
	@mkdir -p build/armv5/tour-out
	cd build/armv5/tour-out && $(QEMU_ARM) $(QEMU_FLAGS) ../tour .

zip:
	@mkdir -p dist
	rm -f dist/$(EXE)-src.zip
	cd .. && zip -qr RetroGridiron32/dist/$(EXE)-src.zip RetroGridiron32 \
	  -x 'RetroGridiron32/build/*' 'RetroGridiron32/dist/*' '*.o' '*.d' '*.tns.zehn' '*/__pycache__/*'
	@ls -l dist/$(EXE)-src.zip

clean:
	rm -rf build/arm build/debug build/host build/host-sdl build/tests build/tools build/tour build/armv5
	rm -f dist/$(EXE).tns

-include $(REL_OBJS:.o=.d) $(DBG_OBJS:.o=.d) $(HOST_OBJS:.o=.d) $(HOST_DIR)/obj/main.d $(ARMV5_OBJS:.o=.d)
