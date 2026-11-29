# Dungeon backtracking: verified local candidate

## Revision and scope

Built from `main` at `66a09912e81d3d5b088036097d1ecc4280cb68fc`, with the local
dungeon-backtracking changes described by the design and completed plan in
`docs/superpowers/`. The root agent owns final review, the direct-main commit,
publication, and clean remote CI. No commit, push, reset, or historical rewrite
was performed by the implementer. Remote clean CI for this candidate is pending
publication; local results below are complete.

The preserved recovery reference is `wip-main` at
`322898e3d15ae31e330eff7bd1aaaa1a390ea40d`. Its old room-level chest flags and
dead-slot flags were unsuitable for current independent evidence/treasure chests
and split-enemy children. This recovery uses coordinate mutations and complete
actors instead of merging that old implementation.

Ordinary campaign UP returns one floor; B1 UP exits. All three to six floors are
remembered for the expedition. Six 420-byte records preserve opened chests,
consumed-potion floor variants, freed cages, all ten 16-byte monster records,
dungeon RNG, and the queen evidence flag. Return visits do not repeat floor-intro
rewards. Queen guidance reflects whether the queen is alive or the friend still
needs freeing. The cache resets on entry and every expedition ending; a portal
can start deep and generate an earlier unvisited floor on ascent.

Save v6 remains 172 bytes, Extra remains 153 bytes, and no SRAM format is added.
Hell, Moon Deep, pit exits, the eight-core story, salvage/mining, bounties,
99-wave space arena, flagship, station contracts, 19 guide pages, and serial
diagnostic remain in the current game. Unopened bag loot keeps its existing
timing-sensitive RNG and probabilities. Restoring dungeon RNG prevents floor
generation from restarting that stream; it does not freeze future bag loot.

## Cartridge and memory evidence

Built with the official GBDK-2020 **4.5.0** Linux toolchain. The acquired archive
SHA256 was `d7857a5f6d135ee4c249043ca26aad9f2ec8ab5d4106d97720d404114f42605c`.
Baseline objects were reused incrementally; header dependents rebuilt normally.

| Budget | Baseline | Candidate |
| --- | ---: | ---: |
| Fixed globals end | CBE3 | CBE5 |
| Stack room below D000 | 1,053 bytes | **1,051 bytes** |
| Bank 0 remaining | 35 bytes | **35 bytes** |
| Bank 5 remaining | 427 bytes | **638 bytes** |
| Bank 37 remaining | 12,823 bytes | **11,486 bytes** |
| New bank-3 cache | 0 | **2,520 bytes, D400..DDD7** |

All ROM banks fit 16 KiB and the hard 1,024-byte stack gate passes. Fleet scratch
at bank 3 D000..D23F and text/Hive in bank 6 retain their allocations. The cache
adds two fixed-RAM bytes; the clue byte is shared rather than duplicated.

Retail `bugstar.gbc` SHA256:
`e984e8a0e7231b88492bbfd50a1cacf2c33a5c15092c675a4b1f22817505cf57`.
The 8-MiB CGB-only MBC5 rumble/battery header and both checksums pass. A real PyBoy
retail boot exercised title input for 420 frames with 14 screen colors.

The existing compiler warnings remain visible. The new caption ternary produces
one additional SDCC warning 110 (optimizer changed conditional flow); its living
queen, defeated queen, and freed-friend branches are covered by runtime tests.
There are no compiler errors, bank overflows, or suppressed memory gates.

## Host and emulator verification

All **22 current CI host commands** passed, and root independently reran them.
They include save/menu serialization, story continuity, 256-world quest/direction
checks, current space/arena/courier/salvage/mining/bounty systems, and link codec.
Existing dungeon tests cover 36,864 generated floors (5,120 labyrinths and 8,192
queens), 20,480 pit rosters plus split combat, and 2,048 queen-memory scenarios.

The new production-code fixture uses eight separate WRAM arrays and full outside
allocation canaries. It passes all six complete records and **43,058 bank
switches**, independent same-room chest rewards/evidence, full-bag retention,
both consumed-potion variants, reused child slots, complete actors/RNG, six
reward-bearing intro events, queen/cage state, first-portal ascent, bounds, and
stair latching. A second fixture executes the actual `dungeon_run` caller and
verifies entry and **EXIT/FAINT/WIN/TITLE/PORTAL** cleanup ordering. The actual
bite test covers freed-cage reward uniqueness. These host cases cover DG_WIN;
the emulator scenario below deliberately leaves the friend pending.

`make dungeon-test-rom` reuses every retail object except `main.o`, compiled with
the existing `TEST_DUNGEON` and `TEST_LVL=12` entry options. It creates a separate
test ROM plus full symbols. Its SHA256 is
`ae4d9cface974269d2182f2b355dc37dd7ec7f15cc5718be7db308f407178c38`.
PyBoy **2.9.0** executed **6,920 frames**, **five expeditions**, **27 floor
entries**, and **12 exact map/actor/dungeon-RNG/clue restores**. Root independently
rebuilt the target and reran the final script with the same results and hashes.

Actual cartridge buttons and instructions performed chest bites/rewards, ordinary
travel through all six floors, queen defeat and return with the cage pending,
save/guide menus, normal exit, faint, title exit, portal exit/re-entry, and ascent
to an earlier unvisited floor. Intro calls occurred only on the 15 first entries;
queen evidence ran once. Full bank-3 lower and upper canaries passed.

The fixture controls player position/health and isolates a stair-latch idle window
from monster knockback. It sets up a low-HP queen away from the cage, then uses a
real A bite. It waits for actual sampled button edges and gameplay attack ticks,
and requires the same trip, B6, and queen kind while awaiting defeat. It does not
skip game instructions or replace dungeon logic. These are controlled emulator
regressions, not a claim of an unassisted playthrough or physical-console testing.

Genuine framebuffers show the defeated-queen pending-cage caption and the updated
**IN A DUNGEON**, page **6/19**, guide. The required CI emulator step uploads these
screens and structured results. The test ROM is excluded from retail artifacts.

The separate unchanged serial diagnostic also built with valid header/bank gates.
Two independently running linked GBC emulators both reached LINKED/BOTH READY at
1,788 frames. This is emulator serial evidence, not a physical cable test.

## Reproduction and remaining work

```sh
ASAN_OPTIONS=detect_leaks=0 python3 tools/check_dungeon_memory.py
make -j2 GBDK_HOME=/opt/gbdk
python3 tools/check_rom_header.py bugstar.gbc
make dungeon-test-rom GBDK_HOME=/opt/gbdk
python tools/check_dungeon_memory_emulator.py test_dungeon.gbc smoke/dungeon
```

The ASan option disables LeakSanitizer only for the local ptrace environment;
address/undefined-behavior sanitizers remain active. CI uses its normal sanitizer
environment and installs the pinned GBDK version before building.

**Remaining recovery work:** `SHORT`/`SHUP` two-floor travel and special art remain
unported. The current art was retained in full. Any later shortcut recovery needs
separate endpoint, arrival-tile, reward, memory, and visual gates against this
implementation. Do not merge the old WIP wholesale. Preserve the historical ref,
review this candidate, publish by ordinary fast-forward to main, and verify clean
remote CI before describing the release as published.
