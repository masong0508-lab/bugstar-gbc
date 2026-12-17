# Planet metatile render performance

Compared against retail 3300c4b98ef1f39f38c67d9b32d4970784f270a0
with GBDK 4.5.0 and PyBoy's execute hooks. This keeps terrain generation,
map bounds, palette changes, camera jobs, WRAM layout, and player controls
untouched. The renderer reads each shared cardinal level once and uses a
256-byte table in bank 4 for the original min/mask calculation. The table
was compared with the original formula for all 256 level combinations.

`tools/check_planet_render_perf.py baseline-dir candidate-dir` compares
actual draw_mt instruction spans using DIV increments (256-T-cycle precision).
Both directories need their corresponding bugstar.gbc, bugstar.map and
planet.lst from build/. The common fresh retail save seeds stars 0, 9 and
17. All 468 initial metatiles matched byte-for-byte in both CGB VRAM banks,
including the coordinates. Initial metatile mean 9,187 → 5,978 T-cycles
(-35%); p95 13,056 → 7,936 (-39%). Mean per tile during the same four
180-frame directional inputs fell by 35%, 38%, and 24% respectively. The
whole walk is not a fixed-work benchmark, as faster redraws can alter
how many cells get drawn. These figures are not gameplay FPS or BGB
or physical-hardware measurements.

Onboarding, creator exit, and 1,700-frame retail title/continue smokes
passed on the isolated performance candidate. GBDK reported 346
bytes free in bank 4 and 1,049 bytes fixed-WRAM stack room. The
initial non-table experiment was rejected because it measured slower.
