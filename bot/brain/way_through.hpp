// THE WAY THROUGH A CAMPAIGN MAP: a fighter (fighter.hpp) playing a map to its exit, as a player
// does the first time through, off nothing but the map's own entities and his nav graph. Every
// half second he plans again:
// - the EXIT (each `trigger_changelevel`'s box) is gone for when a route leads there past every
//   door now shut that only something else opens (a door with a `targetname`: a button, a trigger
//   or a key's pickup moves it);
// - else the nearest STEP a route leads to that is not done yet: a button (walked into, or shot
//   from where he sees it: `button_poke_cmd`), a key, a trigger that fires something (walked
//   through) that OPENS a shut door (its target the door's name, or a counter's or relay's that
//   names it) whose opening would let him reach places he has not seen, or the exit; one he spends
//   `kWayGiveUp_s` past twice the walk there on without doing is left for a while;
// - else the nearest place he has not been (exploring: a way may open where he has not looked);
//   one he spends `kWayGiveUp_s` on without getting there counts as seen;
// - else any step left (a trigger that only lights a lamp or says a word);
// - (`complete`) NO SHOT LEFT (no gun he carries loaded) with monsters to kill: the nearest gun or
//   ammunition he can fire picked up first (`WayKind::arm`): from a fresh start e4m5's shells ran
//   out in half a minute and he spent the rest of the map at hell knights with the axe;
// - nothing at all for `kWayIdle_s` (a ledge a pool let him out on, its doors opened from the
//   other side): back into the water, which leads him out to the map's main part.
// With a CHART of the map (way_chart.hpp) its first stop not done comes before all of it.
// The plan is his `objective` (fighter.hpp): he fights what he meets on the way like anyone, and
// goes on.
//
// THE 100% RUN (`complete`, set before way_init): the exit waits until nothing is left that a
// route reaches: no place unseen, no step not done once (every button pressed, every trigger walked
// through), no SECRET not found (Quake's `trigger_secret` boxes, Quake II's triggers that fire a
// `target_secret`; a secret wall a shot opens, `func_door_secret` or a shot `func_door` with no
// name, is a shot button of its own, `way_complete_init`), and no MONSTER alive he can get near
// (the nearest by the way there, gone for once nothing is unseen; he fights it as he fights any). A
// thing tried `kWayTries` times without being done is given up for good, so a map he cannot clear
// still ends at its exit. The map's time limit is the runner's (`EpisodeOptions::map_seconds`).
//
// Off the hot path: a plan is a few routes on the graph twice a second.
//
// ge:summary The way through a campaign map: the exit, else a button, key or trigger, else explore
// ge:keywords way-through way_init way_plan campaign exit changelevel button key trigger explore
// ge:keywords leader objective shut-door barred play-through episode
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "ai/path.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/tour.hpp"
#include "bot/brain/way_body.hpp"
#include "bot/brain/way_wreck.hpp"

