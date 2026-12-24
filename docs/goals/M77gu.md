Status: done
Milestone: **Return to Castle Wolfenstein on the engine's newer looks**: glass, bodies that fall, the shared weapon effects, skies, the living light and fog
Exit: at `r_quality` 1 to 10 its windows are glass, its dead fall as ragdolls, its weapons show the shared effects, its maps have the engine's skies and the living light where that is better; quality 0 is unchanged pixel for pixel
Labs: `se-rtcw-deaths`, `se-rtcw-level`, `se-rtcw-world`

**Done (2026-12-24)**

- **Glass (M140).** `rtcw/client/rtcw_windows` names the pictures that are panes, and the leaded and lit
  windows painted on a wall. Seen in `se-rtcw-world --spots` on chateau, village2, mp_depot, boss2, xlabs
  and cutscene1.
- **Bodies that fall (M139).** `rtcw/client/gpu_rtcw_fallen` finds a figure's bones from moments of its own
  clips (a death, a run, a walk, a crouch) and hands the body over when it dies. The loper, half a man on his
  hands, has marks of his own (`rtcw_corpse_marks`). A character made only for a scene, with no death among
  its clips, never falls. `se-rtcw-deaths` stages one death a character.
- **Shared weapon effects.** `rtcw/client/rtcw_shared_fx` tells the shared effects of the game's shots,
  blasts, trails, wounds and spent cases. The game's own flash at the muzzle stays: the shared flame is a
  dark star in daylight once past its first moment. Quality 0 draws the game's own effects as before.

- **Skies (M135).** `rtcw/client/rtcw_skies` names the engine's sky for each of the 33 skies the game's own
  maps stand under, by the sky's name, so a map someone made with one of them has it too. Every outdoor map
  was drawn beside its classic look (`se-rtcw-world --looks=classic,modern`). A sky without a row is dealt
  one by its colours, and a grey night came out blood red so.

- **The living light and fog (M129, M138): measured, and left off by default.** Fourteen maps drawn with
  `r_living 1` and 0. Indoors (crypt1, xlabs, end) the living light is deeper. Outdoors our sky as the map's
  lamp burns the picture out (`living_look`'s `sky` of 46; 5 comes near the painted light), a few lamps glare
  (village1's far gate, forest's gatepost), and even at 5 the maps lose the coloured sun and moon light and
  the long shadows they were painted with. So these maps keep their painted light unless `r_living 1`.

- **Burning and rising bodies.** The flames go with the falling body. A medic's patient and a zombie get up
  out of the body where it lies (`rtcw/client/rtcw_getting_up`): turned and moved as one piece into their
  clip over 0.6 s, where they jumped into it before. `se-rtcw-deaths --rises=6` shows it.
- **Every other enhance switch** was gone through: these maps hold no lava or slime, and nobody warps in, so
  those switches mean nothing here; the shared round trails already boil under water.

**Left to shared code**

- Assault's golden horizon: `last-light` stands with its glow behind a hill and is weak. It needs a way for a
  sky's row to say where the painting's light stands, then the row's own value here.
- `living_look` for a version 47 map (its `sky`), the lamps that glare, and this game's column in the table of
  enhance settings (`classic/enhance_games.cpp`).
- The shared muzzle flame's dark star in daylight (`engine/render/muzzle.hpp`).
