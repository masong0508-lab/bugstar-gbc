#!/usr/bin/env python3
"""A retail first-time player can find and revisit the route to the first queen."""
import re
import shutil
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from pyboy import PyBoy


rom = Path(sys.argv[1] if len(sys.argv) > 1 else "bugstar.gbc")

with TemporaryDirectory() as directory:
    cart = Path(directory) / "bugstar.gbc"
    shutil.copyfile(rom, cart)
    boy = PyBoy(str(cart), window="null", sound_emulated=False, cgb=True)
    boy.set_emulation_speed(0)

    def tick(n):
        assert boy.tick(n, render=False, sound=False)

    def tap(key, n=24):
        boy.button(key, 8)
        tick(n)

    def tiles(window, row):
        reg = boy.memory[0xFF40]
        start = 0x9C00 if reg & (0x40 if window else 8) else 0x9800
        return bytes(boy.memory[start + 32 * row : start + 32 * row + 20])

    def until(check, limit=600):
        for _ in range(limit):
            if check():
                return True
            tick(1)
        return False

    try:
        tick(245)
        tap("start", 105)
        tap("a", 160)
        tap("start", 80)
        tap("a")
        assert until(lambda: b"A: NEXT" in tiles(True, 2)), "Opening does not show the continue button on its first page"
        assert until(lambda: b"START > GUIDE" in tiles(True, 4)), "Opening does not advertise the in-game guide"
        for _ in range(45):
            if b"LV 1" in tiles(True, 0):
                break
            tap("a")
        assert until(lambda: b"DOOR:" in tiles(True, 2)), "The planet HUD gives no direction to the dungeon"
        goal = lambda: b"DOOR:" in tiles(True, 2) and any(c in tiles(True, 2) for c in (10,11,12,13))
        assert until(goal), "The goal needs a visible direction glyph as well as its label"
        def door_range():
            return re.search(rb"\b([1-9]\d*) TILES?\b", tiles(True, 2))
        assert until(door_range), "Compass gives a bearing but no distance to the door"
        assert 1 <= int(door_range().group(1)) <= 128, "Range is outside the wrapped map"
        # The linker map is present in CI. Emulate only the "queen defeated"
        # flag in a disposable slot; drive movement and the production prompt.
        if rom.with_suffix(".map").is_file():
            linked = rom.with_suffix(".map").read_text()
            match = re.search(r"([0-9A-F]{8})\s+_sv\b", linked)
            assert match, "WRAM save symbol missing from linked map"
            address = int(match[1], 16) & 0xFFFF
            assert boy.memory[address + 75] == 0 and boy.memory[address + 76] == 0
            boy.memory[address + 78] = 0   # first freed world, home
            boy.memory[address + 76] = 1   # one earned data core
            assert until(lambda: b"SHIP:" in tiles(True, 2) and b"TILE" in tiles(True, 2))
            tap("up", 25)                 # step inside interaction range, short of the ship tile
            assert until(lambda: b"SHIP: A TO BOARD" in tiles(True, 2)), "Compass insists on walking onto the ship even when pressing A can board"
            tap("a", 150)
            assert until(lambda: b"BOLT" in tiles(True, 1)), "A did not open the docking dialogue in range"
            for _ in range(12):
                # The ship panel draws tab headings on rows 1 and 2.
                if b"CARE" in tiles(True, 1) or b"CARE" in tiles(True, 2):
                    break
                tap("a", 45)
            else:
                raise AssertionError("Docking dialogue did not advance to ship panel")
            tap("b", 65)
            assert until(lambda: boy.memory[0xff4a] == 120 and b"SHIP: A TO BOARD" in tiles(True, 2)), "The unchanged objective vanished after exiting the ship panel"
            boy.memory[address + 76] = 0
            assert until(door_range), "Compass did not restore the dungeon goal"
        start_range = int(door_range().group(1))
        # Swim/terrain can block one direction; try all four compass signs.
        for direction in ("down", "right", "up", "left"):
            boy.button(direction, 100)
            tick(113)
            if door_range() and int(door_range().group(1)) != start_range:
                break
        else:
            raise AssertionError("Door distance never updated after player movement")
        assert until(lambda: boy.memory[0xff4a] == 120), "The normal goal is a separate visible row"
        tap("select", 24)
        assert goal(), "A temporary item message hid the goal row"
        assert boy.memory[0xff4a] == 112 and tiles(True, 3).strip(b"\0 "), "Item feedback needs its own visible row"
        tap("start", 45)
        assert boy.memory[0xff4b] == 39 and boy.memory[0xff4a] == 8, "Pause panel still uses the cramped dimensions"
        assert b"GUIDE" in tiles(True, 4), "Guide not placed directly below Resume"
        tap("up")
        assert b"A: END SESSION" in tiles(True, 15), "Quit hint should distinguish returning to title from closing the pause panel"
        tap("a")
        assert b"BACK TO TITLE?" in tiles(True, 4) and b"B: STAY" in tiles(True, 6)
        tap("b")
        assert b"A: END SESSION" in tiles(True, 15), "Cancel should restore the quit help label"
        tap("down")
        tap("down")
        tap("a", 50)
        assert b"FIRST STEPS" in tiles(False, 1), "Guide should open at the progression checklist"
        assert b"WALK ON THE DOOR." in tiles(False, 6)
        tap("b", 55)
        assert b"SYSTEM" in tiles(True, 1), "Back should return from the guide"
        tap("b", 55)
        assert until(goal), "Navigation did not return after closing the guide"
        def switch_guide_arrow():
            tick(180)
            tap("start", 70)
            assert until(lambda: boy.memory[0xff4a] == 8 and b"SYSTEM" in tiles(True, 1)), "Pause did not open for the options check"
            for _ in range(4):
                tap("down")
            tap("a", 45)
            assert until(lambda: b"OPTIONS" in tiles(False, 0)), "Options did not open"
            for _ in range(12):
                tap("down")
            assert b"GUIDE ARROW" in tiles(False, 11), "Guide option was not selected"
            tap("right")
            tap("b", 60)
            assert until(lambda: boy.memory[0xff4a] == 8 and b"SYSTEM" in tiles(True, 1)), "Options did not return to Pause"
            tap("b", 70)

        switch_guide_arrow()
        assert until(lambda: boy.memory[0xff4a] == 128), "Turning the guide off must not leave a visible compass row"
        switch_guide_arrow()
        assert until(lambda: boy.memory[0xff4a] == 120 and goal()), "Enabling the guide again must restore the visible compass"
        print("First steps: visible compass, independent feedback, pause guide, and arrow toggle PASS")
    finally:
        boy.stop()
