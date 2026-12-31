// NAVIGATION PROVEN BY THE MOVE: where a player can go on a map, found by asking the player move
// itself. A bot plans on this graph and then plays through the same move a person does, so a link
// exists only where a person's commands would really get there, and a change to the move (a step
// height, the friction, the air) changes the graph the next time it is built.
//
// THE NODES (`build_nav`): the map's floor is sampled on a grid of `spacing` units across the world
// solid's bounds. Down each grid column, from the top, the player's box is traced down
// (`player_trace`); a hit on a plane with normal z >= 0.7 (a floor a player stands on) is a node at
// the trace's end, the box's origin 24 above the feet and 1/32 above the floor, as the move itself
// snaps a standing player. The column is searched again below that floor for the next free space,
// so a room under a ledge gets its own nodes. TREADS: a stair's tread narrower than the grid (16
// deep, between two columns' samples) would leave a riser too high to jump; between two
// neighbouring columns more than a step and at most two jumps apart, the floor is sampled every 4
// units on the line between them, and a floor strictly between their heights gets a node at the
// middle of its run, in the column that holds it (`NavSettings::treads`, off by default). A node is
// numbered in column order (x outer, y inner) and then from the top down, so the graph is a pure
// function of the world and the settings.
//
// THE LINKS, in two passes. First from every node to every node of the eight neighbouring columns
// (at most 64 units up). Then to nodes further away but within `reach` and 64 units up, where the
// first pass's walks do not already get there in 1.5 times a straight run's time and a quarter
// second: the target higher than a step and at most 2.5 columns across, or a gap between them (a
// column on the straight line with no floor within 24 units of either end's height, where the
// player's box is free at the higher end's height: a pit, not a wall), tried only between two EDGE
// nodes (those with a neighbouring column that has no floor near their height). Each
// candidate is PROVEN (`prove_link`): a player standing still at the start is given commands of
// `msec` (77 a second at 13 ms), the view turned at the target every command and the forward axis
// pressed to the full, and is moved by `player_move` over the same solids until it stands on the
// ground within `arrive` units across and 2 up or down of the target (reached), or runs out of
// `limit_s`, or falls below the target, or gets no nearer for a quarter second on the ground (in
// the air a player overshoots and comes back), or (a jump) touches the ground anywhere before the
// target (refused: one flight; a standing jump may land 24 units short and step on). The kinds,
// tried in this order until one reaches (a neighbour: walk, then jump when it is higher than a
// step; anything further: jump):
//   walk   no button; the target within a step's height of the start or below it (a drop when it
//          is more than a step below: it walks off and falls);
//   jump   a jump on the move: the player starts moving toward the target at the full
//          `maxspeed`, then half and a quarter of it (the link keeps the speed that reached: the
//          pilot arrives at it), the jump pressed on the first command; kept only when the floor
//          behind the start has room to run up (`run_up` units of free, level ground straight
//          back: the move reaches full speed from standing in about a tenth of a second, some 16
//          units); last, onto a neighbour, a STANDING jump (speed 0, no run-up): stairs too
//          high to climb and too shallow to run up on, hopped against the riser as people do.
// A link's TIME is the proof's, in seconds; the graph's search costs links by it.
//
// Built once a map, off the hot path (it allocates); `nav_route`, `nav_nearest` and the reads do
// not allocate beyond the route's own vector. Deterministic to the bit: floats in the move's own
// order, the view's yaw through core's libm. Held by tests/shooterbots_nav_test.cpp and drawn by
// the `se-nav` lab.
//
// ge:summary Navigation proven by the move: floor nodes off the hulls, links proven by player_move
// ge:keywords nav navigation nav-graph navmesh waypoint waypoints node link walk drop jump
// ge:keywords running-jump moving-jump run-up prove prove_link build_nav nav_route nav_nearest
// ge:keywords nav_add_links nav_close_entries teleport-link nav_reach nav_hash map_world
// ge:keywords reachability mover door plat ride route path a-star bot swim swim-node water
// ge:keywords rocket-jump flip back-rocket-jump rocket_burst rocket_blast turn-room tricks
// ge:keywords nav_add_tricks rocket-jump-level nav-jumper jump-level grenade-jump
// ge:keywords prove_grenade_jump grenade_at grenade-fuse blast-jump head-jump prove_head_jump
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "ai/path.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/pmove.hpp"
#include "shooter/world.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

struct NavSettings {
  // Set from another thread, the build is given up: the graph is then half made, for nobody to use
  // (`build_map_nav` answers false). Read once a node.
  const std::atomic<bool>* stop = nullptr;
  float spacing = 32;    // the grid's columns, units apart
  float reach = 224;     // the furthest a jump link is tried, units across
  float arrive = 8;      // a proof arrives within this across, units
  float limit_s = 2.5f;  // a proof gives up after this long, s
  float run_up = 32;     // a jump needs this much free, level floor behind its start
  int msec = 13;         // a proof's command length, ms
  // The stairs' treads between the grid's columns get nodes (`build_nav`). Off: on e1m2 they
  // found the yellow armour's south tread but cost frags elsewhere (many new standing jumps);
  // a key item's last steps are a scripted route's (games/q1/bots/q1_item_routes) instead.
  bool treads = false;
  // Floors in a corridor narrower than the grid get nodes (`nav_add_squeezes`). Off by default:
  // the campaign's maps turn it on, where a way out missed seals a bot in its room.
  bool squeeze = false;
  // What a jump over lava or slime costs a route on top of its time, s (`nav_harden_jumps`): a way
  // round this much longer is walked instead.
  float harm_jump_s = 2;
  // The floors of slots no column's box fits get nodes (nav_columns.hpp's pockets: boss2's escape
  // pods). Off by default: both games' campaigns turn it on, apart from the squeezes (Quake II's
  // campaign keeps those off).
  bool pockets = false;
  // A walk along a beam (a floor no wider than a player's box with a deep fall on both sides) is a
  // lip as a walk over lava is (`nav_mark_beams`: `NavLink::brink_side`). Off by default: Quake's
  // campaign turns it on (e1m6's zigzag beam over the spike pit).
  bool beams = false;
  // A gap narrower than a column (no floor halfway, no wall) hopped at `kHopRun` to the
  // neighbour on its far side. Off by default: Quake's campaign turns it on (e3m7's ledge by
  // its pit, where the teleporter sets him down: 20 units from the floor and no link off it).
  bool hops = false;
  // A pit that jumps in a row cross from beam to beam is tried in one jump as well, where one
  // proves (e4m2's hall of beams before its exit: the row's beams are hard to stop on). Off by
  // default: Quake's campaign turns it on.
  bool one_leap = false;
  // A free-standing lift's top is jumped off to the floors it lifts him to (e4m8's block before
  // the side galleries). Off by default: Quake's campaign turns it on.
  bool lift_leaps = false;
  // The view is a client's (a standalone bot's, `docs/sebot.md`): triggers are never sent, so a
  // teleporter counts by the map's entity text alone, left out only by a deathmatch's spawnflag.
  bool client_view = false;
};

