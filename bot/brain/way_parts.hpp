// The way through's parts (way_through.cpp): the small reads its init and its plan share: a
// spot's distance, an entity's origin and edict, boxes touched and crossed, the node in a box,
// walls and lifts by their edict, which links are open and the search past the barred ones.
//
// ge:summary The way through's shared parts: boxes, edicts, open links, the searches past bars
// ge:keywords way_parts touches crosses shut_crossings link_open reach_past reach_back
// ge:keywords locked_moved is_wall is_lift say_way name_linked_doors way_idle idle hopeful
// ge:keywords way_forgive given-up forgiven way_car_shut way_car_back elevator-trap
// ge:keywords way_one_sided one-way-door
// ge:keywords way_button_opens way_door_coming hopeful-door e1m8 button-door
// ge:keywords way_waits_at found_shut door-found-shut
// ge:keywords way_dry_node dry-shot fish way_leave_prey pack zombie e1m3
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp tests/shooterbots_way_parts_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ai/path.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_through.hpp"
#include "shooter/map_spec.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots::way_parts {

// A turning door this far or less over an exit is its hatch, units.
constexpr float kHatchOver = 256;

float dist(sh::Vec3f a, sh::Vec3f b);

// The time he has had nothing to do since (`WayThrough::idle_since`), after a plan at `t`: -1 while
// he has something (`busy`: a step, a monster, a gun, a place to see), else when it began. A clock
// left running from an earlier idle spell lifted every door the first moment city1's bot dropped
// off its graph, and he ran to a secret door shut till its button.
double way_idle(double since, bool busy, double t);

// (`complete`) Whether a step given up for good (`kWayForever`) is given one more try now, from
// node `from`: once only, and only from kWayGivenFar or more from where it was given up (a wall
// left twice from the pool under it while the climb out failed is tried again from the floor
// beside it). Gives the try (left_until -1, one try short of giving up) when it says yes.
bool way_forgive(WayStep& st, const NavGraph& g, int32_t from);

sh::Vec3f origin_of(const char* org);

int edict_of(const ge::shooterbots::BotView& s, const char* model);
// The live entity whose box is the brush model's `lo`..`hi` (a unit's slack each way): a trigger,
// whose model the server's view does not keep (Quake II's fields). -1 when none.
int way_edict_by_box(const ge::shooterbots::BotView& s, ge::shooter::Vec3f lo,
                     ge::shooter::Vec3f hi);

// Which of the graph's killing boxes (`NavGraph::hurt_boxes`) the field at `mins`..`maxs` is; -1
// none.
int32_t way_hurt_box(const ge::shooterbots::NavGraph& g, ge::shooter::Vec3f mins,
                     ge::shooter::Vec3f maxs);

// Quake's doors that touch move as one, and a group with a name opens only to what fires it: an
// unnamed leaf of a named group is as shut as its named mate (e4m1's flood gate, opened by the
// button that fires its partner, kept him pressing on it for the whole map). Each unnamed leaf
// takes its group's name. Quake II pairs doors by an explicit team instead.
void name_linked_doors(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                       std::vector<EntityBlock>& blocks);

// A player's box (origin at its middle, 16 across, 24 down and 32 up) touches the box.
bool touches(sh::Vec3f p, sh::Vec3f lo, sh::Vec3f hi);
// Whether his box at `p` meets one of the doors the step opens, where it stands now: no place to
// set the step off from.
bool in_own_door(const WayStep& st, const BotView& s, sh::Vec3f p);

// Where a brush entity's model stood when the map spawned it (its `origin`, else the map's own):
// a level entered again keeps its doors and buttons where they were left.
sh::Vec3f spawned_at(const EntityBlock& b);

// Whether locked door `k` has moved off where it stood shut (a turning bridge: turned; a bridge
// slid out of the floor, `kLockedOut`: all the way out to where the map drew it, `locked_at`, so
// one still rising or sinking again, as e2m6's pool bridges do on their clock, is still shut), or
// is gone.
bool locked_moved(const WayThrough& w, const ge::shooterbots::BotView& s, size_t k);
// Whether the ramp of way over `h` (`MapNav::Hatch::span`) is swung up now.
bool span_up(const ge::shooterbots::BotView& s, const MapNav::Hatch& h);
// Exit `st` leads to map `goes`: whether he has played it, and which of `been` (in the order he
// left them) it was the last time.
void way_note_been(const std::vector<std::string>& been, std::string_view goes, WayStep& st);
// Exit `st`, to `to` (its map and the place in it, `jail4$jail3b`), is another door to a map he has
// gone to from here before (`used`, the exits taken from this map): a place he has not been, and
// no way back (jail3's two doors to jail4, the prison's upper half behind the second).
void way_note_other_door(const std::vector<std::string>& used, std::string_view to, WayStep& st);
// Whether of two ways back to maps he has played `a`, `a_cost` away, is taken before `b`: the one
// to `back_to` (its place in `WayThrough::been`, -1 for none), then the map left longest ago first,
// the nearer of two to the same.
bool way_back_first(const WayStep& a, double a_cost, const WayStep& b, double b_cost,
                    int back_to = -1);
