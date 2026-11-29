# Campaign dungeon backtracking

## Intent and scope

Recover ordinary two-way dungeon stairs and remembered floors from the preserved
WIP without importing its older combat, story, art, or save code. The preserved
reference is `wip-main` at `322898e3d15ae31e330eff7bd1aaaa1a390ea40d`; it remains
untouched. The owner has
authorized direct-main continuation; the root agent owns review and publication.
This implementation makes no commits or remote changes.

The current campaign has three to six floors. DOWN advances one floor. UP returns
one floor, and UP on B1 leaves the dungeon. Every campaign floor remains remembered
for the whole expedition. Hell, Moon Deep, and the city pit keep their current
escape behavior. `SHORT`/`SHUP` two-floor shortcut stairs and their special art are separate,
unported work, not a prerequisite for this change.

## State and memory contract

Use six 420-byte records in WRAM bank 3 at D400..DDD7, with a compile-time bound
against E000. Each record contains a 256-byte grid (two bits per map coordinate),
all ten complete 16-byte `Mon` records, a two-byte RNG, a clue flag, and a visited
flag. Fleet drawing owns bank 3 D000..D23F and must remain untouched. Bank 6 is
already occupied by text at D000..D36F and Hive above D370.

At stair departure, pack four bank-1 map cells into one local byte before switching
to bank 3. Zero represents unmodified/closed objects, one represents an opened
chest or freed cage, two a FLOOR tile, and three a FLOOR2 tile. On regeneration,
apply one only to a base chest/cage and apply two/three only to a base potion.
Ordinary generated floor cells are unchanged. This preserves each chest and the
exact floor variant left by a consumed potion without changing action-time code.
Never copy between two switchable-bank pointers under one selected bank. Fixed-RAM
`Mon` arrays may be copied directly. Every cache path returns with bank 1 selected.

Capture complete monsters, including dead slots, split children, queen brood,
health, positions, and AI state. Restore the dungeon RNG so regeneration does not
restart its stream. Unopened bag loot retains its separate, timing-sensitive RNG
and existing probabilities; this feature guarantees remembered opened/consumed
objects and no repeated payouts, not fixed future loot outcomes. Restore the
existing queen clue flag. Run `floor_intro` only on a
floor's first entry, preventing repeated healing, potion, gold, or XP events.
The existing Save/Extra formats, all reward counters, and eight-core story remain
unchanged. A freed cage must never award another friend on a cached return.

Reset the cache at campaign entry and after every expedition result: exit, portal,
faint, victory, and title. A save/load starts a fresh expedition as it already does.
A first portal entry at a deeper floor leaves earlier floors unvisited; they are
generated normally if the player climbs to them. There is no eviction. New
expeditions remain replayable; duplicate-reward prevention applies within a trip.

## Interfaces and files

`src/dungeon_gen.c` (ROM bank 37) owns the cache and these banked functions:

- `void dg_trip_reset(void)`: invalidate all six records and arrival/revisit state.
- `void dg_floor_left(void)`: capture the current valid campaign floor.
- `UINT8 dg_travel(UINT8 result)`: validate UP/DOWN, capture, change depth, and
  select the arrival side; return one only when another floor should run.
- `UINT8 dg_stair_step(UINT8 tile, UINT8 *was_on)`: preserve the stair latch and
  return a DG result only after leaving the arrival tile and stepping on a stair.
- `void dg_floor_intro(void)`: show floor/queen guidance from restored state and
  run the existing introduction/reward function once. A defeated queen gets no
  living-queen banner; a closed cage gets a reminder to bite it. Use existing
  WRAM text scratch for the caption instead of increasing the scene's stack.
- `void dg_make_floor(void)`: retain current generation, then restore a remembered
  floor and place an ascending player on its DOWN stair.

`src/dungeon_int.h` declares these interfaces, a revisit byte, and the existing
clue byte (shared rather than duplicated). Arrival state is one private byte.
`src/dungeon.h` appends DG_UP without renumbering existing results. Small hooks in
`src/dungeon.c` preserve combat and call these functions. `src/wram.h` documents
the allocation. Update the existing dungeon guide page, retaining all 19 pages.

## Alternatives considered

The WIP room-level chest bits lose unopened reward chests, and its dead-slot bits
can resurrect a rewarded parent when a child reused its slot. Full 1024-byte maps
plus monsters do not fit six records in the available bank-3 tail. Coordinate
packing plus full actors fits, preserves every current mutation, and requires no
new SRAM format. This is the authorized approach.

## Verification and limits

Add a runtime fixture using actual production functions, eight independent WRAM
arrays, and canaries for fleet scratch, the map, text, and Hive. Cover six records,
independent chest rewards, full-bag potions and both floor variants, reused actor
slots, first-entry rewards/clue, queen/cage completion, travel bounds, portal
starts, reset, and stair latching. Keep existing generator and full CI checks.
Build with pinned GBDK 4.5.0, enforce every 16-KiB ROM bank and at least 1024 bytes
of fixed-RAM stack headroom, and exercise real PyBoy travel and menu restoration.
Baseline is main 66a09912e81d3d5b088036097d1ecc4280cb68fc: 1053 stack bytes,
427 ROM-bank-5 bytes free, and 12823 ROM-bank-37 bytes free. Physical hardware
verification is outside this emulator-backed change.
