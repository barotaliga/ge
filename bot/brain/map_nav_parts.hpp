// THE MAP NAV'S PARTS SHARED BETWEEN ITS FILES (map_nav.cpp, map_nav_push.cpp, map_nav_ramps.cpp,
// map_nav_sinks.cpp):
// a model's box off the map, an entity's origin off its text, and the ways the pushes
// (`trigger_push`) carry a player. Not for callers outside the map nav: build_map_nav (map_nav.hpp)
// is its interface.
//
// ge:summary The map nav's shared parts: a model's box, an origin from text, the pushes' links
// ge:keywords map_nav_parts model_box origin_of push_links trigger-push jump-pad pad_launch
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_q3_bots_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/pmove.hpp"
#include "shooter/world.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots::map_nav_parts {

// A model's box, either family: [0] the world, then the inline models ("*N").
struct ModelBox {
  bool ok = false;
  ge::shooter::Vec3f mins, maxs;
};

// The angles a turning bridge met lying down already started from: none it can have.
constexpr ge::shooter::Vec3f kTurnedDown{1e9F, 1e9F, 1e9F};
ModelBox model_box(const ge::shooter::MapSpec& spec, int m);
// Whether `b` is a wall for good: a func_wall nothing names (nothing turns it off or takes it
// away). In a version 46 map a func_static is one too, and a func_explosive only explosives break
// (spawnflag 32), but for the one a match is about (64: dynamite's objective is a way on).
bool plain_wall(const EntityBlock& b, bool v46);
// The edict the mod made of inline model `model`, or -1.
int edict_of(const BotView& s, const char* model);
// Inline model `m` as a solid of the nav's world standing at `origin`.
ge::shooter::Solid model_solid(const ge::shooter::MapSpec& spec, ge::brush::BrushTracer* tracer,
                               int m, ge::shooter::Vec3f origin);
// "x y z" as a point (an entity's `origin`).
ge::shooter::Vec3f origin_of(const char* org);

// The inline models `spec` has, the world's with them.
size_t model_count(const ge::shooter::MapSpec& spec);

// The box of the field a player touches to call `b`, a floor that sinks, down; false without one.
bool call_field(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                const EntityBlock& b, ModelBox& out);

// THE FLOORS THAT SINK OR RISE (map_nav_sinks.cpp).
constexpr int kDoorToggle = 32;  // a door's flag: it stays where a press sends it
// A door that starts open (spawnflags 1) stays where it spawned until a button moves it: a plate
// over a pit, a wall drawn aside.
bool start_open(const EntityBlock& b);
// The doors of a brush map (Quake II's) shut where the map drew them that open straight up, by far
// enough to be a lift (`cut_car_walls` tells which are).
std::vector<LiftCar> rising_doors(const BotView& s, const ge::shooter::MapSpec& spec,
                                  ge::brush::BrushTracer* tracer,
                                  const std::vector<EntityBlock>& blocks);
// Where such a door (drawn from `lo` to `hi`, its map text `b`) lies when it is open, of one found
// at `at`: there, but for one that stands where the map drew it, shut since on a visit before
// (city3's barrier, raised behind him the first time through: with no floor known where it sinks
// to, the room past it was lost to him for good). `spread` is what the game adds to a door's size.
ge::shooter::Vec3f door_open_place(const EntityBlock& b, ge::shooter::Vec3f lo,
                                   ge::shooter::Vec3f hi, ge::shooter::Vec3f at, float spread);
// Whether door `b` (model box `bm`) is a floor that sinks or rises and comes back: named (a
// button or a trigger moves it), straight down or up, its top wide enough to stand on, not
// started open, not a toggle, and back after its wait. One that crushes is a press, no floor.
bool sink_lift(const ge::shooter::MapSpec& spec, const EntityBlock& b, const ModelBox& bm);
// Whether door `b` (model box `bm`) is a floor that sinks for good: named, straight down, never
// back, wide enough to stand on (e2m6's last hall, a slab 582 deep that sinks to the way out under
// whoever crosses it). A gate that sinks is one too; what tells them apart is what fires it
// (`trap_door`: a trigger on its top).
bool sinks_for_good(const EntityBlock& b, const ModelBox& bm);
// A LIFT CALLED FROM ON IT: a named door drawn up its shaft that starts down in it (e1m3's last,
// up to the exit), rises when fired and comes back after its wait, with room to stand on it, and
// fired by a button in its shaft that a rider reaches (at one remove or two). Taken as a wall
// drawn aside, its floor was a pit he left with nothing found.
bool called_lift(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                 const EntityBlock& b, const ModelBox& bm);
// Whether sinking floor `b` (model box `bm`, its way down `way`) is called only from its top:
// every caller is a trigger over its car that a rider at the bottom stands under (e3m2's lift by
// the gold key's hall: its trigger fills the car at the top). A button, or a trigger anywhere
// else, may be reached from below.
bool called_from_top(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                     const EntityBlock& b, const ModelBox& bm, float way);
// Whether sinking floor `b` is held down by who rides it: a trigger that calls it and goes off
// again sooner than it comes back up fills the shaft down to where it lands (e3m4's by the ferries'
// room: he stood on it at the bottom for half a minute at a time).
bool held_down(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
               const EntityBlock& b, const ModelBox& bm, float way);

