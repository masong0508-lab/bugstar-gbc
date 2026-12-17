# Bugstar GBC: local navigation and safer pause prompts

Base: `de6ec11ffcdd9acf2bf8ef8d9650a58d3e2a993d`.

* The gold Door/Ship row shows tile range and direction. Range is the larger
  axis of the shortest wrapped map offset, i.e. the minimum number of diagonal
  tiles on clear ground. It is not a path through terrain.
* The ship prompt uses the same two-axis reach check as pressing A. Players
  no longer need to aim at the ship's center before seeing boarding help.
* The surface HUD redraws the compass when a dialogue or panel restored its
  shorter default height, even if the target and range did not change.
* Pause → To Title names the destination, says whether leaving autosaves,
  and puts a clear Stay choice on B. Cancel restores the original menu and
  core count. Save behavior and layout on cartridge are unchanged.

## Test routes

`tools/smoke_first_steps.py` boots the retail ROM, creates a new bug on a
temporary copy, and checks the surface range while actually walking. With
the linked map present, the test sets only a disposable queen-completion
flag, moves into boarding range, presses A, and checks the objective after
dismissing the ship panel. It also checks the cancel route, options visibility
and the in-game Guide. No physical GBC hardware timing is implied.

Verified artifact: `Bugstar-GBC-Door-Range.gbc`, SHA-256
`3231a8166a0118240ba5867e0f807f19542d68bd0e57679fcc048b750c62c144`.
Built with GBDK 4.5.0; retail first-steps and creator regressions, GBC header,
ROM-bank and WRAM gates, and host menu/save and guide tests passed.
