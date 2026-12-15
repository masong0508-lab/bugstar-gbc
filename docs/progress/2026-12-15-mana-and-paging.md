# Mana refills, bag paging and shop input

Retail source is `c9133426b4c9de3d08442715bc1cfc62bbc2d8ff`. The local GBDK 4.5.0 image has SHA-256 `22903ce9fb493cf5dd30393f48c932bfee4230f6a3a409a191533e083f5ec5ad`.

The planet shop kept MP potions in the existing save counter, while the bag and Select only checked for dropped dew. Both paths now see purchased refills. Quick use prioritizes healing if hurt, then uses a full MP refill for large deficits and dew for smaller ones when both are available. Quick eating can use nectar or jelly after other food runs out. Left and right page through the bag.

The shop reuses each row's price, handles a single action per poll and displays the full balance. Cursor movement no longer rebuilds the inventory list. A sale that would exceed the 32-bit gold limit preserves the stack and balance. No save field or existing item ID moved.

All 23 host checks passed. PyBoy booted the game and loaded a save from the prior build. The dungeon diagnostic covered 31 floor entries with 15 exact restores. The separate link diagnostic initially failed to connect. Synchronizing the two emulators just before role selection produced three consecutive successful runs with the same diagnostic bytes. No physical link test was performed.

Bank 15 has 3,340 bytes free and bank 34 has 8,536. The extra bag row uses one byte of static RAM. Stack allowance is 1,050 bytes. The fixed bank has 35 bytes free and cockpit bank 19 has 354. Keep future growth in switchable banks. Hardware timing, rumble and physical battery retention still need testing.
