// THE PILOT ON THE MOVERS (pilot.hpp): when a plat is stepped onto (at its rest and silent, waited
// for clear of it till then), whether a player is on its top or under it raised, what keeps him
// at a link's start, and the node a plan starts from. The pilot's own parts (`pilot_parts`): only
// pilot.cpp and pilot_movers.cpp include this.
//
// ge:summary The pilot on the movers: a plat boarded at rest and silent, on its top or under it
// ge:keywords pilot plat mover ride board silent at-rest under raised plan_from mover_in_way
// ge:keywords leaf_aside on_mover_top see_movers stepping-clear legs slab rider client-lag
// ge:keywords boards_platform board_free over_pit_rim leave_pit pit-rim stands_in_fall
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "bot/brain/pilot.hpp"
#include "shooterbots/nav.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots::pilot_parts {

struct Want;  // pilot_step_parts.hpp

inline constexpr float kStandUp = 8;      // a node is arrived at within this up or down, units
inline constexpr float kStepHeight = 18;  // the move's step

inline const NavNode& node(const NavGraph& g, int32_t n) { return g.nodes[static_cast<size_t>(n)]; }

inline const NavMover* mover_of(std::span<const NavMover> movers, int32_t ent) {
  for (const NavMover& m : movers)
    if (m.ent == ent) return &m;
  return nullptr;
}

inline bool boxes_meet(Vec3f alo, Vec3f ahi, Vec3f blo, Vec3f bhi) {
  return alo.x < bhi.x && alo.y < bhi.y && alo.z < bhi.z && blo.x < ahi.x && blo.y < ahi.y &&
         blo.z < ahi.z;
}

// Whether a way of kind `k` to `b` passes a leaf (`lo`, `hi`) at its take-off's height (`leap`
// below): a flight's, and a drop's whose fall is clear of the leaf (e1m7's way out, a shaft of a
// thousand units with the sunk bar at its lip: measured from the shaft's floor, he stood there).
bool from_take_off(NavKind k, Vec3f b, Vec3f lo, Vec3f hi);

// Whether a door's leaf, its box now `lo`..`hi`, stands across the way from `a` to `b` (players'
// origins): the way's swept box with its floor a step up, so a door sunk to within a step of the
// floor is walked over. A `leap`'s floor is its take-off's (`a`): a jumper rises from it, so a door
// sunk level with the ledge he jumps down from is under him (e1m4's trap room: its
// door, lowered into the slime pit it is jumped across, held the bot at the ledge for good).
bool leaf_in_way(Vec3f a, Vec3f b, bool leap, Vec3f lo, Vec3f hi);

// Whether a walk from `a` to `b` that only grazes a shut door's box (`lo`..`hi`) goes through a
// slot between the door and a wall of map `w`: his box has no `kSlotRoom` further from the door.
// Nobody threads one (e4m2's barred gate: he pressed at the post beside the shut half of it for two
// minutes at a time), so the door shuts it with its own doorway.
bool slot_beside(const MoveWorld& w, Vec3f a, Vec3f b, Vec3f lo, Vec3f hi);

