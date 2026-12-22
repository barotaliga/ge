// A MAP'S BITS AS ANOTHER FAMILY'S RULES READ THEM: versions 38 and 46 share the plain contents
// bits (solid, lava, slime, water, the clips) and give the others different meanings: one's ladder
// is the other's see-through brush, one's currents the other's hints to bots, a window is solid
// to a player in one and unknown to the other. A map played under the other family's rules
// (classic remix, docs/shooters-edge.md § Classic remix) has its copy for the rules rewritten so
// that each brush, leaf, side and texture says to those rules what it is in its own game:
//
// - **38's bits to 46's rules**: a window is solid; currents and ladders are nothing those rules
//   know; a sky side also stops missiles without a burst and keeps no marks; a lit or see-through
//   side carries no flag that would mean something else (no fall damage, no burst).
// - **46's bits to 38's rules**: the plain bits only; a side that stops missiles without a burst
//   is sky to them.
//
// A version 29 map given brushes (cells.hpp) carries 38's bits. The picture is drawn from the
// map as read, never from a copy rewritten here.
//
// ge:summary A map's contents and surface bits rewritten for the other brush family's rules
// ge:keywords contents-bits surface-flags rule_bits classic-remix other-game-map window ladder
// ge:keywords current sky noimpact version-38 version-46
// ge:skill brush
// ge:test tests/brush_rule_bits_test.cpp
#pragma once

#include "brush/map.hpp"

namespace ge::brush {

// `map`'s bits as the rules of `rules` (v38 or v46) read them; nothing changes when they are the
// map's own already.
void rule_bits(Map& map, Family rules);

}  // namespace ge::brush
