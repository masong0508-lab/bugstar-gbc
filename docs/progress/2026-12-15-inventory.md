# Save slots, recovery items and shop prices

The retail build uses revision `5a57efe1543e2e8f524b99856674ca25a132fdc2`, based on `defe994abccd958a4e6412263e1a1a15b4d4a2b2`. Its SHA-256 is `695256c1c299cec1a080a1460437b8fe1f7860d3cb814b4c838125bdde610d75`.

## Changes

- Quick mana use and the chest duplicate check load the current bag first. Switching slots or seeds clears transient hunger. Bag transfers use the shared bank helpers and retain the 26-byte format and checksum.
- Potions honor the Healthy trait and auto-use reuses the HP cap. Nectar can restore mana at full health.
- Shop rows fit three-digit prices in 18 columns and preserve the red price when gold is short. Each station visit reads the fame discount once. Stack sales multiply the rounded unit price by the count and retain buyback.

## Local verification

Build with GBDK 4.5.0 using `make GBDK_HOME=/path/to/gbdk`. The 8 MiB CGB-only MBC5 rumble and battery image passed both cartridge checksums, bank limits and WRAM checks. Bank 34 has 8,884 bytes free. Static data ends at 0xCBE5, leaving 1,051 bytes below 0xD000 for the stack. The fixed bank has just 35 bytes free. The existing multiple-write warning at the LCD interrupt vector 0x0048 is also present on the parent revision. See `src/raster.c` for the raw STAT handler.

All 23 host checks passed. The new `make loot-test` exercises packed SRAM, slot changes with the same seed, recovery, prices, a 99-item sale and buyback under ASan and UBSan. The sale and both redraws made one fame lookup.

PyBoy 2.9.0 ran the retail title, creator, mirrored save and Continue sequence. A save made on the parent revision also reopened at Bolt's opening dialogue. In separate diagnostic ROMs, five expeditions covered 31 floor entries and 15 exact restores in 7,771 frames. Two linked emulator instances reached BOTH READY.

## Remaining checks

Verify real-cartridge SRAM, rumble, interrupt timing and a physical link cable. The diagnostic handshake covers readiness only. Keep additional code out of the nearly full fixed bank and recheck stack space after changing globals.