// `ride`: stand on a mover's top at rest and be carried to its far end (a plat). `swim`: through
// the water, between two of its cells, from a pool's floor up into it or down out of it, into it
// off a dry edge, or out of it onto a dry node by the climb the move proved (shooterbots/swim.hpp
// `nav_add_swim`).
// `rocket`: a ROCKET JUMP (`prove_rocket_jump`): only for a player with the rocket launcher, its
// rockets and the health for the blast; left out of routes and reach unless asked for.
// `grenade`: a GRENADE JUMP (`prove_grenade_jump`): the same, for a player with the grenade
// launcher (a slow way up: the grenade's fuse is waited out).
// `script`: a SCRIPTED WAY a game wrote for the map (shooterbots/nav_script.hpp): a run of walked
// and hopped points proven by the move as one link, its steps `NavGraph::scripts[NavLink::script]`.
enum class NavKind : uint8_t { walk, drop, jump, ride, swim, rocket, grenade, script };
inline constexpr int kNavKinds = 8;
const char* nav_kind_name(NavKind k);

// MOVERS (doors, plats, anything pushed) are left out of the proofs: the caller lists each as an
// entity and its box (`NavMover`), and a node or a link whose swept box meets a mover's box carries
// that entity (`mover`): the way is open only while the mover is out of it, which the bot checks
// at run time. A mover the caller gives a `travel` (a plat) is also RIDDEN: for every node its box
// holds at rest, a node on its top at the far end of the travel (the columns traced again with
// the mover's model placed there), a `ride` link up to it costing the mover's `ride_s`, and links
// off that top node to the nodes beside it, proven with the mover there like any other.
//
// A jump at this speed or less needs no run-up: forward pressed on the spot and the jump a few
// frames later, before his feet have left even a ledge narrower than he is, units/s.
inline constexpr float kHopRun = 100;

// A mover the proofs leave out: its entity and its box in the world.
struct NavMover {
  int ent = 0;
  Vec3f absmin, absmax;  // its box at rest
  // A mover that carries a player (a plat): its model, where it goes from rest and how long a
  // ride takes (its wait at rest, then the travel), s. Without a model it is only an obstacle.
  const BrushModel* model = nullptr;
  // Or (a version 38 map's plat) its brush model traced by `tracer` (`brushes_solid`).
  ge::bsp::BrushTracer* tracer = nullptr;
  uint32_t brush_model = 0;
  Vec3f travel;
  Vec3f rest;  // where its model stands at rest (a map's plat is built at its top and lowered)
  float ride_s = 0;
  // A floor that sinks when its button is pressed and comes back after its wait (`rest` is down
  // there): it stands raised till then whoever waits under it, so nobody waits it out.
  bool sinks = false;
  // One of those called only by a trigger in its car at the top: from the bottom nobody calls it.
  bool top_called = false;
  // The field whose touch calls it down, if one does (no box: lo.x == hi.x).
  Vec3f call_lo{}, call_hi{};
  // One whose own field fills its shaft and calls it down as long as he stands in it: it takes him
  // down and never up again.
  bool held_down = false;
  // A plat of the first family: whoever touches the field up its whole shaft calls it to him, so
  // nobody goes down that shaft (it comes up under him).
  bool by_touch = false;
  // A MOVING PLATFORM (a train between path corners): where its model stands at each stop, in
  // its order round the track, how fast it goes and how long it waits at each; `rest` is where
  // it stood when the nav was built (its box there is absmin..absmax).
  std::vector<Vec3f> stops;
  std::vector<float> stop_wait_s;
  float speed = 100;
  // Its box's top this far over the floor on it (a rail or a crate riding along, ware1's platform):
  // `absmax` is that floor's height, here and in what the pilot sees of it now.
  float rim = 0;
  float dmg = 0;          // what it does to whoever it is blocked by (a crusher's), per blow
  int32_t end_stop = -1;  // the stop it stays at for good once there (a corner's wait -1), or -1
  // An ELEVATOR: a moving platform with a stop at each floor that moves only when its rider
  // presses one of the buttons beside its top. Its car may have a rim, or a roof, over its floor:
  // `rim` is how far its model goes on past that floor, and `absmax` is the floor's, here and as
  // it stands now. Each button's box, the stop it is pressed at, and
  // whether it sends the car a floor up or a floor down. Empty for a train, which moves by itself.
  struct Call {
    Vec3f lo, hi;
    int32_t stop = 0;
    bool up = true;
    // Which way it is pushed in (level, a unit long), and whether that is only done from off the
    // car, by the floor beside it: pressed first and then stepped on (ware1's at its foot).
    Vec3f into{};
    bool beside = false;
  };
  std::vector<Call> calls;
};

// Whether the mover carries a player (a plat of either map family), not only blocks one.
inline bool ridden(const NavMover& m) { return m.model != nullptr || m.tracer != nullptr; }
// Whether it is a moving platform (two stops or more).
inline bool moving_platform(const NavMover& m) { return ridden(m) && m.stops.size() >= 2; }
// What a step on or off it at stop `k` costs more, s: a corner it passes without waiting there, on
// a run that waits at others, is a moment to catch (e2m4's ring over the pit stands two seconds at
// one side of a ledge and passes the other's: he waited at the second, round after round).
inline float passing_s(const NavMover& m, size_t k) {
  bool waits = false;
  for (const float w : m.stop_wait_s) waits = waits || w > 0;
  return waits && k < m.stop_wait_s.size() && m.stop_wait_s[k] <= 0 ? 5.f : 0.f;
}
// Whether it is an elevator (a moving platform sent from floor to floor by its rider's buttons).
inline bool elevator(const NavMover& m) { return moving_platform(m) && !m.calls.empty(); }
// Whether it is one that runs to a last stop and stays there.
inline bool runs_out(const NavMover& m) {
  return moving_platform(m) && !elevator(m) && m.end_stop >= 0 &&
         static_cast<size_t>(m.end_stop) < m.stops.size();
}
// A ridden mover as a solid of a move's world, its model standing at `origin`.
Solid mover_solid(const NavMover& m, Vec3f origin);

struct NavNode {
  Vec3f origin;  // the standing player's origin
  int32_t first_link = 0, links = 0;
  int32_t col = 0, row = 0;  // its grid column
  int32_t mover = -1;        // the entity a mover whose box holds this node, or -1
  int32_t ride = -1;         // a node on a ridden mover's top at the far end: that mover, or -1
  int32_t stop = -1;         // on a moving platform's top: the stop it stands at then, or -1
  bool swim = false;         // a swim node: a wet cell's centre (no floor under it)
  bool wet = false;          // in water: a swim node, or a floor node under water (a pool's floor)
};