// How far aside (x or y) to walk link `l` from `a` to `b` past the edge of its open door's leaf,
// which stands a little into the way; none when nothing stands in it, or too much, or a wall stands
// where he would go. A sliding door that keeps a lip leaves a doorway narrower than its frame, and
// both lines of nodes through it may brush one side or the other (e3m3's door by its first
// teleporter: 7 units of leaf in the one, the wall in the other, 3 s to be through).
Vec3f leaf_aside(const PilotSense& s, const NavGraph& g, const NavLink& l, int32_t a, int32_t b);
// (`under_plat`) A ridden floor that stands raised and still as a pillar beside the way, a few
// units of it over the place link a -> b goes to (the nav, built with it sunk, laid its nodes
// there): the step sideways past it, as a person walks round it; zero when none is needed or has
// room. jail4's lift, up again behind him: he waited beside it for the rest of the map. `pillar_by`
// is that step for one mover.
Vec3f pillar_by(const Pilot& p, const PilotSense& s, const NavMover& rest, int32_t a, int32_t b);
Vec3f pillar_aside(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b);
// (`lip_walk`) Stepping clear of a mover, `away`, beside a fall: the view held, for the keys pushed
// him off e3m4's rim while it still turned, and no key at all where the floor ends that way. A drop
// of up to kClearDrop is none: up on e3m2's plat, half its height over the hall, he stood in his
// own way for the rest of the map.
constexpr float kClearDrop = 64;
void clear_on_floor(const Pilot& p, const PilotSense& s, Vec3f away, Want& w);
// Standing in a pit no wider than the mover over it (box `lo`..`hi`), its rim over a step's height
// all round: the way out over the rim nearest to him, by a jump (`jump`), or along the pit to where
// one clears it (`along`: the way over is narrower than the pit). `none` with a side open at his
// feet, or none open to a jump.
enum class PitRim : uint8_t { none, along, jump };
PitRim over_pit_rim(const PilotSense& s, Vec3f lo, Vec3f hi, Vec3f& away);
// His keys for it (`Pilot::rim_away`, `rim_s`): the jump begun, or the walk along the pit.
void leave_pit(Pilot& p, const PilotSense& s, Vec3f lo, Vec3f hi, Want& w);
inline constexpr double kRimHeld_s = 0.8;  // a jump's time in the air and a little
// The jump out over that rim, once begun, held its way till he is down again (in the air every way
// is open, and each command's plan had another).
void hold_rim(Pilot& p, const PilotSense& s, double dt, Want& w);

// Whether moving platform `m` (one that travels between stops) is not under the player now: he is
// off its top, clear of its box by more than the client's lag and a hop.
bool off_platform(const Pilot& p, const PilotSense& s, int32_t m);

// Whether the ride `l` (from node `a`, to `b`) is one he waits for over the platform's way
// (`nav_add_lifted`: it comes up through the floor or the water he is in) and it has not picked
// him up yet; then `w` holds him over the middle of its top, his head out of the water if he swims.
bool lifted_soon(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b,
                 Want& w);

// Whether an elevator the route rides next stands at his floor with the button that sends it on in
// the wall beside it, out of reach from its floor (`NavMover::Call::beside`), and he is by it and
// has not pushed it in just now; then `w` takes him to it. Pushed, he goes aboard at once: the car
// starts as the button is home.
bool call_beside(Pilot& p, const PilotSense& s, Want& w);

// Keeps what the platform `ent` (-1: none) does while he waits for it: the way it moves, how long
// it has stood.
void watch_platform(Pilot& p, const PilotSense& s, int32_t ent, float dt);
// A GATE THAT RESTS OPEN and slams shut on whoever comes near (e4m2's, a trigger either side of
// it): seen away from its rest on link `l` from `a` to `b`, kept in `thwarted_s`, and a jump missed
// under it is no miss (`missed_jump`). Two of them cut the only way through and he turned back.
void watch_gate(Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b);

// The keys while he waits for mover `ent` at node `a`: in the water he keeps to the surface (he
// sank to the bottom under e4m4's raft), and on a platform under way he walks along its top to
// where the route leaves it, not left where he climbed on, half over its edge.
// The plat a swimmer's route rides a few links on, away from its rest while he swims into its way
// (b, the node swum to, or he himself lies in it): waited for beside it, as a touch in its field
// under it holds it up for good (train's flooded shaft: three swimmers under its lift kept it at
// the top to the end of the map). -1 for none.
int32_t swum_under(const Pilot& p, const PilotSense& s, int32_t b);
void wait_afloat(Pilot& p, const PilotSense& s, int32_t ent, int32_t a, Want& w);

// Whether the box `mins`..`maxs` fills a part of what a player sweeps from `a` to `b`, by more
// than its skin.
bool stands_in_fall(ge::shooter::Vec3f a, ge::shooter::Vec3f b, ge::shooter::Vec3f mins,
                    ge::shooter::Vec3f maxs);