namespace ge::shooterbots {

constexpr double kWayPlan_s = 0.5;      // he plans again this often, s
constexpr double kWayGiveUp_s = 25;     // a step not done in this long past twice its walk is left
constexpr double kWayPreySpent_s = 45;  // a monster chased this long in all, spells added, is left
constexpr double kWayWetSpent_s = 20;   // the fish, all together, chased this long with none hit
constexpr int kWayPresses = 3;          // a button is gone to and pressed this often with work left
constexpr double kWayFinish_s = 6;      // a wounded monster within this walk goes first, s
constexpr float kWayFinishFit = 60;     // unless he has less health and armour than this
constexpr double kWayPreyGap_s = 4;     // and a spell's time runs on through a break this short, s
constexpr double kWayRetry_s = 60;      // and tried again after this
constexpr double kWayNoRoute_s = 5;     // an exit his pilot finds no route to this long is left
constexpr double kWayForgive_s = 1;     // with none, a jump he gave up on is tried again after this
constexpr double kWayForgiveAgain_s = 60;  // and within this of the last time, kWayNoRoute_s
constexpr double kOutHeld_s = 60;          // a way out shut again is waited for this long
constexpr double kWayCall_s = 1.5;         // waited this long for a lift its button calls: pressed
constexpr double kWayButtonAway_s = 20;    // a button's node not reached this long: another
constexpr double kWayDone_s = 10;  // (`complete`) the exit waits this long past the last thing left
constexpr float kWayTouchBy = 48;  // (`complete`) a node this near a step's box stands by it, units
constexpr float kWayTouchFrom = 96;  // and from this near its node he goes into the box, units
constexpr float kWayHung = 96;       // (`complete`) no node this near a trigger's height: it hangs
constexpr float kWayFallBy = 64;     // and a floor this near across its box and at most
constexpr float kWayFallFrom = 640;  // this over it is walked off to fall through it, units
constexpr float kWayCrawlNear = 32;  // (`complete`) a crawl's point this near: he crawls it, units
constexpr double kWayCrawlOut_s = 15;   // and the way back out is crawled this long at most, s
constexpr double kWayIdle_s = 5;        // nothing to do this long: back into the water
constexpr double kWayBoxedIdle_s = 15;  // boxed in: nothing to reach this long
constexpr double kWayBoxed_s = 30;  // boxed in: the graph searched for longer ways out this often
constexpr float kKeyCovered = 96;   // a locked door this near a key's height covers it, units
constexpr float kWaySeen = 192;     // a node this near where he has stood is explored, units

constexpr uint8_t kLockedOut = 2;       // `locked_turns`: a bridge open only once all the way out
constexpr uint8_t kLockedGone = 3;      // `locked_turns`: a wall open once it is no longer solid
constexpr uint8_t kLockedShown = 5;     // `locked_turns`: a wall open while the server shows none
constexpr uint8_t kLockedRest = 6;      // `locked_turns`: a ramp open while it lies where it rests
constexpr uint8_t kLockedAway = 7;      // `locked_turns`: a floor open while it is where it rests
constexpr uint8_t kLockedUnmet = 8;     // `locked_turns`: a wall put up as a floor, open once met
constexpr uint8_t kLockedSunk = 9;      // `locked_turns`: a pool open once it is down at its bed
constexpr uint8_t kLockedLit = 4;       // `locked_turns`: a lit bridge open once it is solid
constexpr double kWayTour_s = 30;       // (`complete`) the tour worked out again this often, s
constexpr int kWayTourMax = 96;         // and over the nearest this many stops at most
constexpr float kWayStill = 96;         // (`complete`) no further than this, units, in
constexpr double kWayStill_s = 15;      // this long with work to do: what he is on is left
constexpr double kWayStillThere_s = 5;  // and this long at the end of his route
// (`complete`) A step given up for good is tried once more, with nothing else to do, from a node
// this far from where it was given up (hangar1's secret wall, left twice from the pool under it
// while the climb out failed, never tried from the floor beside it once he was out).
constexpr float kWayGivenFar = 256;
constexpr double kWayHopeful_s = 20;  // (`complete`) and for this long the doors taken as open
// A door hoped open and found shut is hoped open no more for this long (ware1's, opened only from
// the floor behind it: the nearest of every hope, walked up to every half minute to the end).
constexpr double kWayFoundShut_s = 150;
constexpr float kWayFoundIn_s = 3;  // and stood at this long, walked into, it is found shut
constexpr int kWayTries = 2;        // (`complete`) a step or a monster left this often is given up
constexpr double kWayForever = 1e30;  // the time a thing given up for good is left until

enum class WayKind : uint8_t { exit, button, key, trigger, explore, monster, secret, arm, tend };
inline constexpr int kWayKinds = 9;
const char* way_kind_name(WayKind k);

// A breakable wall of this much health is not shot through: something else breaks it (mine4's
// slabs, a laser's).
inline constexpr int kToughPane = 1000;

struct WayStep {
  sh::Vec3f lo, hi;  // its box (the item's spot grown a little)
  std::string target, name;
  // A trigger that waits for something to make it live (Quake II's TRIGGERED: bunk1's strip by
  // its locked doors, live once the button beside it is pressed): its name and the names that fire
  // it in turn (a trigger the button fires), left for good until a step with one as its target is
  // done.
  std::vector<std::string> gate;
  // And the monsters whose death fires one of those names (a `deathtarget`: biggun's boss, whose
  // death wakes the strip that opens the way north): any of them dead wakes it too.
  std::vector<int> gate_dead;
  // What the relays among them wait before they fire, and when it is live by that (-1: not woken).
  float gate_delay_s = 0;
  double gate_live_at = -1;
  bool unshut = false;        // a button whose door starts open and has not been shut yet
  bool reached = false;       // a trigger with doors: the last plan's search reached its node
  bool repeats = false;       // a trigger_multiple: it fires each time he walks in
  bool flips = false;         // it turns a field off, and on again at the next touch
  bool once = false;          // a trigger_once: met, it never fires again
  double shot_sought = -1e9;  // a shot button's place last sought among those he reaches, s
  int32_t node = -1;          // where it is reached from
  int button = -1;            // a button's index in the fighter's spots
  int need_bit = 0;           // the key's item bit pressing it takes (a lock's, `door_is_lock`)
  int key_bit = 0;            // a key's item bit (Quake's), or
  bool passed = false;        // a trigger or secret met on the move since it was last looked at
  bool taken = false;         // a trigger that is a thing lying there, taken (e2m6's rune)
  int ent = -1;               // the key lying on the map (Quake II's: taken when it is gone)
  int lies = -1;              // the thing a Quake key is on the map (way_keys_follow)
  bool stood_for = false;  // picked while he stood still for another step: given its own time once
  double left_until = -1;
  double pressed_at = -kWayForever;  // a button: when it was last pressed, s
  WayKind kind = WayKind::exit;
  bool done = false;
  bool opens = false;       // it opens a door that only something else opens (or counts toward one)
  bool keyed = false;       // a trigger or button that opens only for a key: done as its doors open
  bool spent = false;       // a trigger's key turned in it: it does nothing more, whatever comes
  std::string lock;         // and the key that lock wants (`key_data_cd`)
  bool comes = false;       // a key not in the world yet (way_keys.hpp, way_key_bearers)
  bool revisit = false;     // an exit to a map he has played: taken last
  int been_at = -1;         // which of `WayThrough::been` it leads to, the last time he was there
  int left_by = 0;          // an exit: the times he has left this map by it (`WayThrough::used`)
  bool sends_back = false;  // it opens something on another map (jail2's console, for jail3)
  bool leaves = false;      // a button that leads to a level change (base2's lift down to bunk1)
  bool drains = false;      // a button that moves water (it strands him in the pool): pressed last
  bool dooms = false;  // a button that sets off a killbox or a lethal blast (biggun's, the base
                       // blown up 22 s on): pressed last, then straight out by the exit
  bool ever = false;   // (`complete`) done once: a lift's button shut again is not pressed again
  // (`complete`) Times it came to be done, and whether it was at the last plan: a button whose door
  // shuts again behind him is pressed kWayPresses times, not each time it shuts (e4m5's, 28 times
  // in five minutes, the door to the exit's key lock never tried).
  int presses = 0;
  bool in_pad = false;  // a button that turns on the teleporter he stands in now
  bool was_done = false;
  bool again = false;            // pressed before, to be pressed again for want of anything to do
  int tries = 0;                 // (`complete`) times it was left
  double away_since = -1;        // a button's node not reached since then, s (-1: reached)
  int32_t given_from = -1;       // (`complete`) the node he stood on when it was given up for good
  bool forgiven = false;         // (`complete`) and given one more try once, from somewhere else
  bool first = false;            // (`complete`) taken before the tour's stops (a blast weapon)
  bool reach_in = false;         // (`complete`) its node lies by it, not in it: the last stretch is
                                 // walked or swum into its box (`way_reach_in`)
  std::vector<sh::Vec3f> crawl;  // (`complete`) or crawled from its node, ducked (a nook under a
                                 // floor: base1's silencer), these origins in turn
  bool fall = false;        // (`complete`) the crawl a walk off a floor over it, falling through it
  std::vector<int> doors;   // those doors' entities
  std::vector<int> covers;  // a key's: the locked doors (WayThrough::locked) lying over it
};

// An exit: a trigger walked through, or a button pressed, that changes the level.
inline bool way_exit(const WayStep& st) { return st.kind == WayKind::exit || st.leaves; }
// A place the chart names (`go`): nothing to press there, only passed.
inline bool way_place(const WayStep& st) {
  return st.kind == WayKind::trigger && st.name == "place";
}

struct WayStats {
  int64_t plans = 0, by_kind[kWayKinds] = {}, steps_done = 0, left = 0;
  int64_t fallbacks = 0;       // times he stepped back the way he came (way_fallback.hpp)
  int64_t given_up = 0;        // (`complete`) steps and monsters given up for good
  int64_t forgiven = 0;        // (`complete`) times the jumps he gave up on were given another try
  int64_t forgiven_steps = 0;  // (`complete`) steps given up for good tried once more elsewhere
  int64_t retried = 0;  // (`complete`) times nothing was left to do and the left was tried again
  int64_t hopeful = 0;  // (`complete`) times every door was taken as open with nothing to do
  int64_t stood = 0;    // (`complete`) steps and monsters left for standing still on the way
};

struct WayThrough {
  bool complete = false;                // the 100% run (set before way_init)
  double complete_until = kWayForever;  // and after this game time, only the way out (a map he
                                        // cannot clear still ends at its exit in its time)
  double busy_at = -kWayForever;        // (`complete`) the last time something was left to do
  std::vector<sh::Vec3f> crawl_out;     // (`complete`) the way back out of a nook, ducked
  double crawl_out_at = 0;              // since this game time
  WayBody body;                         // the monster stood in his way
  std::vector<std::string> avoid;  // maps an exit to is no way on (a secret level; before way_init)
  std::vector<WayStep> steps;
  std::vector<int> locked;  // doors something else opens: their entities
  std::vector<int> fields;  // those of them that kill (`hurt_gate`): never taken as open
  // For each of `fields`, its box among the nav's `hurt_boxes` (-1 none): off for the lip guard
  // once it is gone, on again when it is back.
  std::vector<int32_t> field_boxes;
  // A locked door that has opened and shut again by itself: since when it stands open (-1: shut),
  // and the longest it has stood so, s (`shuts_first`).
  struct Brief {
    int32_t ent = -1;
    float since = -1, open_s = 0;
    int shuts = 0;
  };
  std::vector<Brief> openings;
  // A door a train opens in passing (a corner's `pathtarget`), and that train: once the train has
  // been sent off its rest the door is on its way open (`train_passing`).
  struct Passing {
    int32_t door = -1, train = -1;
    sh::Vec3f rest, end;  // the corners it stands on till it is sent, and stops on for good
    sh::Vec3f at;         // where it was last seen moving to, and since when it stands there
    double still_since = 0;
  };
  std::vector<Passing> passing;
  Passing cart;            // the cart he waits to ride, watched for a body in its way (jam.hpp)
  bool wait_cart = false;  // whether `wait_lift` is one (a moving platform)
  std::vector<sh::Vec3f> locked_at;  // and where each stands shut (a turning bridge: its angles)
  std::vector<uint8_t>
      locked_turns;  // and whether each is a turning bridge (map_nav.hpp; 2: slid out)
  std::vector<uint8_t> locked_opened;  // by `locked`: seen away from its shut place
  std::vector<float> locked_back;  // and how long each stands open before it shuts, s (0: stays)
  // What he went through such a door for (`way_brief_step`): the step, or the place not yet seen
  // (-1: none), kept to once he is through while the door stands open.
  int brief = -1;
  int32_t brief_look = -1;
  // The maps he has played (set before way_init): an exit to one is taken last, once nothing else
  // is left (base3's way on is back through base2, by another exit than the one he came in by).
  // In the order he left them: of several such ways, the map left longest ago first (jail3's four
  // maps round it: from jail4 he went back there for good, the red key in his hand jail2's).
  std::vector<std::string> been;
  // The exits he took from this map on earlier visits, each as the map names it (`jail4$jail3`).
  std::vector<std::string> used;
  bool keys_carried = false;  // he came in with keys of an earlier map: a lock is worth a try
  std::vector<int> turners;   // turning doors a step opens (`func_door_rotating`): their entities
  std::vector<sh::Vec3f> turners_at;  // and the angles each rests shut at
  std::vector<int> hatches;  // turners lying over an exit (base2's floor hatch over its shaft)
  std::vector<int> cars;     // doors a button moves that bar no one (a lift's car)
  std::vector<sh::Vec3f> cars_at;  // and where each rests
  // The buttons that call a car, each with where it stands unpressed: one that waits before it
  // calls leaves him the time to walk on.
  struct CarCall {
    int car = -1, button = -1;
    sh::Vec3f at;
  };
  std::vector<CarCall> car_calls;
  std::vector<int> sinks;           // floors that sink under a button and come back (ridden)
  std::vector<sh::Vec3f> sinks_at;  // and where each stands until called
  std::vector<int32_t> barred;      // those shut now (the plan's)
  std::vector<int32_t> barred_was;  // and at the last plan
  std::vector<uint8_t> shut_trap;   // (`shuttrap`) traps while the barred doors stay shut
  // The doors shut now with no hope taken (a hopeful while bars none: `hopeful_until`), and the
  // traps while they stay shut: no prey is chased into one (e1m4's ogres in the pit behind the
  // door its trigger opens, dropped in to while every door was hoped open: stood there for good).
  std::vector<int32_t> held_shut, held_shut_was;
  std::vector<uint8_t> held_trap;
  std::vector<int32_t> node_door;  // each node: the bridge it stands on (map_nav.hpp), -1 none
  // The links whose line crosses a secret wall at rest (a drop past it down a hidden lift's shaft
  // carries no mover of its own): (the link's index, its from node, the wall's entity).
  struct Crossing {
    int32_t link = 0, from = 0;
    int door = -1;
  };
  std::vector<Crossing> crossings;
  // The links inside such a wall's box that its shape leaves free, past it or a step at a time over
  // it.
  std::vector<Crossing> clear_of;
  // The drops through a floor door (MapNav::hatches) shut now (it rests over its hole): their
  // links, and at the last plan.
  std::vector<int32_t> hatch_shut, hatch_shut_was;
  std::vector<int32_t> beam_shut;  // the links through a laser (beams.hpp), among them
  int32_t beams_known = 0;         // `SeenBeams::changes` they were found at
  size_t beams_links = 0;          // and how many links the nav had
  // An elevator's boarding links away from its car (in hatch_shut), and those of them open on the
  // way back (a floor reached only by riding it, where he leaves it: `way_car_back`).
  std::vector<int32_t> car_shut, car_back;
  // The links into a door that shuts again from the side none of its triggers is on: no way back
  // (`way_one_sided`).
  std::vector<int32_t> one_sided;
  // The rides up a draught a button takes away (`way_draft_rides`): shut once it is pressed.
  struct DraftRide {
    int32_t link = 0, from = 0;
    int button = -1;  // of `Fighter::button_spots`
  };
  std::vector<DraftRide> draft_rides;
  // The links into an exit's box from outside it (way_exits.hpp): each with its from node and its
  // exit's step, shut to his routes while another step is his; and his step at the last rebuild.
  struct ExitLink {
    int32_t link = 0, from = 0, step = -1;
  };
  std::vector<ExitLink> exit_links;
  int exit_step_was = -2;
  std::vector<int> walls;  // the secret walls among `locked`
  // A toggled wall that starts off (security's field across the way to its boss): its model and the
  // steps that put it up. The server shows no wall that is off, so it joins `locked` once it is
  // seen up (`way_raised_walls`).
  // (`floor`) Or one that is a floor (map_nav.hpp `NavBridge::wall`), shut from the start and in
  // `met` once it is seen up or the step that puts it up is done.
  struct RaisedWall {
    std::string model;
    std::vector<int> steps;
    int floor = -1;
  };
  std::vector<RaisedWall> raised;
  std::vector<int> met;
  // Monsters whose death opens one of `locked` (way_gates.hpp) or brings a key (way_keys.hpp).
  std::vector<int> key_monsters;
  // A floor door that starts open and closes when fired (e3m2's over the key's pillar, shut as the
  // pillar sinks): its edict, where it spawned, and (found the first time it stands closed) the
  // links through it, shut while it is away from where it spawned (`closed_shut`).
  struct Closer {
    int door = -1;
    sh::Vec3f spawn{};
    bool known = false;
    bool flat = true;  // a floor; else an upright door (a doorway) fired shut
    std::vector<int32_t> links, froms;
  };
  std::vector<Closer> closers;
  // The upright doors that stay open for good, each a wall where its leaf comes to rest (e3m3's
  // key door sticks out a stride into its doorway: he pressed at its edge until the time ran out).
  std::vector<Closer> leaves;
  // The trains that wait to be started: the map was built without them, and where they stand is a
  // wall until they leave (hangar2's block in the channel, pushed at for the rest of the map).
  std::vector<Closer> unstarted;
  std::vector<WayWreck> wrecks;  // walls put up once for good (way_wreck.hpp)
  std::vector<int32_t> closed_shut, closed_from, closed_was;
  struct Body {
    int ent = -1;
    sh::Vec3f at;
    double until = 0;
  };
  std::vector<Body> bodies;  // that held him up (`unwedge`): the way goes round them
  struct KeyDoor {
    int door = -1, bit = 0;  // a Quake key door among `locked`, and its key's item bit
  };
  std::vector<KeyDoor> key_doors;
  std::vector<uint8_t> on_top;  // each node: standing on its mover's top (a lift's floor)
  std::vector<int> lifts;       // the shut doors whose button is pressed from their top
  // The way back (`reach_back`): each node's incoming links, and the nodes he returns from.
  std::vector<int32_t> rev_first, rev_link, rev_from, back_stack;
  std::vector<uint8_t> returns, back_here, back_exit;  // and from here, and to an exit
  // Riding a mover (the plan held meanwhile) as it goes now, since: `ride_leg` -1 not riding, 0 it
  // stands, 1 it bears him across, 2 it goes up or down (or he climbs a ladder).
  double ride_since = -1;
  int ride_leg = -1;
  double out_open_at = -1e9;  // (`complete`) a way out was last open to him
  double on_open_at = -1e9;   // and a way on, to a map he has not played
  double under_since = -1;  // on a still lift to the strip he is after since (`way_lift_to_strip`)
  // Plats that wait for a trigger, and trains on a round with no end: shut until they first move.
  std::vector<int> plats;
  std::vector<uint8_t> link_shut;  // scratch: each link, shut now
  std::vector<int64_t> gain;       // each locked door: the places not yet seen its opening reaches
  std::vector<int64_t> gain_back;  // and the places at all (seen or not)
  std::vector<uint8_t> seen;       // nodes he has stood near
  ge::ai::Search search;
  WayStats stats;
  // The map's chart (way_chart.hpp): its stops as steps, in order; the stop he is at and whether a
  // route led there at the last plan (for the log).
  std::vector<int> chart;
  int chart_at = -1;
  int chart_out = -1;  // the stop that is this visit's way out, -1 when the chart names none
  bool chart_open = false;
  // Its stop without a route, and since when (`way_chart_wades`).
  int chart_held_at = -1;
  double chart_held = 0;
  // The stop a door was opened anew for with no way to it seen behind that door, and how often.
  int chart_blind = -1;
  int chart_blinds = 0;
  double chart_shut_at = -1;  // its stops done and its way out not open yet, since; -1 not so
  std::vector<std::string>* log = nullptr;  // each change of plan said, when given
  double plan_at = -1, step_since = 0;
  double step_for = kWayGiveUp_s;  // how long the step he is on is given (its walk's worth more)
  int step = -1;                   // the step he is on, -1 none (exploring)
  int calling = -1;                // a button step pressed to call the lift he waited for, -1
  // The lift he waits for over his last plans, whichever goal lay past it: which, since when, and
  // when he last did.
  int32_t wait_lift = -1;
  double wait_lift_since = 0, wait_lift_at = -1e9;
  // (`complete`) A boss only the map's lightning hurts (Quake's Chthon): the electrodes (the
  // doors whose target is `lightning`) and where each rests, the button steps that move each, the
  // button step that fires the bolt, and the doors the boss's death opens and where they rest.
  // While those stand shut he moves both electrodes, then fires the bolt, again and again.
  struct Bolt {
    std::vector<int> electrodes;
    std::vector<sh::Vec3f> electrodes_at;
    std::vector<double> off;               // per electrode, how far off its rest it last stood
    std::vector<uint8_t> home;             // and whether it is on its way back there
    std::vector<std::vector<int>> plates;  // per electrode, the step indices
    int fire = -1;                         // the step index
    std::vector<int> wake;                 // the steps that wake the boss (its rune), first
    std::vector<int> after;                // the doors the boss's death opens
    std::vector<sh::Vec3f> after_at;
  } bolt;
  // (`complete`) A boss only an arrival inside him kills (Quake's last): the teleporter whose way
  // out rides a train round him, as a step entered only while that ride is in him, and the place
  // beside it as a step he waits at.
  struct Rift {
    int gate = -1, wait = -1;  // step indices, -1: no such boss here
    bool in = false;           // the ride was in him when last looked at
    bool known = false;        // the ways through where he stands, read once
    std::vector<int32_t> links, froms;
  } rift;
  double idle_since = -1;        // nothing to do since then, -1 something
  double no_route_since = -1;    // the exit chosen and his pilot with no route to it since then
  double stuck_since = -1;       // (`complete`) his pilot with no route to what he is on since then
  double forgiven_at = -1e9;     // when the jumps he gave up on were last given another try
  int dive = -1;                 // the water's entry (MapNav::entries) he goes back in by, -1 none
  int out = -1;                  // and the one on the far side he swims to and climbs out by
  std::vector<uint8_t> trapped;  // the nodes he could walk to when he went back in
  int32_t explore = -1;          // the place not seen he is going to
  double explore_since = 0;      // and since when
  int32_t brief_to = -1;         // where a door open for a while was last gone in for, a node
  double brief_to_at = 0;        // and when it last came first
  WayKind kind = WayKind::explore;
  // (`complete`) The monster he goes for (an entity, -1 none), since when, and each entity's
  // tries and the time it is left until.
  int prey = -1;
  double prey_since = 0;  // (started again each plan its health fell: he is hurting it)
  float prey_hp = 0;      // its health at the last plan
  // (`complete`) The item he goes to for a gun or its shot (an entity, -1 none) at the last plan
  // and when that was, each item's time gone to in all, and the items left for good: one he
  // stands on and cannot take (full, or not what it seemed), or never reaches.
  int arm_ent = -1;
  // Stepping back along his own way (way_fallback.hpp).
  struct Back {
    std::vector<int32_t> trail;  // the floor nodes he came by, the newest last
    ge::shooter::Vec3f last;     // where he stood at the newest
    float strong = 0, lost = 0;  // his strength at the last look, and what he lost lately
    double tick = 0, quiet_since = 0, since = 0, again = 0;
    int32_t place = -1;  // the node he steps back to; -1: not stepping back
  } back;
  std::vector<int32_t>
      parked;  // the crates resting against a lift's only button (way_parked_calls)
  // The monster he shoots before a jump over a pit that kills (way_fallback.hpp `way_shoot_first`):
  // its health when last seen to fall and since when, and until when none is waited for.
  struct ShootFirst {
    int ent = -1;
    float health = 0;
    double since = 0, again = 0;
  } shoot_first;
  int tend_ent = -1;  // and the one he takes between fights (way_tend.hpp), since its last plan
  double tend_tick = 0;
  // The last one gone to and when, and how often he fell off the way to each: twice, and it is
  // left for good (e4m6's box on a ledge over the hall, fallen from thirteen times).
  int tend_last = -1;
  double tend_last_at = 0;
  std::vector<uint8_t> tend_falls;
  std::vector<uint8_t> tend_starts;  // how often he has set out for each
  double arm_tick = 0;
  std::vector<double> arm_spent;
  std::vector<uint8_t> arm_left;
  sh::Vec3f still_at;         // (`complete`) where he last moved from with work to do
  double still_since = -1;    // and since when (-1: no work, or moving)
  double ride_tick = -1;      // his last plan spent waiting for a ride that comes by itself
  double ride_waited = 0;     // and how long he has waited at this place (`way_waits_ride`)
  double hopeful_until = -1;  // (`complete`) nothing to do: every door taken as open until then
  std::vector<double> found_shut;  // by `locked`: hoped open in vain, till when no hope is on it
  std::vector<double> prey_left;
  std::vector<uint8_t> prey_tries;
  std::vector<float> prey_full;    // the most health each has been seen with
  std::vector<double> prey_spent;  // the time each has been chased since it was last left, s
  // (`complete`) The time spent on monsters in the water since one was last hit, s: from the shore
  // the water hides them, and e4m5's four, turned to one after the other, took six minutes. Past
  // kWayWetSpent_s they are left there.
  double wet_spent = 0;
  bool dry = false;       // no gun he carries has a shot left (`way_dry`)
  double prey_tick = -1;  // the last frame a monster was chased (-1: none)
  int prey_last = -1;     // and the monster it was
  // (`complete`) A monster on no node he reaches: the reached node it is shot from (-1 none), and
  // when that was looked for (`way_parts::way_shot_spot`), by entity.
  // Only once nothing is left to explore: before, Armagon, off the graph, was fought with the
  // scatter from the first second instead of the guns the map holds (hipend lost its finish).
  bool spots_on = false;
  // BOXED IN (`way_break_out`): nothing to reach for kWayIdle_s with the map not done; the runner
  // looks for longer drops and jumps out (nav_breakout.hpp), at most every kWayBoxed_s.
  bool boxed = false;
  double boxed_at = -kWayForever;
  int boxed_turns = 0;    // the searches since one found a way out
  int64_t broke_out = 0;  // the links it added
  std::vector<int32_t> prey_spot;
  std::vector<double> prey_spot_at;
  // (`complete`) THE TOUR (tour.hpp): the stops open now (a step's index, or -1 - a monster's
  // entity) in the quickest order through them all and out, worked out again every kWayTour_s or
  // when the first stop is gone; the time from each to each, and its own search.
  bool toured = true;  // the tour's order rather than the nearest stop each time
  Tour tour;
  std::vector<int32_t> tour_stops, tour_nodes;
  std::vector<double> tour_cost;
  ge::ai::Search tour_search;
  double tour_at = -1;
  int64_t tours = 0;
  // (`complete`, a party of bots: party.hpp) The steps (by index) and the monsters (by entity)
  // another bot of the party holds (1): not his while he has work of his own. With none of his
  // own left and some held (`mates_help`, set by his last plan), he holds off the exit and helps.
  // 2: no one's (too far from the people playing): never his, and the exit waits for it.
  std::vector<uint8_t> mates_steps, mates_prey;
  bool mates_help = false;
  int64_t mates_skipped = 0;  // plans with a stop left to a mate
};

// The steps off `spec`'s entities (the fighter's buttons already read by `fighter_init`), the
// doors something else opens.
void way_init(WayThrough& w, const Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
              const ge::shooter::MapSpec& spec);
// (`complete`) The secret walls a shot opens (`func_door_secret`, a `func_door` with `health` and
// no name) added to the fighter's buttons as shot ones, before way_init reads them.
void way_complete_init(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                       const ge::shooter::MapSpec& spec);
// (`boxed`) The longer drops and jumps out of where the plan reaches (`nav_break_out`), added to
// `nav` in place (every bot on it gets them), said in the plan's log; the plan then planned again.
// The links it added (0: none proven).
int64_t way_break_out(WayThrough& w, MapNav& nav, const ge::shooterbots::BotView& s, int me,
                      double t);
// The plan for the fighter in entity `me`: his objective (and his poke at a button) set.
void way_plan(WayThrough& w, Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
              int me, double t);

// The command after a fighter's own (the leader's or a companion's): wedged on his way (no further
// than kWayStuck in kWayStuck_s while he means to move), he jumps and steps aside, a side a
// second, as a person shoves at a corner.
// The leader's command after his own, going back into the water (the plan's `dive`): over the
// edge, then across to the far side's entry (`out`) and up onto its land.
void way_dive(const WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s, int me,
              sh::MoveCmd& cmd);
// (`complete`) The leader's command after his own, at a step whose box no node of his reaches
// (base1's pool secret, a strip over the water at the foot of a ledge he cannot climb): from its
// node, into the box.
void way_reach_in(WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s, int me,
                  sh::MoveCmd& cmd);

// (`complete`) A trigger or secret hung over the floor, no floor node within `kWayHung` of it
// (e3m5's in the pit under the top floor, t30 for the second tube): touched only falling through
// it, so its node is the floor beside the open air over it (one `reach` holds first) and its crawl
// the walk off the edge, steered into it on the way down (`WayStep::fall`).
void way_fall_steps(WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s,
                    const ge::ai::Search& reach);

// A link from `a` to `b` goes through the floor door from `lo` to `hi`: it passes the door's
// middle height, and there or at its lower end (a drop falls straight once past the edge) it is
// over the door, a player's half width allowed.
bool way_through_floor(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi);
// A link from `a` to `b` passes inside the box from `lo` to `hi` (a shut door's, grown by the
// player's box): a point every 8 units along it inside, its two ends too. With `rim_free` (a wall
// that goes, `gate_of`'s) a start standing at the box's rim (within `kWayRim` of a side across) is
// left out: a node there (boss1's, 4 units into the wall before the lift, where he stood) kept
// every link out of it shut while the wall stood, the way away from the wall too, and he stood
// there for good. A door's rim keeps its start: there he waits for it, or shoots it from afar
// (Dissolution's r2m5, its rim left out for every door, lost the way to its first key).
constexpr float kWayRim = 8;
bool way_link_in_box(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi, bool rim_free);
// The brush mover player `me` of `s` stands on (its top at his feet, his box over it), or -1.
// Read off the boxes: Quake II's rules leave the player's `groundentity` unset.
constexpr float kGroundMoverGap = 2;  // its top this near his feet, units
int way_ground_mover(const ge::shooterbots::BotView& s, int me);
// Whether he stands, at `goal`, on a mover at rest under the strip of a step not done (an exit or a
// trigger) that lies over his head in the mover's shaft, or under his feet: only riding it takes
// him there.
bool way_lift_to_strip(const WayThrough& w, const ge::shooterbots::BotView& s, int me,
                       int32_t goal);
// Whether player `me` of `s` stands on a mover that is moving (a lift on its way).
bool way_on_moving(const ge::shooterbots::BotView& s, int me);
// Whether the mover under him cannot lift him where he stands, but could from its middle.
bool way_pinned_on_mover(const ge::shooterbots::BotView& s, int me);
// With nothing to go to (`f.objective` none) on a moving mover, the keys take him to its middle
// and hold him there till it stops: boss1's first lift, its button pressed from on it, rose with
// him roaming on it, his box over its edge caught the ledge's lip, and the lift went back down.
// So does one pinned under a ledge of the shaft (`way_pinned_on_mover`), whatever he goes to: lab's
// second elevator stood under him in mid-shaft for the rest of the map. True when it set the keys.
constexpr float kHoldMiddle = 16;  // within this of a mover's middle he stands still, units
constexpr float kHoldKey = 200;    // and is walked there at this key, units/s
// And one the way out's button has started up under him (train's last lift: he walked off it as it
// rose, back to the button below, and stood under it for the rest of the map).
bool way_hold_on_mover(const WayThrough& w, const ge::shooterbots::NavGraph& g, const Fighter& f,
                       const ge::shooterbots::BotView& s, int me, sh::MoveCmd& cmd);
// Whether he stands on a car on its way up whose floor held the node of his step, a button that
// leaves the map.
bool way_carried_out(const WayThrough& w, const ge::shooterbots::NavGraph& g,
                     const ge::shooterbots::BotView& s, int me);
// The node a player standing on touches the box from, nearest its middle; else the nearest a step
// beyond it; else one under it that a fall through it lands on; else none.
int32_t way_node_in(const ge::shooterbots::NavGraph& g, sh::Vec3f lo, sh::Vec3f hi,
                    bool key = false);
// Door `e` (spawnflags `sf`, `named` when it has a targetname) noted as a closer
// (`WayThrough::closers`) when it starts open: lying flat, a floor that closes when fired; upright
// and named, a doorway a trigger shuts behind him that no touch opens again (e2m2's trap room,
// whose north door rises shut as he walks in and leaves the south door the way on).
void way_note_closer(WayThrough& w, const ge::shooterbots::BotView& s, int e, const char* sf,
                     bool named);
// Door `e` noted as one that stays open (`wait` under 0) with its leaf in the way of some links.
void way_note_leaf(WayThrough& w, const ge::shooterbots::BotView& s, int e, const char* sf,
                   const char* wait);
// The train `e` that something starts, noted as a wall where it waits (`WayThrough::unstarted`).
void way_note_unstarted(WayThrough& w, int e);
// The closers and the open leaves away from where they spawned: their links in `closed_shut`
// (through the floor, or across the doorway; each found the first time it stands closed and still);
// whether that set changed since the last call.
bool way_closed_floors(WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s);
// (`shuttrap`) The nodes from which no way leads back to the main part's core (`MapNav::core`)
// while the doors `barred` stay shut: the links through them (`NavLink::mover`) cut. A closet a
// drop leads into and only a trigger's door out of (e1m4's ogres over the slime pit: dropped in to
// kill them, he stood there for the last eight minutes) is a trap until that door moves.
std::vector<uint8_t> way_shut_trap(const ge::shooterbots::NavGraph& g,
                                   const std::vector<uint8_t>& core,
                                   const std::vector<int32_t>& barred);
// Whether prey at node `n` waits for him: it stands in a trap (`trap`, the nav's pools he cannot
// climb out of, or `held`, the traps while the doors shut with no hope taken stay shut:
// `WayThrough::held_trap`) and he, at `from`, is not in one. e1m4's ogres in the pit behind the
// door its trigger opens: chased in while every door was hoped open, he stood there for good.
bool way_prey_trapped(const std::vector<uint8_t>& trap, const std::vector<uint8_t>& held, int32_t n,
                      int32_t from);
// (`complete`) A map with monsters only a blast puts down (e3m2's zombies): the weapons lying on it
// that blast (`BotArsenal::blast_pickup`) as steps walked over first (`WayStep::first`), so he
// carries one before they wait.
void way_blast_steps(WayThrough& w, const Fighter& f, const MapNav& nav,
                     const ge::shooterbots::BotView& s);

// Whether no gun he carries has a shot left: the axe is all he has. A gun that spends nothing
// (Quake II's blaster) always has one.
bool way_dry(const Fighter& f, const ge::shooterbots::Stats& now);

// THE AXE AT A BUTTON ONLY A SHOT OPENS: with no gun loaded, `step`'s place becomes the reached one
// nearest its button, near enough for the axe (e2m2: shut in with the shambler, all of it shot at
// him, the button that opens the hall was left for good).
void way_axe_place(const WayThrough& w, const Fighter& f, const NavGraph& g, const Stats& now,
                   WayStep& step);

// Whether the thing `step` has him shoot is out of reach of all he holds: no gun with a round in it
// but a lobber, and it is farther from where he would stand than the axe reaches.
bool way_out_of_shot(const Fighter& f, const Stats& now, const WayStep& step);

// With monsters left (`preys`, `complete`) or a button to shoot next (`to_shoot`) and no shot left
// in any gun he holds: the nearest reached (`reach`) gun or ammunition lying there that he can fire
// (its node; -1 none). An item gone to past kWayGiveUp_s and twice the walk to it, in all, is left
// for good (`arm_left`). `to_shoot`: a button to shoot is next, which a lobbed shot hardly hits and
// an axe never.
int32_t way_arm(WayThrough& w, const Fighter& f, const ge::shooterbots::BotView& s,
                const ge::shooterbots::Stats& now, bool preys, bool to_shoot, double t,
                const std::function<bool(int32_t)>& reach);

// The doors the button he is after opens, for the way's log: number, model and where each stands.
std::string way_doors_note(const WayThrough& w, const ge::shooterbots::BotView& s);
// The monster he is after, for the way's log: its number, model and health, how long it has been
// chased, and his weapon and ammunition.
std::string way_prey_note(const WayThrough& w, const Fighter& f, const ge::shooterbots::BotView& s,
                          int me);

constexpr float kWayStuck = 24;
constexpr double kWayStuck_s = 1.5;
struct Wedge {
  sh::Vec3f still_at;                    // where he last moved from
  double still_since = 0;                // and since when he has not
  double rests_since = -1;               // no way pressed since then (-1: he presses one)
  int64_t shoves = 0;                    // commands he jumped and stepped aside to come free
  int64_t shots = 0;                     // commands he fired at a monster that held him up
  int body = -1;                         // the body he is up against, no fight of his (-1: none)
  double body_since = 0, body_seen = 0;  // since when, and last
  sh::Vec3f body_at;                     // and where he stood as he came up against it
  sh::Vec3f low_at;                      // where he last moved a step from (`under_low_roof`)
  double low_since = 0;                  // and since when he has not
  sh::Vec3f pinned_at;                   // where no key has moved him from at all
  double pinned_since = 0;               // since when
  // The time of the commands held back for one long one (`long_pull`), ms, and how many.
  int pull_ms = 0, pulls = 0;
};
// PINNED in a crack narrower than a tick of his run: `cmd` one of `kPullTicks`, the
// first ones empty and their time given to the last, along the map's direction number `phase` of
// eight. Where the move keeps places in eighths of a unit, each tick's step between two slopes is
// rounded back into where he was, at 72 commands a second for good (hangar1, under the ladder out
// of the water: no key moved him from 32 s to the end); one command of 50 ms gets out, as it does
// for a player whose game stutters.
void long_pull(Wedge& w, int phase, sh::MoveCmd& cmd);

// `held`: his pilot keeps him there on purpose (waiting for a mover, lining up a jump, flying it):
// no wedge, the stillness counted from now (`way_held`). Shoved off boss1's ledge as the ferry he
// had waited for came, his jump onto it was thrown aside into the lava. So does the stand short of
// a lift not there (mine4's ore bucket: shoved off the ledge as it came, down its shaft). `way`:
// held up by bodies no shove got him past (city3's prisoner beside a barrel: wedged between the two
// to the end of the map), his way goes round where they stand for half a minute.
void unwedge(Wedge& w, Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
             sh::MoveCmd& cmd, bool held = false, WayThrough* way = nullptr);
inline bool way_held(const ge::shooterbots::Pilot& p) {
  return p.mode == ge::shooterbots::PilotMode::wait || p.lift_braked ||
         ge::shooterbots::leaping_mode(p.mode);
}

// THE PIT'S LIP: on dry ground outside a trap (map_nav.hpp: no way on foot back out), a wish
// that would carry him over the lip of one (a stride ahead, a floor under it only the trap's, a
// landing with no node near it unless his route goes down, or none within kEdgeFall) is turned
// back, whatever pressed it (a dodge, a U-turn): a fight's side step in base2 dropped him into its
// south pool for good. A route of his own into the trap is let be. True when it turned the keys.
constexpr float kEdgeLook = 40;    // the stride looked along, units
constexpr float kEdgeDrop = 64;    // a floor this far down is a step, units
constexpr float kEdgeFall = 1024;  // past it, a floor this far down is a drop's landing, units
bool way_edge(const MapNav& nav, const Fighter& f, const ge::shooterbots::BotView& s, int me,
              sh::MoveCmd& cmd);

// INTO THE TRIGGER: a step's trigger, secret or exit out of his box though he is within
// kTouchReach of it (a thin one past its node at a corridor's end: base3's way back to base2, one
// that fires only for a player facing into it), or within kTouchNear over open floor (its node a
// step outside it, or the pilot waiting on a mover beside it: e2m6's trigger round the pillar it
// lowers), is walked into, facing it. True when it turned the keys.
constexpr float kTouchReach = 64;
constexpr float kTouchNear = 96;
bool way_touch(const WayThrough& w, const ge::shooterbots::BotView& s, int me, sh::MoveCmd& cmd);

// The same for the item he fetches between fights (`tend_ent`, `arm_ent`), once he stands at the
// node nearest it and fires at no one: a dead guard's drop lies between the nodes (mintro's, 62
// units off: looked at for 25 s). True when the keys are taken.
bool way_take(const WayThrough& w, const Fighter& f, const ge::shooterbots::BotView& s, int me,
              sh::MoveCmd& cmd);
// The time a monster's chase since `tick` (its last plan, -1: none) adds to its spent clock at
// `t`: all of it when that plan chased `last` = `prey` under kWayPreyGap_s ago, else none. One he
// turns to and from every plan (jail1's infantry behind the bars, an explore between) is chased
// all along; one who was another's moment ago starts at nothing.
double way_prey_run(double tick, int last, int prey, double t);
// WAITING FOR A RIDE THAT COMES BY ITSELF (a train on its loop) is no time wasted on what he is on:
// the clocks that leave a step, a monster and a stand stop meanwhile, up to kWayRideWait_s at one
// place. e3m4's two trains pass a landing every 24 s, and every errand over the well was left on
// its rim a moment before one came.
constexpr double kWayRideWait_s = 45;
void way_waits_ride(WayThrough& w, const ge::shooterbots::Pilot& p, sh::Vec3f self, double t);
// Whether one riding a mover (or a ladder, not `carried`) since `since` seconds plans again, the
// mover going at `borne`: soon on one that stands, late on one going up or down, never on one that
// bears him across. Halfway no node of its own is near, and the plan made there began on the ledge
// under it: e3m4's train was stepped off over the pool time after time, ten minutes of it.
bool way_ride_replans(Vec3f borne, bool carried, double since);
// Notes a monster's health; true when it has less than it once had (he, or another, has hurt it).
bool way_note_wound(WayThrough& w, int e, float health);
// The last one chased is dead: the fish's shared clock (`wet_spent`) starts again.
void way_wet_kill(WayThrough& w, const ge::shooterbots::BotView& s);

}  // namespace ge::shooterbots
