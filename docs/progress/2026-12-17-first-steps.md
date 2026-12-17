# First steps and the door signal
Base commit: a3825d7a547f68a2923a8f062dae4c59be2a37f9.

- The first retail dialogue page explains A, D-pad, and Start → Guide before the story begins. The story keeps Bolt's motive, rescue stakes, and eight memories.
- The pause menu places Guide immediately below Resume. The title and surface guide open on First Steps: walk onto the door tile, descend, beat the queen, use A at the ship, and open the space map with Select. The Buttons page separates context-sensitive uses of Select.
- The surface HUD now uses signed, wrapped tile deltas from the live player to the actual dungeon door or ship. It guides toward the ship after that world's queen or when it is time to launch for the finale. Directions show a destination bearing, not a guaranteed obstacle-free path. No save or progress field is changed.
- Temporary find/fish/etc. feedback retains priority. Guide Arrow off hides the destination bearing even when a ladybug cap is configured. The space arrow checks the same option bit rather than the entire shared option byte.
- `tools/smoke_first_steps.py` drives the retail title → slot → creator → planet route, observes the tutorial/door cue, opens the guide with Start, Down, A, and checks that the HUD comes back after returning to play. BGB and physical cartridge hardware are not covered by PyBoy.
