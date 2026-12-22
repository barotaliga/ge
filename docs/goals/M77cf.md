Status: done
Milestone: **Every campaign map held to the original**: each of Return to Castle Wolfenstein's thirty-two campaign maps, its films' with them, drawn at quality 0 from eight spots and compared with the original's own frames, and what differs mended
Exit: `se-rtcw-world` scores the 256 views; every one within 16 levels over 99% of the picture, or the reason written here
Labs: `se-rtcw-world`

**The check (2026-12-22).** `porting/parity/rtcw-look/campaign-views.txt` holds the spots (a map's
eight show most of its materials between them) and `tour.py` takes the original's pictures of them,
a map in one start. The lab draws the same views with no door, lift or grate, as the original's
pictures have none (`--looks=classic` for the classic picture alone, `--fog=off` for clear air).

**What was wrong, and is mended.** Two things, both of the air:

- The fog was measured from the eye in the campaign; the original's is the depth straight ahead, as
  in multiplayer (`rtcw_frame_fog`). (Its default asks the driver for the distance from the eye; the
  driver this was compared on draws both alike, by the depth.)
- Clouds of a sky that names no fog of its own stood clear; the original's stand in the air's, as
  far off as the view reaches of the map (`rtcw_sky_haze`). A sky drawn in a scene behind the map
  that has no fog itself stays clear, which is why mp_village's looked like the rule.

**Scores**, 256 views, the share of the picture within 4 levels: 94.0% before, 99.4% after, and
within 16 levels 99.6%. factory went from 83% to 99%, forest from 90% to 100%, norway from 90% to
99.8%, trainyard from 93% to 99.6%. Within 16 levels, 244 views are over 99%; the rest:

- **Rooms behind shut doors** (rocket-2, rocket-7, dam-6, village1-5, castle-4, baseout-2, dig-2):
  with the doors left out the original draws nothing there; the door covers it in play.
- **Flames** (factory-5, trainyard-4, chateau-8, crypt2-6): the same flame some hundredths of a
  second apart; at the right moment trainyard's is at 99.9%.
- **boss2-2**: a fault of the original's, left: its sky is added to a frame that is never cleared,
  so it burns out to white. Ours shows the clouds.
- **dam-4**: the moon is missing. The original draws a sky's `sunshader` picture where its sun
  stands; the kit reads the word and draws nothing (M77dc).

Smaller, over 99% and left: escape1's and escape2's clouds ripple by where they hang, and ours hang
nearer (M77dd); boss2-3's floor mist reaches a wall's foot that the original leaves clear, cause not
found.

The multiplayer maps are not in this row: they get the same comparison once the order of the packs is
in (M77bh), with `tour.py` and a list of their own spots.
