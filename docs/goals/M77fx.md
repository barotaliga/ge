Status: open
Milestone: **Pieces that thin out, soft shades and wading rings in Quake, Quake II and Quake III Arena**: gibs and debris fade instead of vanishing, figures darken the ground they stand on, a wader leaves rings, for who asks
Exit: a setting for each a game takes, off until the player turns it on and held off in classic mode; each of the three games takes each effect or says why not; pictures of each on a real map, before and after
Labs: `se-client` views on `e1m1`, `base1` and `q3dm1`; `se-map-tour` shows the classic look unchanged

A session that writes only GPL-2.0-or-later code. The parts are `engine/detail/thinning.hpp`,
`shades.hpp` and `wading.hpp` (`docs/detail.md`), lengths in one unit of the caller's choice.

1. The place first (`layering`, `variables`): what the three games share goes in the classic layer or the
   shared client; the settings start off, no game gets a look by the lift alone, and a game may leave an
   effect without a setting of its own.
2. Thinning: the client's gibs and debris in their last second or two (`thin_left` or `debris_shown`), drawn after the
   solid things by `thin_shares`; a model's skin is its own picture, so `make_thin_book` matters only
   for Quake III Arena's shaders. A corpse the server takes away gives no warning: thin the client's copy.
3. Shades: `figure_shades` in the map's unit for players, monsters by the width of their box, the feet
   only where a model has named ones; `receivers_world` over the world's faces, the cutter the marks
   use for doors and lifts. Quake III Arena has a blob shade of its own at `cg_shadows` 1: keep it in the
   classic look, and let this replace it only where the setting says so.
4. Rings: the client's contents test as `WadeWater`; slime and lava leave none. Not where the liquid is
   simulated, which has its own.
5. Measure `lay_shades` with a full server on the release build and record it in `docs/perf.md`.
