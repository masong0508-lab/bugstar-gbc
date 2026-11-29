#ifndef WRAM_H
#define WRAM_H
/* The GBC's work RAM is 32 KB: C000-CFFF is always there, and D000-DFFF shows one of 7 banks (SVBK, 1..7).
   The game's variables and the stack live in C000-CFFF (the stack starts at D000 and grows down: see the Makefile's
   -Wl-g.STACK=0xD000; tools/check_banks.py checks the variables leave it room). The big buffers sit at fixed places in
   WRAM bank 1, which is always the one selected, so they cost the always-there RAM nothing:
     D000  the bug canvas (bug.c)            1824
     D720  the fades' palette copies (fx.c)   256
     D820  a dungeon floor map (dungeon.c)   1024
     DC20  the stars of space (space.c)       512
     DE20  the bug creator's second scratch   480  (WRAM_MAKE2)
   WRAM banks 2..7: see the bank map below. Switch with wram_bank(n), and switch back to 1 before anything above is used.
   Nothing in an interrupt touches these. */
#ifdef __SDCC
#include <gb/gb.h>
#define WRAM_AT(addr, type) ((type *)(addr))
#define wram_bank(n) (SVBK_REG = (n))
#define BUG_TILE(f, c) ((unsigned char *)0xD000 + ((unsigned int)((f) * 11 + (c)) << 5))   /* the 32 bytes of frame f, cell c; bank WB_BUGTILES must be selected (11 = BUG_MAXCELL, checked in bugbuild.c) */
#else
static unsigned char wram_host[4096];                    /* (the PC host tests: a plain array instead) */
#define WRAM_AT(addr, type) ((type *)(wram_host + ((addr) - 0xD000)))
#define wram_bank(n)
static unsigned char wram_host_bt[2 * 11 * 32];          /* (host tests: its own array, so it does not overlap the canvas) */
#define BUG_TILE(f, c) (wram_host_bt + (((f) * 11 + (c)) << 5))
#endif
#define WRAM_BPX   0xD000
#define WRAM_MAKE  0xD720   /* the bug creator's scratch (bigbug.c, bugmake.c): shares the fades' copies, which are never in use while it runs */
#define WRAM_FADE  0xD720
/* Kart World reuses the 256-byte fade palette scratch only while racing.
   The fade driver is idle between kart_race's road_start/road_stop.
   Store temporary scanline values (144 bytes), reverse curves (16 bytes),
   and palette words (24 bytes) here. The STAT ISR still reads its separate
   road_scx[] in always-mapped C000 memory, never switchable WRAM. */
#define WRAM_KART_TAB   WRAM_FADE
#define WRAM_KART_REV   (WRAM_FADE + 144)
#define WRAM_KART_PAL   (WRAM_FADE + 160)
#define WRAM_KART_END   (WRAM_FADE + 184)
#define WRAM_DMAP  0xD820
#if WRAM_KART_END > WRAM_DMAP
#error Kart World staging overlaps the dungeon map
#endif
#define WRAM_STARS 0xDC20
#define WRAM_MAKE2 0xDE20
#define WRAM_TXT   0xDE20   /* transient text scratch (480 bytes; shares WRAM_MAKE2, which only the bug creator uses). Build a message, say it, done: never keep it across a call that can open the creator. */
/* WRAM bank map (D000-DFFF window; bank 1 is always selected, so every function that switches must switch back to 1 before it returns):
     1  the fixed buffers above
     2  wild.h XA (D000: kills, bank, visits...) + life.c animals (D100)       - nothing else may use bank 2
     3  WB_SCRATCH: fleet.c ship drawing (D000..D23F); campaign floor memory D400..DDD7
     4  WB_ARENA:   fleet_battle.c arena (D000)
     5  WB_BUGTILES: bug_set's sprite tiles (D000, 704 bytes)
     6  textsoft.c shadow D000..D36F; BUG HIVE D370..DFFF (hive_int.h)
     7  fleet.c save block (D000) + wingmen (D100) */
#define WB_BUGTILES 5   /* bank 5: the bug's cut sprite tiles, 2 frames x 11 cells x 32 bytes = 704 at D000 (bugbuild.c writes, bugspr.c uploads) */
#define WB_SCRATCH 3
#define WB_ARENA   4
#define WB_DG_CACHE 3
#define WRAM_DG_CACHE 0xD400   /* six 420-byte campaign records; keep clear of fleet drawing through D23F */
#endif