// A scripted way's steps (shooterbots/nav_script.hpp): each point a standing player's origin,
// jumped onto (`hop`, a stair's tread) or walked to.
struct ScriptStep {
  Vec3f at;
  bool hop = false;
  bool duck = false;  // walked to ducked (a crawlway under a low roof: Quake II's)
};
struct NavScript {
  std::vector<ScriptStep> steps;
};

// A way out of a pit of liquid by a rocket (shooterbots/escape.hpp): where the swimmer starts
// backing (eyes just under the surface), the view's heading away from the ledge, the shot's pitch
// down, the node landed on, the blast's points and the proof's time (backing and flight), s.
struct NavEscape {
  Vec3f from;
  float yaw = 0;
  float pitch = 80;
  int32_t to = -1;
  float damage = 0;
  float time_s = 0;
  int8_t fire_level = 2;  // the shot goes rising at this waterlevel or less (3 under, 2 eyes out)
};

struct NavLink {
  int32_t to = 0;
  NavKind kind = NavKind::walk;
  float time_s = 0;    // the proof's time
  int32_t mover = -1;  // a mover the proof's path crosses, or -1
  float speed = 0;     // a jump's speed toward the target at its start, units/s
  bool back = false;   // a rocket jump played as the flip (`RocketJumpSpec::back`)
  float pitch = 0;     // a rocket jump's shot, degrees down (0: the player's own)
  uint8_t level = 0;   // a rocket jump's: the least jumper's level that takes it (`NavJumper`)
  float lead = 0;      // a grenade jump's: the jumper stands this far past the grenade, units
  // A grenade jump's: a COMBO, a rocket fired straight down on the jump as the grenade bursts
  // (both launchers and two rockets: `NavJumper::combos`).
  bool combo = false;
  // A standing jump up into an updraft (map_nav.cpp `push_links`): taken from a stand, no keys,
  // so the draft takes him at its middle.
  bool updraft = false;
  int32_t script = -1;  // a scripted way's: its index in `NavGraph::scripts`
  bool teleport =
      false;            // a teleporter's: walked INTO its trigger (at the link's start), not across
  int32_t escape = -1;  // a rocket out of a pit's liquid: its index in `NavGraph::escapes`
  bool brink = false;   // a walk or drop along the lip over lava or slime (`nav_mark_harm`)
  bool brink_side =
      false;  // a walk or drop whose side step falls into lava or slime (`nav_mark_side_harm`)
  bool snare =
      false;         // into a trap's line of fire or onto a crusher's plate (`NavJumper::snare_s`)
  bool gap = false;  // a jump over a gap at a hopper's speed (`speed` past a run's; nav_gaps.hpp)
  bool tight =
      false;  // a jump over a pit a few units from a wall or a miss (`nav_mark_tight_jumps`)
  bool deadly = false;  // a leap over lava or slime (`nav_harden_jumps`)
  bool hot = false;     // a blast jump the server's hot file recorded (`NavJumper::hot`)
  // A climb up a ladder (a game's, unproven: the move it is proven on has no ladders): faced at
  // `face` (degrees, into the ladder), forward held with the view up, until over its top.
  bool ladder = false;
  float face = 0;
  float leave_z = 0;  // and one left sideways onto a floor beside it: from this height (0: its top)
  // A moving platform's link (onto it, off it, or a ride on it): the stop the platform stands at
  // for it (onto and off: then; a ride: where it ends), or -1.
  int32_t stop = -1;
};

// A blast jump: a rocket jump or a grenade jump.
inline bool nav_blast(NavKind k) { return k == NavKind::rocket || k == NavKind::grenade; }

// WHO TAKES A BLAST JUMP on a route or a reach: nobody, by default. Rocket jumps with `rockets`,
// grenade jumps with `grenades`; a jumper of `level` (0 amateur, 1 intermediate, 2 expert) takes
// none above his level, and each costs him `extra_s` more than its link's time (the health and
// the ammunition, weighed by how sure his hands are: the less sure, the more a jump must save
// before he tries it).
struct NavJumper {
  bool rockets = false;
  bool grenades = false;
  bool combos = false;   // the combos (`NavLink::combo`) taken: both launchers, two rockets
  bool scripts = true;   // the scripted ways taken (a game's switch)
  bool escapes = false;  // the rockets out of a pit's liquid (`NavLink::escape`) taken
  bool gaps = false;     // the jumps over a gap at a hopper's speed (`NavLink::gap`) taken
  bool hot = true;       // the blast jumps a hot file recorded (`NavLink::hot`) taken
  // A hopper not yet at a gap's speed takes a gap whose takeoff the route reaches this long or
  // more after setting off (room to hop up to the speed on the way); negative: never.
  float gap_build_s = -1;
  uint8_t level = 2;
  float extra_s = 0;
  // A walk or drop along a lip over lava or slime (`brink` or `brink_side`) costs this share of
  // its time more (`sidebrink`: a route up a ramp over a pit keeps to its middle, off the edge).
  float lip_share = 0;
  // A link into a trap's line of fire or onto a crusher's plate (`NavLink::snare`) costs this much
  // more, s: walked round where there is a way round.
  float snare_s = 0;
  // A jump with no room to miss (`NavLink::tight`) costs this much more, s: people take the
  // roomier line beside it.
  float tight_s = 0;
  // `midroute`: a walk into a node at its floor's edge (`NavGraph::room` 0: a wall, a drop beside
  // it) costs this share of its time more, one a grid step further in half that: a route keeps to
  // a lane's middle where that is cheap, as people fly a room (dm2's pillars: the grid's shortest
  // way runs 26 units off them, people's flights 70-100). Needs `nav_room`.
  float wall_share = 0;
  // `jumpcuts`: every cut link kept off the route (a jump missed twice, pilot.cpp `missed_jump`);
  // off, only those through a mover or a gap trick.
  bool cuts_all = false;
  // Whether he takes `l` at all (any link but a blast jump or a gap's: always).
  bool takes(const NavLink& l) const {
    if (l.kind == NavKind::script) return scripts;
    if (l.escape >= 0) return escapes;
    if (l.gap) return gaps && l.level <= level;
    if (!nav_blast(l.kind)) return true;
    if (l.hot && !hot) return false;
    if (l.combo) return combos && l.level <= level;
    return (l.kind == NavKind::rocket ? rockets : grenades) && l.level <= level;
  }
  // Whether he takes the gap `l` reached `at_s` into the route, building the speed on the way.
  bool builds_to(const NavLink& l, double at_s) const {
    return l.gap && gap_build_s >= 0 && l.level <= level && at_s >= gap_build_s;
  }
  // What `l` costs him, s.
  float cost_s(const NavLink& l) const {
    if (nav_blast(l.kind)) return l.time_s + extra_s;
    const float walked = l.brink || l.brink_side ? l.time_s * (1 + lip_share) : l.time_s;
    return walked + (l.snare ? snare_s : 0) + (l.tight ? tight_s : 0);
  }
};