// Whether he can step off the platform `m` he is carried on onto the floor `to` stands on now: that
// floor a step over him (by the time he is at the edge) or a drop under him, the way out open at
// his height and a little above it (it carries him on while he runs), and floor from the platform's
// edge on. One that never stands still at the floor is left like this, as a person leaves it
// (fact2's cars: waited for at the stop's height, one carried him on up into the top of its shaft
// and stalled on him there for good). Till the last moment it is open: a monster in the way out is
// passed over its head.
bool steps_off_now(const Pilot& p, const PilotSense& s, const NavMover& m, const NavNode& to);

// Each ridden mover's height noted, and when it moved (`Pilot::movers_seen`): once a command.
void see_movers(Pilot& p, const PilotSense& s);
// Whether ridden mover `m` has not moved for a beat (a plat's wait at its rest is silent).
bool silent(const Pilot& p, int32_t m);
// Whether the player stands on mover `ent`'s top as it is now (true for one that is not ridden).
bool on_mover_top(const Pilot& p, const PilotSense& s, int32_t ent);
// (`ledgestop`) Whether link `l` drops off a rim by a moving platform (a train's car), or steps
// level onto one in a campaign (e3m4's over the well), which comes and goes by itself; not by a
// lift, whose shaft it would drop down (e1m1's, waited for beside its top at rest for good: the
// button that sends it down is over it).
bool drops_to_platform(const Pilot& p, const NavLink& l);
// Whether the player stands on ridden mover `ent`'s top, inside its box: aboard it.
bool aboard(const Pilot& p, const PilotSense& s, int32_t ent);
// Whether the link from `a` to `b` takes a campaign's bot off the platform he stands on: nothing
// further on is braked for then, as it carries him off meanwhile (e3m6's two rafts, seven minutes
// ridden on the one for want of the other).
bool leaves_platform(const Pilot& p, const PilotSense& s, int32_t a, int32_t b);
// Two moving platforms on one track (e2m4's two on the ring over its pit): where the one his route
// boards next is not there and the other is, he takes that one, the route put on it (whichever
// comes first, as a person does; he let each pass while he waited for the other, for minutes).
void board_the_nearer(Pilot& p, const PilotSense& s);
// Whether the link a -> b's mover keeps the pilot at its start now.
// Where moving platform `rest` (the nav's) stands now, `now` its box as the player sees it.
Vec3f platform_at(const NavMover& rest, const NavMover& now);
// Whether the moving platform he rides has left the stop the next link steps off at, and stands at
// another: the way on is worked out from there. Lining up for a jump off e3m4's train he was borne
// on to its next stop, a step from where he was going, and waited there for the first to come by.
bool borne_past(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b);
// Whether a rider's run at `spot`, `d` across from him, takes him there with the keys let go.
bool coasts_to(const PilotSense& s, Vec3f spot, float d);
// (`belthop`) Whether the ground under him carries him back against his run (a conveyor belt), felt
// as a person feels it: he gets on slower than his legs go. Called once a command.
bool belt_drags(Pilot& p, const PilotSense& s, float dt);
// (`belthop`) Hops along a belt that carries him back, unless he stands for a platform (waiting for
// it, on it, or with one coming up on his way): whether it did.
bool hop_the_belt(Pilot& p, const PilotSense& s, float dt, bool platform_ahead, Want& w);
// Whether there is floor under him, a step up or `down_to` down at most, all along `go` from where
// he is.
bool floor_all_along(const PilotSense& s, Vec3f go, float down_to = 20);
// Whether a moving platform goes straight up or down between two stops (more than a step): if so,
// `lo` and `hi` are its box over that leg, the one nearest `by` where it has several.
bool rises(const NavMover& m, Vec3f by, Vec3f& lo, Vec3f& hi);
bool mover_in_way(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b);
// Whether jump `l` onto the top of a pump (a platform up and down, a moment at the stop it is
// boarded at) would, begun now from the run-up's start, come down with it away from there.
// (pilot_transfer.cpp) Whether link `l` from node `a` jumps off one moving platform onto another.
bool transfer(const NavGraph& g, const NavLink& l, int32_t a);
// Whether the jump `l` onto a platform that comes and goes across the floor, begun now, finds it at
// the stop it was proven at as he lands, and (off another such platform) his own at its stop as he
// leaps. Nothing for any other link or mover.
std::optional<bool> passing_in_step(const Pilot& p, const PilotSense& s, const NavLink& l,
                                    int32_t a, int32_t b);
