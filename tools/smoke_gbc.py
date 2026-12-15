#!/usr/bin/env python3
"""Exercise the retail game through character creation and a battery-save reload."""
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory

from pyboy import PyBoy

rom = Path(sys.argv[1] if len(sys.argv) > 1 else "bugstar.gbc")
out = Path(sys.argv[2] if len(sys.argv) > 2 else "smoke/boot.png")
out.parent.mkdir(parents=True, exist_ok=True)


def run(cart, inputs, frames):
    boy = PyBoy(str(cart), window="null", sound_emulated=False, cgb=True)
    boy.set_emulation_speed(0)
    shots = {}
    try:
        for frame in range(frames):
            if frame in inputs:
                boy.button(inputs[frame], 8)
            render = frame + 1 in (200, 300, 500, frames)
            assert boy.tick(1, render=render, sound=False), f"Stopped on frame {frame}"
            if render:
                shots[frame + 1] = boy.screen.image.convert("RGB")
    finally:
        boy.stop()
    return shots


def varied(image):
    return len(image.getcolors(maxcolors=256) or [0] * 257) >= 4


# A previous final-frame capture could land in a white loading interval.
# Isolate the cartridge so this never reads or writes the player's .ram file.
with TemporaryDirectory() as tmp:
    cart = Path(tmp) / "bugstar.gbc"
    shutil.copyfile(rom, cart)
    frames = run(cart, {245: "start", 350: "a", 510: "start", 590: "a"}, 950)
    assert all(varied(image) for image in frames.values()), "Blank title, slot, creator or planet"
    assert len({image.tobytes() for image in frames.values()}) == 4
    frames[200].save(out)
    save = (Path(tmp) / "bugstar.gbc.ram").read_bytes()
    assert len(save) == 32768 and save[:6] == b"BUGC\x06\x00"
    assert save[31:35] == b"PIP\0" and save[:170] == save[4096:4266]
    resumed = run(cart, {245: "start"}, 750)
    # At both checkpoints Bolt's opening dialog is waiting for input.
    # Match its text area so a title loop or slot picker cannot pass.
    dialog = (8, 104, 152, 136)
    assert varied(resumed[750]) and varied(frames[950].crop(dialog))
    assert resumed[750].crop(dialog).tobytes() == frames[950].crop(dialog).tobytes()
    print(f"Retail GBC passed 1,700 frames, title, creator, mirrored save and Continue. Snapshot {out}")