// How the build went, for the lab.
struct NavCounts {
  int64_t columns = 0, proofs = 0, commands = 0;
  int64_t refused = 0;              // candidates no kind reached
  int64_t no_run_up = 0;            // jumps that reached but had no room to run up
  int64_t treads = 0;               // tread nodes added between columns
  int64_t squeezes = 0;             // squeeze nodes added in corridors narrower than the grid
  int64_t by_kind[kNavKinds] = {};  // links kept, by NavKind
};

// A box in the world, `mins` to `maxs`.
struct NavBox {
  Vec3f mins, maxs;
};

struct NavExtraLink;  // (below)

struct NavGraph {
  NavSettings set;
  MoveSettings move;  // the move its links were proven with; the pilot flies with it
  Vec3f lo, hi;       // the grid's corner and far corner (the world's bounds)
  int32_t cols = 0, rows = 0;
  std::vector<NavNode> nodes;
  std::vector<NavLink> links;  // each node's run [first_link, first_link + links)
  // The fastest any link crosses ground, units a second (`nav_fastest`, the route's heuristic):
  // worked out on first use and kept while `links` stays at the same storage and size. A change to
  // a link's time or a node's place in place clears it (`nav_links_changed`); a debug build checks
  // it on every route. A graph is routed on by one thread at a time.
  mutable double fastest = 0;
  mutable const NavLink* fastest_at = nullptr;
  mutable size_t fastest_n = 0;
  std::vector<int32_t> col_first, col_n;  // each grid column's nodes (top first); a ridden
                                          // mover's top nodes come after every column's
  std::vector<NavMover> movers;           // the movers it was built with, at rest
  // The entities of every train and door that hurts whoever it meets, the ones the nav holds as
  // solid where they end up among them (they are not in `movers`): what a bot steps clear of.
  std::vector<int32_t> crushers;
  NavCounts counts;
  // The swim nodes (shooterbots/swim.hpp `nav_add_swim`), after every other node: from `swim_first`
  // on, each a wet cell of the cube grid at `swim_lo`, `swim_cell` a side, found by its cell.
  int32_t swim_first = -1;
  Vec3f swim_lo;
  float swim_cell = 0;
  int32_t swim_nx = 0, swim_ny = 0, swim_nz = 0;
  std::vector<int32_t> swim_node;  // each cell's swim node, -1 none
  // The nodes at the top of water a mover raises (bot/brain/map_nav_floods.cpp), after the swim
  // nodes: from here on, or -1. In no column and no cell, looked through one by one.
  int32_t flood_first = -1;
  // Each node's ROOM (`nav_room`): grid steps to the nearest edge of its floor; empty until asked.
  std::vector<uint8_t> room;
  // The scripted ways a game added (`NavKind::script` links index them).
  std::vector<NavScript> scripts;
  // The rockets out of a pit's liquid (`NavLink::escape` links index them; shooterbots/escape.hpp).
  std::vector<NavEscape> escapes;
  // The draughts up (a push's box) narrower than a grid step: no node stands in the middle of one,
  // so whoever rides it steps into its middle himself (`draft_middle`, pilot_route.cpp).
  std::vector<NavBox> drafts;
  // The drops through a hole narrower than a grid step, and where over it each is let go from
  // (`slit_middle`, pilot_route.cpp).
  struct Slit {
    int32_t from = -1, to = -1;
    Vec3f middle;
  };
  std::vector<Slit> slits;
  // Each node's: a floor in lava or slime (`nav_mark_harm`); empty: none known.
  std::vector<uint8_t> harm;
  // A campaign's (0: off): a fall deeper than this to where the walk knows no floor, nor water, is
  // one into a hole near a known pit (mine4's shafts), harm too to the brink's guard.
  float hole = 0;
  // Each node's: shallow slime waded for want of another way (nav_breakout.hpp `nav_wade`); empty:
  // none.
  std::vector<uint8_t> waded;
  // The boxes of the triggers that kill (map_nav.hpp's `hurt_boxes`): pits the world's contents do
  // not show, which the brink guard keeps off (`nav_hurt_at`); empty: none.
  std::vector<NavBox> hurt_boxes;
  // The links into doors that only a trigger on their other side opens (map_nav_parts.hpp's
  // `one_way_links`): no way for a match's players.
  std::vector<NavExtraLink> one_way;
  // Which of them are off now, one for each (a field its name turned off: the way through sets it
  // as it sees one gone; shared by the bots of a match). Null: all of them stand for good.
  std::shared_ptr<std::vector<std::atomic<uint8_t>>> hurt_off;
  // Where the lasers start that only sting (bot/brain/beams.hpp): walked through when need be.
  std::vector<Vec3f> mild_beams;
};

// Whether link `l` from node `a` may wait for its mover, the time a route adds for one
// (`mover_penalty_s`): not a step along a moving platform's own top (e4m4's raft: off it onto the
// shore and back on by its other end was the cheaper way along it).
inline bool nav_link_waits(const NavGraph& g, const NavNode& a, const NavLink& l) {
  return l.mover >= 0 && !(l.kind == NavKind::walk && a.stop >= 0 && a.mover == l.mover &&
                           g.nodes[static_cast<size_t>(l.to)].mover == l.mover);
}

// Whether a build was told to give up (`NavSettings::stop`).
inline bool nav_stopped(const NavSettings& set) {
  return set.stop != nullptr && set.stop->load(std::memory_order_relaxed);
}

// One proof's result.
struct NavProof {
  bool reached = false;
  bool landed = false;  // a blast jump's: blown into the air and down again, standing (anywhere)
  float time_s = 0;     // to arrival (or to the refusal)
  int commands = 0;
  Vec3f end;     // where the player stood at the end
  Vec3f lo, hi;  // the player's box swept over the proof
};

// The move's solids of a map alone: solids[0] its world model (hulls 0 and 1, its bounds).
void map_world(const BrushModel& map, MoveWorld& world);

// Moves a player from `from` toward `to` by commands as the header says; `kind` picks the buttons
// and the start (walk and drop: standing, no button; jump: moving at `speed` toward `to`, jump
// pressed first). `path`, when given, gets each command's
// origin.
NavProof prove_link(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                    NavKind kind, float speed, const NavSettings& set,
                    std::vector<Vec3f>* path = nullptr);

