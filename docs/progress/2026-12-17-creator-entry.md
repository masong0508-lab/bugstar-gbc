# Creator entry and exit, 2026-12-17

On the retail ROM built from 757efd5, the editor was visible 148 PyBoy
frames after save-slot confirmation. START did not open the confirmation
while SELECT was held: the editor's SELECT handling bypassed the exit check.
The header also had no permanent exit prompt.

The replacement polls START before handling any edit controls, displays
START: PLAY (new game) or START: DONE (Mirror), and keeps tab and back/undo
controls visible. The confirmation renders once and waits for input;
A accepts and B returns to the editor. No save writes occur until the
player accepts a new bug. The save structure and slot-overwrite prompt are
unchanged. The large preview is drawn in short batches after the editor
appears. The scaler now reads the last real canvas row when smoothing
the lower edge instead of looking before the zero-padding row.

Measured in PyBoy with the same retail new-game inputs: 65 frames to
a visible creator, down from 148. The creator route confirms START wins
over SELECT, B returns to editing, and A reaches the main game with a
mirrored save. The existing retail smoke passed title, creator, first
dialog, and Continue from the save. GBDK 4.5.0 ROM/header/bank gates and
host save/menu and link codec tests passed. BGB, physical hardware, and
overall gameplay frame pacing have not been verified.

ROM SHA-256: `5ac0b407a1c0c0b7c8a46f00b75f6a9bf33c2555b68a5c87a44049644489de86`.
