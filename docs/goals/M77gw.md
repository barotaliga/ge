Status: in progress
Milestone: **Return to Castle Wolfenstein's enemies in Quake and Quake II** (`cr_monsters rtcw`): a campaign's monsters become its soldiers, undead and machines, each with its own health, weapons, figure, sounds and way of deciding
Exit: e1m1 and Quake II's first level played through their own rules against its enemies, with pictures; the record filled by its module, each row held to the module's tables by a test
Labs: `se-remix-campaign --monsters=rtcw`, `se-client --remix-monsters=1 --remix-game=rtcw`

Its numbers and minds are its module's alone, so the shared code names no number of its own, as with the weapons
of `cr_items` (M77gg).

- **The record** (done): `classic/lent_monsters.hpp`. A row is one enemy: figure, clips baked to ten frames a second,
  attacks, sounds, health by skill, and plain functions for how it decides, notices and takes a blow.
  `GameModule::lends_monsters` hands the rows over; `lent_fault` says what is wrong with one.
- **The think** (done): `classic/lent_monsters_play.hpp` plays a row 0.1 s at a time for any game that hands it a
  `Body` (how it moves, sees and strikes there). A row with no mind of its own takes the default.
- **Who plays which part** (done): the `rtcw` column of `profiles/remix_monsters.hpp`.
- **The other way** (done here, built by M77gx): its own campaign is told `sv_monsters` and dresses its people itself.
- **Its rows** (done): `rtcw/server/rtcw_lent_monsters.*`, eleven enemies, each with the figure, clips, weapon,
  sounds and numbers its own campaign gives it, and `rtcw_lent_minds.*`, five ways of deciding: gunmen who
  steady their aim, reload behind cover and throw now and then; the flamethrower's man and the giants, who walk
  on firing; the dead with claws, spirits and the warrior's shield; the loper's leap and shock. Each number of
  the module's tables is held to them by `rtcw_lent_monsters_test`, which also plays every row against a player
  standing still at three distances. The super soldier's boss health (1300) is the proto-soldier's 600 here.
- **Open**: Quake's campaign running the rows; Quake II's; the figures baked for the window; RtCW offered by
  `cr_monsters` and both menus.