// A HEAD JUMP: a teammate stands at `from` (a standing origin, his box a solid), the jumper on his
// head, then a jump toward `to` moving at `speed` as `prove_link`'s.
NavProof prove_head_jump(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                         float speed, const NavSettings& set);

// The graph of `world` (solids[0] the world, its mins and maxs its bounds; any other solid in the
// list is proven against too), the movers left out and tagged.
void build_nav(const MoveWorld& world, std::span<const NavMover> movers, const MoveSettings& move,
               const NavSettings& set, NavGraph& g);

// The node nearest `p` among the columns round it, the ridden movers' top nodes (within 256
// across) and the swim node of the cell `p` is in, within 64 units up or down; -1 when none.
int32_t nav_nearest(const NavGraph& g, Vec3f p);

// A link a map adds that no proof finds (a teleporter: from every node its trigger holds to the
// node at its destination), at `time_s`.
struct NavExtraLink {
  int32_t from = 0, to = 0;
  NavKind kind = NavKind::walk;
  float time_s = 0.1f;
  float speed = 0;        // a jump's speed at its start, units/s (NavLink::speed)
  bool back = false;      // a rocket jump's flip (NavLink::back)
  float pitch = 0;        // and its shot (NavLink::pitch)
  uint8_t level = 0;      // and its level (NavLink::level)
  float lead = 0;         // a grenade jump's stand past the grenade (NavLink::lead)
  bool combo = false;     // and a rocket on it as it bursts (NavLink::combo)
  bool updraft = false;   // a standing jump up into an updraft (NavLink::updraft)
  int32_t mover = -1;     // a mover the way crosses (NavLink::mover): shut, it bars the link
  int32_t script = -1;    // a scripted way's steps (NavLink::script)
  bool teleport = false;  // a teleporter's (NavLink::teleport)
  int32_t escape = -1;    // a rocket out of a pit's liquid (NavLink::escape)
  bool gap = false;       // a jump over a gap at a hopper's speed (NavLink::gap)
  bool hot = false;       // a blast jump a hot file recorded (NavLink::hot)
  bool ladder = false;    // a climb up a ladder (NavLink::ladder)
  float face = 0;         // and the heading into its face (NavLink::face)
  float leave_z = 0;      // and the height it is left sideways at (NavLink::leave_z)
  int32_t stop = -1;      // a moving platform's stop it is for (NavLink::stop)
  bool deadly = false;    // over lava or slime (NavLink::deadly)
};

// THE ROCKET JUMP, as the baseline mod makes it (games/shooters_edge/rules: common_weapons.cpp's
// `launch`, combat.qc's `radius_damage` and `blow_push`): the player runs at the target at `speed`,
// and on one command presses jump and fires with the view `pitch` degrees down; the rocket starts
// at the eye less 8 (and 8 down), flies at `missile_speed` and bursts `back_off` short of where it
// meets the world; the blast takes `damage` less half the distance to the player's middle, half
// of that to its own shooter, and pushes him `push` units/s a point away from the burst. From
// there the view is on the target and forward held through the flight, as in a jump.
// THE FLIP (`back`): the skilled rocket jump. The player runs at the target and turns into the
// jump, strafing through the turn (`flip_keys`), so he leaves the floor at speed with his back to
// it; he fires `back_pitch` down behind him with the jump and turns the view back to the target
// in flight at `turn` degrees a second, strafing round the other way. The burst behind pushes him
// forward as much as up: a flatter, faster flight than the shot at the feet, under a lower ceiling,
// and the pitch places it (steeper: higher and shorter), so a skilled player lands it on the spot
// he chose.
struct RocketJumpSpec {
  float pitch = 80;  // degrees down at the shot (straight down leaves no wish across the floor)
  float missile_speed = 1000, back_off = 8;
  float damage = 120, self_share = 0.5f, push = 8;
  float eye = 22;
  bool back = false;
  float back_pitch = 55;  // degrees down at the shot behind
  float turn = 720;       // the view's turn back in flight, degrees a second
  // The free floor its turn into the jump needs beyond the run-up at the full speed, units (a
  // human hand's turn round, 0.4 s, at 320; less in proportion slower).
  float turn_room = 128;
  // Commands run straight at the target before the jump and the shot (0: jump at once): a run-up
  // over a step, a stair or a ramp that lifts the jump at its end (shooterbots/jump_finder.hpp).
  int run = 0;
};
// The keys a player holds turning round on a run toward heading `way` with the view at `view`
// (degrees): of the eight a hand presses (forward, back, a side, or a side with either), the one
// nearest the way in the view's frame; `forward` and `side` -1, 0 or 1 (side right positive).
void flip_keys(float way, float view, float& forward, float& side);

// The rocket a player standing at `origin` fires along the view `angles` (pitch down, yaw): where
// it bursts and how long it flies first, s; `ok` false when it meets nothing within 4096.
struct RocketBurst {
  bool ok = false;
  Vec3f at;
  float flight_s = 0;
};
RocketBurst rocket_burst(const MoveWorld& world, Vec3f origin, Vec3f angles,
                         const RocketJumpSpec& rj = {});
// The blast at `at` on its own shooter `s`: the push away from it, off the ground; returns the
// points it takes from him, 0 when he stands too far for any.
float rocket_blast(MoveState& s, Vec3f at, const RocketJumpSpec& rj = {});

// The rocket jump from `from` toward `to` run on the move with the blast's push; reached as a
// jump is (standing on the target, or landed anywhere when the caller reads `end`). `health`, when
// given, gets the blast's points to the jumper.
NavProof prove_rocket_jump(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                           float speed, const NavSettings& set, const RocketJumpSpec& rj = {},
                           float* health = nullptr, std::vector<Vec3f>* path = nullptr);

// THE GRENADE JUMP, as the baseline mod throws a grenade (weapons.qc's `fire_grenade`): from the
// eye less 8 (and 8 down) along the view at `speed`, `up` more upward, falling at `gravity`,
// bouncing off the world (its speed into the surface turned back by `bounce` less one), at rest
// on a floor once a bounce leaves it rising slower than 60, and bursting `fuse` seconds after the
// shot with a rocket's blast (`blast`: its damage, share and push). The player stands still at
// the start and fires `pitch` down toward the target; the grenade rolls to rest ahead of him; he
// walks to `lead` units past it toward the target (its owner passes through it: the blast behind
// throws him forward as well as up), presses jump `jump_before_s` before the fuse and holds
// forward at the target through the flight.
struct GrenadeJumpSpec {
  float pitch = 80;
  float speed = 600, up = 200, gravity = 800, bounce = 1.5f, fuse = 2.5f;
  float jump_before_s = 0.1f;
  // A COMBO: a rocket fired this far down (degrees) on the jump command as well; 0: none.
  float rocket_pitch = 0;
  RocketJumpSpec blast;  // the burst's damage, self share and push, and the eye's height
};
// Where a grenade fired by a player standing at `origin` along the view `angles` is `t` seconds
// after the shot (its flight run in `msec` steps against the world).
Vec3f grenade_at(const MoveWorld& world, Vec3f origin, Vec3f angles, float t,
                 const GrenadeJumpSpec& gj = {}, int msec = 13);
