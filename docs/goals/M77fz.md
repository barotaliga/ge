Status: done
Milestone: **Return to Castle Wolfenstein's window on the shared parts**: its own moves felt at once, its words for a player aimed at, its place line, its scopes and its loading page through what every game now shares, and its own code for them is gone
Exit: the module keeps only its numbers, names and pictures for the five; its tests of them pass unchanged but for the calls; the HUD lab's pictures and the match's digest unchanged
Labs: `se-rtcw-hud`, `se-rtcw-match`

The module's side of M77cn, M77co, M77cp, M77cq and M77ct. A session that writes GPL-3.0-or-later code
does it (`lift` § One licence per session). Each part stands alone:

1. **Own moves** (M77cn): `hear_own_ahead` becomes `ge::gen3::own_events_ahead` and
   `own_events_answered` over one `OwnEvents` beside the run ahead; `take_items` becomes the game's
   `takes` and `took` handed to `run_ahead_take` (`kits/gen3/run_ahead.hpp`), the reach staying the
   module's. Quake III Arena's `games/q3/net/q3_predict.cpp` is the pattern.
2. **Words** (M77co): the module fills a `ge::classic::TargetWords` (who is aimed at, who hurt the player
   last, a player's name) and calls `add_target_words` with `keys` true; its own commands go.
3. **Place line** (M77cp): the marked brushes go into `Locs::areas` and `place_here` answers; the words
   stay the module's where the original's differ from `place_line`'s.
4. **Lenses** (M77cq): each scope and the binoculars become a `ge::shooter::Lens` set as
   `Controls::scope`; the steps are `lens_step`'s, the mouse `lens_slow`'s. Where the original's steps are
   even in degrees and not in magnification, keep its views as the module's own table.
5. **Loading page** (M77ct): the page reads a `JoinGreeting` made by `greeting_of`.

**In:** all five. What stays the module's own, and why:

- Lenses: the ranges, the glide and the mouse are `sh::Lens`, `lens_ease` and `lens_slow`; the steps
  (even in degrees, set by the player) and the drift (the server aims shots by it) are the module's table.
- The loading page: `greeting_of` splits the server's greeting; its lines keep the colour marks, which the
  page draws.

Found on the way: "You are near ..." never showed on the game's own maps, since the grounds were looked for
by a contents bit no retail map sets. They are found by the map's objective entities now (19 grounds over
the eight maps).

The place line: the told grounds are `ge::shooter::LocArea`s with their slanted sides, `place_here` is asked
with the player's box, and "You are near ..." stays the module's words.
