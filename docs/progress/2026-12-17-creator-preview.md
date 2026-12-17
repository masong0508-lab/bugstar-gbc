# Faster Game Boy Color bug creator

The creator uses the mini sprite builder's already-drawn first pose instead of redrawing it. Mini sprites skip empty 2×2 blocks, and the larger preview skips transparent Scale2x footprints. The second pose is split across polled intervals and occupied-tile scaling is limited per input poll. Both previews preserve the old pixels and palette selection.

## Retail PyBoy comparison

Exact before revision: `7dddb09331f0b8735843d555c18f51cee9fb8a77`. Same new-game slot and creator controls on both ROMs. Numbers are **elapsed GBC display frames**, not frames rendered per second.

| Action | Controls before → after | First large pose before → after | Both large poses before → after |
| --- | ---: | ---: | ---: |
| Open creator | 65 → 43 | 159 → 87 | 257 → 152 |
| Change Length | 2 → 2 | 191 → 98 | 304 → 172 |
| Undo | 2 → 2 | 155 → 82 | 252 → 146 |

The comparison checked both large poses, tile palette attributes, and mini-sprite data, including Undo. The input smoke test must continue to pass an eight-frame Start tap while Select is held, and verify cancellation, confirmation, and first save. Retail boot and Continue, First Steps, host save/menu tests, cartridge header, ROM banks and stack budget also passed. No physical-device timing has been measured.

```sh
python3 tools/check_creator_perf.py BASELINE.gbc BASELINE_BUILD/bigbug.lst bugstar.gbc build/bigbug.lst
python3 tools/smoke_creator.py bugstar.gbc
```
