# Clearer pause panel and visible goal arrows

The 160×144 retail pause panel is now 16 tiles wide instead of 12.
Resume, Guide, Status and Save are grouped at the top, with space before
the remaining tools and before quitting. The order of the controls and
menu actions is unchanged. Moving the cursor updates the two changed
cursor tiles instead of rewriting the full menu list; the idle menu no
longer animates the cursor or header. The slide moves 16 pixels per frame
instead of 8.

On the planet surface, a gold DOOR or SHIP cue has its own row and uses
direction glyphs with words. The bearing points at the original destination
in wrapped tile coordinates; it does not promise an obstacle-free route.
Temporary notes get a separate row only while active. With Guide Arrow off,
the persistent cue is hidden and temporary notes retain one row. The
destination row is written only when its side/target changes or a screen
transition invalidates it.

The retail first-steps smoke checks visible glyphs, item feedback living
alongside the door cue, roomier pause geometry, and restoring the goal after
opening the Guide and returning to the planet. PyBoy does not establish
physical hardware or BGB frame rate.

On the identical retail PyBoy pause route, Start-to-settled dropped from 17
to 15 displayed frames, including the larger panel draw; the visible slide
dropped from 11 to 7 frames. The combined build also independently re-ran
the terrain benchmark: 468 metatiles retained exact tile and attribute
bytes, and mean initial cost fell from 9,187 to 5,974 T-cycles per metatile
(about 35% less). This is not an overall FPS estimate.

The dungeon diagnostic selects menu entries by their actual visible labels
rather than the old numeric row order and still verifies the original
save-write, guide, title, floor reconstruction and WRAM invariants.