// The grenade jump from `from` toward `to`, standing `lead` past the grenade, run on the move with
// the blast's push; reached as a rocket jump is. `health`, when given, gets the blast's points.
NavProof prove_grenade_jump(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                            float lead, const NavSettings& set, const GrenadeJumpSpec& gj = {},
                            float* health = nullptr, std::vector<Vec3f>* path = nullptr);

struct NavRoute {
  std::vector<int32_t> nodes;  // from the start to the goal; empty: no way
  float time_s = 0;            // the links' proof times summed
  size_t expanded = 0;
};

// The fastest any link of `g` crosses ground (the straight distance over its proof time), units a
// second; kept in `g` between calls (`NavGraph::fastest`).
double nav_fastest(const NavGraph& g);
// Clears `g`'s kept `nav_fastest` after a link's time or a node's place changed in place.
inline void nav_links_changed(NavGraph& g) { g.fastest_at = nullptr; }

// Whether `l` is a walk over the floor under `mover`, a lift called only from its top: with it
// raised for good its ride is barred, its pit's floor is not (e3m2's, the only way out of it a
// walk to the teleporter beside it).
bool nav_under_raised(const NavGraph& g, const NavLink& l, int32_t mover);

// The quickest way from node `from` to node `to` (A* on the proofs' times, the heuristic the
// straight distance at the fastest speed any link has); links through a mover cost
// `mover_penalty_s` more, links through a mover in `barred` (a door found shut) are not taken, and
// nor is any link in `cut` (its `from` and `to`: a way an open door's leaf still stands across);
// rocket jumps as `jumper` takes them. `cut` is read on links through a mover and gap tricks only;
// `shut` on every link (a bridge or a floor door the nav holds as a solid carries no mover, so its
// links shut while it is in were taken as `cut`: `bridgeseen`).
NavRoute nav_route(const NavGraph& g, int32_t from, int32_t to, ai::Search& search,
                   float mover_penalty_s = 1, std::span<const int32_t> barred = {},
                   std::span<const NavExtraLink> cut = {}, const NavJumper& jumper = {},
                   std::span<const NavExtraLink> shut = {});

// Every node a player at node `from` can get to (`search.reached(n)` after; costs the links'
// times), and how many, `from` itself included; rocket jumps as `jumper` takes them, and no link
// through a mover in `shut` (a door shut that no route goes through), nor any in `shut_links`
// (onto a bridge still in: `nav_route`'s `shut`).
int32_t nav_reach(const NavGraph& g, int32_t from, ai::Search& search, const NavJumper& jumper = {},
                  std::span<const int32_t> shut = {},
                  std::span<const NavExtraLink> shut_links = {});

// Adds `extra` to each node's run of links (after the proven ones), keeping the runs contiguous.
void nav_add_links(NavGraph& g, std::span<const NavExtraLink> extra);

// Closes the nodes `closed` marks (one byte a node, nonzero closed) to entry from the rest: every
// link from an open node into a closed one is cut, the links out of them and among them kept (a
// pool no route should lead into, left by its own way out). Returns how many links were cut, and
// lists them in `cut_links` when given (the ways in, for a caller that enters on purpose).
int64_t nav_close_entries(NavGraph& g, std::span<const uint8_t> closed,
                          std::vector<NavExtraLink>* cut_links = nullptr);
// The same for the nodes that `harm` (lava, slime), but for a lift that stands in the harm: one
// ridden only from harmed floor whose top has no clean floor beside it keeps its steps back down.
// Whoever stands up there came through the harm already (e4m5's lift in the slime pool: he rode it
// up out of the slime and stood on its top for the rest of the map).
int64_t nav_close_harm(NavGraph& g, std::span<const uint8_t> harm);

