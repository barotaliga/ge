// A REAL MAP'S NAV FOR THE BOTS: the graph a map's fighters plan on, built off its world model and
// what its entity text says of the rest, one way for every caller (the team game, the co-op party,
// the campaign's run-through) and either map family (clip hulls, or a version 38 map's brushes
// traced through one tracer the nav keeps), off what every rules runner keeps alike (the edicts,
// the model list: `shooterbots/bot_view.hpp`), so Quake's rules and Quake II's build it the
// same:
// - a door that starts open (spawnflags 1) is a solid of the nav's world where it stands (a wall
//   drawn aside, a trap's bars); one that is a plate (thin, wide: a BRIDGE that a button slides
//   out) stands where the map drew it, out, and the nodes on it are kept so a caller can shut them
//   while the bridge is still in; every other door (a secret one too) and every plat is a MOVER
//   (shooterbots/nav.hpp), a plat ridden from its foot to its top;
// - a teleporter is a link from every node its trigger holds to the node at its destination (one
//   another entity switches on, by its name, is left out: nothing says when it works); a trigger
//   brush and its destination lifted 27 units, or Quake II's pad (its touch box 16 units square
//   over the pad's centre) and its destination lifted 10;
// - lava and slime: no way leads into a floor node standing in them (`harm`), nor onto a bridge
//   that moves when touched (a trap over its pit), no swim node is
//   made in them and no bridge or trick lands there; a jump over them or landing at an edge
//   over them is flown again past its target and from a slower run, kept only when both hold,
//   and costs more (`nav_harden_jumps`);
// - water: part of the graph (shooterbots/swim.hpp `nav_add_swim`): its cells swim nodes, joined to
// a
//   pool's floor and, by the climb out the move proves, to the dry edges round it; the SWIM FIELD
//   still leads a swimmer off the graph out to the map's main part (the most nodes a start spot
//   reaches; `start_class` names the starts);
// - OUT OF A PIT BY ROCKET (shooterbots/escape.hpp `nav_add_escapes`): from every liquid at least
//   waist deep, rockets fired down at the surface proven onto the ledges round it (the main part's
//   dry floor, never a bridge), and a link from each liquid node to the cheapest; dm2's lava pits
//   have no other way out;
// - the map's ROCKET-JUMP TRICKS (the game's book, shooterbots/map_book.hpp: the jumps people make
// there again and
//   again), each proven by the move into a rocket link at its level (shooterbots/nav.hpp
//   `nav_add_tricks`), after the pockets are bridged, landing only where a way back leads out;
//   each trick, and each rocket jump a pocket was bridged by, as a grenade jump too where the
//   move flies one (a player with the grenade launcher and no rocket launcher);
// - the map's GAP TRICKS (the book's: people's speed jumps over a pit, the strafe jump over
//   dm2's lava), each proven into a jump link at a hopper's speed (shooterbots/nav_gaps.hpp
//   `nav_add_gap_tricks`) after the risky jumps are hardened, landing where a way back leads.
//
// ge:summary A real map's nav for the bots: movers, teleporters, water closed, the swim field
// ge:keywords map-nav build_map_nav movers doors plats teleporters water swim-field nav-graph
// ge:keywords open-doors-as-floor start-open real-map bridge swim-nodes water-in-graph
// ge:keywords rocket-tricks tricks-in-nav escapes lava-escape gap-tricks speed-jump
// ge:keywords either-family version-38 rules-common teleporter-pad brushes-nav
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "ai/path.hpp"
#include "bot/brain/bot_view.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/escape.hpp"
#include "bot/brain/swim.hpp"
#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooter/map_spec.hpp"
#include "shooterbots/map_book.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/nav_gaps.hpp"