// Whether a train is one car of a conveyor belt (map_lifts.cpp): its ring runs level and jumps back
// from the belt's end to its start (a corner with Quake II's teleport flag, 1), so nobody rides it
// round (fact2's eight cars over a pool of slime). It drags whoever stands on it along:
// `belt_drags` (pilot_movers.hpp).
bool belt_car(const std::vector<EntityBlock>& blocks, const EntityBlock& train);

// The ways every push that is on from the start carries a player (map_nav_push.cpp).
std::vector<NavExtraLink> push_links(const NavGraph& g, const ge::shooter::MapSpec& spec,
                                     const std::vector<EntityBlock>& blocks,
                                     const ge::shooter::MoveWorld& world,
                                     const ge::shooter::MoveSettings& move);

// The boxes of the drafts up too narrow for a node to stand in their middle (`NavGraph::drafts`).
std::vector<NavBox> narrow_drafts(const ge::shooter::MapSpec& spec,
                                  const std::vector<EntityBlock>& blocks,
                                  const ge::shooter::MoveSettings& move);

// Whether wheel `b` (a `func_rotating`, its box `box`) is a flat fan that turns too slowly to stop
// a fall between its blades, and hurts nobody: hangar2's over the pit under its hatches, 30 degrees
// a second, the only way on is down past it.
bool slow_fan(const EntityBlock& b, const ModelBox& box);
// Whether wheel `b`, `wheel` its model where it stands, is a disc without gaps that turns as
// slowly: a floor to walk over and drop off (hangar2's two cogs under the slot in the round room's
// pillar, the way down to its pit; the pit's own floor lies under them).
bool slow_disc(const EntityBlock& b, const ge::shooter::Solid& wheel);

// The drops through a floor door whose box at rest is `lo` to `hi`, in world `w` without it: from
// each node at the rim of its hole to the node under it (map_nav_slits.cpp), noted in `g.slits`.
std::vector<NavExtraLink> slit_drops(NavGraph& g, const ge::shooter::MoveWorld& w,
                                     ge::shooter::Vec3f lo, ge::shooter::Vec3f hi,
                                     const std::vector<uint8_t>& harm);

// The drops through the holes in the map's own floors that are hardly wider than a player (q3dm13's
// over its red armour), into the parts of the graph its main part does not lead to: `main` one byte
// a node, 1 where it does. Noted in `g.slits` as `slit_drops`' are.
std::vector<NavExtraLink> floor_slits(NavGraph& g, const ge::shooter::MoveWorld& w,
                                      const std::vector<uint8_t>& main,
                                      const std::vector<uint8_t>& harm);

// The links into the doors that only a trigger on their other side opens (map_nav_one_way.cpp).
std::vector<NavExtraLink> one_way_links(const NavGraph& g, const ge::shooter::MapSpec& spec,
                                        const std::vector<EntityBlock>& blocks);

// The drops through the holes that turning leaves lie over (a `func_door_rotating` hinged along the
// floor, shut and flat until used: base2's two over the shaft its exit lies in), in world `w`
// without any of them; `doors` gets each drop's leaf.
std::vector<NavExtraLink> leaf_drops(const BotView& s, const ge::shooter::MapSpec& spec,
                                     const std::vector<EntityBlock>& blocks, NavGraph& g,
                                     const ge::shooter::MoveWorld& w,
                                     const std::vector<uint8_t>& harm, std::vector<int>& doors);

// The climbs up every ladder of version 38 or 46 map `m` (map_nav_ladders.cpp); `doors` gets the
// doors that start open and lift a ladder into place once they are used (`MapNav::ladder_doors`),
// `lids` the climbs under a turning leaf still shut over them, which are none of the climbs
// returned. With `swimmers`, once the water is in the graph: the climbs up from the water alone,
// for a ladder that begins in mid water, its foot out of reach of the pool's floor.
std::vector<NavExtraLink> ladder_links(const BotView& s, const NavGraph& g, const ge::brush::Map& m,
                                       const std::vector<EntityBlock>& blocks,
                                       std::vector<int32_t>& doors,
                                       std::vector<MapNav::LidClimb>& lids, bool swimmers = false);

// The jumps from one moving platform to another, each where it stops (map_nav_transfers.cpp).
std::vector<NavExtraLink> platform_transfers(const NavGraph& g, const ge::shooter::MoveWorld& world,
                                             const ge::shooter::MoveSettings& move);

