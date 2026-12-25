// THE PARTS MONSTERS PLAY: what a campaign's monster is for in a fight, said once and named here,
// so each game says which of its own play each part (its `defs/`, `<id>_monster_parts.hpp`) and no
// game's table names another's. Classic remix (`cr_monsters`) goes from a monster to its part and
// from the part to the chosen game's, so a new game adds one table of its own and is paired with
// every other at once.
//
// - **A part is a role, never a picture or a kind of model**: a monster drawn as a sprite plays
//   one as a model does.
// - **Many to one**: a game's first row with a part is who stands for it; the rows after it play
//   the part too, and only lead away from it. A monster may play several parts: its first row is
//   its own part.
// - **A part a game has nobody for** falls back to a wider one (`wider_part`), else the map's own
//   monster stays.
//
// ge:summary The parts campaign monsters play, and the pairing of any two games by them
// ge:keywords monster-parts monster-part plays-part wider_part who_plays cr_monsters remix role
// ge:skill classic shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::classic {

enum class MonsterPart : uint8_t {
  none,
  rifleman,  // a guard with a short gun
  hound,     // the weakest
  trooper,   // rapid fire
  blades,    // runs up and cuts
  brute,     // throws grenades
  champion,  // blades and a gun, the strongest of the usual ones
  flyer,
  ghoul,   // slow, wears you down
  leaper,  // claws, from a jump
  homing,  // rockets, or what follows you
  giant,   // the heaviest walker
  swimmer,
  odd,    // a drifter or a jumping blob
  medic,  // raises the dead
  brain,  // pulls you in
};

// The part looked for when a game has nobody for `part`; none: there is no such part.
constexpr MonsterPart wider_part(MonsterPart part) {
  switch (part) {
    case MonsterPart::medic:
      return MonsterPart::champion;
    case MonsterPart::brain:
      return MonsterPart::homing;
    default:
      return MonsterPart::none;
  }
}

struct PlaysPart {
  std::string_view classname;
  MonsterPart part = MonsterPart::none;
};

// The part `classname` plays by a game's `rows`; none: it plays none.
constexpr MonsterPart part_of(std::span<const PlaysPart> rows, std::string_view classname) {
  for (const PlaysPart& r : rows)
    if (r.classname == classname) return r.part;
  return MonsterPart::none;
}

// Who plays `part` by a game's `rows`; empty: nobody.
constexpr std::string_view who_plays(std::span<const PlaysPart> rows, MonsterPart part) {
  for (; part != MonsterPart::none; part = wider_part(part))
    for (const PlaysPart& r : rows)
      if (r.part == part) return r.classname;
  return {};
}

}  // namespace ge::classic
