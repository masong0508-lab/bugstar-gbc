#!/usr/bin/env python3
"""GBC readable HUD guide regression; no ROM font overflow or fake HUD counters."""
import ast
from pathlib import Path
import re

src=Path("tools/make_guide.py").read_text()
hdr=Path("src/guide_pages.h").read_text()
segment=src.split("PAGES = [",1)[1].split("\nbad = [",1)[0]
pages=ast.literal_eval("["+segment)
assert len(pages)==19, ("guide page count",len(pages))
assert '#define GUIDE_N 19' in hdr
assert len(re.findall(r'\("INSTRUMENTS","HEART STAR SHIP COIN"',src))==1
titles=[t for t,_,_ in pages]
assert titles.index("INSTRUMENTS")==titles.index("IN SPACE")+1
for title,icons,lines in pages:
    assert len(title)<=20, title
    assert len(icons.split())==4, title
    assert len(lines)==9,(title,len(lines))
    for line in lines: assert len(line)<=20,(title,line)
for label in ("HEART: YOUR HEALTH","SHIP SHIELD UPGRADE","USES MP TO BLOCK.",
              "STAR: MAGIC POINTS","COIN: MONEY YOU OWN","LV: YOUR LEVEL."):
    assert label in hdr and label in src,label
# The guide dots use x=1..GUIDE_N. At 19, all dots remain in the
# 20-tile-wide (160px) GBC view, with no new sprite allocations.
assert len(pages)<20
guide=Path("src/guide.c").read_text()
assert "sys_space ? GUIDE_INSTRUMENTS : 0" in guide
assert f"#define GUIDE_INSTRUMENTS {titles.index('INSTRUMENTS')}" in hdr
assert titles.index("STATION JOBS")==titles.index("STATIONS")+1
for line in ("< >: BROWSE OFFERS", "HUNT: DOCK ANYWHERE", "LOCAL OR LONG ROUTE.", "DOCK AT THE MARKED", "STATION TO GET PAID."):
    assert line in pages[titles.index("STATION JOBS")][2] and line in hdr
assert "3 ARROWS: 2 FLOORS." in pages[titles.index("IN A DUNGEON")][2] and "3 ARROWS: 2 FLOORS." in hdr
print("GBC HUD help: 19 indexed pages, 20-column text, instrument meanings PASS")
