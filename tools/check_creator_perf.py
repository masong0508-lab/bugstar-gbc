#!/usr/bin/env python3
"""Compare real retail creator open/change latency and both pose pixel streams.

Usage: check_creator_perf.py BASE.gbc BASE/bigbug.lst NEW.gbc NEW/bigbug.lst
Each ROM must be beside the corresponding linker .map. Uses PyBoy execute
hooks, a fixed title/slot input route, both large poses, and exact mini sprite
tile bytes. Measured display frames are not real-hardware timing.
"""
import hashlib
import re
import shutil
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from pyboy import PyBoy


def show_return(rom, listing):
    asm = listing.read_text()
    def label(name):
        return int(re.search(r"^\s*([0-9A-F]{8}) +\d+ _big_" + name + r"::", asm, re.M)[1], 16)
    start, end = label("show"), label("clear")
    (ret,) = [int(m[1], 16) for m in re.finditer(r"^\s*([0-9A-F]{8}) C9 .*\sret\s*$", asm, re.M)
              if start <= int(m[1], 16) < end]
    linked = int(re.search(r"([0-9A-F]{8})\s+_big_sho(?:w)?\b", rom.with_suffix(".map").read_text())[1], 16)
    return linked >> 16, (linked & 65535) + ret - start


def run(rom, listing, directory):
    cart = directory / "bugstar.gbc"
    shutil.copyfile(rom, cart)
    boy = PyBoy(str(cart), window="null", sound_emulated=False, cgb=True)
    boy.set_emulation_speed(0)
    frame = 0
    poses = {}

    def map_start():
        return 0x9C00 if boy.memory[0xFF40] & 8 else 0x9800

    def row(y):
        a = map_start() + 32 * y
        return bytes(boy.memory[0, a:a + 20])

    def rendered(_):
        base = map_start() + 2 * 32 + 1
        tile_s = []
        attr_s = []
        for y in range(10):
            a = base + y * 32
            tile_s.append(bytes(boy.memory[0, a:a + 12]))
            attr_s.append(bytes(boy.memory[1, a:a + 12]))
        allowed = [t // 120 for ts, ats in zip(tile_s, attr_s) for t, a in zip(ts, ats) if a & 8]
        if not allowed:
            return
        assert len(set(allowed)) == 1
        pose = allowed[0]
        if pose in poses:
            return
        flipped = any(a & 32 for row in attr_s for a in row)
        bg = bytearray()
        for ts, ats in zip(tile_s, attr_s):
            for t, a in zip(ts[::-1] if flipped else ts, ats[::-1] if flipped else ats):
                if a & 8:
                    offset = 0x8000 + t * 16
                    bg.extend(bytes([a & ~32]) + bytes(boy.memory[1, offset:offset + 16]))
                else:
                    bg.extend(bytes([a]) + bytes(16))
        mini = bytes(boy.memory[0, 0x8800:0x8AC0])  # sprite tiles 128..171, 2 poses
        poses[pose] = (frame, hashlib.sha256(bg).hexdigest(), hashlib.sha256(mini).hexdigest())

    bank, ret = show_return(rom, listing)
    assert boy.memory[bank, ret] == 0xC9, "Incorrect big_show return location"
    boy.hook_register(bank, ret, rendered, None)

    def tick(n=1):
        nonlocal frame
        for _ in range(n):
            frame += 1
            assert boy.tick(1, render=False, sound=False)

    def until(predicate, limit, message):
        for _ in range(limit):
            if predicate():
                return frame
            tick()
        raise AssertionError(message)

    try:
        tick(245)
        boy.button("start", 8)
        tick(105)
        initial = frame
        boy.button("a", 8)
        visible = until(lambda: boy.memory[0xFF40] & 0x80 and b"NEW BUG" in row(0),
                        300, "Creator controls did not appear")
        until(lambda: len(poses) == 2, 600, "Initial two poses did not appear")
        result = {"initial": (visible - initial, *[poses[k][0] - initial for k in (0, 1)])}
        images = {"initial": tuple(poses[k][1:] for k in (0, 1))}
        for title, key in (("length", "right"), ("undo", "b")):
            poses.clear()
            old = row(13)
            initial = frame
            boy.button(key, 8)
            visible = until(lambda: row(13) != old and b"LENGTH" in row(13),
                            120, f"No {title} control response")
            until(lambda: len(poses) == 2, 600, f"No two completed poses after {title}")
            result[title] = (visible - initial, *[poses[k][0] - initial for k in (0, 1)])
            images[title] = tuple(poses[k][1:] for k in (0, 1))
        assert images["length"] != images["initial"], "Length input never changed art"
        assert images["undo"] == images["initial"], "Undo did not restore both sizes and poses"
        return result, images
    finally:
        boy.stop(save=False)


if __name__ == "__main__":
    a, a_ls, b, b_ls = [Path(p).resolve() for p in sys.argv[1:5]]
    with TemporaryDirectory() as temp:
        work = Path(temp)
        before, old_art = run(a, a_ls, work)
        after, new_art = run(b, b_ls, work)
    assert old_art == new_art, "Large/mini preview pixels or palette banks differ"
    for mode in before:
        assert after[mode][0] <= before[mode][0], f"{mode}: slower control feedback"
        assert all(a < b for a, b in zip(after[mode][1:], before[mode][1:])), f"{mode}: preview speed regression"
        print(f"{mode}: {before[mode]} -> {after[mode]} display frames (controls, pose 0, pose 1)")
    print("Both large poses, per-tile palette attributes and mini sprite bytes match through length change and Undo.")