namespace ge::shooterbots {

struct NavBridge {
  int ent = -1;                // the door's edict
  ge::shooter::Vec3f spawn;    // where it stood when the map began (in: no bridge yet)
  std::vector<int32_t> nodes;  // the nodes standing on it, out
  // Of those, the ones it alone holds up: no floor of the map's own under the player's box there
  // without it (`nodes` takes a box beyond its edge too, so a walkway's nodes beside its root:
  // shut with it, a bot standing there planned on across it; `bridgeseen` takes these).
  std::vector<int32_t> own;
  bool touch = false;  // no name: it moves when touched (a trap: in, under whoever steps on)
  // A FLOOR DOOR (`floor_door`): a plate resting shut as a floor that a button slides away (dm2's
  // big room). Its nodes stand on it at rest (`spawn`) and are shut while it is away from there.
  bool floor = false;
  float wait = 0;  // a bridge's: how long it stays out once moved out, s (<= 0: for good)
  // A TURNING BRIDGE: a plate on a hinge that starts turned up (`func_door_rotating`, starting
  // open) and turns down into the floor the map drew when it is used (base2's over the south
  // pool, swung down by the lever that opens the way on). Its nodes stand where the map drew it,
  // shut while its angles are still `spawn_angles`.
  bool turns = false;
  ge::shooter::Vec3f spawn_angles;
  // A wall or a hatch that starts shut and turns DOWN into a floor or a ramp once it is used
  // (map_nav_ramps.cpp; train's wall by the pools, the ramp out of fact1's pit): a turning bridge
  // whose nodes stand on it where it lies turned (`solid`), however it slopes. Shut across the
  // links through it at rest as any turning door is.
  bool ramp = false;
  // A DRAWBRIDGE: a turning bridge too thick to be a plate, which starts turned up and comes down
  // for a moment. Open to him only once it lies: met at the edge it comes down on, it swings back.
  bool lies = false;
  // A LIT BRIDGE: a wall its name switches on that starts off (`func_togglewall`, starting off),
  // a plate across a gap (hip1m2's force bridge over the flooded hall, lit by the button up the
  // lift from the tunnel). Its nodes stand where the map drew it, shut while it is not solid.
  bool lit = false;
  // A WALL PUT UP AS A FLOOR (`walls_put_up`; Quake II's `func_wall` that appears when fired: the
  // Laboratory's maintenance bridge, turned out by the button at its foot): its inline model, 0 for
  // any other bridge. The server shows no wall that is off, so until it is seen `ent` is a slot no
  // entity ever has, and its nodes are shut (`way_raised_walls`).
  int wall = 0;
  // Where its origin stands all the way out: where the map drew it ({0}), or (a SLIDE-OUT
  // bridge, `slides_out`: a slab drawn in its slot that a button runs out over a gap) its rest
  // plus its travel.
  ge::shooter::Vec3f out_at;
  int solid = -1;  // its solid in the nav's world, for one that starts open (it stands out there)
  // THE WALKS OVER IT WHILE IT IS DOWN (`nav_bridge_under`): links between the floors either side
  // of a pillar sunk flush in a floor, shut once it leaves its rest (e2m6's stair, raised out of a
  // pool for ten seconds: with it up alone in the map, the pool was two and one had no way out).
  std::vector<NavExtraLink> under;
  // A FLOOR DOOR THAT GOES FOR GOOD (`nav_floor_gone`; e4m5's slab, slid away for good by the way
  // in): its solid in the nav's world, the links on its floor that do not hold without it (`lost`,
  // shut while it is away) and the ones only its going makes (`gone`: a jump up out of the trench
  // it leaves, shut while it rests). Its other links hold either way.
  bool for_good = false;
  // HUNG over a pit (`hung_bridge`): floor from the start, which its button only takes away for a
  // while. Never shut to him, and its buttons are no steps.
  bool hung = false;
  int floor_solid = -1;
  std::vector<NavExtraLink> lost, gone;
  // A floor that sinks for good under whoever stands on its trigger (e2m6's last hall): how long
  // it takes to the bottom, s; its nodes there ride it down. 0 for a floor that slides away.
  float sink_s = 0;
};

// (nav_floor_gone.cpp) Fills `lost` and `gone` of each floor door of `bridges` that goes for good,
// its `nodes` known, by the move with it out of the world, and adds the `gone` ones to `g`. How
// many links it added.
int64_t nav_floor_gone(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                       const NavSettings& set, std::vector<NavBridge>& bridges, NavGraph& g);

// (nav_step_hops.cpp) Adds to `g` a hop up each low rise that is walked down and not up again: a
// ledge with a foot too steep to stand on. How many it added.
int64_t nav_step_hops(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                      const NavSettings& set, NavGraph& g);

// (nav_pit_jumps.cpp) Adds to `g` the running jumps down over slime or lava longer than the build's
// `NavSettings::reach`, where the way round takes seconds more or there is none; `harm` marks the
// floors in it (one byte a node). How many it added.
int64_t nav_pit_jumps(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                      const NavSettings& set, std::span<const uint8_t> harm, NavGraph& g);
// (nav_pit_jumps.cpp) Adds to `g` the running jumps over slime or lava onto a floor no way leads
// to (or one seconds longer) that come down between two of its nodes, a walk from the one jumped
// for: the build keeps only a flight that ends on a node. How many it added.
int64_t nav_pocket_jumps(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                         const NavSettings& set, std::span<const uint8_t> harm, NavGraph& g);

// (nav_sunk_stair.cpp) A copy of the nav's `world` with every pillar of `bridges` that starts sunk
// in its floor down there (`world` holds it raised), or null when there is none.
std::unique_ptr<MoveWorld> pillars_down(const MoveWorld& world, std::span<const NavBridge> bridges);

// (nav_sunk_stair.cpp) Gives each bridge of `bridges` that sinks into a floor its `under`, proven
// by the move with every pillar where it started, and adds them to `g`. How many links it added.
int64_t nav_bridge_under(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                         const NavSettings& set, std::vector<NavBridge>& bridges, NavGraph& g);

// (`trapfloor`, nav_trap_floor.cpp) Each crushing train of `movers` that comes to rest for good
// (a `dmg` and an `end_stop`: r2m2's boulder fills its pit to the rim) made a floor where it rests:
// its box there put in `world`, a bridge out there for good in `bridges` (its nodes shut till it
// comes), and the train taken out of `movers`. How many it made.
int64_t nav_trap_floors(std::vector<NavMover>& movers, MoveWorld& world,
                        std::vector<NavBridge>& bridges);

// (nav_snare.cpp) Marks each link of `g` that ends in a wall trap's line of fire or on the plate of
// a crusher that comes to whoever stands on it (`NavLink::snare`). How many it marked.
int64_t nav_snares(const std::vector<EntityBlock>& blocks, const ge::shooter::MapSpec& spec,
                   const MoveWorld& world, NavGraph& g);

// (nav_snare.cpp) The brush models of `blocks`' trains and doors that hurt whoever they meet
// (`NavGraph::crushers`).
std::vector<const char*> crusher_models(const std::vector<EntityBlock>& blocks);

// A crawl (`add_crawlways`): a region under a roof too low to stand under, searched as a tree of
// ducked cells (16 units apart) from where it was first entered; its ends where he stands again,
// each by the node there.
struct MapCrawl {
  struct Cell {
    ge::shooter::Vec3f at;  // a ducked player's origin
    int parent = -1;        // the cell it was reached from (-1: the first)
  };
  std::vector<Cell> cells;
  std::vector<std::pair<int, int32_t>> ends;  // (cell, the node he stands by there)
};

struct MapNav {
  // A version 38 map's: the map the world's solids trace and the tracer they share (single
  // threaded: the nav and the bots that read it trace on one thread).
  std::shared_ptr<const ge::brush::Map> brushes;
  // The move the nav's walks and jumps are planned with: Quake's unless its caller sets
  // another before `build_map_nav` (Quake II's: `q2_nav_move`).
  ge::shooter::MoveSettings move;
  std::unique_ptr<ge::brush::BrushTracer> tracer;
  ge::shooter::MoveWorld world;
  ge::shooterbots::NavGraph graph;
  ge::shooterbots::SwimField swim;
  std::vector<ge::shooterbots::NavMover> movers;
  std::vector<uint8_t> wet;      // the nodes standing in water (swim nodes too)
  std::vector<uint8_t> harm;     // the floor nodes in lava or slime: no way leads into them
  std::vector<uint8_t> shallow;  // of them, the ones in slime to the waist (`nav_wade`)
  std::vector<ge::shooterbots::NavExtraLink> wade_links;  // and the steps down into those
  std::vector<NavBox> hurt_boxes;  // the killing triggers' boxes (`hurt_boxes`), for the guard
  ge::shooterbots::SwimNavCounts swim_nav;        // the water in the graph
  ge::shooterbots::NavBridgeCounts bridges_made;  // the pockets bridged
  ge::shooterbots::NavTrickCounts tricks_made;    // the map's tricks proven into blast jumps
  ge::shooterbots::NavTrickCounts
      bridged_grenades;                           // grenade jumps beside the bridges' rocket jumps
  ge::shooterbots::NavHardenCounts hardened;      // the jumps over lava or slime
  ge::shooterbots::NavEscapeCounts escapes_made;  // the rockets out of a pit's liquid
  ge::shooterbots::NavGapCounts gaps_made;        // the map's gap tricks proven into jump links
  std::vector<uint8_t> trap;  // the nodes no way on foot leads back from to the main part
  std::vector<uint8_t> core;  // the main part's core the traps are reckoned from (`nav_core`)
  std::vector<ge::shooterbots::NavExtraLink> entries;  // the links into the water the graph closed
  std::vector<NavBridge> bridges;
  // The doors that start open and stood shut as he came in (a map come back to), and where each
  // lies when it is open.
  struct FoundShut {
    int32_t ent = -1;
    ge::shooter::Vec3f open{};
  };
  std::vector<FoundShut> found_shut;
  // The turning doors that rest as a ramp and swing up only while used (their entities; train's
  // out of the hall by the pools): floors of the nav's world, never a door on his way.
  std::vector<int32_t> rest_ramps;
  // The trapdoors held as they hang open, for the lip they leave (`turned_floors`).
  std::vector<int32_t> trap_lips;
  // The map's scripted routes to key items (the book's), each proven or refused.
  struct ScriptMade {
    std::string name;
    bool held = false;
    float time_s = 0;
    int32_t from = -1, to = -1, mover = -1;
  };
  std::vector<ScriptMade> scripts_made;
  int crawlways = 0;             // scripted ways ducked under a low roof (Quake II's maps)
  std::vector<MapCrawl> crawls;  // the crawls searched for them
  ge::ai::Search main;           // what the map's main part reaches (the most a start spot reaches)
  int32_t main_n = 0;
  // THE DROP THROUGH A FLOOR DOOR (`hatch_drops`, set before `build_map_nav`): a floor door that
  // slides away opens a hole to the floor below (e1m6's corridor over the way down, opened by the
  // button at its end). Each node that walks onto one gets a drop link through it to the node under
  // it, open only while the door is away from where it rests: those links (`hatches`).
  bool hatch_drops = false;
  // ONE-WAY TRICKS (`one_way_tricks`, set before `build_map_nav`): a trick's landing needs no way
  // back on foot to the main part (a single-player map is run forward: a ledge a rocket jump
  // reaches leads on, and nobody comes back for it).
  bool one_way_tricks = false;
  // THE HOT FILE'S ROCKET JUMPS (`hot_tricks`, set before `build_map_nav`; spam.hpp `hot_tricks`):
  // proven as the book's are, after them, into rocket links marked `hot` (`hot_tricks_made`).
  std::vector<ge::shooterbots::NavTrick> hot_tricks;
  ge::shooterbots::NavTrickCounts hot_tricks_made;
  struct Hatch {
    int32_t link = -1, from = -1, to = -1;
    int door = -1;            // the floor door's edict
    ge::shooter::Vec3f rest;  // where it rests (shut)
    bool trap = false;        // a trap door: a trigger on its top opens it under the walker
    ge::shooterbots::NavKind kind = ge::shooterbots::NavKind::drop;  // or a swim up from below
    // A walk over a ramp swung up (map_nav_parts.hpp `swung_spans`): `rest` its angles then.
    bool span = false;
    bool leaf = false;  // a leaf that turns down off its hole: `rest` its angles while shut
  };
  std::vector<Hatch> hatches;
  int64_t teleport_links = 0, closed_links = 0, harm_links = 0;
  int64_t hurt_nodes = 0;    // floor nodes in a killing trigger (`mark_hurt_harm`)
  int64_t pit_nodes = 0;     // floor nodes of the dead pits (`mark_dead_pits`), a campaign's
  int64_t hurt_links = 0;    // ways across one, cut (`cut_hurt_links`)
  int64_t draft_falls = 0;   // falls down into an updraft, cut (`cut_draft_falls`)
  int64_t lift_falls = 0;    // falls down a plat's shaft, cut (`cut_lift_falls`)
  int64_t held_rides = 0;    // rides up on a lift its own field holds down (`cut_held_rides`)
  int64_t car_walls = 0;     // ways through a lift car's walls and rails, cut (`cut_car_walls`)
  int64_t ladder_links = 0;  // climbs up a ladder (Quake II's, `NavLink::ladder`)
  // The doors that start open, a ladder on them let down out of reach: it is there to climb once
  // they are used (hangar2's, up out of the water by the button on the ledge over it).
  std::vector<int32_t> ladder_doors;
  // The climbs under a turning leaf shut over the ladder's top (mine3's, up out of the water to
  // the lever over the bridge): made with the hatches, open once `door` has turned.
  struct LidClimb {
    ge::shooterbots::NavExtraLink link;
    int32_t door = -1;
  };
  std::vector<LidClimb> lid_climbs;
  // The water a mover raises in a pit (Quake II's `func_water`): the nodes of its top once it is
  // up, no way across till then. `drawn_up`: the map draws it raised and it starts sunk.
  struct Flood {
    int32_t ent = -1;
    bool drawn_up = false;
    std::vector<int32_t> nodes;
    float sinks = 0;  // a pool that burns, `nodes` its bed's: how far down it goes when let out
    NavBox box;       // and where it stands until then: harm, for the lip guard and a landing
  };
  std::vector<Flood> floods;
  int64_t brink_links = 0;  // walks and drops along a lip over lava or slime (`nav_mark_harm`)
  // Walks and drops a side step off into it (`nav_mark_side_harm`), and walks along a beam
  // (`nav_mark_beams`).
  int64_t side_brink_links = 0;
  double build_ms = 0;  // wall time, never in a digest
};

// A box from `mn` to `mx` swept from `a` to `b` through world `w`: its world solid and every brush
// solid standing in it (the plain walls `add_walls` puts there), the nearest hit of them all and
// started or all in solid if in any. What a crawl is searched by: through the world solid alone,
// jail1's ran through the plain wall that seals a deathmatch way and he tried it for minutes.
ge::shooter::HullTrace crawl_trace(const ge::shooter::MoveWorld& w, ge::shooter::Vec3f a,
                                   ge::shooter::Vec3f b, ge::shooter::Vec3f mn,
                                   ge::shooter::Vec3f mx);

// (Quake II's maps) The crawlways under roofs too low to stand under, found through world `w`
// (`crawl_trace`) from the graph's nodes and added as scripted ways walked ducked, one each way
// between places the graph does not already join; how many links. Each crawl searched
// is kept in `keep` (null: none), for what lies in one (base1's silencer, under a floor).
int add_crawlways(const ge::shooter::MoveWorld& w, NavGraph& g,
                  std::vector<MapCrawl>* keep = nullptr);
// The ducked way through crawl `c` from its cell `a` to its cell `b` (the cells' origins).
std::vector<ge::shooter::Vec3f> crawl_path(const MapCrawl& c, int a, int b);

// The doors and plats of `spec` as movers, off its entity text and the edicts `s` made of them.
// A version 38 map's plats ride on `tracer` (the nav's own; null: none ridden).
std::vector<ge::shooterbots::NavMover> map_movers(const ge::shooterbots::BotView& s,
                                                  const ge::shooter::MapSpec& spec,
                                                  ge::brush::BrushTracer* tracer = nullptr);
// DISSOLUTION OF ETERNITY'S PLAT RIDDEN BY TOUCH (a `func_new_plat` with spawnflag 16 and none of
// 1, 2 or 4, which pick its other modes: the elevator, the toggle, the drop-and-wait): called and
// ridden like a plat, built at the top of its ride. Its travel in units, for one resting at the
// bottom: its height's size for a negative height, its built height less 8 with none. 0 for
// anything else; for one resting at the top (a positive height), ridden down and called from
// below only from under it (r2m5's pillar, called from nowhere: the bot waited at its foot); and
// for one with a name, which answers no touch until its first use, a use that moves nothing, so
// nothing the bot sees says when it rides (r2m6's, stood on for minutes).
// Dissolution of Eternity's ELEVATOR `b` (a func_new_plat in its elevator mode, its `rest` set
// where it is built, `models` the map's brush models): its "cnt" floors "height" apart (unset:
// its own height less 8), from where it is built up (its top floor when it says 8), at its
// "speed" (150), and the func_elvtr_button blocks that target it (a down button says 1), given it
// by `make_elevator`; false when it has none.
bool elevator_of(NavMover& m, const EntityBlock& b, std::span<const EntityBlock> blocks,
                 std::span<const ge::shooter::BrushModel> models);
// The floor a rider stands on in a mover with a rim or a roof over it (`NavMover::rim`): the lowest
// place in it, at its middle, a player stands at (ware1's elevator with a rim 64 units high round
// its floor, its underground car, walked through from platform to platform). `m.absmax` is brought
// down to it; a mover with no such place keeps its top.
void find_car_floor(NavMover& m);
// Door `b` as an elevator: one that stays where it is sent (a toggle), straight up or down, wide
// enough to stand on, with a button of its own beside it at each of its two ends (ware1's between
// its halls: a wall to the nav, he stood on it above the button he was after). `m.rest` is where
// it was built; false when it is no such door.
bool door_elevator(NavMover& m, const EntityBlock& b, std::span<const EntityBlock> blocks,
                   const ge::shooter::MapSpec& spec);
// Train `b` as an elevator: one a `trigger_elevator` sends from floor to floor, each button that
// names the trigger holding the corner it is sent to (`pathtarget`), its floors over each other
// (mine2's great lift between the two mines). `m.rest` is where it stands; false when it is none.
bool train_elevator(NavMover& m, const EntityBlock& b, std::span<const EntityBlock> blocks,
                    const ge::shooter::MapSpec& spec);
float new_plat_ride(const char* classname, const char* spawnflags, const char* height,
                    const char* targetname, float built_height);
// (`crusher`) Marks in `harm` the nodes of `g` a crushing train (one with a `dmg` and an
// `end_stop`) pins for good: those a standing player would share with its box where it comes to
// rest for good. One standing on its top there is free (it is the way on). A crusher that only
// passes harms nothing: whoever it pins goes free when it moves on. How many nodes it marked.
int64_t mark_crusher_harm(const NavGraph& g, const std::vector<NavMover>& movers,
                          std::vector<uint8_t>& harm);

// The walks that pass over lava or slime on the very tip of a floor's corner (a few units to one
// side and he is in it: e3m1's catwalk, cut across its inner corner) cost more, so that a way with
// room for the feet is taken where there is one. The links it made dearer.
int64_t shy_of_tips(NavGraph& g, const ge::shooter::MoveWorld& w);

// Takes the harm off the shaft floors a waiting plat covers: with its top over the lava or slime
// down there, whoever boards stands on the plat (e3m6's way out rests 16 over the lava in its
// shaft; marked, no way led onto it). Returns how many nodes it cleared.
int64_t clear_covered_harm(const NavGraph& g, const std::vector<NavMover>& movers,
                           const ge::shooter::MoveWorld& w, std::vector<uint8_t>& harm);
// (`hurtbox`) A trigger that kills (a `trigger_hurt` of `kHurtKills` or more a touch: Ground
// Zero's rboss has pits under its walkways that do 10000 through any protection): the box it is
// touched in. One that starts off and is switched on by its name is left out (it may never be).
constexpr float kHurtKills = 100;
struct HurtBox {
  ge::shooter::Vec3f mins, maxs;
  bool near = true;    // its edges and lip harm too (`kHurtMargin`, `kHurtLip`); a wheel's, only it
  bool wheel = false;  // a wheel that turns from the start: harmless under a floor
};
// Takes out of `boxes` the wheels whose top lies at or under a floor of the world's (hangar2's fan
// under the grate at the bottom of its shaft): nobody stands on one, or falls into it. How many.
int64_t drop_covered_wheels(std::vector<HurtBox>& boxes, const ge::shooter::MoveWorld& w);
// Marks in `harm` the nodes of `g` a standing player there comes within `kHurtMargin` of a
// killing trigger's box with (`mark_crusher_harm`'s box: 16 round, 24 down, 32 up): rboss's pits
// end corridors whose floor slopes in, so a node at the box's edge slid him in. How many nodes it
// marked.
constexpr float kHurtMargin = 32;
// A floor plate that starts a blade harms only within this of the blade's box (units): boss2's
// gallery plate stands 80 off its blade; boss1's plates start fans 360 over them.
constexpr float kBladeNear = 160;
// A pit's lip and sides: a node over a killing box or within `kHurtMargin` of it across harms up
// to this high over its top (rboss's strips lie 64 to 150 under the floor round their pits; he
// fell in off the lip and slid in down the side). A bridge higher over it is free.
constexpr float kHurtLip = 96;
// A wheel's top (`HurtBox::near` false): a node standing on it, up to this over its box.
constexpr float kHurtOnTop = 8;
// A pit's floor round a killing strip (a box 32 or less high; feet under its top and a step):
// within this across of it
// harms too, so no way leads down there (rboss's grinder pits: their rings, 16 over the strip and
// 60 off it, were explored and every way out of them passed it).
constexpr float kHurtFloor = 128;
int64_t mark_hurt_harm(const NavGraph& g, const std::vector<HurtBox>& boxes,
                       std::vector<uint8_t>& harm);
// A LIP TO JUMP FROM: a node harmed only as a pit's lip (level floor behind it, his box clear of
// the killing one) that a jump leaves for floor beyond the pit is no harm: ware1's subway tracks,
// 72 under a platform, are jumped from its edge. Nor is what lies across the pit well over the
// box (the car parked over those tracks). Returns how many were cleared.
constexpr float kTakeOffOver = 56;  // nearer over the box than this, he stands in the pit
int64_t clear_take_offs(const NavGraph& g, const std::vector<HurtBox>& boxes,
                        std::vector<uint8_t>& harm);
// (`hurtgate`) Whether `b` is a killing trigger something takes away (a named `trigger_hurt` of
// `kHurtKills` or more, or one a killing `target_laser` shares its name with, on from the start,
// that a `killtarget` in `blocks` names): boss1's fields
// in front of the two wall buttons the exit counts, each removed by the floor plate across the
// floor. Or turns off: one with flag 2 that a `target` names (ware1's train tracks, dead once the
// power cube is taken, and the way on lies across them). The nav keeps its ways (no harm, no cut);
// the way through shuts them while it stands (way_through.cpp's gates) and makes what removes it a
// step.
bool hurt_gate(std::span<const EntityBlock> blocks, const EntityBlock& b);
// Whether a mover of shape `points`, its box `mins`..`maxs`, has room on its top to stand on: a
// thin wall set slantwise fills a box as wide as a floor's and has none (e4m8's, before a secret
// room with its button inside: taken for a lift, it never counted as shut, and he stood before it
// from the key to the end of the map).
bool room_on_top(const ge::shooter::Hull& points, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs);
// (`sunkstep`) Whether door `b`, drawn from `mins` to `maxs`, is a SUNK STEP: named, not started
// open, straight down (angle -2) once and for good (a wait under 0), at least `kStepWide` (24)
// across each way, with room in `world` to stand on its top at rest and where it sinks to (its
// height less its lip, 8 unless it says: in `way`). e1m6's staircase is eight such pillars flush
// in the floor, each sinking by its own lip into a step down to the lower floor; the nav puts each
// where it sinks to and leaves it out of the movers, so its nodes stand on the steps (taken as a
// mover, its nodes stood under it and the bot waited on it for good). A gate that sinks into the
// floor has a wall or a lintel over it at rest, so it is no step.
bool sunk_step(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
               const MoveWorld& world, float& way);
// Whether door `b`, drawn from `mins` to `maxs`, is a RAISED STEP: named, not started open, wide
// enough to stand on, its top under a liquid at rest, raised straight up (angle -1) by its height
// less its lip (in `move`) to where a player stands on it clear of the liquid. e3m3's stair out of
// the lava up to the ledge is four of these, raised for a few seconds by a plate in the floor. A
// bridge to the nav (`NavBridge`), its nodes where it stands raised, shut while it is down.
bool raised_step(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                 const MoveWorld& world, ge::shooter::Vec3f& move);
// A FLOOR LET DOWN OVER A GAP: a named plate that starts up in the air and comes down (angle -2,
// by a lip that carries it further than its own thickness) to where a player stands on it with a
// gap under it (e4m5's over the lava before its exit, let down by the gold key's door). Its travel
// in `move`; a bridge from then on, as one that slides out.
bool lowered_span(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                  const MoveWorld& world, ge::shooter::Vec3f& move);
// A HUNG BRIDGE: a named door drawn at rest as a deck across a gap, dropped away for a time by a
// button (angle -2), its chains or posts making its box too tall for a plate (bunk1's over the
// lava, let down into it for four seconds by the button at either end). `deck` is the door alone,
// `world` the map without it: a player stands on it all along its longer way, in steps he walks,
// and hardly anywhere under it. A floor to the nav, shut only while it is away.
bool hung_bridge(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                 const ge::shooter::Solid& deck, const MoveWorld& world);
// Which of `doors` (`mins`/`maxs` their boxes at rest, one each) are a FOLDED STAIR: two or more of
// one name at different heights, each a step high or less, slid level for good out of one recess
// (a wait of -1), a lower one further, with room to stand on its front edge there (boss1's six out
// of the exit's plinth). Each one's travel in `moves`; bridges from then on, as one that slides
// out.
std::vector<uint8_t> folded_stair(std::span<const EntityBlock* const> doors,
                                  std::span<const ge::shooter::Vec3f> mins,
                                  std::span<const ge::shooter::Vec3f> maxs, const MoveWorld& world,
                                  std::vector<ge::shooter::Vec3f>& moves);
// Whether a plate resting shut at `mins`..`maxs` lies over a STAIR that climbs up through it: with
// it away, floors under it whose standing body crosses it, one after another up to near its top
// (e3m3's slab in the second hall's gallery, the only way up there once it slides away). A door
// to the nav then, not a floor: the way is the stair's, shut until it moves. `world` without it.
bool covers_stair(ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs, const MoveWorld& world);
// (`sunkstair`) Of `steps` (doors `sunk_step` takes), the ones on a STAIR: at least three of
// that door's name sinking by different lips (e1m6's eight pillars of t5, e1m3's five of t12).
// A door that sinks alone is a gate, not a stair (hip2m1's tall bars before the key, which three
// buttons sink; Dissolution's r2m5 has one too), and stays a mover the plan waits on. By index.
std::vector<uint8_t> sunk_stair(std::span<const EntityBlock* const> steps);
// Whether a level `trigger_push` (its box, its `angle` in degrees) carries whoever stands in it
// into `kill`: its box moved on along the push by its own length meets it (one the push runs
// away from, even touching its back, carries nobody in). Only pushes along an
// axis are read (rboss's two run south into its pits); up, down and any other angle carry none.
// Such a push kills as its pit does (`hurt_boxes` adds its box).
bool push_carries_into(const HurtBox& push, int angle, const HurtBox& kill);
// Cuts from `g` every walk, drop and jump whose line (every 16 units across, at its higher end's
// height, and a drop anywhere down to its floor's height under that line) takes a standing
// player's box into a killing box: rboss's electric strip in a pit's
// floor lies between nodes on either side of it, and a walk across it killed him. How many cut.
// A drop's landing too: on its floor up to `kDropCarry` on past its node, where a fall at a
// run carries on; and a jump down's all the way down over its landing.
constexpr float kDropCarry = 96;
int64_t cut_hurt_links(NavGraph& g, const std::vector<HurtBox>& boxes);

// Cuts the ways down the shaft of a plat a touch calls (`NavMover::by_touch`): its field fills the
// shaft, so it comes up under whoever falls in and carries him back. Returns how many.
int64_t cut_lift_falls(NavGraph& g, std::span<const NavMover> movers);
// Cuts the rides up on a lift that stays down while he is on it (`NavMover::held_down`): the way
// is down its shaft and out at the bottom. Returns how many.
int64_t cut_held_rides(NavGraph& g, std::span<const NavMover> movers);
// A door that may be a lift: its edict, and its solid where it stands.
struct LiftCar {
  int32_t ent = -1;
  ge::shooter::Solid solid;
};
// Cuts the ways through the walls and railings of the `cars`, doors that rise with whoever stands
// on their floor (mine3's lift out: open on one side, a post at two corners, knee-high rails). The
// nav walks where a door stands as if it were not there, and he pressed at the rail from the side.
// A door with no floor of its own to stand on is no car and keeps its ways. Returns how many;
// `walled` marks the nodes in the walls themselves, which no later bridge may land on.
int64_t cut_car_walls(NavGraph& g, std::span<const LiftCar> cars, std::vector<uint8_t>& walled);
// Tells each fall or walk through a pillar that sinks when called (`NavMover::sinks`), where it
// stands raised, that mover (`NavLink::mover`), so the pilot waits for it to go down. The nav's
// proofs hold it sunk, its top level with the floor they land on. Returns how many.
int64_t tag_sunk_falls(NavGraph& g, std::span<const NavMover> movers);
// The map's nav built into `out` (whose world and graph the movers point into: keep it where it
// is), on either map family: the clip hulls of `spec.models` or the brushes of `spec.brushes`.
// `book`: the game's people's tricks and routes by map (shooterbots/map_book.hpp), each proven by
// the move. False with `error` when no floor holds a node. `set`: the grid's (a trick map's narrow
// platforms need a finer one than the default 32 units: the `se-trick` lab's --spacing).
// A version 46 map's always looks for the ways narrower than it (`NavSettings::squeeze`).
bool build_map_nav(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                   const ge::shooterbots::MapBook& book, const char* start_class, MapNav& out,
                   std::string& error,
                   const ge::shooterbots::NavSettings& set = ge::shooterbots::NavSettings{});
// The grid a campaign's map is built on: its corridors narrower than the grid get nodes
// (`NavSettings::squeeze`), so a narrow way out of a room does not seal a bot in it, and so do
// its slots (`NavSettings::pockets`); its walks along a beam over a deep fall are lips
// (`NavSettings::beams`), and a gap narrower than the grid is hopped (`NavSettings::hops`).
// A jump over lava is taken only where walking round takes much longer (`kCampaignHarmJump_s`): he
// has one life and the whole map's time, and a miss is the end of him (e1m7's rune's island, left
// by a jump over the lava with its steps down to the ledge at his back).
inline constexpr float kCampaignHarmJump_s = 8;
inline ge::shooterbots::NavSettings campaign_nav_settings() {
  ge::shooterbots::NavSettings set;
  set.squeeze = true;
  set.pockets = true;
  set.beams = true;
  set.hops = true;
  set.one_leap = true;
  set.lift_leaps = true;
  set.harm_jump_s = kCampaignHarmJump_s;
  return set;
}
// Quake II's campaign keeps the plain grid: the squeeze nodes were measured on Quake's packs
// alone, and base1's 298 moved its route onto a wedge it stood in from 60 s (it had finished at
// 479 s).
inline ge::shooterbots::NavSettings q2_campaign_nav_settings() {
  ge::shooterbots::NavSettings set;
  set.pockets = true;  // its slots keep their nodes: boss2's escape pods are the way out
  // fact1's lift rises free in its hall, a jump short of the ledge that leads to the ladder up.
  set.lift_leaps = true;
  set.harm_jump_s = kCampaignHarmJump_s;
  return set;
}
// Quake II's move as the nav and the pilot read it: its top speed (300) and friction (6) (its
// stop speed, acceleration and gravity are Quake's already), and its air: with the
// server's air acceleration `air_accelerate` 0 (`q2_air_accelerate`, its default) a plain
// acceleration of 1 against the whole wish, a jump's flight barely steered; otherwise 10 against
// a wish of 30, Quake's strafing. In the water half the wish swum and its own water jump (350 up,
// a lip within 20 over the origin), so the climbs out the swim proves are ones it can make.
ge::shooter::MoveSettings q2_nav_move(float air_accelerate);

// Whether a climber's box rises clear up the ladder `lmins`..`lmaxs` from the foot at `o`, facing
// heading `face` (0, 90, 180 or 270: into the ladder): in front of its face (pressed to it, as the
// climb holds forward) and across it no nearer its sides than his half width, straight up to
// `kLadderClimbClear` under its top. A ladder that runs on down a sloped wall under an overhang
// (boss2's shaft out of the pit under the gallery: the shaft 3 units in from the wall the ladder
// climbs below it) stops the climber's head under the overhang for good, and links nothing.
// `met` gets the edict in the way (0 the world, -1 none).
constexpr float kLadderClimbClear = 24;
bool ladder_climb_clear(const ge::shooter::Server& sv, ge::shooter::Vec3f lmins,
                        ge::shooter::Vec3f lmaxs, ge::shooter::Vec3f o, float face,
                        int32_t* met = nullptr);

// The box a blade sweeps once turning (a `func_rotating`'s brush model `mins`..`maxs`, turned
// round `origin` or its box's middle, about x for flag 4, y for 8, else z): the disc round the
// axis through its farthest corner, its own extent along the axis. A box off `origin` is the
// model built round it, moved there. boss2's gallery blade, started by a floor plate in front of
// its doorway, held him in its turn for the rest of the map; its sweep is harm (`HurtBox::near`
// false: only a node in it).
ge::shooterbots::HurtBox blade_sweep(ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                                     const ge::shooter::Vec3f* origin, int flags);

}  // namespace ge::shooterbots
