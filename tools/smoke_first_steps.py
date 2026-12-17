#!/usr/bin/env python3
"""A retail first-time player can find and revisit the route to the first queen."""
import shutil
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from pyboy import PyBoy


with TemporaryDirectory() as directory:
    cart = Path(directory) / "bugstar.gbc"
    shutil.copyfile(sys.argv[1] if len(sys.argv) > 1 else "bugstar.gbc", cart)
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
        assert until(lambda: boy.memory[0xff4a] == 120), "The normal goal is a separate visible row"
        tap("select", 24)
        assert goal(), "A temporary item message hid the goal row"
        assert boy.memory[0xff4a] == 112 and tiles(True, 3).strip(b"\0 "), "Item feedback needs its own visible row"
        tap("start", 45)
        assert boy.memory[0xff4b] == 39 and boy.memory[0xff4a] == 8, "Pause panel still uses the cramped dimensions"
        assert b"GUIDE" in tiles(True, 4), "Guide not placed directly below Resume"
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
