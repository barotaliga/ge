Status: open
Milestone: **Return to Castle Wolfenstein's signs use the shared ones**: its table of who sees which sign handed to `genres/shooter/signs.hpp`, and the mark over whoever carries its documents named as a `CarrierMark`; its module keeps only its numbers, its pictures and its names
Exit: `rtcw_signs` holds no rule and no placement of its own; the pictures of its signs and of a carrier are the same before and after; it needs a session that may write GPL-3.0-or-later code
Labs: `se-rtcw-level` with `--calling` and `--carrying`, before and after

**Why (2026-12-23).** The shared half landed with M77cv and M77en. The rule table takes a game's own rows
(`SignRule`: the mark, the picture, who sees it, whether the dead wear it), so its order and its
sides are data. `q3/client/q3_things_meshes.cpp` shows a game on the shared table that draws with
its own meshes; `client/signs.hpp` § `CarrierMark` is what a carrier's row holds.
