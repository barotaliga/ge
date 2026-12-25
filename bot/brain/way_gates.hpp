// The way through's waking triggers (way_through.hpp): a trigger that waits to be made live, the
// names that wake it, the doors such a live trigger opens by touch, and the side of its doors it
// is walked into from, and the place a shot button is shot from.
//
// ge:summary Triggers a button wakes: the names that wake one, touch doors, the near side's node
// ge:keywords way_gate_names way_wake_gates way_touch_opened way_trigger_sides triggered gate
// ge:keywords trigger-multiple touch-door wake bunk1 way_shot_sides shot-button force-field
// ge:keywords way_key_monsters way_key_prey trigger_counter monster-target hip1m2
// ge:keywords way_brief_step brief-bridge raised-stair e2m6 way_lit_bridge force-bridge togglewall
// ge:keywords lit-bridge way_parked_calls way_call_blocked parked crate lift-button
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_through.hpp"
#include "shooter/entity.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

constexpr int kTriggerWaits = 4;  // a trigger's flag: it waits to be made live (Quake II's)

// Whether trigger block `b` waits to be made live (spawnflags kTriggerWaits).
bool trigger_waits(const EntityBlock& b);

// Whether only running clocks fire what is named `name`: timers that start on and trains
// that run by themselves past a corner that fires it, through relays or not, one at least, and
// nothing else (train's shuttle shuts the hall behind it at each end). A door on one opens and
// shuts by itself all map long, so it is waited for, never a gate something must open.
bool way_on_clock(const std::vector<EntityBlock>& blocks, const char* name);

// The living monster (or prisoner) standing nearest `at` within `within` units: -1 when none.
int way_monster_near(const BotView& s, ge::shooter::Vec3f at, float within);

// Step `st` (a trigger named `name` that waits) gated on its name and every name that fires it in
// turn (a trigger the button fires: bunk1's t97 wakes t98's strip through a trigger_once), and on
// the monsters of `s` whose death fires one (`WayStep::gate_dead`), left for good until
// way_wake_gates opens it.
void way_gate_names(WayStep& st, const char* name, const std::vector<EntityBlock>& blocks,
                    const BotView& s);

// A trigger made live by a step done (the button that wakes it pressed) or by a monster's death
// (one of `gate_dead` gone from `s`) is walked into once the relays between have waited.
void way_wake_gates(WayThrough& w, const BotView& s, double t);

// Shut way `k` of `locked` now `moved` from its shut place or not: the moment it opens, a step
// beside it that was left for a while is tried again at once (ware1's button behind a panel: tried
// through the shut panel, left, and the panel opened with him walking away from it).
void way_door_opened(WayThrough& w, const Fighter& f, const BotView& s, size_t k, bool moved,
                     double t);

// Whether locked door `e` (its edict `de`) is one a live trigger_multiple reaching across it opens
// each time he walks up (bunk1's pairs by the strips their buttons wake): a door he opens by
// touch, not a barrier.
bool way_touch_opened(const WayThrough& w, const NavGraph& g, const ge::shooter::Edict& de,
                      int32_t e, ge::shooter::Vec3f self);

// A fall through a trigger that opens the doors lying under it is not shut by them (e1m6's shaft:
// the pillars filling it sink into a stair under whoever drops onto them): those crossings go.
void way_fall_opens(WayThrough& w, const NavGraph& g, const BotView& s);

// A trigger reaching across the doors it opens is walked into on his side of them (a node in its
// box he reaches), not at the node first chosen beyond them.
void way_trigger_sides(WayThrough& w, const NavGraph& g, const BotView& s);

// A shot button whose node he does not reach (the one nearest it that sees it, in a room he has
// not got into) is shot from the nearest node he reaches that sees it within kShotFrom (bunk1's
// switch behind its force field, shot from the corridor through the room's far door).
void way_shot_sides(WayThrough& w, Fighter& f, const NavGraph& g, const BotView& s, double t);

// Whether `b` is a wall that stands till something far stronger than his guns has cut it (a
// `func_explosive` of `kToughWall` health or more: mine4's four before its driller).
constexpr double kToughWall = 1000;
bool way_tough_wall(const EntityBlock& b);
// The tough walls the lasers that `name` turns on cut, their edicts into `out`: a `target_laser`
// with a level beam along its angle. Whether there are any.
bool way_laser_opens(const BotView& s, const std::vector<EntityBlock>& blocks, const char* name,
                     std::vector<int>& out);

