#!/usr/bin/env python3
"""Exercise real GBC dungeon return travel with PyBoy and the linked symbols.

Build the existing TEST_DUNGEON entry point with TEST_LVL=12 and lcc -Wl-j,
then run: python tools/check_dungeon_memory_emulator.py test_dungeon.gbc OUTDIR
Only main.o needs that test define; every dungeon/reward/menu object is retail.
The fixture sets up player position, health and a low-HP queen in WRAM. It marks
enemies inactive to isolate the stair latch and a queen fight away from the cage. Actual
buttons and cartridge instructions perform bites, stair travel, saving, menus,
portal use and exits. Hooks observe code entry; they do not skip game code.
The exhaustive separate-bank host test covers additional seeds and split actors.
"""
from pathlib import Path
import argparse
import hashlib
import io
import json
import re

from pyboy import PyBoy


class Campaign:
    # GBDK 4.5's packed v6 layout, also checked by the save/host regression suite.
    SV = {"seed": (6, 4), "zone": (10, 1), "level": (11, 2),
          "hp": (13, 2), "mp": (15, 2), "gold": (17, 4),
          "friends": (72, 1), "potions": (74, 1), "cores": (76, 1)}

    def __init__(self, rom, out):
        self.out = out
        out.mkdir(parents=True, exist_ok=True)
        self.symbols = {}
        for line in rom.with_suffix(".noi").read_text().splitlines():
            m = re.match(r"DEF (\S+) (?:0x)?([0-9A-Fa-f]+)$", line)
            if m:
                self.symbols[m[1]] = int(m[2], 16)
        assert "_dg_floor_intro" in self.symbols, "Build with lcc -Wl-j for full symbols"
        self.boy = PyBoy(str(rom), window="null", sound_emulated=False,
                         cgb=True, ram_file=io.BytesIO(bytes(32768)))
        self.boy.set_emulation_speed(0)
        self.frames = self.trips = self.ticks = self.restores = self.clues = 0
        self.entries, self.captions, self.events = [], [], []
        self.saved, self.calls = {}, {}
        self.quiet_on_entry = False
        self.fresh = False
        self.hook("_dungeon_run", self.trip)
        self.hook("_dg_make_floor", self.generate)
        self.hook("_dg_floor_left", self.leave)
        self.hook("_dg_floor_intro", self.enter)
        self.hook("_dg_stair_step", self.step)
        self.hook("_dlg_say", self.caption)
        self.hook("_floor_intro", lambda: self.events.append((self.trips, self.depth())))
        self.hook("_boss_evidence", self.evidence)
        for name in ("_sysmenu_run", "_guide_run", "_slot_write", "_portal_set", "_dungeon_won"):
            self.hook(name, lambda name=name: self.calls.__setitem__(name, self.calls.get(name, 0) + 1))

    def hook(self, name, callback):
        value = self.symbols[name]
        self.boy.hook_register(value >> 16, value & 65535, lambda _: callback(), None)

    def addr(self, name):
        return self.symbols[name] & 65535

    def get(self, name, n=1):
        address = self.addr(name)
        return int.from_bytes(bytes(self.boy.memory[address:address + n]), "little")

    def put(self, name, value, n=1):
        address = self.addr(name)
        self.boy.memory[address:address + n] = list(value.to_bytes(n, "little"))

    def sv(self, field, value=None):
        offset, size = self.SV[field]
        address = self.addr("_sv") + offset
        if value is not None:
            self.boy.memory[address:address + size] = list(value.to_bytes(size, "little"))
        return int.from_bytes(bytes(self.boy.memory[address:address + size]), "little")

    def depth(self):
        return self.get("_dg_depth")

    def dmap(self):
        return bytes(self.boy.memory[1, 0xD820:0xDC20])

    def cache(self):
        return bytes(self.boy.memory[3, 0xD400:0xDDD8])

    def state(self):
        address = self.addr("_dg_mon")
        return (self.dmap(), bytes(self.boy.memory[address:address + 160]),
                self.get("_dg_rng", 2), self.get("_dg_clue_seen"))

    def trip(self):
        self.trips += 1
        self.saved.clear()
        self.fresh = True
        if self.trips == 1:
            assert self.sv("seed") == 0x2468ACE1 and self.sv("level") == 12
            self.sv("zone", 3)
            options = self.addr("_opt")
            for offset in (0, 1, 2, 6):  # music, sfx, autosave, hunger
                self.boy.memory[options + offset] = 0
            self.boy.memory[options + 15] = 3  # instant text
            self.boy.memory[3, 0xD240:0xD400] = [0xA7] * 0x1C0
            self.boy.memory[3, 0xDDD8:0xE000] = [0xA7] * 0x228
        self.sv("hp", 200)
        self.sv("mp", 100)

    def generate(self):
        if self.fresh:
            assert not any(self.cache()), "New expedition retained an old floor record"
            self.fresh = False

    def leave(self):
        self.saved[self.depth()] = self.state()

    def enter(self):
        revisited = self.get("_dg_revisit")
        if revisited:
            assert self.depth() in self.saved, "Restored an unvisited floor"
            assert self.state() == self.saved[self.depth()], "Map/actor/RNG/clue changed on return"
            self.restores += 1
        else:
            assert self.depth() not in self.saved, "Forgot a visited floor"
        if self.entries and self.entries[-1][:2] == (self.trips, self.depth() + 1):
            assert self.get("_dg_bx", 2) == self.get("_dg_dn_x") * 16 + 8
            assert self.get("_dg_by", 2) == self.get("_dg_dn_y") * 16 + 12
        self.entries.append((self.trips, self.depth(), revisited))
        if self.quiet_on_entry:
            # After checking the exact restored actor bytes, isolate the latch
            # from ordinary monster knockback during this one idle window.
            self.quiet_monsters()
            self.quiet_on_entry = False

    def quiet_monsters(self, keep=None):
        for actor in range(10):
            if actor != keep:
                self.boy.memory[self.addr("_dg_mon") + actor * 16 + 9] = 0

    def step(self):
        self.ticks += 1

    def caption(self):
        # GBDK 4.5 SM83 ABI enters dlg_say with text pointer in BC.
        # The old hook read a stale text scratch bank before the copy.
        regs = self.boy.register_file
        pointer = regs.B * 256 + regs.C
        value = bytearray()
        for offset in range(112):
            ch = self.boy.memory[(pointer + offset) & 0xFFFF]
            if not ch:
                break
            value.append(ch)
        self.captions.append(value.decode("ascii", errors="replace"))

    def evidence(self):
        self.clues += 1

    def tick(self, count=1):
        assert self.boy.tick(count, render=True, sound=False), "Emulation stopped"
        self.frames += count

    def until(self, predicate, label, limit=2400, dialogue=False, scenario=None):
        for frame in range(limit):
            if scenario is not None:
                assert scenario(), f"Unexpected scenario exit while waiting for {label}"
            if predicate():
                self.boy.button_release("b")
                return
            if dialogue:
                if frame % 20 == 0:
                    self.boy.button_press("b")
                elif frame % 20 == 2:
                    self.boy.button_release("b")
            self.tick()
        self.boy.screen.image.save(self.out / "failure.png")
        raise AssertionError(f"Timed out: {label}; B{self.depth()}, trips {self.trips}, entries {self.entries}")

    def play(self):
        before = self.ticks
        self.until(lambda: self.ticks >= before + 3, "active gameplay", dialogue=True)
        self.tick(2)

    def tap(self, button, settle=8):
        bit = {"right": 1, "left": 2, "up": 4, "down": 8,
               "a": 16, "b": 32, "select": 64, "start": 128}[button]
        self.boy.button_press(button)
        self.until(lambda: self.get("_keys") & bit, f"{button} press sampled", limit=180)
        self.boy.button_release(button)
        self.until(lambda: not self.get("_keys") & bit, f"{button} release sampled", limit=180)
        self.tick(settle)

    def position(self, cell):
        self.put("_dg_bx", (cell % 32) * 16 + 8, 2)
        self.put("_dg_by", (cell // 32) * 16 + 12, 2)

    def safe(self):
        self.position(next(i for i, tile in enumerate(self.dmap()) if tile in (0, 1)))
        self.play()

    def stair(self, tile, expected, new_trip=False):
        self.safe()  # clears the actual arrival latch
        cell = self.dmap().index(tile)
        before = len(self.entries)
        trips = self.trips
        self.position(cell)
        self.until(lambda: len(self.entries) > before, "stair transition", dialogue=True)
        assert self.depth() == expected, (tile, self.depth(), expected)
        assert self.trips == trips + int(new_trip)
        self.play()

    def chest(self, cell):
        # Face left/right from a dry neighbour and let A run the actual bite.
        self.sv("hp", 200)
        grid = self.dmap()
        for delta, direction in ((-1, "right"), (1, "left"), (32, "up"), (-32, "down")):
            neighbour = cell + delta
            if 0 <= neighbour < 1024 and grid[neighbour] in (0, 1):
                self.position(neighbour)
                self.tap(direction, 1)
                break
        else:
            raise AssertionError("No chest approach")
        before = self.sv("gold")
        self.tap("a", 1)
        self.until(lambda: self.dmap()[cell] == 7, "real chest bite", dialogue=True)
        self.play()
        assert self.sv("gold") > before, "Chest did not pay"
        # Dialogue pauses the attack timer. Count actual gameplay iterations,
        # not display frames, before preparing another bite.
        before = self.ticks
        self.until(lambda: self.ticks >= before + 13, "bite cooldown", dialogue=True)

    def menu(self, label):
        count = self.calls.get("_sysmenu_run", 0)
        self.tap("start", 16)
        self.select_command("SYSTEM MENU")
        assert self.calls.get("_sysmenu_run", 0) == count + 1
        self.select_command(label)

    def select_command(self, label):

        # Use the visible item names and actual cursor, not a fixed menu
        # index or box geometry. Bank 0 holds the window's character tiles.
        pattern = re.compile(rb"([\x0a> ])" + re.escape(label.encode("ascii"))
                             + rb"(?=[ \x00\x05]|$)")

        def selected():
            lcdc = self.boy.memory[0xFF40]
            assert lcdc & 0x20, "Pause window not visible"
            start = 0x9C00 if lcdc & 0x40 else 0x9800
            matches = [m[1] for y in range(18)
                       if (m := pattern.search(bytes(self.boy.memory[0, start + y * 32:
                                                                           start + y * 32 + 20])))]
            assert matches, f"Pause item {label!r} not rendered"
            return any(cursor in (b"\x0a", b">") for cursor in matches)

        for _ in range(18):
            if selected():
                self.tap("a", 40)
                return
            self.tap("down")
        raise AssertionError(f"Could not select pause item {label!r}")

    def canaries(self):
        assert bytes(self.boy.memory[3, 0xD240:0xD400]) == bytes([0xA7]) * 0x1C0
        # PyBoy rejects E000 as a banked slice endpoint, even when exclusive.
        # Include DFFF explicitly so the entire 552-byte upper guard is tested.
        upper = bytes(self.boy.memory[3, 0xDDD8:0xDFFF]) + bytes([self.boy.memory[3, 0xDFFF]])
        assert upper == bytes([0xA7]) * 0x228

    def run(self):
        self.play()
        assert self.depth() == 1 and self.get("_dg_floors") == 6
        self.stair(4, 2)
        self.sv("hp", 10)
        self.sv("potions", 1)
        self.tap("start", 12)
        self.select_command("DRINK POTION")
        self.play()
        assert self.sv("hp") > 10 and self.sv("potions") == 0
        self.sv("hp", 200)
        chests = [i for i, tile in enumerate(self.dmap()) if tile == 6]
        assert chests, "Controlled B2 seed must contain a chest"
        opened = chests[0]
        self.chest(opened)
        self.stair(5, 1)
        self.stair(4, 2)
        assert self.dmap()[opened] == 7
        self.position(opened + 32 if self.dmap()[opened + 32] in (0, 1) else opened - 32)
        self.tick(20)
        self.boy.screen.image.save(self.out / "b2-remembered-chest.png")

        # On upward arrival the player remains on DOWN without bouncing.
        self.stair(4, 3)
        self.quiet_on_entry = True
        self.stair(5, 2)
        count = len(self.entries)
        position = (self.get("_dg_bx", 2), self.get("_dg_by", 2))
        self.tick(32)
        assert len(self.entries) == count
        assert (self.get("_dg_bx", 2), self.get("_dg_by", 2)) == position
        assert self.dmap()[self.get("_dg_dn_y") * 32 + self.get("_dg_dn_x")] == 4

        # Saving and the 19-page guide must leave stored floors untouched.
        cache = self.cache()
        writes = self.calls.get("_slot_write", 0)
        self.tap("start", 8)
        self.tap("b", 8)
        self.play()
        self.menu("SAVE")
        assert self.calls.get("_slot_write", 0) == writes + 1
        self.tap("b", 35)
        self.play()
        self.menu("GUIDE")
        assert self.calls.get("_guide_run", 0) == 1
        for _ in range(5):
            self.tap("right")
        self.boy.screen.image.save(self.out / "guide-backtracking.png")
        self.tap("b", 40)
        self.tap("b", 35)
        self.play()
        assert self.cache() == cache

        # Complete six-floor travel, then defeat the real queen and return.
        for depth in range(3, 7):
            self.stair(4, depth)
        assert any("SOMETHING BIG IS BREATHING" in caption for caption in self.captions)
        assert not any(caption.startswith("FLOOR B") for caption in self.captions), "Ordinary floors must not open modal captions"
        self.quiet_monsters(keep=9)
        chests = [i for i, tile in enumerate(self.dmap()) if tile == 6]
        assert chests
        self.chest(chests[0])
        assert self.clues == 1 and self.get("_dg_clue_seen") == 1
        queen = self.addr("_dg_mon") + 9 * 16
        assert self.boy.memory[queen + 4] == 12 and self.boy.memory[queen + 9] == 1
        # A bite also processes the tile after actors. Place this controlled
        # fight on dry floor away from the cage, so victory leaves it pending.
        grid = self.dmap()
        cell = next(i for i in range(33, 990) if all(grid[i + d] in (0, 1)
                    for d in (-33, -32, -31, -1, 0, 1, 31, 32, 33)))
        qx, qy = (cell % 32) * 16 + 8, (cell // 32) * 16 + 12
        self.boy.memory[queen:queen + 4] = list(qx.to_bytes(2, "little") + qy.to_bytes(2, "little"))
        self.boy.memory[queen + 5] = 1
        self.boy.memory[queen + 13] = 0  # no brood call during fixture setup
        self.sv("hp", 200)
        self.put("_dg_bx", qx, 2)
        self.put("_dg_by", qy + 24, 2)
        self.tap("up", 1)
        self.tap("a", 1)
        self.until(lambda: self.boy.memory[queen + 9] == 0, "real queen bite", limit=180,
                   dialogue=True, scenario=lambda: self.depth() == 6 and self.trips == 1 and
                   self.boy.memory[queen + 4] == 12)
        self.play()
        gold = self.sv("gold")
        self.stair(5, 5)
        self.stair(4, 6)
        lcdc = self.boy.memory[0xFF40]
        row = (0x9C00 if lcdc & 0x40 else 0x9800) + 64
        assert self.boy.memory[0xFF4A] == 120
        assert bytes(self.boy.memory[0, row:row + 18]) == b"FIND AND FACE CAGE"
        self.boy.screen.image.save(self.out / "queen-defeated-return.png")
        self.play()
        assert self.boy.memory[queen + 9] == 0 and self.clues == 1
        assert self.sv("gold") == gold, "Return repaid queen/intro rewards"
        assert self.dmap()[chests[0]] == 7
        if len(chests) > 1:
            self.chest(chests[1])
            assert self.clues == 1, "Second chest repeated queen evidence"
        for depth in range(5, 0, -1):
            self.stair(5, depth)
        self.stair(5, 1, new_trip=True)

        # Re-entry starts a new expedition, including after faint/title/portal.
        assert self.get("_dg_revisit") == 0
        self.stair(4, 2)
        assert self.dmap()[opened] == 6, "New trip retained an opened chest"
        before = self.trips
        self.sv("hp", 0)
        self.until(lambda: self.trips > before, "faint reset", dialogue=True)
        self.play()
        self.stair(4, 2)
        before = self.trips
        self.menu("TO TITLE")
        self.tap("a", 1)
        self.until(lambda: self.trips > before, "title exit reset", dialogue=True)
        self.play()
        self.stair(4, 2)
        self.stair(4, 3)
        self.boy.memory[self.addr("_ex") + 74] = 4  # actual selected PORTAL spell
        self.sv("mp", 100)
        before = self.trips
        self.tap("start", 12)
        self.boy.screen.image.save(self.out / "dungeon-commands.png")
        self.select_command("CAST SPELL")
        self.until(lambda: self.trips > before, "portal reset", dialogue=True)
        self.play()
        assert self.depth() == 3 and self.get("_dg_revisit") == 0
        self.stair(5, 2)
        assert self.get("_dg_revisit") == 0, "Portal-first ascent reused an earlier trip"
        self.stair(4, 3)
        assert self.get("_dg_revisit") == 1

        # Find the deterministic optional shortcut on B2..B4. Keep the
        # original seed and ordinary-stair scenarios, and exercise the
        # same retail instructions through both shortcut endpoints.
        self.stair(5, 2)
        for source_depth in range(2, 5):
            if 11 in self.dmap():  # D_SHORT
                break
            if source_depth < 4:
                self.stair(4, source_depth + 1)
        else:
            raise AssertionError("Controlled seed has no campaign shortcut")
        source_cell = self.dmap().index(11)
        self.quiet_on_entry = True
        self.stair(11, source_depth + 2)
        assert self.dmap()[(self.get("_dg_by", 2)-2)//16*32+self.get("_dg_bx",2)//16] == 12
        self.boy.screen.image.save(self.out / "shortcut-up-arrival.png")
        count = len(self.entries)
        self.tick(32)
        assert len(self.entries) == count, "Shortcut bounced on arrival"
        gold = self.sv("gold")
        self.quiet_on_entry = True
        self.stair(12, source_depth)
        assert self.get("_dg_revisit") == 1
        assert (self.get("_dg_by",2)-2)//16*32+self.get("_dg_bx",2)//16 == source_cell
        assert self.sv("gold") == gold, "Return repeated a floor reward"
        self.boy.screen.image.save(self.out / "shortcut-down-return.png")
        count = len(self.entries)
        self.tick(32)
        assert len(self.entries) == count, "Return shortcut bounced"
        self.canaries()
        assert len(self.events) == len(set(self.events)), "Floor intro repeated during an expedition"
        result = {"frames": self.frames, "expeditions": self.trips,
                  "floor_entries": len(self.entries), "exact_restores": self.restores,
                  "floor_intro_calls": len(self.events), "evidence_calls": self.clues,
                  "shortcut_source_depth": source_depth, "shortcut_round_trips": 1,
                  "entries": self.entries, "captions": self.captions,
                  "calls": self.calls}
        (self.out / "emulator-results.json").write_text(json.dumps(result, indent=2) + "\n")
        print(f"Real GBC campaign PASS: {self.frames} frames, {self.trips} expeditions, "
              f"{len(self.entries)} floor entries, {self.restores} exact map/actor/RNG/clue restores")
        print("Real bites/rewards, six floors, queen guidance, no-bounce stairs, save/guide menus, "
              "exit/faint/title/portal resets, first-portal ascent, paired shortcuts and bank-3 canaries PASS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    game = Campaign(args.rom, args.out)
    try:
        game.run()
        print("ROM SHA256:", hashlib.sha256(args.rom.read_bytes()).hexdigest())
    except Exception:
        game.boy.screen.image.save(args.out / "failure.png")
        raise
    finally:
        game.boy.stop(False)


if __name__ == "__main__":
    main()
