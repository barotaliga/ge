Status: done
Milestone: **Return to Castle Wolfenstein on the engine's newer looks**: glass, bodies that fall, the shared weapon effects, skies, the living light and fog
Exit: at `r_quality` 1 to 10 its windows are glass, its dead fall as ragdolls, its weapons show the shared effects, its maps have the engine's skies and the living light where that is better; quality 0 is unchanged pixel for pixel
Labs: `se-rtcw-deaths`, `se-rtcw-level`, `se-rtcw-world`

**Done (2026-12-24)**

- **Glass (M140).** `games/rtcw/client/rtcw_windows` names the pictures that are panes, and the leaded and lit
  windows painted on a wall. Seen in `se-rtcw-world --spots` on chateau, village2, mp_depot, boss2, xlabs
  and cutscene1.
- **Bodies that fall (M139).** `games/rtcw/client/gpu_rtcw_fallen` finds a figure's bones from moments of its own
  clips (a death, a run, a walk, a crouch) and hands the body over when it dies. The loper, half a man on his
  hands, has marks of his own (`rtcw_corpse_marks`). A character made only for a scene, with no death among
  its clips, never falls. `se-rtcw-deaths` stages one death a character.
- **Shared weapon effects.** `games/rtcw/client/rtcw_shared_fx` tells the shared effects of the game's shots,
  blasts, trails, wounds and spent cases. The game's own flash at the muzzle stays: the shared flame is a
  dark star in daylight once past its first moment. Quality 0 draws the game's own effects as before.

- **Skies (M135).** `games/rtcw/client/rtcw_skies` names the engine's sky for each of the 33 skies the game's own
  maps stand under, by the sky's name, so a map someone made with one of them has it too. Every outdoor map
  was drawn beside its classic look (`se-rtcw-world --looks=classic,modern`). A sky without a row is dealt
  one by its colours, and a grey night came out blood red so. Assault's row turns its sky's last glow to where
  the game has it, between the hills (`SkyRow::light_yaw`).

- **The living light (M129): on by default, the owner's choice (2026-12-26).** It was first measured and left
  off: outdoors our sky as the map's lamp burned the picture out, a few lamps glared, and the maps lost
  their coloured sun. The shared light has since been put right for these maps, and thirty-three places in
  eight maps were drawn again beside the original. What is left: village1's shaded snow is grey where the
  paint is blue. The cost in software at quality 9: a frame of escape2 117 to 177 ms, of forest 103 to 133 ms
  (`se-rtcw-world --frames`), and a map's first play works the light out in the background.

- **Burning and rising bodies.** The flames go with the falling body. A medic's patient and a zombie get up
  out of the body where it lies (`games/rtcw/client/rtcw_getting_up`): turned and moved as one piece into their
  clip over 0.6 s, where they jumped into it before. `se-rtcw-deaths --rises=6` shows it.
- **Every other enhance switch** was gone through: these maps hold no lava or slime, and nobody warps in, so
  those switches mean nothing here; the shared round trails already boil under water.

**Left to shared code**

- The shared muzzle flame's dark star in daylight (`engine/render/muzzle.hpp`).