// THE HARM AND ITS BRINK (`nav_mark_harm`): the floor nodes in lava or slime kept on the graph
// (`NavGraph::harm`), and every walk or drop passing within `reach` across of one lying a step or
// more under it marked `brink`: the lip of a lava pit, where a hop's arc or a side step ends in
// it (the pilot's hop and strafe stretches end there: `PilotSettings::brink`). Returns how many
// links it marked.
int64_t nav_mark_harm(NavGraph& g, std::span<const uint8_t> harm, float reach = 40);
// Whether a harm node lies within `reach` across of `p` and under it (8 units or more).
bool nav_harm_near(const NavGraph& g, Vec3f p, float reach);
// Whether the floor a player at rest at `p` stands on is a harm node's: the node nearest him within
// two cells and a jump's height is one. It knows what the liquid in the pit now does not show
// (waste3's slime tank, drained as the map begins, with no way out of it).
bool nav_harm_floor(const NavGraph& g, Vec3f p);
// The node of that floor: the nearest within two cells and a jump's height, -1 none.
int32_t nav_floor_node(const NavGraph& g, Vec3f p);
// Whether a player standing at `p` (16 round, 24 down, 32 up) touches one of `NavGraph::hurt_boxes`
// (a pit a killing trigger fills, which no contents show).
bool nav_hurt_at(const NavGraph& g, Vec3f p);
// Whether one lies under `p` and over height `floor_z` (the void round a map in the air: far below,
// no floor between).
bool nav_hurt_under(const NavGraph& g, Vec3f p, float floor_z);
// Whether the move's air keys carry a flight (an air acceleration with no cap on the wish: Quake
// II's): forward in the air gains speed toward the way, and a key let go there is a flight lost.
inline bool air_carries(const MoveSettings& m) { return m.air_wish_cap <= 0 && m.air_accel > 0; }
// THE SIDE STEP INTO THE HARM (`nav_mark_side_harm`): a walk or drop over a deep pit (a ramp or a
// walkway high over its lava: dm2's ramp up to the yellow armour runs 100-160 over it) has no harm
// floor within `nav_mark_harm`'s reach, yet a run that cuts a corner off it falls in. Along every
// walk and drop within `near` across of a harm node lower than it, every 16 units, the player's box
// is swept `side` units out to each side (a wall stops it) and dropped to the floor: lava or slime
// at its feet marks the link `brink_side`. Needs `NavGraph::harm` (`nav_mark_harm` first). Returns
// how many links it marked.
int64_t nav_mark_side_harm(NavGraph& g, const MoveWorld& world, float side = 72, float near = 320);
// THE BEAMS (`nav_mark_beams`; `NavSettings::beams`): a walk along a floor hardly wider than a
// player's box, the floor falling away on both sides (e1m6's zigzag beam over the spike pit, 16
// units across, a fall back to the room's start), is walked as a lip. Along its line, every 16
// units, the player's box is moved out to each side, across the walk and along each axis (4 units
// at a time), until the floor under it comes down more than `deep` under the walk's height; where
// both sides of one of those fall within `width` of each other (no wall met first), the link is
// marked `brink_side`: its corners turned at, not cut,
// and it costs a lip's share more. One such place is enough (a walk off a beam's corner has the
// other arm under it at its ends). A marked walk on which the box hangs off the beam's edge (no
// floor within 10 units of its middle somewhere along it: a diagonal across a corner, held by 3
// units of the beam) costs 10 s more, so the route keeps to the beam's arms. Only level walks
// (their ends within a step). Returns how many links it marked.
// A jump down onto such an edge costs the same more.
int64_t nav_mark_beams(NavGraph& g, const MoveWorld& world, float width = 64, float deep = 64);
// Whether the player's box swept from `p` toward `to` (a wall stops it; a stair's step or two
// climbed), then dropped to the floor (400 units at most), stands in lava or slime.
bool nav_falls_in_harm(const MoveWorld& world, Vec3f p, Vec3f to);
// Whether a player standing at `p` (its origin) would stand on a mover's top as `now` has them (a
// platform's or a door's box now; no part of the static world the harm checks trace): the guards
// that keep a player off lava take a step onto boss1's ferry over it for the floor it is, and the
// top of a door sunk into its slot (e1m4's gate t72 beside the slime) the same.
bool nav_on_mover_top(std::span<const NavMover> now, Vec3f p);
// THE VOID (`nav_floor_in_void`, nav_void.cpp): whether a floor at `p` (the player's origin on it)
// lies wholly in the world's point-hull rock and its open player hull runs on to the world's edge
// or beyond any closed pocket: a map whose player hull was compiled unsealed. The build keeps such
// floors out of the graph. `cache` keeps what each flood learned (cells by the world's 16-unit
// grid: 0 unknown, 1 a pocket, 2 the void) for the next floor of the same map.
struct NavVoid {
  std::vector<uint8_t> cell;
};
bool nav_floor_in_void(const MoveWorld& world, Vec3f p, NavVoid& cache);
// SQUEEZES (`nav_add_squeezes`, nav_squeeze.cpp; `NavSettings::squeeze`): the floors of a corridor
// narrower than the grid, found off the columns beside each floor of `col_floors` (by column, i
// times the rows plus j) and added to the column that holds each; how many.
int64_t nav_add_squeezes(const MoveWorld& world, const NavGraph& g,
                         std::vector<std::vector<Vec3f>>& col_floors);

// LIFTED (`nav_add_lifted`, nav_lifted.cpp): a ride from each floor or water node over a moving
// platform's run straight up, the platform coming up through that floor, to its top at the run's
// upper stop; how many. After every node is in (the water's too).
int32_t nav_add_lifted(NavGraph& g);
// PASSED FLOORS (`nav_pass_floors`, nav_lifted.cpp): a moving platform that waits nowhere on its
// round gets a stop more for each floor of `nodes` its top passes level with, beside a run straight
// up or down (never past 32 stops). One that waits anywhere, or an elevator, is left as it is.
void nav_pass_floors(NavMover& m, std::span<const NavNode> nodes);
// Where a player stands on a platform's top, its box `lo` to `hi` in `there`, when no column of the
// grid is held up there (ware2's two are frames round a hole a player wide): the spot in `at` with
// the most room to stand all round it, nearest the middle among those; false when there is none.
bool nav_frame_spot(const ge::shooter::MoveWorld& there, Vec3f lo, Vec3f hi, Vec3f& at);

// REPAIRING POCKETS (`nav_bridge_pockets`): after the build (and the water, the teleporters),
// a POCKET is a set of nodes, joined by links among themselves, that the map's main part (the
// nodes `main` marks) does not reach. For each pocket the links the build never tries are tried,
// proven by the move as any other: from a main node to a pocket node (in) and back (out), the two
// within `far` across, the target at most `up` higher and at most `down` lower, the nearest pairs
// first, at most `tries` of them a way: a walk or a drop, then a running jump at the full speed,
// three quarters and a half, then a standing jump. A jump that lands standing on another node of
// the pocket (or of the main part, going out) than the one aimed at is kept as a link to that
// node: a long jump rarely lands on a grid point. The first way that holds for a pocket is kept;
// `main` is grown by what the pocket's nodes reach, so a pocket beyond it is tried next.
struct NavBridgeSettings {
  float far = 384;   // the most across a link tried, units
  float up = 60;     // the target at most this much higher, units
  float down = 640;  // and at most this much lower, units
  int tries = 32;    // pairs proven a pocket and way
  int least = 1;     // pockets smaller than this many nodes are left alone
  // Last, ROCKET JUMPS (`prove_rocket_jump`) from a running start at the full speed and half and
  // from standing, to a target at most `rocket_up` higher, on at most `rocket_tries` pairs; only
  // once no other way adds a pocket, and only into a pocket with a way back out of it. The FLIP
  // is tried first, at each of `flip_pitches` (the skilled jump, placed by its pitch) from the
  // full speed on the nearest `rocket_tries` pairs with the floor behind for its run and turn,
  // then from half of it, then standing; then the shot at the feet on the nearest pairs. The
  // first that lands on its target, on the way to a wanted node, is kept; failing that, the best
  // landing (leading to a wanted node first, then on target).
  bool rockets = true;
  float rocket_up = 280;
  int rocket_tries = 24;
  float rocket_cost_s = 3;  // a rocket jump's link costs this more (the rocket and the health)
  float flip_pitches[5] = {55, 65, 45, 75, 35};
  RocketJumpSpec rj;
  // The nodes worth a rocket jump (one byte a node: an item's); empty: any pocket. With them, a
  // landing from which one of its pocket's is reached on foot is taken before any other.
  std::span<const uint8_t> wanted;
  // The nodes no way may lead into (one byte a node: a floor under lava or slime); empty: none.
  // They are in no pocket and no link lands on them.
  std::span<const uint8_t> avoid;
};
struct NavBridgeCounts {
  int64_t pockets = 0, bridged_in = 0, bridged_out = 0, by_rocket = 0, by_flip = 0, proofs = 0;
};
NavBridgeCounts nav_bridge_pockets(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                                   std::vector<uint8_t>& main, const NavBridgeSettings& set = {});

