Status: done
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
- **Who plays which part** (done): `kRtcwMonsterParts` in `profiles/remix_monsters.hpp`.
- **The other way** (done here, built by M77gx): its own campaign is told `sv_monsters` and dresses its people itself.
- **Quake's campaign** (done): `monster_lent` in our campaign mod (`games/q1/server/rules_campaign_lent*.cpp`): its senses,
  steps, hiding places and every strike; the packs' own program is set aside for the mod, as for Quake II's.
- **Quake II's campaign** (done): a lent row is a kind of its own (`games/q2/server/q2_lent_monster*.cpp`), so what the game
  does to any monster (medics, triggers, combat points, a save) works on it too. A death by one reads as its row says.
- **Sides** (done): `LentMonster::side`; two of one side never turn on each other.
- **The figures** (done): `client/remix/lent_figures.cpp` bakes a row's runs and weapon to ten frames a second, once.
- **The setting** (done): `cr_monsters rtcw` and the MONSTERS row of both menus.
- **Drawn**: heads, hats and belts by the campaign's skin files, checked on Quake's e1m1 (`se-client`) and Quake II's
  demo1 (`se-q2-deaths --remix=<folder> --kinds=ai_soldier`: he hunts, fires, dies). Mended on the way: a joined
  figure's frames all fell in one group, so every borrowed player (`cr_player`) stood in his first pose.
- **With the module's own rows** (M77gx): all eleven figures open from the packs, and soldier, officer, elite guard, zombie,
  armoured zombie, loper, venom gunner and super soldier were seen in Quake's e1m1 to e1m7 or Quake II's demo levels.
- **Left out**: a lent monster dies by its animation only (no fallen body under `v_ragdoll 1`). The blackguard, the
  sniper and the proto soldier stand for monsters the free episodes hardly have, so only their figures were checked.
