// THE FLOORS DOWN A GRID COLUMN for the nav's build (nav.cpp's `build_nav`): the player's box
// lowered down the column at (x, y), each floor it comes to rest on, and the pockets beside it: a
// floor between walls narrower than the box plus the column's offset off its middle (boss2's
// escape pods, 44 units across, the columns 16 off the middle) gets no node from the column,
// whose box fits nowhere on it. The box slid 8 or 16 off the column fits; one that meets a wall
// again within `kPocketPast` on along the slide stands in a slot, a pocket (one on a sill or a
// ledge, open on past it, does not). A pocket's floor is kept only where no neighbouring column's
// floor is open to it (`nav_merge_pockets`).
//
// ge:summary The nav's floor columns: the floors down a grid column and the pockets beside it
// ge:keywords nav column_floors floor-column pocket escape-pod slot nav_merge_pockets boss2
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

constexpr float kNavFloorNormal = 0.7f;  // a plane this upright is floor a player stands on
constexpr float kScanStep = 8;           // the column's search for free space below a floor, units
constexpr float kPocketSlide[2] = {8, 16};  // the slides tried, units
constexpr float kPocketPast = 32;           // a slot's wall this near on along the slide, units

// Whether a player's box passes from `a` to `b` (both standing, a step up allowed): the same open
// floor, no wall between.
bool open_between(const ge::shooter::MoveWorld& world, ge::shooter::Vec3f a, ge::shooter::Vec3f b);

// The floors down one grid column at (x, y), from `top` to `bottom`, top first; with `pockets`,
// the floors of the pockets beside it too, kept apart for the caller to weigh against its
// neighbours' (`nav_merge_pockets`).
void column_floors(const ge::shooter::MoveWorld& world, float x, float y, float top, float bottom,
                   std::vector<ge::shooter::Vec3f>& out,
                   std::vector<ge::shooter::Vec3f>* pockets = nullptr);

// Whether ridden mover `m`'s top is ridden from the grid column at (x, y): only where the player's
// whole box stands on the top, since a ride from a column on its edge ends half over the drop. A
// top hardly wider than the box (e2m6's pillars that rise out of its pool, 38 units across) is
// ridden from a column over it at all: the plat lifts any box it touches. A wider one whose every
// column of the first `rest` nodes lies on its edge (e2m2's hidden lift out of its pit, 46 across,
// the grid's columns at 8 and 40) is ridden with (x, y) moved in to where the box fits.
bool ride_column(const NavGraph& g, const NavMover& m, size_t rest, float& x, float& y);

// (x, y) moved in from the edges of ridden mover `m`'s top to where the player's whole box stands
// clear of the shaft's walls; whether it moved.
bool ride_inward(const NavMover& m, float& x, float& y);

// Whether a floor at `at`, below ridden mover `m`'s bottom at rest, is no place to ride it from:
// he stands clear under it, a column it rises away from, or another mover fills the shaft there
// (xship's two lifts in one shaft: the lower one's top under the upper one's bottom, a "ride" up
// the upper one from there led him round the lower one for minutes). The bed of the pit a lift
// rests in is none of that: his box doesn't fit under it, so he stands on its top (e3m4's last
// lift, nine units clear of its pit: without it no way across its top was found).
bool ride_under(std::span<const NavMover> movers, const NavMover& m, ge::shooter::Vec3f at);

// Each pocket (its column's index, column-major over `rows`, and its floor) into its column's
// floors, top first, where no floor of the column or its eight neighbours (nor an earlier pocket)
// stands open to it at its height: a space the grid misses whole. A strip along a wall, which the
// next column's floor reaches, is that floor. With `chain` above 0 an earlier pocket stands for
// this one only within that many units across it: a corridor of slots (64 wide, its walls on the
// columns' lines) else gets a node in every second column, too far apart for a walk between them.
void nav_merge_pockets(const ge::shooter::MoveWorld& world, int32_t cols, int32_t rows,
                       const std::vector<std::pair<size_t, ge::shooter::Vec3f>>& pockets,
                       std::vector<std::vector<ge::shooter::Vec3f>>& col_floors, float chain = 0);

// With no such room, the speed a step or two over a narrow floor still gives him before its lip
// (16 units from a stand): a jump proven at it is pressed as a hop's, once he has it.
inline constexpr float kShortRun = 160;

// Free, level floor straight back from `from`, away from `to`, for `dist` units: the room a jump
// at a run is run up in. With a `step`, a floor that far up or down is as good.
bool room_to_run_up(const ge::shooter::MoveWorld& world, ge::shooter::Vec3f from,
                    ge::shooter::Vec3f to, float dist, float step = 0);

}  // namespace ge::shooterbots
