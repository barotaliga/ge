Status: in progress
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

**Left**

- Skies: a table by map, once the engine's wartime skies and the far land behind a map are in.
- The living light and fog (M129, M138): measured with `r_living 1` on the campaign's maps first.
- Not looked at in play: a body raised by a medic, a burning one, a zombie that gets up again.
