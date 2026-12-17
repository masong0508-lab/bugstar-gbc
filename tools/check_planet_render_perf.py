#!/usr/bin/env python3
"""Compare retail draw_mt timings and exact CGB tile/attribute bytes.

Example: check_planet_render_perf.py old-dir new-dir. Each directory contains
bugstar.gbc, bugstar.map and the corresponding planet.lst (or build/planet.lst).
Uses PyBoy 2.9+ execute hooks and DIV (256-T-cycle resolution, reported as
T-cycles per metatile, not whole-game FPS).
"""
import hashlib
import re
import shutil
import statistics
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from pyboy import PyBoy


def hooks(folder):
    asm = folder / "planet.lst"
    if not asm.exists():
        asm = folder / "build/planet.lst"
    text = asm.read_text()
    def label(name):
        return int(re.search(r"^\s*([0-9A-F]{8}) +\d+ _" + name + r":", text, re.M)[1], 16)
    start, boundary = label("draw_mt"), label("job_run")
    ret = list(re.finditer(r"^\s*([0-9A-F]{8}) C9 .*\sret\s*$", text, re.M))
    (offset,) = [int(m[1], 16) for m in ret if start <= int(m[1], 16) < boundary]
    load = int(re.search(r"([0-9A-F]{8})\s+_planet_r\b", (folder / "bugstar.map").read_text())[1], 16)
    bank, base = load >> 16, (load & 65535) - label("planet_run")
    return bank, base + start, base + offset


def boot(cart):
    p = PyBoy(str(cart), window="null", sound_emulated=False, cgb=True)
    p.set_emulation_speed(0)
    return p


def tick(p, n):
    assert p.tick(n, render=False, sound=False)


def tap(p, key, n):
    p.button(key, 8)
    tick(p, n)


def sample(folder, scratch, fixture):
    rom = scratch / "run.gbc"
    shutil.copyfile(folder / "bugstar.gbc", rom)
    shutil.copyfile(fixture, scratch / "run.gbc.ram")
    boy = boot(rom)
    start = None
    records = []

    def enter(_):
        nonlocal start
        start = (boy.register_file.A, boy.register_file.E, boy.memory[0xFF04])

    def exit(_):
        x, y, div = start
        duration = ((boy.memory[0xFF04] - div) & 255) * 256
        pos = 0x9800 + 2 * (x & 15) + 64 * (y & 15)
        signature = bytes(boy.memory[b, pos + offset] for b in (0, 1) for offset in (0, 1, 32, 33))
        records.append((x, y, signature, duration))

    bank, enter_addr, exit_addr = hooks(folder)
    assert boy.memory[bank, exit_addr] == 0xC9, "Linked draw_mt RET not found"
    boy.hook_register(bank, enter_addr, enter, None)
    boy.hook_register(bank, exit_addr, exit, None)
    try:
        tick(boy, 245)
        tap(boy, "start", 450)
        for _ in range(35):
            if b"LV 1" in bytes(boy.memory[0x9C00:0x9C14]):
                break
            tap(boy, "b", 26)
        tick(boy, 180)
        # Full terrain paint: deterministic coordinates and byte-for-byte tile/attr evidence.
        first_paint = records[:156]
        initial_count = len(records)
        for key in ("right", "down", "left", "up"):
            boy.button(key, 180)
            tick(boy, 190)
        return first_paint, records[initial_count:]
    finally:
        boy.stop(save=False)


def describe(rows):
    cost = [r[3] for r in rows]
    return f"{len(rows)} tiles, mean {statistics.mean(cost):.0f}, median {statistics.median(cost):.0f}, p95 {sorted(cost)[len(cost)*95//100]:.0f}"


def main():
    baseline, candidate = (Path(a).resolve() for a in sys.argv[1:3])
    with TemporaryDirectory() as directory:
        d = Path(directory)
        rom = d / "seed.gbc"
        shutil.copyfile(baseline / "bugstar.gbc", rom)
        boy = boot(rom)
        try:
            tick(boy, 245)
            tap(boy, "start", 105)
            tap(boy, "a", 160)
            tap(boy, "start", 80)
            tap(boy, "a", 700)
        finally:
            boy.stop()
        save = rom.with_suffix(".gbc.ram")
        assert save.read_bytes()[:6] == b"BUGC\x06\x00", "Missing retail save fixture"
        left, right = [], []
        for star in (0, 9, 17):
            fixture = d / f"star{star}.ram"
            subprocess.run([sys.executable, "tools/emu/mksave.py", str(save), str(fixture),
                            f"star={star}", "story=1"], check=True)
            a, aw = sample(baseline, d, fixture)
            b, bw = sample(candidate, d, fixture)
            assert len(a) == len(b) == 156
            assert [v[:3] for v in a] == [v[:3] for v in b], f"Star {star} initial tile/attr difference"
            fingerprint = hashlib.sha256(b"".join(x[2] for x in b)).hexdigest()[:16]
            print(f"Star {star} initial {fingerprint}: {describe(a)} -> {describe(b)} T-cycles")
            if aw and bw:
                print(f"Star {star} walking: {describe(aw)} -> {describe(bw)} T-cycles")
            else:
                print(f"Star {star} walking metatiles: {len(aw)} -> {len(bw)}")
            left.extend(a)
            right.extend(b)
        print(f"All initial tiles: {describe(left)} -> {describe(right)} T-cycles")


if __name__ == "__main__":
    main()