// The swim across each pit whose water a mover raises, its nodes added to `g`
// (map_nav_floods.cpp).
std::vector<MapNav::Flood> flood_nodes(const BotView& s, const ge::shooter::MapSpec& spec,
                                       const ge::shooter::MoveWorld& world,
                                       const std::vector<EntityBlock>& blocks, NavGraph& g);
// The pools of lava or slime a mover lets down (`Flood::sinks`), with the nodes of their beds.
std::vector<MapNav::Flood> sinking_pools(const BotView& s, const ge::shooter::MapSpec& spec,
                                         ge::brush::BrushTracer* tracer,
                                         const std::vector<EntityBlock>& blocks, const NavGraph& g);
// Where the map's lasers start that only sting (`kMildBeam`, `NavGraph::mild_beams`).
std::vector<ge::shooter::Vec3f> mild_beams(const std::vector<EntityBlock>& blocks);

// The falls down into an updraft (e3m5's air tube, 1,600 units) cut: it throws him back up.
int64_t cut_draft_falls(NavGraph& g, const ge::shooter::MapSpec& spec,
                        const std::vector<EntityBlock>& blocks,
                        const ge::shooter::MoveSettings& move);

// The boxes of what a player in a pit could use to get out: triggers, buttons, doors, lifts, walls
// that break (map_nav_pits.cpp).
std::vector<NavBox> usable_boxes(const ge::shooter::MapSpec& spec,
                                 const std::vector<EntityBlock>& blocks);
// THE DEAD PITS (map_nav_pits.cpp): marks in `harm` the small floors that only falls of 48 or more
// lead to and nothing leads out of (`trap`: the nodes with no way back to the map's core), with no
// water, no mover and none of `use` by them. How many nodes it marked.
int64_t mark_dead_pits(const NavGraph& g, const std::vector<uint8_t>& trap,
                       const std::vector<NavBox>& use, std::vector<uint8_t>& harm);

// The ways every teleporter in the game takes a player (map_teleports.cpp). A thin one no node
// touches gets a node of its own in `g`.
std::vector<NavExtraLink> teleport_links(const BotView& s, NavGraph& g,
                                         const ge::shooter::MapSpec& spec,
                                         const std::vector<EntityBlock>& blocks,
                                         const ge::shooter::MoveWorld& world,
                                         const ge::shooter::MoveSettings& move, bool client_view);

// Whether he stands at `at` on the map's own floor (`world`'s solid 0), a sill over the bridge
// whose top is `top`: hangar1's bridge slides in under the landings at both its ends, and those
// were taken for the bridge, shut till it is out, with its button on one of them.
bool stands_over(const ge::shooter::MoveWorld& world, ge::shooter::Vec3f at, float top);

// The doors that turn down into a floor or a ramp (map_nav_ramps.cpp): each a solid of `world`
// where it lies once turned, and a bridge of `bridges` (`NavBridge::ramp`). One that rests as a
// ramp already is a solid where it rests, its entity in `rest_ramps`;
// a trapdoor that falls when stepped on is held as it hangs, for the lip it leaves (`trap_lips`).
void turned_floors(const BotView& s, const ge::shooter::MapSpec& spec,
                   ge::brush::BrushTracer* tracer, const std::vector<EntityBlock>& blocks,
                   ge::shooter::MoveWorld& world, std::vector<NavBridge>& bridges,
                   std::vector<int32_t>& rest_ramps, std::vector<int32_t>& trap_lips);
// THE WALLS PUT UP AS A FLOOR (map_nav_ramps.cpp): a named `func_wall` that starts off and lies
// flat with room on it, a floor of `world` where the map drew it and a bridge (`NavBridge::wall`).
void walls_put_up(const BotView& s, const ge::shooter::MapSpec& spec,
                  ge::brush::BrushTracer* tracer, const std::vector<EntityBlock>& blocks,
                  ge::shooter::MoveWorld& world, std::vector<NavBridge>& bridges);
// THE WAY OVER A RAMP WHILE IT IS SWUNG UP (`rest_ramps`, train's: at rest it slopes down to the
// pools, and for the six seconds a shot button holds it up it lies across to the room with the red
// key): a walk from the floor at its hinge to the floor past its free end, each pace proven with
// the ramp turned, put in `links`; open only while the ramp is turned (`MapNav::Hatch::span`).
std::vector<MapNav::Hatch> swung_spans(const BotView& s, const ge::shooter::MapSpec& spec,
                                       ge::brush::BrushTracer* tracer,
                                       const std::vector<EntityBlock>& blocks,
                                       const ge::shooter::MoveWorld& world,
                                       const std::vector<int32_t>& ramps, const NavGraph& g,
                                       std::vector<NavExtraLink>& links);
// The nodes of `g` standing on `br` where it lies turned, whatever the slope.
void turned_floor_nodes(const ge::shooter::MoveWorld& world, const NavGraph& g, NavBridge& br);

}  // namespace ge::shooterbots::map_nav_parts
