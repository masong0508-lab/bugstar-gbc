# Dungeon Backtracking Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Root explicitly requested inline execution without subagents or commits.

**Goal:** Let players climb back through all six campaign floors without resetting rewards, objects, or monsters.

**Architecture:** Regenerate deterministic geometry and restore coordinate mutations, complete actors, RNG, and clue state from six records in WRAM bank 3. ROM bank 37 owns cache/travel logic; bank 5 keeps small scene hooks. Existing SRAM formats and non-campaign modes are unchanged.

**Tech Stack:** GBDK-2020 4.5.0 C, Python host harnesses with ASan/UBSan, PyBoy 2.9.0.

**Spec:** `docs/superpowers/specs/2026-11-29-dungeon-backtracking-design.md`

**Preserved reference:** `wip-main` at
`322898e3d15ae31e330eff7bd1aaaa1a390ea40d`. `SHORT`/`SHUP` special art and two-floor
travel remain separate, unported work; no existing art is removed.

**Review clarification:** Restore only the dungeon RNG to avoid restarting its
stream during regeneration. Keep `loot_chest`'s existing timing-sensitive RNG and
reward probabilities; unopened future loot is not frozen. Opened objects and
consumed rewards cannot pay again during the expedition.

## Global Constraints

- Six 420-byte records in WRAM bank 3 D400..DDD7; never touch fleet D000..D23F.
- Preserve at least 1024 stack bytes and every 16-KiB ROM-bank limit.
- Keep Save version 6 (172 bytes), Extra (153 bytes), all story/reward systems, and 19 guide pages.
- Ordinary campaign stairs only; Hell/Moon/pit escape semantics unchanged.
- No commits, pushes, PRs, subagents, or edits to the root-owned AGENTS.md.

## Review Focus

- First portal entry at B6 followed by ascent must generate uncached B5 normally (Task 1).
- Reused monster slots must preserve children and not repay original enemies (Task 1).
- Bank-switch early exits must restore bank 1 without touching text/Hive/fleet (Task 1).
- A queen defeated before ascent must stay dead; a freed cage cannot repay friends (Task 1).
- Menus and title/load/new expeditions must not expose stale floor records (Tasks 1 and 3).

## File responsibilities

- Modify `src/dungeon_gen.c`, `src/dungeon_int.h`, `src/dungeon.h`, `src/dungeon.c`, `src/wram.h`: cache and travel.
- Create `tools/check_dungeon_memory.py`; adapt `tools/check_dungeon_spawn_runtime.py`: production-code regression tests.
- Modify `tools/make_guide.py`, generated `src/guide_pages.h`, `.github/workflows/build.yml`: instructions and required regression gate.
- Create `tools/check_dungeon_memory_emulator.py`: controlled real-ROM travel/save/menu checks, using symbols and PyBoy. Add `make dungeon-test-rom` and a required CI emulator gate; upload framebuffers/results, keeping the test ROM separate from retail artifacts.
- Record exact evidence in `.superpowers/sdd/dungeon-backtracking` and a final project progress note.

### Task 1: Cache and ordinary two-way stairs

**Interfaces:** Produce the six banked interfaces in the spec. `dg_travel` consumes existing DG results and returns whether to continue. `dg_stair_step` consumes a metatile and the scene's existing latch. `dg_make_floor` exposes `dg_revisit` and restores shared `dg_clue_seen`.

- [x] Write the runtime regression harness using actual generation, bite, floor-intro, and travel functions. Give each WRAM bank its own array and verify canaries outside the exact cache/map/scratch ranges.
- [x] Run `ASAN_OPTIONS=detect_leaks=0 python3 tools/check_dungeon_memory.py`; observe missing behavior before production changes.
- [x] Implement the record, packed copy/restore, guards, lifetime, and stair helpers in bank 37. Add compile-time capacity and record-size checks, and minimal scene/header hooks.
- [x] Verify two same-room chests retain separate gold/loot rewards; full-bag potions remain; both consumed floor variants survive; complete child/queen actor snapshots and RNG survive; event rewards/clues do not repeat.
- [x] Verify the living queen retains its warning, while a cached defeated queen shows pending-cage guidance without another queen banner or reward; a freed cage reports the friend free.
- [x] Verify all six records, upward/downward round trips, arrival latching, first portal entry, bounds, all reset results, and unchanged Hell/pit exits.
- [x] Run the new harness plus existing dungeon generation/combat and queen-memory tests. Expected: all PASS under ASan/UBSan, with no canary/bank violations.

### Task 2: Player instructions and CI gate

**Interfaces:** Consume Task 1's new ordinary UP behavior. Preserve `GUIDE_N=19` and the guide generator's existing content outside its dungeon page.

- [x] Update the dungeon page to explain UP one floor, B1 exit, and per-trip floor memory; retain 20-column line limits.
- [x] Regenerate the guide and inspect the diff for unrelated asset changes.
- [x] Add `tools/check_dungeon_memory.py` to CI beside the existing dungeon checks.
- [x] Run `python3 tests/guide_page_test.py` and the full current CI host-check sequence plus `make test` and `make link-test`. Expected: all PASS. Retain existing compiler warnings in the report rather than hiding them.

### Task 3: Cartridge and actual emulator verification

**Interfaces:** Consume the complete Task 1/2 source. Symbols resolve fixed-RAM state; PyBoy drives real buttons and inspects banked WRAM, not a replacement simulation.

- [x] Wait for baseline build session 24517 before editing product source; capture baseline boot/header/map evidence.
- [x] Preserve baseline ROM/map, then reuse its objects with `make -j2 BUILD=build_baseline OUT=bugstar.gbc GBDK_HOME=/workspace/scratch/06dea8d5d02d/toolchains/gbdk`; inspect bank/stack output and run the ROM-header check.
- [x] Implement a real-emulator regression script with controlled campaign state. Verify down/up, independent chest memory, actor state, first-visit behavior, menus preserving cache, new-trip reset, and no immediate stair bounce; save genuine framebuffers.
- [x] Run the emulator regression and existing boot smoke; build/run the unchanged serial diagnostic if final shared-source changes require it.
- [x] Record final ROM SHA256, source base plus dirty diff identity, exact memory budgets, test counts, screenshots, and explicitly unported SHORT/SHUP art/travel. Leave all source uncommitted for root review.

## Execution record

Progress, rulings, and the final report live in `.superpowers/sdd/dungeon-backtracking`.
The explicit root execution authorization covers this plan; no additional approval pause is needed.

Completed local evidence and continuation instructions are recorded in
`docs/progress/2026-11-29-dungeon-backtracking.md`. Clean remote CI remains pending
root review and direct-main publication.
