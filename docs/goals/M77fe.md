Status: done
Milestone: **Return to Castle Wolfenstein's walls all drawn where the original draws them**: the black gaps in crypt1 and castle settled
Exit: each gap M77de's tour found is shown to be ours or the original's; a place the original itself leaves undrawn no longer reads as a wall ours lacks (`original_tour.sh --game=rtcw --maps=crypt1,castle`)
Labs: `se-rtcw-world`, `se-map-tour`

No wall is missing in ours. The two views M77de's tour named, looked into on 2026-12-23:

- **crypt1-3: the map has no surface there.** A line from the eye through the gaps meets none of the
  map's surfaces: they are sides its maker left out. The original draws nothing there either and
  never clears its frame, so it kept the pixels of the spot before: all 6,287 pixels black in ours
  were crypt1-2's own picture, to the bit. Started at that spot it is black in the same places, with
  its doors and things drawn too.
- **castle-7: a room behind a shut door.** The original leaves it out while the door is shut, and the
  tour hides the door, so the clouds show through the doorway. With the door drawn there is no gap.
  M77cf's note on shut doors covers it; it stays at 99.2%.

The tour now has the original clear its frame for the first frames at each spot (`r_clear`) and paints
what is left of that colour black (`se-map-tour --holes`, which also tells each view's share).