// THE MONSTERS A DOOR WAITS ON: those whose `target` opens one of the doors only something else
// opens (`WayThrough::locked`), straight or through a counter or a relay (hip1m2's four soldiers
// on counter t125, the door *98 to the rest of the map). Even on the way through alone
// (`complete` off), with nothing else he reaches to do, the nearest of them he reaches and that
// is alive is hunted (`way_key_prey`): with none hunted he explored the same rooms for 800 s.
void way_key_monsters(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks);
// The nearest such monster alive whose node he reaches (`w.search`): its edict, its node in
// `node` and the way's cost in `cost`; -1 when none.
int way_key_prey(const WayThrough& w, const BotView& s, const NavGraph& g, int32_t& node,
                 double& cost);
// The doors train `train` (its entity block) opens in passing: those its corners name
// (`pathtarget`), each told by `names_door` into `out` and kept in `w.passing`. Whether any.
bool way_train_opens(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks,
                     const EntityBlock& train,
                     const std::function<bool(const std::string&, std::vector<int>&)>& names_door,
                     std::vector<int>& out);
// THE STEP A DOOR STANDS OPEN FOR: while a door or a bridge that goes back after its wait
// (`locked_back`) is open, or a bridge on its way up, the nearest step open that `reach` takes in
// only past it; -1 when none. Taken before all else: pressed for and then left while he walked off
// after a monster, e2m6's stair sank again each time with the button at its top never touched.
// With no such step, `look`: the nearest place not yet seen past it (-1: none; one of `no_place`
// is none), gone to before all else the same (e3m3's shot button opens the door to a teleporter
// for three seconds: he shot it, and turned to the next errand, for the whole map).
int way_brief_step(WayThrough& w, const Fighter& f, const MapNav& nav, const BotView& s,
                   int32_t from, double t, const std::function<bool(int32_t)>& reach,
                   const std::function<bool(size_t)>& no_place, int32_t& look);
// A LIT BRIDGE (map_nav.hpp `NavBridge::lit`): wall `e`, off at the start, as a floor shut to him
// till it is solid (`kLockedLit`), its nodes shut with it (hip1m2's force bridge to the silver
// keycard: left out of the nav, the keycard and all past it were out of his reach). False when `e`
// is no lit bridge (a force field instead).
bool way_lit_bridge(WayThrough& w, const MapNav& nav, int e);
// A WALL PUT UP AS A FLOOR (`NavBridge::wall`), not up yet: shut to him with its nodes until it is
// met (`WayThrough::met`). The slot it is known by, -1 when the wall of `model` is no floor.
int way_wall_floor(WayThrough& w, const MapNav& nav, const char* model);

// The toggled walls that started off and now stand up (`WayThrough::raised`): each joins the locked
// doors, open while it is off, with the links through it shut while it stands, and the steps that
// put it up take it for their door.
void way_raised_walls(WayThrough& w, Fighter& f, const ge::shooterbots::NavGraph& g,
                      const ge::shooterbots::BotView& s);

// A LIFT'S BUTTON PARKED IN: whether a thing resting in the box `lo` to `hi` leaves no room for a
// player to stand before the button `c` and push it; and the rides such a thing among the locked
// doors keeps from him while it rests there (ware1's crate, back from its round, against the button
// at the lift's foot: he pushed at the crate for the rest of the map). They are its crossings, so
// what sends it off again is what he looks for.
bool way_call_blocked(const ge::shooterbots::NavMover::Call& c, sh::Vec3f lo, sh::Vec3f hi);
void way_parked_calls(WayThrough& w, const ge::shooterbots::NavGraph& g,
                      const ge::shooterbots::BotView& s);
// Whether `st` sends off a crate parked so now. It comes round and parks there again (ware1's), so
// the button is pressed each time he needs the lift, however often he has pressed it.
bool way_unparks(const WayThrough& w, const WayStep& st);

// Whether the way he has now to node `n` (`w.search`) takes a leap over lava or slime. No secret
// and no item he passes is worth one: a miss ends the map, and he plays it with one life (e3m3's
// door over the lava, shot open from across it, burnt every run that went on through it).
bool way_leaps_harm(const WayThrough& w, const ge::shooterbots::NavGraph& g, int32_t n);

}  // namespace ge::shooterbots