// Whether a walk off a ledge onto the top of a platform that turns at its stop without a wait, more
// than a step or two off, begun now finds it there as he comes down (ware1's loader: watched till
// it stood there, it was gone again before he was over it). Nothing for any other link or mover.
std::optional<bool> stepping_in_step(const Pilot& p, const PilotSense& s, const NavLink& l,
                                     int32_t a, int32_t b);
// How many `wait_s` a ridden mover that stands still is waited for before it is barred: a lift
// called only from its top, raised, one, and none in a campaign, where nobody is up there to call
// it (e3m2's: his way from the pit turned from node to node, each a wait begun anew).
float still_waits(const Pilot& p, const NavMover* rest);
// Whether a platform waits at none of its stops.
bool never_waits(const NavMover& m);
// Carried by one platform past another that stands at its stop, within a hop of its nearest edge: a
// few steps and a leap onto it from where he is, not from the jump's own start (hangar2's cog
// passes the great lift's whole side, and stands at the stop beside it for a second in ten). True
// while he does; his keys are in `w`.
bool transfer_hop(Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b, int msec,
                  Want& w);
// Carried by one platform till the jump onto another is in step: at the jump's run-up on his own
// platform's top, as it goes, facing it, so that he goes the moment they are (hangar2's two loaders
// are in step for a third of a second twice a minute; he lined up in that time and missed it).
void await_transfer(Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b, int msec,
                    Want& w);
bool jump_out_of_step(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b);
// Standing on a mover afloat over the water his way goes straight down into (bunk1's barrels, a
// pool swum between them; a lift's raised car): `to`, the place in the water, lies under it. Walks
// off its nearest side open to go down past, and on until he is off. False when he stands on none.
bool off_what_floats(Pilot& p, const PilotSense& s, Vec3f to, Want& w);
// Waiting at a door that stands open, `now` its box, its leaf across the link taken: every link
// through it that the leaf meets is cut (`Pilot::cut`), once it has stood still a moment and leaves
// another link through free (e1m1's secret door over the well: he watched it for as long as a door
// is waited for, on a lift that went down again), else after that whole wait. True when cut.
bool round_open_leaf(Pilot& p, const NavMover& now, float dt);
// Standing on a plat on its way up, called by his touch, whose floor his way ends on (e1m1's well:
// a trigger half way up its shaft is the goal, its node on the plat's floor under water): he keeps
// still and is carried through the goal, never stepped off back into the water.
bool carried_to_goal(const Pilot& p, const PilotSense& s);
// Whether walk or drop `l` from node `a` to `b` steps onto a moving platform's top from off it
// (what the move proved at its stop: `board_free` keeps the brink guard off it).
bool boards_platform(const NavGraph& g, const NavLink& l, int32_t a, int32_t b);
// Whether `l` runs off a moving platform's top onto a floor (ware2's, off its highest stop over a
// slit to the ledge under it), he still about as high as the stop it was proved from: the guard,
// which saw only the slit, turned him back on the edge and he sank with the platform, each round.
bool leaves_platform(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b);
// The same with the raised-plat check (`under_plat`) on or off whatever the settings say: a
// swimmer's (`swim_waits`) always looks for a lift over the node it swims to.
bool mover_in_way(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b,
                  bool under);