// THE TRICKS (`nav_add_tricks`): rocket jumps people make on a map again and again, read off
// their recorded games (the `se-rj` lab's tricks; a game keeps each map's as data), each proven by
// the move as any rocket jump: from the floor nodes within `near` of where people took off (the
// nearest `takeoffs` of them), as the flip when people flipped it, at their pitch and 8 and 16
// degrees either side, from the run they had (no faster than the move's maxspeed, with the floor
// behind to run it), three quarters of it and standing. The first proof that lands standing on a
// node within `land` across (and 32 up or down) of where people landed, one from which a way leads
// back on foot to the main part (`back`, one byte a node; empty: any), is kept as a rocket link at
// the trick's level, costing its flight and `cost_s`. With `grenades`, a GRENADE JUMP is proven
// for each too (`prove_grenade_jump`, from the same takeoffs, standing each of `leads` past the
// grenade) and kept the same way at the first level (a standing jump timed by the fuse needs no
// skilled hands): the way up for a player with the grenade launcher and no rocket launcher.
struct NavTrick {
  Vec3f from, to;      // where people took off and landed (their origins)
  bool back = false;   // flipped (`RocketJumpSpec::back`)
  float pitch = 45;    // the shot, degrees down
  float run = 320;     // the run at the shot, units/s (0: standing)
  uint8_t level = 0;   // the least level that makes it (`NavLink::level`)
  bool combo = false;  // people laid a grenade and fired a rocket on it (`NavLink::combo`)
  bool hot = false;    // read off the server's hot file, not the game's book (`NavLink::hot`)
};
struct NavTrickSettings {
  float near = 64;   // a takeoff node within this of people's takeoff, units
  int takeoffs = 4;  // the nearest this many tried
  float land = 64;   // a landing within this across of people's, units
  float cost_s = 0;  // the link costs its flight and this (a jumper's own price is `NavJumper`)
  RocketJumpSpec rj;
  bool rockets = true, grenades = false;
  // A COMBO for a trick people made as one (`NavTrick::combo`): the grenade jump with a rocket
  // fired under the feet on the jump (`GrenadeJumpSpec::rocket_pitch`), tried when no rocket
  // jump alone lands; kept as a grenade link with `combo` at least at the middle level.
  bool combos = false;
  float leads[4] = {16, 32, 0, 48};
  GrenadeJumpSpec gj;
};
struct NavTrickCounts {
  int64_t held = 0, flips = 0, grenades = 0, combos = 0, proofs = 0;
  // Each trick's link start, -1 where no proof landed: its rocket jump's and its grenade jump's.
  std::vector<int32_t> rocket_from, grenade_from;
};
NavTrickCounts nav_add_tricks(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                              std::span<const NavTrick> tricks, std::span<const uint8_t> back,
                              const NavTrickSettings& set = {});

// ELEVATORS (nav_elevator.cpp). `make_elevator` gives `m` (its `rest` where the car is built) a
// stop for each of `floors` floors `apart` units apart, from the built floor up (or down, when it
// is built `at_top`), and a call for each button of `buttons` at a floor it can leave that way
// (`car_mid_z`: the middle of the car's box as built); false, and no stops, when no button sends
// it.
struct ElevatorButton {
  Vec3f lo, hi;
  bool down = false;
  Vec3f into{};  // `NavMover::Call`'s
  bool beside = false;
};
bool make_elevator(NavMover& m, int floors, float apart, bool at_top, float speed, float car_mid_z,
                   std::span<const ElevatorButton> buttons);
// `nav_cut_shafts`: each link of the graph that crosses an elevator's shaft (not its own) proven
// again with the car at each floor, cut where one fails; how many were cut.
int64_t nav_cut_shafts(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                       std::span<const NavMover> movers);

// RISKY JUMPS (`nav_harden_jumps`): a jump over a floor that harms (lava, slime: the nodes `harm`
// marks, one byte a node: `kNavDeadly` where a miss burns, 1 where it only traps him, in a grid
// column under the jump's line and below both its ends), or landing within `beside` of one lower
// than its target (an edge over it: the jumper's momentum carries him on past where the proof
// stood), is one a miss of kills. Each jump of them is flown again at a point `overshoot` past its
// target (the momentum a landing keeps): one whose flight ends in the harm or well below its target
// is removed; each running jump left is proven again from `slow` of its speed (late hands arrive
// slower than the proof ran; 0: none is kept), removed when it no longer lands; every one left
// (blast jumps too) costs `risk_s` more.
constexpr uint8_t kNavDeadly = 2;
struct NavHardenCounts {
  int64_t over = 0, removed = 0, proofs = 0;
};
// A jump off a moving platform's top (a link with its mover and stop) is flown again with the
// platform where it stops, one of `movers` (without it the flight starts over the drop it spans).
NavHardenCounts nav_harden_jumps(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                                 std::span<const uint8_t> harm, float slow = 0.9f, float risk_s = 2,
                                 float beside = 192, float overshoot = 48,
                                 std::span<const NavMover> movers = {});

// TIGHT JUMPS (`nav_mark_tight_jumps`): a jump over a pit whose way a few units (`aside`) to
// either side meets a wall, or whose landing that far short or aside has no floor, is marked
// `NavLink::tight`. Its time stays its own (what is reached in time is unchanged); a jumper pays
// `NavJumper::tight_s` for it. Returns the links marked.
int64_t nav_mark_tight_jumps(const MoveWorld& world, NavGraph& g, float aside = 8);

// The nodes from which a way leads, on foot (or swimming, riding, teleported: anything but a
// rocket jump), to a node `mark` marks; one byte a node.
std::vector<uint8_t> nav_back(const NavGraph& g, const std::vector<uint8_t>& mark);

// THE CORE of the nodes `mark` marks: the largest set of them each of which leads to every other
// and back on the links `nav_back` takes (a strongly connected part), one byte a node. A pocket a
// drop leads into and nothing out of is marked yet outside it: what `nav_back` from the core does
// not reach is a trap.
std::vector<uint8_t> nav_core(const NavGraph& g, const std::vector<uint8_t>& mark);

// THE ROOM a node has: how many grid steps it stands from the nearest edge of its floor (an edge
// node has fewer than eight walk links to the floor nodes of its neighbouring columns: a wall, a
// drop, water beside it), at most `most`; a walker may stray `room x spacing` off the line between
// two such nodes and stay on the floor. Swim nodes and ridden tops have none. Fills `g.room`; not
// in `nav_hash` (a read of the graph, not part of it).
void nav_room(NavGraph& g, int most = 3);

// The graph's bits: every node's origin and mover (and the mover it rides, where any does), every
// link's target, kind, time, mover and speed.
uint64_t nav_hash(const NavGraph& g);

}  // namespace ge::shooterbots