// Whether what is fired as `target`, by relays and counters or straight, opens something on another
// map of the unit (jail2's console, for the pyramid on jail3): done, he goes back to the map that
// he came from.
bool way_sends_back(std::span<const ge::shooterbots::EntityBlock> blocks, const char* target);
// Whether all such steps he can do are done (cool1's coolant drains by two consoles), one at least.
bool way_sent_back(std::span<const WayStep> steps);
// Whether `at` is inside the box from `lo` to `hi`.
bool way_inside(ge::shooter::Vec3f at, ge::shooter::Vec3f lo, ge::shooter::Vec3f hi);
// Whether the strip of a way back among `steps` hangs over a lift, from the car's bottom `lo` to
// the top of its shaft `hi`, over the head of a player down there: the car's ride is the way to it.
bool way_strip_in_car(const std::vector<WayStep>& steps, ge::shooter::Vec3f lo,
                      ge::shooter::Vec3f hi);
// The models ("*N") of the doors named `target` that start open: no door to him, and a lift for
// all that when one stands under such a strip (security's, a cage sunk in the floor before the
// place he comes in at: he pressed its button for want of anything nearer and was back on jail3
// at 3 s).
std::vector<const char*> way_open_cars(std::span<const ge::shooterbots::EntityBlock> blocks,
                                       const char* target);

// Whether train `p.train` is on its way now, off the corners it stands on.
bool off_its_stops(const ge::shooterbots::BotView& s, const WayThrough::Passing& p);
// Whether door `ent` is one a train opens in passing and that train is off its rest now.
bool train_passing(const WayThrough& w, const ge::shooterbots::BotView& s, int32_t ent);
// Whether locked door `k`, open at `t` or not (`moved`), shuts again before he gets to it from
// `self`: it has done so by itself more than once, and what is left of the time it stands open is
// less than the run there takes.
bool shuts_first(WayThrough& w, const ge::shooterbots::BotView& s, size_t k, bool moved, float t,
                 ge::shooter::Vec3f self);

// The mover the link from node `a` to node `b` goes through or past, -1: none.
int32_t way_link_mover(const ge::shooterbots::NavGraph& g, int32_t a, int32_t b);

// Every node a player at `from` gets to past no door in `barred` (nav_reach with the doors), on
// the links his `jumper` takes (no rocket jump without a launcher: base1's exit, reached by one
// down the lift's shaft, stood him still at the start with no route the pilot would take).
// A link from `a` to `b` goes through the wall from `lo` to `hi`: it passes the wall's middle on
// its thin axis (x or y), the line meets the wall's width there, and a player at either end
// stands at the wall's height (a drop through a hidden lift's doorway starts level with it).
bool crosses(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi);

// The links shut while the doors in `barred` stand shut: those crossing a secret wall among them.
void shut_crossings(WayThrough& w, const std::vector<int32_t>& barred, size_t links);
// A trap train's floor (map_nav.hpp `nav_trap_floors`) is shut till it is all the way there, and
// the nodes on its top with it.
void way_trap_floor(WayThrough& w, const std::vector<NavBridge>& bridges, int e);
// An elevator's boarding links where its car is not (`pilot_cars_away`) into `w.car_shut` and
// `w.hatch_shut`: shut on the way there.
void way_car_shut(WayThrough& w, Pilot& p);
// Those of `w.car_shut` open on the way back (`reach_back`), into `w.car_back`: a floor whose
// landing only the car reaches from `from` has the car there when he comes back (he rode it up),
// and one he walks or drops to has it where it stands now (r1m7's ground, dropped to with the car
// left upstairs, was a trap for good).
void way_car_back(WayThrough& w, const NavGraph& g, int32_t from, const NavJumper& jumper);
// The doors that shut again behind him and open only for a trigger on their other side, as the
// links into them from this side: `w.one_sided`, shut on every way back. Found once, at the start.
void way_one_sided(WayThrough& w, const NavGraph& g);
// The buttons that call the car `e` (its entity text `car`), into `w.car_calls`; and whether one of
// them stands pressed: called, the car is about to leave and is boarded.
void way_car_calls(WayThrough& w, const std::vector<EntityBlock>& blocks,
                   const ge::shooterbots::BotView& s, const EntityBlock& car, int e);
bool way_car_called(const WayThrough& w, const ge::shooterbots::BotView& s, int e);

bool is_wall(const WayThrough& w, int32_t e);

// A shut door whose own button's place is on its top (a lift at rest, called from on it): the
// pilot takes him onto it.
bool is_lift(const WayThrough& w, const Fighter& f, int32_t e);

// Whether link `li` is open to him past the doors in `barred` (after shut_crossings).
std::vector<uint8_t> shut_doors(const std::vector<int32_t>& barred, const WayThrough* w);
bool link_open(const NavGraph& g, size_t li, const std::vector<uint8_t>& shut,
               const std::vector<int32_t>& node_door, const NavJumper& jumper, const WayThrough* w);