// (`under_plat`) The ridden mover (at its rest in the graph) on its way, away from its rest, whose
// box takes the player's place now, or within `margin` of it (units): one coming down on him,
// stepped clear of. Null when none.
const NavMover* over_him(const Pilot& p, const PilotSense& s, float margin);
constexpr float kCrushNear = 48;  // a mover on its way is stepped clear of this far off, units
// (`wholeride`) Whether his box, standing on plat `m`, pokes out past its edge; `spot`, where he
// rides on it, moved in until his box is over it whole (its middle, on a plat narrower than he).
bool over_plat_edge(const Pilot& p, const PilotSense& s, int32_t m, Vec3f& spot);
// Whether the player is under ridden mover `m`, raised off its rest.
bool under_raised(const Pilot& p, const PilotSense& s, int32_t m);

// A plan made anew to get off `from` that begins there again, or steps back onto it at once (from
// beside e4m8's lift onto it: he planned at every command, stood there and held the lift up).
bool leads_back(std::span<const int32_t> route, int32_t from);

// Whether he stands on the floor of mover `m`'s car (its box's foot), its roof or upper deck over
// him.
bool on_car_floor(const PilotSense& s, int32_t m);
// The node a plan starts from: the nearest, or the nearest off a ridden mover he is under.
int32_t plan_from(const Pilot& p, const PilotSense& s);
// Whether node `a`, in the frame of a door slid away from its rest, is held by the door where it
// stands now, open: no place to start a way from. A hatch that opens only part of its
// hole (cool1's over the fans: 88 of 220 units) keeps such a node for good, and a bot who came down
// on the slid leaf waited there for it, "a mover in the way", to the end of the map.
bool held_by_open_door(const Pilot& p, const PilotSense& s, int32_t a);
// Its first half: afloat under a floor too high to step on to (`from`), the nearest water node he
// can swim straight to; `from` itself otherwise.
int32_t from_the_water(const Pilot& p, const PilotSense& s, int32_t from);

// Whether mover `m` is a floor that sinks when its button is pressed (`NavMover::sinks`): raised
// till then whoever waits under it, so it is never waited out from off its shaft (e1m1's start
// lift, waited for at its foot for six minutes while its button went unpressed).
bool sinks(const NavGraph& g, int32_t m);

// Where a rider of `mover`, carried up to `top`, stands: `spot` moved to the middle of a small plat
// (`lift`: no platform on a course, no button to press) or of a floor sunk well under its top; how
// near it he stands still, units.
float ride_middle(const Pilot& p, const PilotSense& s, int32_t mover, bool lift, Vec3f top,
                  Vec3f& spot);

// Waiting for floor `m`, one that sinks, raised and still, with the field that calls it down near
// (`NavMover::call_lo`): the keys into that field, off the floor's own top too (e4m4's gate, which
// he stood on and before for half a minute at a time). A campaign's bot only.
bool to_call_field(const Pilot& p, const PilotSense& s, int32_t m, Want& w);

// Waiting at the foot of a raised lift (`m`) with another player under it: he stands in that one's
// way out, and the lift turns back up off him each time it comes down. The keys step him back from
// it (`w`, the view kept), or to a side with a wall behind him. False when no one is under it or he
// stands clear already.
bool let_out(const Pilot& p, const PilotSense& s, int32_t m, Want& w);
// Standing at `at` beside a shut door, nearest to a node in its doorway: the node on his own side
// of it to start from, not one every way off which is through the door (e2m3's trap: he stood
// before it for minutes with no way anywhere). `cut`: links no plan takes just now, shut the same
// (an open leaf stands across them); `swims`: he floats, so the water's cells beside him do.
// `from` itself otherwise.
int32_t beside_shut(const NavGraph& g, int32_t from, Vec3f at, std::span<const int32_t> shut,
                    std::span<const NavExtraLink> cut = {}, bool swims = false);
// On a ladder (from its foot node at `A`, faced at yaw `face`), under its top: kept in front of
// the node across its face, and come to at a run along the face, stopped before a foot is put on
// it.
void ladder_line(const PilotSense& s, Vec3f A, float face, Want& w);

}  // namespace ge::shooterbots::pilot_parts
