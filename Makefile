# BUGSTAR GBC - GBDK-2020. Build: make   (needs GBDK_HOME, e.g. /opt/gbdk)
GBDK_HOME ?= /opt/gbdk
LCC = $(GBDK_HOME)/bin/lcc
# -Wm-yC: GBC only. -Wm-yt0x1E: MBC5+RUMBLE+RAM+BATTERY. -Wm-yo512: 512 ROM banks = 8 MB, the most MBC5 can do. -Wm-ya4: 32K SRAM
# (GBDK banked calls reach banks 1..255; banks 256..511 are for data, switched with SWITCH_ROM_MBC5_8M)
# -Wl-g.STACK=0xD000: the stack tops out at D000, so all of WRAM D000-DFFF (7 banks) is free for big buffers (src/wram.h)
FLAGS = -Wm-yC -Wm-yt0x1E -Wm-yo512 -Wm-ya4 -Wm-yn"BUGSTAR" -Wl-g.STACK=0xD000 -Wl-g_hvs=0xD370 -Wl-g_hv_map=0xD600 -Wl-g_hv_vis=0xDA00 -Wl-g_hv_que=0xDE00 -Wl-g_hv_dq=0xDF00 -Wl-g_hvd=0xDF40
# Each .c compiles to its own object in build/ (make -j2 builds two at once, and only what changed is rebuilt).
# Test builds go to their own folder and ROM: make DEFS="-DTEST_SPACE" BUILD=build_test OUT=test.gbc
DEFS ?=
BUILD ?= build
OUT ?= bugstar.gbc
SRCS = $(wildcard src/*.c)
OBJS = $(SRCS:src/%.c=$(BUILD)/%.o)
HDRS = $(wildcard src/*.h)
all: $(OUT)
# which headers each object needs (tools/deps.py follows the #includes), so a header change rebuilds only the files that use it
$(BUILD)/deps.mk: $(SRCS) $(HDRS) tools/deps.py
	@mkdir -p $(BUILD)
	python3 tools/deps.py $(BUILD) > $@
-include $(BUILD)/deps.mk
$(BUILD)/%.o: src/%.c
	@mkdir -p $(BUILD)
	$(LCC) $(FLAGS) $(DEFS) -c -o $@ $<
$(OUT): $(OBJS)
	$(LCC) $(FLAGS) -Wl-m -o $@ $(OBJS)
	python3 tools/check_banks.py $(basename $(OUT)).map
	-python3 tools/ram_report.py $(basename $(OUT)).map
clean:
	rm -rf build build_* host_test bugstar.gbc test*.gbc *.map *.sym *.noi *.lst *.ihx *.o *.asm
# Regenerate the title art (needs python3 + numpy + pillow); the generated src/title_art.* are committed.
# Regenerate the bug part art (src/bugparts.c, tools/bugparts_check.png); needs python3 (+ pillow for the PNG).
bug:
	python3 tools/make_bug.py
art:
	python3 tools/make_title.py && python3 tools/img2gbc.py
# Regenerate the font + UI tiles (src/font.c, src/font.h, tools/font_check.png); needs python3 (+ pillow for the PNG).
font:
	python3 tools/make_font.py
# Runs the save/menu logic on the PC against a fake SRAM (needs only gcc).
test:
	gcc -std=gnu99 -O0 -w -fno-builtin -Itests/stub -Isrc '-DSRAM=(sram_buf+stub_bank*8192)' '-DRAM_ON()=' '-DRAM_OFF()=' '-DRAM_BANK(b)=(stub_bank=(b))' -include tests/pre.h tests/host_test.c src/input.c src/save.c src/save_guard.c src/rumble.c src/econ.c src/menus.c src/util.c src/text.c src/textsoft.c src/font.c src/hud.c src/dialog.c src/sysmenu.c src/spell.c src/bug.c src/bugbuild.c src/bugparts.c src/traits.c -Wl,--wrap=tr_hp -o host_test && ./host_test && echo "host tests: ALL OK"
loot-test:
	@mkdir -p build
	gcc -std=c11 -O1 -g -fpack-struct=1 -ffunction-sections -fdata-sections -Wl,--gc-sections \
	  -fsanitize=address,undefined -fno-sanitize-recover=all -Itests/stub -Isrc \
	  tests/loot_test.c src/util.c src/traits.c -o build/loot_test
	./build/loot_test
# Link packet/Ready parser on the host (no GBDK or emulator needed).
link-test:
	@mkdir -p build
	gcc -std=c99 -O1 -Wall -Wextra -Werror -fsanitize=undefined \
	  tests/link_proto_test.c src/link_proto.c -o build/link_proto_test
	./build/link_proto_test
# Real dungeon regression entry: reuse every retail object except main.o.
# Keep its ROM/symbols separate; only bugstar.gbc is the retail artifact.
dungeon-test-rom: $(OUT)
	@mkdir -p build_dungeon_test
	$(LCC) $(FLAGS) -DTEST_DUNGEON -DTEST_LVL=12 -c -o build_dungeon_test/main.o src/main.c
	$(LCC) $(FLAGS) -Wl-m -Wl-j -o test_dungeon.gbc $(foreach obj,$(OBJS),$(if $(filter $(BUILD)/main.o,$(obj)),build_dungeon_test/main.o,$(obj)))
	python3 tools/check_banks.py test_dungeon.map
	python3 tools/check_rom_header.py test_dungeon.gbc
# Diagnostic ROM links only the tiny cable path + font, NEVER the campaign.
# The full source wildcard previously pushed bank 0 over its 16-KiB ceiling.
# Keep it test-only, separate objects and zero default ROM/WRAM overhead.
link-rom:
	@mkdir -p build_link
	$(LCC) $(FLAGS) -DTEST_LINK -c -o build_link/link_diag.o src/link_diag.c
	$(LCC) $(FLAGS) -DTEST_LINK -c -o build_link/link_proto.o src/link_proto.c
	$(LCC) $(FLAGS) -DTEST_LINK -c -o build_link/link_cable.o src/link_cable.c
	$(LCC) $(FLAGS) -DTEST_LINK -c -o build_link/font.o src/font.c
	# The retail image reserves WRAM by naming _hvs/_hv_map/etc in game
	# object files. Standalone link test must omit those undefined symbols.
	$(LCC) $(filter-out -Wl-g_%,$(FLAGS)) -Wl-m -o link.gbc build_link/link_diag.o build_link/link_proto.o build_link/link_cable.o build_link/font.o
	python3 tools/check_banks.py link.map
.PHONY: all clean art bug font test loot-test link-test link-rom dungeon-test-rom