void reach_past(const NavGraph& g, int32_t from, const std::vector<int32_t>& barred,
                const std::vector<int32_t>& node_door, const NavJumper& jumper,
                ge::ai::Search& search, WayThrough* w = nullptr);

// The nodes he gets back to `to` from, on the open links (the reverse of reach_past, the crossings
// as reach_past last left them): `w.returns`.
void reach_back(const NavGraph& g, int32_t to, const std::vector<int32_t>& barred,
                const std::vector<int32_t>& node_door, const NavJumper& jumper, WayThrough& w);

// (The way through alone, not `complete`) A button's step that opens a door worth opening
// (`WayThrough::gain`) and whose node he has not reached (`w.search`) for kWayButtonAway_s moves to
// the nearest node of the button's he does reach (`ButtonSpot::press_nodes`): e1m1's pool button
// was pressed from a sill over it that nothing reaches, so the person's stand-in never pressed it
// and the door its counter opens stayed shut. A node out of reach only for a moment (r2m5's start,
// in the air) is kept. Not in the 100% run, which finishes e1m1 without it: there r2m5's button
// that opens the outside walks, pressed from below, sent him round them till the time ran out.
void way_button_nodes(WayThrough& w, const Fighter& f, double t);

// (`complete`) A MONSTER ON NO NODE HE REACHES (a ledge, a cage, behind bars): the reached node
// (`reach`) nearest it, within kWayShotSpot, whose eye sees it clear of the world; -1 none, and
// -1 for one that flies or swims (fought where it comes).
// Looked for again every kWayShotSpotAgain_s per monster (it moves; the reached set grows), the
// answer kept in `w.prey_spot` between. Skipped before, the monster was left for good and the
// map's kills stopped short of it (jail1's infantry behind the bars, a sniper on a ledge).
// `off`: no nearer it than this.
inline constexpr float kWayBlastOff = 40;         // a blast's spot is this much past its room
inline constexpr float kWayShotSpot = 900;        // units
inline constexpr double kWayShotSpotAgain_s = 3;  // s
inline constexpr int kWayShotSpotTries = 24;      // the nearest nodes traced, at most
int32_t way_shot_spot(WayThrough& w, const NavGraph& g, const ge::shooterbots::BotView& s, int e,
                      const std::function<bool(int32_t)>& reach, double t, float off = 0);

// (`complete`) A MONSTER IN THE WATER (a fish): one at `at` whose nearest node `n` is wet (`wet`)
// is shot from the reached node (`reach`) nearest it within kWayDryShot that is dry, not swum
// after; -1 when there is none. Any other `n` is its own.
inline constexpr float kWayDryShot = 700;  // units
int32_t way_dry_node(const NavGraph& g, std::span<const uint8_t> wet, int32_t n, sh::Vec3f at,
                     const std::function<bool(int32_t)>& reach);

// (`complete`) Monster `left` (an edict) left, from `preys` (each monster reached: its edict and
// the node it is fought from): for a while (`kWayRetry_s`), and for good after kWayTries; and THE
// PACK WITH IT: every other monster fought from the same node waits as long. Four zombies on an
// e1m3 ledge, each shot from one spot he could not hold, were chased in turn for 250 s, each new
// one its own clock.
void way_leave_prey(WayThrough& w, std::span<const std::pair<int, int32_t>> preys, int left,
                    double t);

// Whether a button step not yet pressed (never done) opens door `door` (an edict). Such a door is
// not hoped open at first, so the plan looks for the button's way round instead of standing at the
// door (hip2m1, not finished with them hoped open, finished with them kept shut).
bool way_button_opens(std::span<const WayStep> steps, int door);

// Whether the way found to `node` goes down a drop too deep to be jumped back up.
bool way_down_a_drop(const NavGraph& g, const ge::ai::Search& search, int32_t node);

// Whether the button that opens door `door` also calls a lift and was pressed a moment ago: the
// lift bears him up to a door that opens by the time he is there. Such a door is taken as open
// (e3m4's last button: with the way on past a door still shut he walked off the lift as it left
// for the far end of the map, and came back to press it again and again).
bool way_door_coming(std::span<const WayStep> steps, std::span<const sb::NavMover> movers, int door,
                     double t);

// Whether the pilot has stood at door `door` (an edict) long enough to know it does not open for
// him: walked into for a beat, or left off his plans for it.
bool way_waits_at(const shooterbots::Pilot& p, int32_t door);
inline constexpr double kWayPressIdle_s = 20;  // nothing to do this long: hoped open after all

// What his way to `node` looks like from where he stands, for the plan's log: the fighter's and the
// pilot's state, what a straight trace to the next node meets, the next links.
void say_way(WayThrough& w, const Fighter& f, const NavGraph& g, const ge::shooterbots::BotView& s,
             int me, sh::Vec3f self, int32_t node, const char* what);

}  // namespace ge::shooterbots::way_parts
