// A MAP'S PLACE NAMES as any shooter reads them: the points a team calls out ("safe [ra]",
// "enemy at [quad-low]"), each a position and a short name, and the AREAS a map marks, each a box
// or a solid with slanted sides, and its name. The place a spot is called by is the name of the
// smallest area it is in, else of its nearest point (`place_here` says which it was, so a line on
// the screen can say "in" or "near"). How a game gets them (a file, a recording, its own naming) is
// the game's: the classic `.loc` format is games/shooters_edge/classic/locs.hpp.
//
// `nearest_loc` does not allocate (its `seen` is the caller's). Deterministic: a stable order.
//
// ge:summary A map's place names as points and marked areas: the place a spot is in, or near
// ge:keywords loc locs place-name places callout nearest-loc loc_name_at loc_places place-middle
// ge:keywords area-labels teamplay marked-area loc-area place_here where-am-i you-are-near
// ge:keywords slanted-area area-sides place-body PlaceBody
// ge:keywords nearest_place placed_name side-list side_list_due
// ge:skill shooter bots
// ge:test tests/classic_locs_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::shooter {

struct Loc {
  std::string name;
  Vec3f at;
  std::string raw;  // the name as the file writes it, macros kept ("": `name`)
};

// One side of a marked area: the plane's normal, pointing out of the area, and its distance from
// the map's origin along it.
struct LocSide {
  Vec3f normal;
  float dist = 0;
};

// A part of the map that is one place: a brush its maker marked, or a room of a plan. It is its
// box, cut by `sides` when it has any (the slanted ones are enough: the box holds the upright).
struct LocArea {
  std::string name;
  Vec3f mins, maxs;
  std::vector<LocSide> sides = {};
};

struct Locs {
  std::vector<Loc> points;
  std::vector<LocArea> areas;
  std::string from;  // where they came from: a file's path, or how the game made them
};

// Each place once: its name at the middle of its points, in the order the names first appear (a map
// pictured with its places named; a callout's place read as one spot).
std::vector<Loc> loc_places(const Locs& locs);

// Whether the straight line from `from` to a point is clear (no solid between them), for a
// nearest point that must be in sight; empty: every point counts.
using LocSight = std::function<bool(Vec3f from, Vec3f to)>;

// The point nearest `p` (the first of equals), or nullptr with none; with `range` above 0, only a
// point at most that far (units, straight line) counts, and with `seen`, only one it says is in
// sight from `p`.
const Loc* nearest_loc(const Locs& locs, Vec3f p, float range = 0, const LocSight& seen = {});

// Who asks: a box about `p` by its low and high corners from it; as it stands, `p` alone.
struct PlaceBody {
  Vec3f lo{0, 0, 0}, hi{0, 0, 0};
};

// The smallest marked area (by its box; the first of equals) that `body` at `p` is in, or nullptr.
// In it: no side of the area has the whole body in front of it; one that just touches is in.
const LocArea* loc_area_at(const Locs& locs, Vec3f p, const PlaceBody& body = {});

// The place at `p`: an area `body` is in (`in` true), else its nearest point (as `nearest_loc`); an
// empty name with neither. Does not allocate: the name is `locs`'s own.
struct PlaceHere {
  std::string_view name;
  bool in = false;
};
PlaceHere place_here(const Locs& locs, Vec3f p, float range = 0, const LocSight& seen = {},
                     const PlaceBody& body = {});

// The name of the place `p` is in (`place_here`'s), or "" with none.
std::string loc_name_at(const Locs& locs, Vec3f p, float range = 0, const LocSight& seen = {});

// The same question of a game's own points (its map's entities, a list it keeps): the nearest of
// those `each` names to `p` that `seen` can see, as whatever `each` calls it, `none` with none.
// `each(visit)` calls `visit(id, at)` for every point; a tie goes to the later one when
// `later_wins`. Allocates nothing.
template <class Id, class Each, class Seen>
Id nearest_place(Vec3f p, Id none, Each&& each, Seen&& seen, bool later_wins = false) {
  Id best = none;
  float best_d = 0;
  bool found = false;
  each([&](Id id, Vec3f at) {
    const Vec3f d = p - at;
    const float dd = d.x * d.x + d.y * d.y + d.z * d.z;
    if (found && (later_wins ? dd > best_d : dd >= best_d)) return;
    if (!seen(p, at)) return;  // asked only of a point that would be nearer
    best = id;
    best_d = dd;
    found = true;
  });
  return best;
}

// A speaker as his side reads him: his name, then his place in brackets when it is known:
// "Bo (quad)".
std::string placed_name(std::string_view name, std::string_view place);

// THE SIDE'S LIST, sent every so often: whether it is time again (`told_ms` moved on when it is).
// The game then names each player's place and sends each side its own.
inline bool side_list_due(int32_t& told_ms, int32_t now_ms, int32_t every_ms = 1000) {
  if (now_ms - told_ms <= every_ms) return false;
  told_ms = now_ms;
  return true;
}

// THE POINTS PRUNED: every point taken out whose going changes the place named at none of `spots`
// (where a player can be: the map's open space sampled), with `range` and `seen` as above, so a
// room marked by fifty points of one name keeps the few its edges need. A point goes only when
// each spot it named still gets the same name from another (a spot it alone reached keeps it).
// Tried name by name, the most-pointed name first, each name's points last to first, until a
// pass takes none. The points kept stay in their order; the number taken out.
int prune_locs(Locs& locs, const std::vector<Vec3f>& spots, float range = 0,
               const LocSight& seen = {});

}  // namespace ge::shooter
