// A BOT MAP BUILT FROM A MAP FILE, ITS FIRST STEP: THE SPACE a bot can be in (M83c phase 1). A
// bot map (aas.hpp) is made of the places where a player's box can stand, so its walls are the
// map's solids grown by that box: a point of the grown space is where the box's middle can be.
//
// - **The solids**, from any family the brush reader takes: 38's and 46's brushes as stored,
//   29's point-tree cells made brushes (`brush/cells.hpp`), 46's curved patches one slab a facet
//   (their walls and bevels as the collision has them). The world's, and the brush entities a bot
//   meets as they stand: walls and statics as solids; pushers, teleporter triggers, hurting volumes
//   and doors as marks the space keeps (a hurt is kept as lava: a place to keep out of), never as
//   walls; and what a game says may go in a match (`BotWallRule`, bot_walls.hpp) as a door is.
// - **Growing**: each solid that stops a player gets its missing axis-aligned sides at its bounds
//   and a side along each slanted edge it has no side across, so a grown corner is not a spike;
//   then every side moves out by the box's furthest corner against it. A solid is grown once for
//   each box a player has (standing, ducked), liquids and marks once by the standing box.
// - **The tree**: the grown solids split into convex leaves by the map compiler's brush tree
//   (`brush/compile/tree.hpp`), its portals made, then each leaf judged: the boxes that fit it are
//   those no solid grown by that box covers it for (none: solid), and what it holds is every
//   liquid and mark it is inside. Two mends after the tree's cuts: a leaf with no room inside
//   (two cuts a hair apart) is shut, since its portals would join the rooms either side of it
//   through a wall; and an open leaf whose middle a grown solid holds (a sliver whose piece a cut
//   lost) is that solid's. A flood from where players are put and items lie, through the open
//   leaves, fills every leaf it never reaches: the hollows in walls are gone, and so is the outside
//   of a sealed map. A map open to the void (an arena floating in space, walled by nothing above
//   its pit) keeps the open air round it: a bot jumps through it.
//
// Each step is a pure function of the map, in a fixed order, so the space is the same bits on
// every machine.
//
// ge:summary A bot map's space built from a map file of any family: solids grown by the box, leaves
// ge:keywords bot-map aas-build botmap grown-brushes presence-box bevels brush-tree leaves
// ge:keywords botmap_space flood any-family cells patches m83c
// ge:skill gen3 bots brush
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "brush/compile/tree.hpp"
#include "brush/map.hpp"
#include "shooter/body_boxes.hpp"

namespace ge::gen3 {

namespace mapc = ge::brush::mapc;
struct BotWallRule;

// The boxes a bot map is built for: the player standing and ducked (the ducked box 12 units lower
// than the move's, as the game's own bot maps have it), of the game's own body or of `body`
// (another game's, the server's `sv_body`): its width, its heights, and for a body that never
// ducks the standing box in the ducked one's place.
struct BotBox {
  int32_t presence = 0;  // kAasPresenceStand or kAasPresenceCrouch
  double mins[3] = {}, maxs[3] = {};
};
std::vector<BotBox> bot_boxes(const ge::shooter::BodyBoxes* body = nullptr);

struct BotSpace {
  std::vector<BotBox> boxes;  // the boxes it was cut for (bot_boxes)
  mapc::Planes planes;
  mapc::Tree tree;
  // By the tree's node: the boxes that fit a leaf (0: solid, or not a leaf) and what it holds
  // (the bot map's area contents: liquids, teleporters, pushers, movers with their model number).
  std::vector<int32_t> presence, holds;
  // A version 38 map's ladders: each ladder brush's box (lo, hi), whose faces a bot climbs.
  std::vector<std::array<mapc::V3, 2>> ladders;
  // What went in: solids by kind, the grown pieces, the sides added as bevels, the seeds of the
  // flood and how many of them stood in solid.
  int32_t solids = 0, patches = 0, marks = 0, grown = 0, bevels = 0;
  int32_t seeds = 0, buried_seeds = 0;
  // Leaves the tree's cuts left open inside a grown brush (a sliver it lost the piece of), mended.
  int32_t mended = 0;
  int32_t flat = 0;      // leaves with no room inside, shut
  int32_t reopened = 0;  // flat leaves between two open places the flood reached, opened again
  // What came out: open leaves, those a standing box fits, those only a ducked one fits.
  int32_t open = 0, standing = 0, ducked_only = 0;
  bool open_to_void = false;        // the flood met the region's edge
  int32_t void_seed = -1;           // the entity whose flood met it first
  std::vector<mapc::V3> void_path;  // the way it went, from the edge back to the seed
  std::vector<std::string> warnings;
};

// Why a stage of the build answers nothing when its `onward` said to stop.
inline constexpr const char* kBotMapGivenUp = "it was given up";

// The space of `map` into `out`; false with why when the map has no world, nothing a player stands
// on, or no point entity where a player fits, or when `onward` gave it up (`kBotMapGivenUp`). Its
// tree is built on up to `threads` threads (0: as many as the machine has), the same on any number.
// `walls` names the brush entities that may go in a match (null: doors alone).
bool botmap_space(const ge::brush::Map& map, BotSpace& out, std::string& error,
                  const ge::shooter::BodyBoxes* body = nullptr, const mapc::Onward& onward = {},
                  size_t threads = 0, const BotWallRule* walls = nullptr);

// The tree's leaf `point` is in.
int32_t botmap_leaf_at(const BotSpace& space, const double point[3]);

}  // namespace ge::gen3
