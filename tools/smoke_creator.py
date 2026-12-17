#!/usr/bin/env python3
"""Retail creator: visible Start, priority over Select, cancel, then enter gameplay."""
import shutil
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from pyboy import PyBoy


def test(cartridge):
    with TemporaryDirectory() as temp:
        cart = Path(temp) / "bugstar.gbc"
        shutil.copyfile(cartridge, cart)
        boy = PyBoy(str(cart), window="null", sound_emulated=False, cgb=True)
        boy.set_emulation_speed(0)

        def frames(n):
            assert boy.tick(n, render=False, sound=False)

        def row(y):
            base = 0x9C00 if boy.memory[0xFF40] & 8 else 0x9800
            return bytes(boy.memory[base + 32 * y : base + 32 * y + 20])

        def wait(y, text, limit=120):
            for elapsed in range(limit):
                if boy.memory[0xFF40] & 0x80 and text in row(y):
                    return elapsed
                frames(1)
            return None

        try:
            frames(245)
            boy.button("start", 8)
            frames(105)
            boy.button("a", 8)
            appeared = wait(0, b"NEW BUG", 300)
            assert appeared is not None, "New game did not reach the creator"
            print(f"Creator visible after {appeared} frames from slot confirmation.", flush=True)
            frames(35)
            header = row(0)
            footer = row(16)
            boy.button_press("select")
            frames(8)
            boy.button("start", 8)
            first = wait(14, b"READY, PIP?")
            boy.button_release("select")
            assert first is not None, "Start was ignored while Select was held"
            boy.button("b", 8)
            assert wait(0, b"START: PLAY") is not None
            frames(20)
            assert b"READY, PIP?" not in row(14), "Back did not return to editor"
            boy.button("start", 8)
            assert wait(14, b"READY, PIP?") is not None
            boy.button("a", 8)
            frames(360)
            assert b"NEW BUG" not in row(0), "Accept did not leave the creator"
            assert b"START: PLAY" in header, "Creator did not display its exit"
            assert b"SEL: TAB" in footer and b"B: BACK" in footer, "Missing tab/back controls"
            assert appeared < 100, "Creator waited too long to show controls"
        finally:
            boy.stop()
        save = (Path(temp) / "bugstar.gbc.ram").read_bytes()
        assert len(save) == 32768 and save[:6] == b"BUGC\x06\x00"
        assert save[31:35] == b"PIP\0" and save[:170] == save[4096:4266]
        print(f"Retail creator accepted, cancelled and saved; editor visible after {appeared} frames.")


test(sys.argv[1] if len(sys.argv) > 1 else "bugstar.gbc")
