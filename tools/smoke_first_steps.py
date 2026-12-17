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
        tap("start", 45)
        assert b"GUIDE" in tiles(True, 4), "Guide not placed directly below Resume"
        tap("down")
        tap("a", 50)
        assert b"FIRST STEPS" in tiles(False, 1), "Guide should open at the progression checklist"
        assert b"WALK ON THE DOOR." in tiles(False, 6)
        tap("b", 55)
        assert b"SYSTEM" in tiles(True, 1), "Back should return from the guide"
        tap("b", 55)
        assert until(lambda: b"DOOR:" in tiles(True, 2)), "Navigation did not return after closing the guide"
        print("First steps: retail intro controls, door direction, guide access, and return PASS")
    finally:
        boy.stop()
