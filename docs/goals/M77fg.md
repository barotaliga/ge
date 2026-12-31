Status: done
Milestone: **Return to Castle Wolfenstein's signs use the shared ones**: its table of who sees which sign handed to `genres/shooter/signs.hpp`, and the mark over whoever carries its documents named as a `CarrierMark`; its module keeps only its numbers, its pictures and its names
Exit: `rtcw_signs` holds no rule and no placement of its own; the pictures of its signs and of a carrier are the same before and after; it needs a session that may write GPL-3.0-or-later code
Labs: `se-rtcw-level` with `--calling` and `--carrying`, before and after

**Why (2026-12-23).** The shared half landed with M77cv and M77en. The rule table takes a game's own rows
(`SignRule`: the mark, the picture, who sees it, whether the dead wear it), so its order and its
sides are data. `games/q3/client/q3_things_meshes.cpp` shows a game on the shared table that draws with
its own meshes; `client/hud/signs.hpp` § `CarrierMark` is what a carrier's row holds.

**Done (2026-12-23).** `games/rtcw/client/rtcw_signs.hpp` hands `sh::sign_over` its own rows
(`kRtcwSignRules`: a call, typing and waiting for a medic are his side's business; a lost connection
and a player just helped up are for all; the campaign takes the first row alone), says what is so of a
player as the shared bits (`rtcw_sign_marks`), and hangs every picture by `sh::sign_lift` from a
`SignShape`. The documents are a `CarrierMark` (`kRtcwDocumentsMark`), whose effect bits the scene
reads too. What stays the game's: that only a living medic sees who waits, the pictures, the heights
(a sign does not come down with one who crouches; the documents do), and that a sign and the documents'
mark do not make room for each other. `se-rtcw-level` drew the same bytes before and after on mp_beach
(`--signs=1 --carrying=1`, and `--carrying=1` alone) and escape1 (`--signs=1`); the crouched carrier and
every height are held bit for bit by `tests/rtcw_signs_test.cpp`.
