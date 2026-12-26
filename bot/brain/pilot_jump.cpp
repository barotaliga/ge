// THE RUN-UP AND THE JUMP (pilot_step_parts.hpp): a jump missed and the ones beside it given up,
// the flip's turn round and its lead, the view the keys land under, the heading across a pit at a
// lip and the strafe across it, and the run-up, the run and the jump itself (`approach_jump`).
//
// ge:summary The pilot's run-up and jump: the line, the run, the flip, a lip's jump, a miss
// ge:keywords pilot approach_jump run-up jump flip missed_jump lip_crossing strafe_across
// ge:keywords lip_ahead lipjump jumpfly backstep runupkeys view_when_keys_land shot_view_ready
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#include <algorithm>
#include <cmath>
#include "bot/brain/pilot_gaps.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"

#include "shooterbots/kit.hpp"
#include "shooterbots/nav_columns.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr float kJumpAlong = 0.9f;  // a jump goes moving at least this share of its speed
constexpr float kJumpOver = 1.15f;  // and at most this share (and 16 u/s) of it
constexpr float kJumpAim = 0.95f;   // with the velocity within this cosine of the jump's way
constexpr float kOffJump = 0.87f;   // `jumpbrink`: a run off the jump's way by more than 30 degrees
constexpr float kPastStart = 24;    // past a jump's start this far without its speed: run up
constexpr float kPastFoot = 32;     // past a standing jump's foot this far: walked back to
constexpr const char* kHeldTill = "at a jump's start till the platform is back";
constexpr float kAirHarmNear = 160;  // `steer_off_harm`: harm this near across and below, units
constexpr float kAirPushLeast = 40;  // and a velocity this far off the run's, units/s
constexpr float kStoppedAt = 30;     // stopped short of its foot: slower than this, units/s
constexpr float kHopOnto = 44;   // and the foot this far over him at most, a jump's height, units
constexpr float kFootNear = 64;  // by a pit, a standing jump's foot this near is slowed to, units
constexpr float kProud = 8;      // a button stands this far proud of its floor at most
constexpr float kFlyFrom = 24;   // `jumpfly`: a jump flown from this far before its start
constexpr float kFlyFromProud = 56;  // off a button: from its edge, not from the step down past it
constexpr float kProudLeast = 0.5f;  // this far over the floor he is on a button, not on it
constexpr float kSlowSpare = 0.9f;   // `slow_jump_flies`: the share of the run left
constexpr float kSlowFacing = 45;    // and the view this near the jump's way, degrees
constexpr float kStillJump = 20;  // a standing jump up into an updraft: slower than this, units/s
constexpr float kAcross =
    100;  // a standing jump: carried across its line faster is a slide, units/s
constexpr float kStillAt = 12;      // and this near its foot, units
constexpr float kPastKerb = 64;     // the drop behind a landing is looked for this far past it
constexpr float kLongRun = 72;      // the longest run-up taken over a drop, units,
constexpr float kLongUnder = 96;    // the drop it is taken over, at the least: a way back round,
constexpr float kRunStep = 8;       // the floor behind it felt for this far at a time,
constexpr float kRunShare = 0.98f;  // of the speed it brings him to, all but this is short of it,
constexpr float kRunSpare = 4;      // and this much of it left behind him
constexpr int kLongHeld_ms = 400;   // held off its start this long, it is given up
constexpr float kHeldRun =
    0.75f;                       // the share of the run-up a jump held off its start is run at from
constexpr int kPressAhead = 2;   // a hop's lip is seen this many times as far ahead
constexpr float kPushLost = 45;  // what the air's keys, late, leave out of a hop's push, units/s
constexpr float kStepRun = 1.5f;   // a hop's step is this many times its speed at the most
constexpr float kCoast_s = 0.15f;  // with no key pressed he slides on this long at his speed, s
constexpr float kStillKeys =
    160;                        // a velocity this far off the wished one: keys held full, units/s
constexpr float kAcrossOn = 3;  // `strafe_across`: on the crossing within this, degrees
constexpr float kAcrossBeat_s = 0.04f;  // and on it the side keys swapped this often, s
// `lip_crossing`: the headings tried, degrees
constexpr int kCrossFan = 60, kCrossStep = 5;
constexpr float kCrossEvery = 8, kCrossMost = 640;  // and the places along each, units
constexpr float kCrossWay = 2;           // a crossing's cost a degree off the route's way, units
constexpr float kWayAhead = 160;         // the route's way read at its node this far on, units
constexpr double kCrossTurnFloor = 0.5;  // a turn within 60 degrees costs nothing (made in the air)
constexpr float kSill = 8;               // a step down this low is run off, not walked down, units
constexpr float kFallPull = 800;         // the pull he falls by there, units/s2
constexpr float kStopsAtLip = 240;       // slower than this he can stop at a lip, units/s
constexpr float kKeysSoon_s = 0.05f;     // and the braking keys wanted this long before they bite
constexpr int kKeyLate = 2;     // over a pit, the jump key is pressed this much farther ahead still
constexpr float kLipTurn = 40;  // running this far off a jump's way he turns first, degrees
constexpr float kLipAhead = 4;  // `lipjump`: a lip looked for this many commands ahead
constexpr float kDropLipNear =
    96;                          // `dropstep`: a deep drop's top this near (across): its lip, units
constexpr float kRunOnFrom = 8;  // `backstep`: a run-up this far behind the start or more runs on
constexpr float kGiveUpFromKin = 128;  // (`giveup`) and its start this near
constexpr float kJumpKin = 72;  // a jump given up takes those beside it, start and end this near
constexpr float kSlowing_s = 0.25f;  // a run slows to a jump's speed in about this, s
constexpr float kFacing = 10;        // a run-up goes when the view is this near the jump's way, deg
constexpr float kTurnRate = 400;     // a hand turning round on the spot, degrees a second
constexpr float kFlipFacing = 25;    // a flip goes with the view this near straight behind, deg
constexpr float kFlipSpare_s = 0.05f;  // a flip's turn starts this much earlier than it takes, s
constexpr float kOnLine = 10;          // a jump is run at on its line within this across, units
constexpr int kBrakesAhead = 3;        // a slow run sees the lip this many times as far ahead
constexpr float kBraked = 40;          // at a lip: this slow he is stopped, and walks back, units/s
constexpr float kLipLeap = 30;     // too fast to stop at a lip, jumped this near the way, degrees
constexpr int kHandLate_ms = 40;   // a hand's keys land this late
constexpr int kStopsIn_ms = 400;   // and a run is braked within this
constexpr float kLastStop = 3;     // `last_stop`: a brake these many commands later is too late
constexpr float kDeepUnder = 256;  // a pit this deep under a jump is not one to be tried again
constexpr float kHarmDeep = 1024;  // and its bed looked for this far down
constexpr float kHarmUnder = 48;   // `over_harm`: lava or slime this near across under the way

// A FLIP on the route ahead past only walks: true, `back` the view's heading at its shot (behind,
// away from its target) and `v` its speed; `d_to_flip` how far along the route its start is.
size_t flip_index(const Pilot& p) {
  const NavGraph& g = *p.g;
  for (size_t j = p.k + 1; j + 1 < p.route.size() && j <= p.k + 12; j++) {
    const NavLink* l = link_of(g, p.route[j], p.route[j + 1]);
    if (!l) return 0;
    if (l->kind == NavKind::rocket && l->back) return j;
    if (l->kind != NavKind::walk) return 0;
  }
  return 0;
}

// How far the floor of the world is under him, units, a button's height at most; -1: further.
float over_floor(const PilotSense& s) {
  if (s.world == nullptr) return -1;
  const HullTrace tr =
      player_trace(*s.world, s.origin, {s.origin.x, s.origin.y, s.origin.z - kProud});
  return !tr.startsolid && tr.fraction < 1 ? tr.fraction * kProud : -1;
}

// Whether he slides down a slope, off the ground by the move's word: slow, and it is just under
// him.
bool slides(const PilotSense& s) {
  constexpr float kSlideSlow = 60;   // down it, units/s: a fall is past this in a tenth of a second
  constexpr float kUnder = 2;        // units
  constexpr float kWalkable = 0.7f;  // the least upward part of a floor he stands on
  if (s.world == nullptr || s.velocity.z > 0 || s.velocity.z < -kSlideSlow) return false;
  const HullTrace tr =
      player_trace(*s.world, s.origin, {s.origin.x, s.origin.y, s.origin.z - kUnder});
  return !tr.startsolid && tr.fraction < 1 && tr.plane.normal.z < kWalkable;
}

// `jumpfly`: a jump pressed now lands by `T` (within a gap's landing, pilot_gaps.hpp), and under
// a keyboard pressed a command or two late too, flown by the move from here.
bool jump_flies(const Pilot& p, const PilotSense& s, int msec, Vec3f T) {
  if (s.world == nullptr) return false;
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  // What he stands on may be no part of the world he flies in (a button let into the floor): flown
  // from the floor just under him, as in the air over it the jump would do nothing.
  PilotSense from = s;
  if (s.onground) {
    const HullTrace tr =
        player_trace(*s.world, s.origin, {s.origin.x, s.origin.y, s.origin.z - kProud});
    if (!tr.startsolid && tr.fraction < 1) from.origin = tr.endpos;
  }
  if (!gap_lands(*s.world, move, from.origin, s.velocity, T, msec, p.set.gap_past,
                 p.set.gap_strafe))
    return false;
  return !p.set.curve_keys || gap_lands_late(p, from, msec, T);
}

// A jump pressed now comes down across the pit on a floor as high as `T`'s, wherever on it.
bool jump_crosses(const Pilot& p, const PilotSense& s, int msec, Vec3f T) {
  if (s.world == nullptr) return false;
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  const JumpFlight f = fly_jump(*s.world, move, s.origin, s.velocity, T, msec, 1.5f, false);
  const float dz = f.end.z - T.z;
  return f.landed && dz <= kStepHeight && dz >= -kStepHeight &&
         (one_floor(*p.g, *s.world, f.end, T) || !over_harm(*p.g, s.world, f.end, T));
}

// Whether a run braked now, the keys a hand late (less what they have been held already), ends on
// the floor he runs on.
bool stops_here(const Pilot& p, const PilotSense& s, int msec, int held_ms = 0) {
  if (s.world == nullptr) return true;
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  MoveState st;
  st.origin = s.origin;
  st.velocity = s.velocity;
  st.maxspeed = s.maxspeed;
  st.ground = 0;
  MoveCmd c;
  c.msec = static_cast<uint8_t>(msec);
  c.angles = {0, heading(-s.velocity.x, -s.velocity.y), 0};
  for (int ms = 0; ms < kStopsIn_ms; ms += msec) {
    if (ms >= kHandLate_ms - held_ms) c.forward = static_cast<int16_t>(move.maxspeed);
    const float z0 = st.origin.z;
    player_move(st, c, move, *s.world);
    if (st.ground < 0 || st.origin.z < z0 - kStepHeight) return false;
    if (across({}, st.velocity) < kBraked) return true;
  }
  return true;
}

// A pit's lip ahead that this run neither jumps from nor stops at a moment later: braked now. Seen
// only at the lip, a run off e4m6's button (its ledge 340 over the hall) was jumped at 150 to 220
// units/s, or too early off the button's edge, half the time short: half a minute's way back up.
bool last_stop(const Pilot& p, const PilotSense& s, int msec, Vec3f T) {
  const float dt = static_cast<float>(msec) * 0.001f;
  PilotSense on = s;
  on.origin = {s.origin.x + s.velocity.x * dt * kLastStop,
               s.origin.y + s.velocity.y * dt * kLastStop, s.origin.z};
  if (stops_here(p, on, msec) || !stops_here(p, s, msec)) return false;
  // The jump as it will be pressed: at the lip, where the floor (a sill lower at most) ends.
  PilotSense lip = s;
  for (int ms = 0; ms < kStopsIn_ms; ms += msec) {
    const Vec3f at{lip.origin.x + s.velocity.x * dt, lip.origin.y + s.velocity.y * dt, s.origin.z};
    const HullTrace tr = player_trace(*s.world, at, {at.x, at.y, at.z - kSill - 1});
    if (tr.startsolid || tr.fraction >= 1) break;
    lip.origin = {at.x, at.y, tr.endpos.z};
  }
  return !jump_flies(p, lip, msec, T) && !jump_crosses(p, lip, msec, T);
}

// (`ledgestop`) A jump slower than its own speed, flown with room to spare: the view on it, and
// the flight there with no gain in the air and a tenth of the run lost. A corner turned out of at
// 140 units/s onto e4m5's ledges fell short of a gap a run clears by far, a round of the hall each.
bool slow_jump_flies(const Pilot& p, const PilotSense& s, int msec, Vec3f T) {
  const float off = wrap(p.yaw - yaw_at(s.origin, T));
  if (off > kSlowFacing || off < -kSlowFacing) return false;
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  const Vec3f v{s.velocity.x * kSlowSpare, s.velocity.y * kSlowSpare, s.velocity.z};
  return gap_lands(*s.world, move, s.origin, v, T, msec, p.set.gap_past, false);
}

// (`stephop`) A step up right beside him, too high to walk, hopped onto from where he is: nobody
// backs up for a run at one (e2m7's stair of slabs, risen for five seconds: he was still lining up
// on the first when they sank). The view on it, and the flight there with the keys alone.
bool step_hops(const Pilot& p, const PilotSense& s, int msec, Vec3f T) {
  constexpr float kHopAcross = 56;  // the step's node at most this far off, units
  constexpr float kHopRise = 45;    // and at most this much over his feet: a jump's height
  const float rise = T.z - s.origin.z;
  if (s.world == nullptr || rise <= 0 || rise > kHopRise || across(s.origin, T) > kHopAcross)
    return false;
  const float off = wrap(p.yaw - yaw_at(s.origin, T));
  return off < kSlowFacing && off > -kSlowFacing && jump_flies(p, s, msec, T);
}

}  // namespace

// A jump missed (landed short, or no nearer its start): the second miss of the same one is not a
// jump this player makes, and it is never planned again.
void missed_jump(Pilot& p, NavExtraLink j) {
  // An updraft's jump is never missed: the draft lifts whoever is in it, and where it sets him down
  // (off the landing node, by the tube's top) is no fault of the jump. Cut, it shut off e3m5's
  // upper floors from below for the rest of the map.
  if (const NavLink* l = link_of(*p.g, j.from, j.to); l != nullptr && l->updraft) return;
  // Nor one something kept him from a moment ago: a gate that slammed on him (`watch_gate`), which
  // the next try finds open, or a monster where it comes down (`landing_held`; e4m8's lift, its
  // top's only way off cut so again and again for four minutes).
  constexpr double kThwarted_s = 3;
  if (p.set.lip_walk > 0 && p.clock_s - p.thwarted_s < kThwarted_s) return;
  int times = 0;
  for (const NavExtraLink& e : p.short_jumps) times += e.from == j.from && e.to == j.to ? 1 : 0;
  if (p.short_jumps.size() < 256) p.short_jumps.push_back(j);
  if (times != 1) return;
  // It and every jump beside it (the graph lays a jump from each node along an edge): from within
  // kJumpKin of its start to within kJumpKin of its end.
  const NavGraph& g = *p.g;
  const Vec3f fa = node(g, j.from).origin, fb = node(g, j.to).origin;
  for (size_t na = 0; na < g.nodes.size(); na++) {
    const NavNode& n = g.nodes[na];
    // (`giveup`) The starts further along too: a plan again starts the same jump a node or three
    // along its run-up (dm2's flip to the quad, from nodes 96 units apart).
    const float from_kin = p.set.give_up ? kGiveUpFromKin : kJumpKin;
    if (across(n.origin, fa) > from_kin || n.origin.z > fa.z + kJumpKin ||
        n.origin.z < fa.z - kJumpKin)
      continue;
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& kl = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      const Vec3f to = node(g, kl.to).origin;
      const NavKind kin = p.set.give_up ? j.kind : NavKind::jump;  // (`giveup`) its own kind
      if (kl.kind != kin || across(to, fb) > kJumpKin || to.z > fb.z + kJumpKin ||
          to.z < fb.z - kJumpKin)
        continue;
      const NavExtraLink e{static_cast<int32_t>(na), kl.to, kl.kind, kl.time_s};
      p.failed.push_back(e);
      p.cut.push_back(e);
    }
  }
}

// The run-up and the jump from S toward T at `v`: line up behind S (the run-up point, `run_up`
// back along the jump's way), run at S with the forward axis held to `v`, and jump at S moving
// at it along the way. True on the command the jump is pressed.
// How long before a flip's start its turn round begins: what the view's hand takes to turn 180
// degrees, its delay and its slew over them (within 0.02 s of the time each profile's hand
// takes to come within 25 degrees), and a little to spare; at least a few commands.
float flip_lead_s(const Pilot& p) {
  const ai::AxisHands& h = p.hands.spec(0);
  const double t = h.delay_s + (h.slew > 0 ? 180 / h.slew : 0) + kFlipSpare_s;
  return t > 0.03 ? static_cast<float>(t) : 0.03f;
}

namespace {

// Whether whoever lands on `B` at the speed he flies at slides on over a lip: no floor a little
// way on along his flight within a fall he walks away from.
bool slides_off(const PilotSense& s, Vec3f B) {
  constexpr float kStops = 120;  // slower than this he stops where he lands
  constexpr float kSlide = 48;   // how far on he slides, units
  constexpr float kUnder = 40;   // a floor no lower than this is walked down to
  const float v = root_of(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
  if (s.world == nullptr || v < kStops) return false;
  const Vec3f on{B.x + s.velocity.x * (kSlide / v), B.y + s.velocity.y * (kSlide / v), B.z + 1};
  if (player_trace(*s.world, {B.x, B.y, B.z + 1}, on).fraction < 1) return false;  // a wall
  return player_trace(*s.world, on, {on.x, on.y, on.z - kUnder}).fraction >= 1;
}

}  // namespace

// A WALK IN THE AIR BESIDE HARM, where the air's keys push (`air_carries`): the keys ask for the
// change from the velocity he has to the run at `target`, so what carries him sideways off the way
// is braked. Forward alone left it: he ran onto mine4's first ramp aslant, flew over it and came
// down past the edge at its foot. (The keys lie under the view as it is, `p.yaw`.)
void steer_off_harm(const Pilot& p, const PilotSense& s, Vec3f target, Want& w) {
  if (!air_carries(p.g->move) || !nav_harm_near(*p.g, s.origin, kAirHarmNear)) return;
  Vec3f run{target.x - s.origin.x, target.y - s.origin.y, 0};
  if (normalize(run) < 1) return;
  const Vec3f push{run.x * s.maxspeed - s.velocity.x, run.y * s.maxspeed - s.velocity.y, 0};
  if (across({}, push) < kAirPushLeast) return;
  const double rs = static_cast<double>(heading(push.x, push.y) - p.yaw) * (core::kPi / 180);
  w.forward = static_cast<float>(core::libm::cos(rs));
  w.side = static_cast<float>(-core::libm::sin(rs));
}

bool fly_home(const MoveSettings& move, Pilot& p, const PilotSense& s, Vec3f B, Want& w) {
  constexpr float kPastHome = 64;       // at most this far past the target, units
  constexpr float kHomeNear = 32;       // nearer than this across, the view is left where it is
  constexpr float kHomeSoon_s = 0.05f;  // about to land: the keys change nothing any more
  constexpr float kFingers_s = 0.1f;    // the fingers from one key to another, at the least
  constexpr float kHomePress_s = 0.1f;  // full keys while more than this much pushing is owed
  if (!air_carries(move)) return false;
  const float g = move.gravity > 0 ? move.gravity : 800;
  const float disc = s.velocity.z * s.velocity.z + 2 * g * (s.origin.z - B.z);
  if (disc < 0) return false;
  const float t = (s.velocity.z + root_of(disc)) / g;
  // The keys pressed now reach him as he lands: on a ledge that ends where he slides on to, they
  // stop him (ware1's rail over the train tracks, slid across and off at 240 units/s).
  const float keys_s = std::max(static_cast<float>(p.hands.spec(1).delay_s), kFingers_s);
  if (t < keys_s + kHomeSoon_s && slides_off(s, B)) {
    const float rel = wrap(heading(-s.velocity.x, -s.velocity.y) - p.yaw) * kDegToRad;
    w.yaw = p.yaw;
    w.forward = static_cast<float>(core::libm::cos(rel));
    w.side = -static_cast<float>(core::libm::sin(rel));
    p.land_brake_s = p.clock_s;
    return true;
  }
  if (t < kHomeSoon_s) return false;
  // Coming down past `B` on the floor it stands on: well landed. Braked for `B` itself, he comes
  // down to its height as he gets there, and on a ledge higher than the jump his feet hit the lip.
  const Vec3f past{s.origin.x + s.velocity.x * t, s.origin.y + s.velocity.y * t, B.z + 1};
  if (s.world != nullptr && across(s.origin, past) > across(s.origin, B) &&
      across(past, B) < kPastHome &&
      (player_trace(*s.world, {B.x, B.y, B.z + 1}, past).fraction < 1 ||  // stopped by a wall
       (!slides_off(s, past) &&
        player_trace(*s.world, past, {past.x, past.y, B.z - kProud}).fraction < 1))) {
    w.yaw = p.yaw;
    w.forward = w.side = 0;
    return true;
  }
  const Vec3f owed{(B.x - s.origin.x) / t - s.velocity.x, (B.y - s.origin.y) / t - s.velocity.y, 0};
  const float off = across({}, owed);
  w.yaw = across(s.origin, B) > kHomeNear ? unwrap(yaw_at(s.origin, B), p.yaw) : p.yaw;
  const float push = move.air_accel * move.maxspeed * kHomePress_s;
  const float share = off < push ? off / push : 1.f;
  const float rel = wrap(heading(owed.x, owed.y) - w.yaw) * kDegToRad;
  w.forward = share * static_cast<float>(core::libm::cos(rel));
  w.side = -share * static_cast<float>(core::libm::sin(rel));
  return true;
}

bool drops_by_harm(const Pilot& p, const PilotSense& s, Vec3f B) {
  constexpr float kAside = 64;  // looked at this far to each side of the landing, units
  for (const Vec3f& to : {Vec3f{B.x + kAside, B.y, B.z}, Vec3f{B.x - kAside, B.y, B.z},
                          Vec3f{B.x, B.y + kAside, B.z}, Vec3f{B.x, B.y - kAside, B.z}})
    if (over_harm(*p.g, s.world, B, to)) return true;
  return false;
}

void brake_keys(const Pilot& p, const PilotSense& s, Want& w) {
  // Slower than this the ground stops him within a step; keys pressed for it arrive as he stands
  // and send him off the other way, as they do on top of a landing's own brake.
  constexpr float kStopsAlone = 150;  // units/s
  constexpr float kBraked_s = 0.35f;  // a landing's brake is over this long after it
  w.forward = w.side = 0;
  if (across({}, s.velocity) < kStopsAlone || p.clock_s - p.land_brake_s < kBraked_s) return;
  const float rel = wrap(heading(-s.velocity.x, -s.velocity.y) - p.yaw) * kDegToRad;
  w.forward = static_cast<float>(core::libm::cos(rel));
  w.side = -static_cast<float>(core::libm::sin(rel));
}

bool land_brake_on(const Pilot& p, const PilotSense& s, Want& w) {
  constexpr float kOn_s = 0.2f;  // the brake held at most this long from its last key in the air
  constexpr float kSlowed = 80;  // slower than this the ground does the rest, units/s
  if (!s.onground || p.clock_s - p.land_brake_s > kOn_s || across({}, s.velocity) < kSlowed)
    return false;
  const float rel = wrap(heading(-s.velocity.x, -s.velocity.y) - p.yaw) * kDegToRad;
  w.yaw = p.yaw;
  w.forward = static_cast<float>(core::libm::cos(rel));
  w.side = -static_cast<float>(core::libm::sin(rel));
  w.jump = false;
  return true;
}

bool landing_taken(const PilotSense& s, Vec3f T) {
  constexpr float kBody = 40;  // his box and the monster's touch within this across, units
  constexpr float kTall = 72;  // or this up and down
  for (const OtherBox& m : s.monsters) {
    const Vec3f d = m.origin - T;
    if (std::fabs(d.x) < kBody && std::fabs(d.y) < kBody && std::fabs(d.z) < kTall) return true;
  }
  return false;
}

const char* landing_held(Pilot& p, const PilotSense& s, Vec3f T, float dt, bool& now, Want& w) {
  constexpr double kHeld_s = 10;     // waited for the monster to go this long, s
  constexpr double kBrake_s = 0.15;  // a landing's brake is done with after this, s
  // A monster standing where the jump over a pit comes down: he would hit it and fall (ware1's
  // gunner across the tracks). Shot from here first, for as long as a fight takes. Before the
  // run-up as well: one begun is broken off, never run on over the edge.
  if ((p.harm_far || p.deep_jump) && p.land_held_s < kHeld_s && landing_taken(s, T)) {
    p.land_held_s += dt;
    p.thwarted_s = p.clock_s;  // lined up again after it: no miss of his
    now = false;
    w.jump = false;
    // Waited for standing, the view and the trigger the fight's; lined up again after it.
    brake_keys(p, s, w);
    p.mode = PilotMode::wait;
    return "a monster on the landing: shot first";
  }
  if (!now) return nullptr;
  p.land_held_s = 0;
  if (p.clock_s - p.land_brake_s >= kBrake_s) return nullptr;
  // The brake pressed for the landing is still taking the speed off him: the jump reckoned on the
  // speed he has now would leave the ledge with none.
  now = false;
  w.jump = false;
  w.forward = w.side = 0;
  return "landed braking: the jump once he stands";
}

// The view the hands will show when keys pressed now arrive (the keys' delay), the view wanted
// held meanwhile: worked out on a copy of the hands. A turn strafed with keys for the view as it
// is now presses them for a view already gone.
bool round_the_wall(const PilotSense& s, Vec3f A, Vec3f B, Vec3f& aim) {
  constexpr float kOffTheLine = 3;  // on the jump's line within this, units
  constexpr float kLineAhead = 64;  // back onto it this far on, units
  if (s.world == nullptr) return false;
  const float len = across(A, B);
  if (len < 1) return false;
  const float dx = (B.x - A.x) / len, dy = (B.y - A.y) / len;
  const float along = (s.origin.x - A.x) * dx + (s.origin.y - A.y) * dy;
  const float lat = (s.origin.x - A.x) * dy - (s.origin.y - A.y) * dx;
  if (along + kLineAhead > len || (lat < kOffTheLine && lat > -kOffTheLine)) return false;
  const HullTrace straight =
      player_trace(*s.world, s.origin,
                   {s.origin.x + dx * (len - along), s.origin.y + dy * (len - along), s.origin.z});
  if (straight.startsolid || straight.fraction >= 1) return false;
  aim = {A.x + dx * (along + kLineAhead), A.y + dy * (along + kLineAhead), B.z};
  return true;
}

bool lands_to_turn(const Pilot& p, const PilotSense& s, Vec3f B, Vec3f next, int msec, Want& w) {
  if (s.velocity.z >= 0) return false;
  const float late = static_cast<float>(p.hands.spec(1).delay_s) + 0.5f * kKeysSoon_s;
  if (s.origin.z + s.velocity.z * late > B.z) return false;
  const float speed = root_of(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
  if (speed < kBraked) return false;
  const float vh = heading(s.velocity.x, s.velocity.y);
  const float turn = wrap(vh - yaw_at(B, next));
  if (turn <= kLipTurn && turn >= -kLipTurn) return false;
  w.yaw = unwrap(yaw_at(B, next), p.yaw);
  const double back =
      static_cast<double>(wrap(vh + 180 - view_when_keys_land(p, w.yaw, msec))) * (core::kPi / 180);
  w.forward = static_cast<float>(core::libm::cos(back));
  w.side = static_cast<float>(-core::libm::sin(back));
  return true;
}

float view_when_keys_land(const Pilot& p, float want, int msec) {
  const ai::AxisHands& k = p.hands.spec(1);
  // The commands in the keys' delay, to the nearest.
  int steps = 0;
  while ((steps + 0.5) * msec < k.delay_s * 1000) steps++;
  if (steps <= 0) return p.yaw;
  ai::Hands h = p.hands;
  const double wanted[4] = {want, p.wanted[1], p.wanted[2], 0};
  double out[4] = {};
  const size_t n = h.axes() < 4 ? h.axes() : 4;
  for (int i = 0; i < steps; i++)
    h.step(std::span<const double>(wanted, n), std::span<double>(out, n));
  return static_cast<float>(out[0]);
}

bool flip_ahead(const Pilot& p, const PilotSense& s, float& back, float& v) {
  (void)s;
  const size_t j = flip_index(p);
  if (j == 0) return false;
  const NavGraph& g = *p.g;
  const Vec3f n = node(g, p.route[j]).origin, t = node(g, p.route[j + 1]).origin;
  back = heading(t.x - n.x, t.y - n.y) + 180;
  v = link_of(g, p.route[j], p.route[j + 1])->speed;
  return true;
}

float d_to_flip(const Pilot& p, const PilotSense& s) {
  const size_t j = flip_index(p);
  if (j == 0) return 1e30f;
  Vec3f at = s.origin;
  float went = 0;
  for (size_t i = p.k + 1; i <= j; i++) {
    const Vec3f n = node(*p.g, p.route[i]).origin;
    went += across(at, n);
    at = n;
  }
  return went;
}

// A rocket jump's shot may go: none ahead, no hand flying the view, or the hand there.
bool shot_view_ready(const Pilot& p) { return p.shot_pitch == 0 || !p.shot_hand || p.shot_ready; }

// `lipjump`: the heading across the pit ahead of `o` (moving along `vh`) to the floor beyond,
// within `kCrossFan` of the velocity: along each heading of the fan, the first place past a lip
// with a floor within a step under the player's box; the one costing least as distance over the
// share of the speed along it (a turn in the air loses the rest), and `kCrossWay` units a degree
// off `way` (the route's heading on: a crossing off it, onto another floor, is not the way).
// `vh` itself when none is found.
// The route's heading on from `at`: at its first node `kWayAhead` or more away (the last else).
float route_heading(const Pilot& p, Vec3f at, float fallback) {
  for (size_t j = p.k + 1; j < p.route.size(); j++) {
    const Vec3f n = node(*p.g, p.route[j]).origin;
    if (across(at, n) >= kWayAhead || j + 1 == p.route.size()) return yaw_at(at, n);
  }
  return fallback;
}

float lip_crossing(const MoveWorld& world, Vec3f o, float vh, float way) {
  float best = vh, cost = 1e30f;
  for (int a = -kCrossFan; a <= kCrossFan; a += kCrossStep) {
    const float h = vh + static_cast<float>(a);
    const double r = static_cast<double>(h) * (core::kPi / 180);
    const Vec3f dir{static_cast<float>(core::libm::cos(r)), static_cast<float>(core::libm::sin(r)),
                    0};
    const double turn = core::libm::cos(static_cast<double>(a) * (core::kPi / 180));
    bool gap = false;
    // NOLINTNEXTLINE(clang-analyzer-security.FloatLoopCounter): whole steps, exact in float
    for (float d = kCrossEvery; d <= kCrossMost; d += kCrossEvery) {
      const Vec3f at = o + dir * d;
      const HullTrace tr = player_trace(world, at, {at.x, at.y, at.z - kStepHeight - 2});
      if (tr.startsolid || tr.allsolid) break;  // a wall (the far side higher): not this way
      const bool floor = tr.fraction < 1;
      if (!floor) gap = true;
      if (gap && floor) {
        const float off = wrap(h - way);
        const float c = d / static_cast<float>(turn > kCrossTurnFloor ? 1.0 : turn) +
                        kCrossWay * (off < 0 ? -off : off);
        if (c < cost) cost = c, best = h;
        break;
      }
    }
  }
  return best;
}

// A flight strafed across, `off` degrees off the velocity (+ left): the view on the velocity,
// forward let go, the side key that turns the velocity toward it (the right one turns it
// clockwise), no key once within `kAcrossOn` (a key swapped each command under late hands swung
// the heading 30 degrees about the line): the heading brought onto the crossing and held.
// `dt`: the time to add to the side's hold (0 where the caller has).
void strafe_across(Pilot& p, float vh, float off, Want& w, float dt) {
  p.side_s += dt;
  w.yaw = unwrap(vh, p.yaw);
  w.forward = 0;
  w.side = off < -kAcrossOn ? 1.0f : off > kAcrossOn ? -1.0f : 0.0f;
  if (w.side != 0) {
    p.strafe_side = static_cast<int8_t>(w.side > 0 ? 1 : -1);
    p.side_s = 0;
    return;
  }
  // On the line: the view held on it and the side keys swapped every `kAcrossBeat_s`, the air's
  // gain each way.
  w.yaw = unwrap(vh + off, p.yaw);
  if (p.side_s >= kAcrossBeat_s) {
    p.strafe_side = static_cast<int8_t>(p.strafe_side >= 0 ? -1 : 1);
    p.side_s = 0;
  }
  w.side = static_cast<float>(p.strafe_side);
}

// `lipjump`: the player's box `kLipAhead` commands on at `v` (a keyboard's jump key goes down a
// command or two late) has no floor within a step under it (in a wall there is no lip: false). Off
// a low sill he is in the air for a moment: where he comes down from it has to be floor too (e4m6's
// slab, a sill 4 units high 16 short of its end: run off, the jump never pressed).
bool lip_ahead(const MoveWorld& world, Vec3f o, Vec3f v, int msec) {
  const float dt = kLipAhead * static_cast<float>(msec) * 0.001f;
  const Vec3f at{o.x + v.x * dt, o.y + v.y * dt, o.z};
  const HullTrace tr = player_trace(world, at, {at.x, at.y, at.z - kStepHeight - 2});
  if (tr.startsolid || tr.allsolid) return false;
  if (tr.fraction >= 1) return true;
  const float sill = at.z - tr.endpos.z;
  if (sill < 1 || sill > kSill) return false;
  const float fall = dt + std::sqrt(2.0f * sill / kFallPull);
  const Vec3f down{o.x + v.x * fall, o.y + v.y * fall, o.z};
  const HullTrace on = player_trace(world, down, {down.x, down.y, down.z - sill - kStepHeight - 2});
  return !on.startsolid && !on.allsolid && on.fraction >= 1;
}

float drop_pace(const Pilot& p, const PilotSense& s, int32_t a, int32_t b) {
  constexpr float kBeside = 96;  // harm this near the landing is missed into
  constexpr float kLeast = 70;   // units/s: over a lip at all
  constexpr float kOver = 40;    // this much over the pace is let run down first
  const NavGraph& g = *p.g;
  if (!s.onground || !deep_drop(g, a, b)) return 1;
  const Vec3f B = node(g, b).origin;
  // Down past the landing already (come down beside it, lower): no fall left to pace, and no root
  // of a height under zero (not a number in the forward key, it stayed in the hands: jail4's bot
  // stood where he had landed for the rest of the map).
  if (s.origin.z <= B.z) return 1;
  const float run = s.maxspeed > 0 ? s.maxspeed : 320;
  if (!nav_harm_near(g, B, kBeside)) return 1;
  const float fall_s = root_of(2 * (s.origin.z - B.z) / g.move.gravity);
  const float pace = std::clamp(across(s.origin, B) / fall_s, kLeast, run);
  // What of his run is not toward the landing counts whole.
  const float d = std::max(across(s.origin, B), 1.f);
  const Vec3f way{(B.x - s.origin.x) / d, (B.y - s.origin.y) / d, 0};
  const float along = s.velocity.x * way.x + s.velocity.y * way.y;
  const float off = std::fabs(s.velocity.x * way.y - s.velocity.y * way.x);
  return along > pace + kOver || off > kOver ? 0.f : pace / run;
}

float drop_ahead(const Pilot& p, const PilotSense& s, int32_t b, int32_t c) {
  constexpr float kDies_s = 0.25f;  // a run let go of is walked out in this long
  if (c < 0 || !s.onground) return 1;
  const Vec3f edge = node(*p.g, b).origin;
  if (across(s.origin, edge) > across({}, s.velocity) * kDies_s) return 1;
  PilotSense there = s;
  there.origin = edge;
  return drop_pace(p, there, b, c);
}

// `dropstep`: the route steps off a deep drop here (its link the one run or the next, its top this
// near): the lip ahead is the way down, not a pit to clear. Jumped, a narrow shaft was flown
// across (q2ctf1's ladder well, 112 units wide): landed on its far rim, the bot walked the
// tunnel's route from the top for the rest of the match.
bool deep_drop_here(const Pilot& p, const PilotSense& s) {
  const NavGraph& g = *p.g;
  for (size_t j = p.k; j < p.k + 2 && j + 1 < p.route.size(); j++)
    if (deep_drop(g, p.route[j], p.route[j + 1]) &&
        across(s.origin, node(g, p.route[j]).origin) <= kDropLipNear)
      return true;
  return false;
}

// Whether a jump from `S` to `T` flies over lava or slime: a harm node (nav.hpp `nav_harm_near`)
// under a quarter, the half or three quarters of its way, at the higher end's height, or lava on
// the bed far under one of them (mine4's chasm, whose lava no node lies in).
// Or a trigger that kills (ware1's tracks).
bool over_harm(const NavGraph& g, const MoveWorld* world, Vec3f S, Vec3f T) {
  const float z = S.z > T.z ? S.z : T.z;
  for (const float f : {0.25f, 0.5f, 0.75f}) {
    const Vec3f at{S.x + (T.x - S.x) * f, S.y + (T.y - S.y) * f, z};
    if (!g.harm.empty() && nav_harm_near(g, at, kHarmUnder)) return true;
    if (world == nullptr) continue;
    const HullTrace down = player_trace(*world, at, {at.x, at.y, at.z - kHarmDeep});
    const int c = water_contents(*world, down.endpos + Vec3f{0, 0, kPlayerMins.z + 2});
    if (c == kContentsLava || c == kContentsSlime || over_kill(g, *world, at)) return true;
  }
  return false;
}

bool one_floor(const NavGraph& g, const MoveWorld& world, Vec3f a, Vec3f b) {
  for (const float f : {0.f, 0.25f, 0.5f, 0.75f, 1.f}) {
    const Vec3f at{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, std::fmax(a.z, b.z) + 1};
    const HullTrace down = player_trace(world, at, {at.x, at.y, at.z - 2 * kStepHeight});
    const int c = water_contents(world, down.endpos + Vec3f{0, 0, kPlayerMins.z + 2});
    if (down.startsolid || down.fraction >= 1 || c == kContentsLava || c == kContentsSlime ||
        over_kill(g, world, at))
      return false;
  }
  return true;
}

// Whether the ground under the half of that way lies `under` or more down.
bool over_drop(const MoveWorld& world, Vec3f S, Vec3f T, float under) {
  const Vec3f mid{(S.x + T.x) * 0.5f, (S.y + T.y) * 0.5f, S.z > T.z ? S.z : T.z};
  const HullTrace down = player_trace(world, mid, {mid.x, mid.y, mid.z - under});
  return !down.startsolid && down.fraction >= 1;
}
bool over_deep(const MoveWorld& world, Vec3f S, Vec3f T) {
  return over_drop(world, S, T, kDeepUnder);
}

// The speed a run at `v` has after `dist` more of floor by a lip, forward held: the ground's
// friction (twice over beside a drop) and its acceleration, a hundredth of a second at a time.
float run_after(const MoveSettings& move, float maxspeed, float v, float dist) {
  constexpr float kTick_s = 0.01f;
  for (int i = 0; i < 100 && dist > 0; i++) {
    const float drop = (v > move.stopspeed ? v : move.stopspeed) * 2 * move.friction * kTick_s;
    v = std::fmax(v - drop, 0.f);
    v = std::fmin(v + move.accelerate * maxspeed * kTick_s, std::fmax(v, maxspeed));
    dist -= v * kTick_s;
  }
  return v;
}

// STEPPED BACK to a jump's run-up point `P`: the view kept down the jump (`down`), the keys toward
// the point under the view as it will be when they land (`runupkeys`; keys for a view not reached
// yet walk the player off the wrong way, off a walkway's edge while the view turns). `careful`:
// over a pit or lava, he comes to a stand there: near it the keys brake what he has on him, and are
// let go of where he slides to it (boss1's ferry: he swayed 20 units either side of the point for
// as long as he waited, and ran at the jump from the end of a sway).
void step_back(const Pilot& p, const PilotSense& s, Vec3f P, float down, int msec, bool careful,
               Want& w) {
  const float d = across(s.origin, P);
  w.yaw = unwrap(down, p.yaw);
  float go = d > 2 * p.set.look ? 1 : d / (2 * p.set.look);
  Vec3f to{(P.x - s.origin.x) / d, (P.y - s.origin.y) / d, 0};
  if (careful && d < kFootNear) {
    w.forward = w.side = 0;
    const Vec3f rest = s.origin + s.velocity * kCoast_s;
    if (across(rest, P) <= p.set.arrive) return;
    constexpr float kGain = 4;  // the velocity that closes on it in a quarter second, 1/s
    to = {(P.x - s.origin.x) * kGain - s.velocity.x, (P.y - s.origin.y) * kGain - s.velocity.y, 0};
    const float wish = normalize(to);
    go = wish > kStillKeys ? 1 : wish / kStillKeys;
  }
  const float keys_view = p.set.runup_keys ? view_when_keys_land(p, w.yaw, msec) : down;
  const ViewAxes ax = angle_vectors({0, keys_view, 0});
  w.forward = dot(to, ax.forward) * go;
  w.side = dot(to, ax.right) * go;
}

void await_platform(const Pilot& p, const PilotSense& s, Vec3f S, Vec3f T, float v, int msec,
                    Want& w) {
  if (!s.onground || s.waterlevel > 0) return;
  Vec3f dir{T.x - S.x, T.y - S.y, 0};
  normalize(dir);
  const float down = heading(dir.x, dir.y);
  const Vec3f P = v <= kHopRun ? S : S - dir * p.g->set.run_up;
  w.yaw = unwrap(down, p.yaw);
  // On the jump's line as well as near its start: off it, the run had to line up again as the
  // platform came.
  const float lat = (s.origin.x - S.x) * dir.y - (s.origin.y - S.y) * dir.x;
  const float off = lat < 0 ? -lat : lat;
  if (across(s.origin, P) > p.set.arrive || off > kOnLine * 0.75f)
    step_back(p, s, P, down, msec, true, w);
}

// `flip`: a rocket jump played as the flip (nav.hpp `RocketJumpSpec::back`): the view turned round
// into the jump from `rocket_flip_lead_s` before its start, strafing through the turn (the keys a
// hand presses nearest the way, `flip_keys`), and the shot only with the view behind.
namespace {

// Whether he stands against a wall the way `dir`: no step gives him speed that way, and the hop is
// up its face (space's slit under a ledge 130 up, a hop in its low gravity: he pressed against it
// for the rest of the map, waiting to be at a run).
bool against_wall(const PilotSense& s, Vec3f dir) {
  constexpr float kTouch = 1;       // units before him
  constexpr float kSquare = -0.7f;  // the wall square across his way
  if (s.world == nullptr || !s.onground) return false;
  const Vec3f from = s.origin + Vec3f{0, 0, kStepHeight};  // over what he steps up on
  const auto tr = player_trace(*s.world, from, from + dir * kTouch);
  return !tr.startsolid && tr.fraction < 1 && dot(tr.plane.normal, dir) < kSquare;
}

bool approach_jump_in(Pilot& p, const PilotSense& s, Vec3f S, Vec3f T, float v, Want& w,
                      Vec3f& target, const char*& because, bool flip, int msec, bool plain,
                      bool still) {
  Vec3f dir{T.x - S.x, T.y - S.y, 0};
  normalize(dir);
  const Vec3f rel{s.origin.x - S.x, s.origin.y - S.y, 0};
  const float along = dot(rel, dir);
  const float lat = rel.x * dir.y - rel.y * dir.x;
  const float lat_abs = lat < 0 ? -lat : lat;
  const float speed = across({}, s.velocity);
  const float along_v = dot(s.velocity, dir);
  const float cosv = speed > 1 ? along_v / speed : 0;
  const float run_up = p.g->set.run_up;
  if (p.harm_from != S || p.harm_to != T) {  // looked at once a jump
    p.harm_from = S;
    p.harm_to = T;
    p.harm_far = over_harm(*p.g, s.world, S, T);
    p.deep_jump = s.world != nullptr && over_deep(*s.world, S, T);
    // From a stand the proof's room brings him to four fifths of a run: in a campaign, over a drop,
    // he takes the floor there is behind it (e2m5's crate: 11 units short of the far ledge each
    // time, and the hall round again).
    p.long_run = 0;
    const bool over = s.world != nullptr && over_drop(*s.world, S, T, kLongUnder);
    // Or up onto a kerb with the drop behind it (e2m5's round its hall: flown over seven times).
    p.drop_jump = p.set.lip_walk > 0 && s.world != nullptr &&
                  (over || over_drop(*s.world, T, T + dir * (2 * kPastKerb), kLongUnder));
    if (plain && p.set.lip_walk > 0 && s.world != nullptr && (p.harm_far || over))
      for (int i = 1; run_up + kRunStep * static_cast<float>(i) <= kLongRun; i++) {
        const float r = run_up + kRunStep * static_cast<float>(i);
        if (!room_to_run_up(*s.world, S, T, r)) break;
        p.long_run = r - kRunSpare;
      }
  }
  p.harm_jump = p.harm_far;
  // A short run's jump off a floor with no room behind its start (`kShortRun`) is a hop.
  const bool short_run = plain && v > kHopRun && v <= kShortRun && s.world != nullptr &&
                         !room_to_run_up(*s.world, S, T, run_up);
  if (v <= kHopRun || short_run) {
    // A standing jump (proven with no run-up: up a stair's tread): to S, then facing T, forward
    // held to the full and the jump pressed, as the proof flew it. A hop over a narrow gap
    // (`v` over 0) presses the jump once forward has brought him to that speed.
    if (v > 0 && !still && (p.harm_jump || p.deep_jump) && air_carries(p.g->move) &&
        s.world != nullptr)
      S = step_from(*s.world, S, dir);
    target = S;
    p.mode = PilotMode::jump;
    const float d = across(s.origin, S);
    // A standing flip: turned round on the spot, then the back key with the jump.
    const float up = heading(dir.x, dir.y) + (flip ? 180 : 0);
    // Held to its foot (the run in carries him on past it): the keys ask for the velocity that
    // closes on it in a quarter second, so the way on is braked rather than circled.
    const auto close_on_foot = [&] {
      // The keys let go of where the ground stops him near enough to it anyway: pressed for the
      // last few units they come whole and late, and he shuffled round the foot of power1's leap
      // to its lift for ten seconds, never still, until he gave it up.
      const Vec3f rest{s.origin.x + s.velocity.x * kCoast_s, s.origin.y + s.velocity.y * kCoast_s,
                       S.z};
      if (across(rest, S) <= kStillAt) {
        w.forward = w.side = 0;
        return;
      }
      const float gain = 4;
      float wx = (S.x - s.origin.x) * gain - s.velocity.x;
      float wy = (S.y - s.origin.y) * gain - s.velocity.y;
      const float wl = across({}, {wx, wy, 0});
      const float k = wl > kStillKeys ? 1.0f : wl / kStillKeys;
      if (wl > 0) wx /= wl, wy /= wl;
      const double rs = static_cast<double>(heading(wx, wy) - p.yaw) * (core::kPi / 180);
      w.forward = static_cast<float>(core::libm::cos(rs)) * k;
      w.side = static_cast<float>(-core::libm::sin(rs)) * k;
    };
    // Straight up, there is no far side of its foot to be past: he stands on it (hangar2's flip up
    // a fan's shaft was got ready for 52 units beside it for eight minutes).
    const bool straight_up = across(S, T) < 1;
    // Well past it as from short of it (fact1's crusher shelf: pulled off its foot by a fight, he
    // flipped into the wall beside it for the rest of the map).
    if (d > p.set.arrive && (along < 0 || d > kPastFoot)) {
      // Already turning to the jump's view as he goes (the keys under it): walked to its foot
      // facing it, the turn round undid the walk and the walk the turn (xship's pod, a standing
      // flip up through its hatch tried for the whole map).
      const float k = d > 2 * p.set.look ? 1 : d / (2 * p.set.look);
      w.yaw = unwrap(up, p.yaw);
      because = "to the foot of a standing jump";
      // Beside a deep pit or lava, slowed as he comes to it (ware1's rail over the tracks, half a
      // stride wide: walked over its far edge).
      if ((p.harm_jump || p.deep_jump) && d < kFootNear) {
        close_on_foot();
        return false;
      }
      const double rs = static_cast<double>(yaw_at(s.origin, S) - p.yaw) * (core::kPi / 180);
      w.forward = static_cast<float>(core::libm::cos(rs)) * k;
      w.side = static_cast<float>(-core::libm::sin(rs)) * k;
      because = "to the foot of a standing jump";
      // Its foot on a step too high to walk up, and stopped at it: hopped up onto (cool1's pump:
      // the way on planned from the tread over him, he walked at its side for fifty seconds).
      const float over = S.z - s.origin.z;
      if (s.onground && !p.jump_pressed && speed < kStoppedAt && over > kStepHeight &&
          over < kHopOnto) {
        w.jump = true;
        because = "a hop onto the step a standing jump starts from";
      }
      return false;
    }
    w.yaw = unwrap(up, p.yaw);
    w.forward = flip || still ? 0.0f : 1.0f;
    // Up into an updraft: from a stand (a step's way on and the draft takes him by its side, where
    // e3m5's tube top held him under its lip).
    const float to_s = across(s.origin, S);
    if ((still || straight_up) && (speed > kStillJump || to_s > kStillAt)) {
      close_on_foot();
      because = still ? "stopping under an updraft" : "to the foot of a jump straight up";
      return false;
    }
    const float off = wrap(p.yaw - up);
    // The shot when the turn is done: the rest of it at about a hand's about-face.
    p.shot_yaw = up;
    p.shot_in_s = ((off < 0 ? -off : off) - kFacing) / kTurnRate;
    if (p.shot_in_s < 0) p.shot_in_s = 0;
    const bool facing = off < kFacing && off > -kFacing;
    if (p.jump_held) {
      w.forward = 0;
      because = kHeldTill;
      return false;
    }
    if (v > 0 && !facing) w.forward = 0;  // no step off a narrow ledge before the hop
    // Still carried across the line at a run (turned off another way to it): stopped first, or the
    // hop goes where he slides (boss1's plate hollow, a hop that went out over the lava beside it).
    if (s.onground && speed * speed - along_v * along_v > kAcross * kAcross) {
      close_on_foot();
      because = "stopping his slide before a standing jump";
      return false;
    }
    // Beside a pit or lava he turns on the spot, the run in stopped first (mine1's crusher shaft:
    // turning to a leap at its lip, he slid on in).
    const bool lip = s.world != nullptr && speed > kStillJump &&
                     lip_ahead(*s.world, s.origin, s.velocity, kBrakesAhead * msec);
    // The step into a hop, begun from a stand, is no run in: braked as one, he took it and stood
    // again for as long as he had a mind to jump (power1's leap to its lift).
    const float aside = speed * speed - along_v * along_v;
    // Over a pit or lava the air's keys come on late and bent, a hand's worth of their push lost:
    // he steps in that much quicker where the jump would come down short without it (ware1's hop
    // to the rail over its live track, which came down 20 units short of it).
    const bool pit = (p.harm_jump || p.deep_jump) && air_carries(p.g->move);
    const bool hurry = v > 0 && pit && s.world != nullptr && along <= kStillAt &&
                       along_v < v + kPushLost &&
                       !gap_lands(*s.world, p.g->move, s.origin, s.velocity - dir * kPushLost, T,
                                  msec, p.set.gap_past, p.set.gap_strafe);
    const float step_most = pit ? std::fmax(kStepRun * v, v + 2 * kPushLost) : kStepRun * v;
    // (Begun with a drift across the line still on him, the step is let go on where the jump lands
    // anyway: braked at the lip at full speed, he slid off it.)
    const bool drifts_over = pit && s.world != nullptr && aside >= kStillJump * kStillJump &&
                             gap_lands(*s.world, p.g->move, s.origin, s.velocity, T, msec,
                                       p.set.gap_past, p.set.gap_strafe);
    const bool stepping = v > 0 && facing && to_s <= p.set.arrive && along_v > 0 &&
                          along_v <= step_most && (aside < kStillJump * kStillJump || drifts_over);
    if ((p.harm_jump || p.deep_jump || lip) && s.onground && !stepping &&
        (!facing || speed > kStillJump) && (speed > kStillJump || to_s > kStillAt)) {
      close_on_foot();
      because = "turning to a standing jump beside a pit";
      return false;
    }
    // No step off a narrow ledge before the hop.
    if ((v > 0 || p.harm_jump || p.deep_jump) && !facing) w.forward = 0;
    // (Its foot so near the lip that he would be off it before his hand has the jump down: now.)
    const bool brink = pit && s.world != nullptr && along_v > kStillJump &&
                       lip_ahead(*s.world, s.origin, s.velocity, kPressAhead * msec);
    if (v > 0 && facing && (along_v < kJumpAlong * v || hurry) && !brink && !against_wall(s, dir)) {
      because = "a step into a hop";
      return false;
    }
    if (s.onground && !p.jump_pressed && facing && shot_view_ready(p)) {
      if (flip) flip_keys(heading(dir.x, dir.y), p.yaw, w.forward, w.side);
      w.jump = true;
      because = flip ? "a standing flip" : "a standing jump up";
      return true;
    }
    because = flip ? "turning round for a standing flip" : "turning to a standing jump";
    return false;
  }
  // The run-up point: as far back as the graph found room to run up (a flip's farther: room for
  // its turn at the speed).
  // (From on a button: its edge is where he leaves the ground, so the whole run is on it.)
  const bool proud = plain && p.harm_jump && over_floor(s) > kProudLeast;
  const float back_up = std::fmax(run_up, p.long_run) + (flip ? v * flip_lead_s(p) : 0) +
                        (proud ? kFlyFromProud - kFlyFrom : 0);
  const Vec3f P = S - dir * back_up;
  // (Held still off the ground is no flight: mine4's machine under his feet carried no weight of
  // his, and he waited half a minute to come down.)
  // Nor is a slide down a slope too steep to stand on (mine1's drill: from the hall's floor down
  // its bowl, no key pressed, until he lay beside the drill).
  const bool flying = (speed > 1 || s.velocity.z > 1 || s.velocity.z < -1) && !slides(s);
  if (p.set.lip_jump && !s.onground && flying && !p.airborne && s.waterlevel == 0) {
    // In the air from a jump of the walk's (a hop's, one at a lip): a person never lines up in
    // the air (the back key there threw away a lip jump's flight across a pit, 450 -> 40 u/s);
    // the flight kept, the view on it, no keys, until it is down.
    target = S;
    if (speed > 1) w.yaw = unwrap(heading(s.velocity.x, s.velocity.y), p.yaw);
    // Only a step down on the run (off a button let into the floor): run on, or the start is come
    // to slow, the keys let go of (boss1's last two buttons, each jumped from over its lava).
    if (plain && s.velocity.z <= 0 && cosv >= kJumpAim && over_floor(s) >= 0) {
      w.yaw = unwrap(heading(dir.x, dir.y), p.yaw);
      w.forward = 1;
      because = "a step down on a jump's run";
      return false;
    }
    w.forward = 0;
    w.side = 0;
    because = "in the air: lining up once down";
    if (p.lip_pressed_s >= 0 && speed > 1) {
      const float vh = heading(s.velocity.x, s.velocity.y);
      strafe_across(p, vh, wrap(p.lip_yaw - vh), w, static_cast<float>(msec) * 0.001f);
      because = "a lip's jump: strafing across the pit";
    }
    return false;
  }
  if (p.mode != PilotMode::run_up && p.mode != PilotMode::jump) {
    p.mode = PilotMode::jump;
    // Over lava, slime or a deep pit, a run is begun only where it can end in the jump: on the
    // line, and with the room or the speed for it. Begun a stride from the lip beside the line, he
    // found himself off it at the start, too fast to stop (mine4's chasm, at the first look at its
    // far side). Nor behind it on the line still turning to it, or carried across it: lab's switch
    // over the slime, pressed from beside the line, was left with the view 80 degrees off and the
    // run half sideways, and he came to the lip at half the jump's speed.
    const float view_off = wrap(p.yaw - heading(dir.x, dir.y));
    const bool settled = (speed <= kSlow || cosv >= kJumpAim) && std::fabs(view_off) < kFacing;
    const bool near = along > -(back_up + p.set.look);
    const bool ready =
        lat_abs <= kOnLine && ((along <= p.set.arrive - back_up && settled) ||
                               (along < 0 && along_v >= kJumpAlong * v && cosv >= kJumpAim));
    if (p.jump_held ||
        (plain && (p.harm_jump || p.deep_jump) && p.set.backstep && s.onground && near && !ready)) {
      p.mode = PilotMode::run_up;
      p.stats.run_ups++;
      p.best = 1e30f;
    }
  }
  // AT A LIP ON A JUMP'S RUN (`lipjump`): about to run off its floor at a run (past the start, or
  // turned to line up again with the momentum still on), a plain jump's run jumps there at T: a
  // person never runs off a lip without the jump (a beam's end was run off lining up again).
  // Not before the start on the jump's own line: the start is a stride from the lip, and a run just
  // up to speed was braked there again and again (the boss's room in boss1, off a pillar 64
  // across).
  // Unless the lip is nearer than the key takes to come down and the jump flies from
  // here: on ware1's block in the subway tracks the start is 12 units from the lip, and a key
  // pressed at the start came down over the edge. Over any pit: e2m5's corner ledge ends before the
  // start, and he ran off it at full speed with no jump five times in six, each time the whole
  // hall round again.
  const bool late = s.world != nullptr && s.onground &&
                    lip_ahead(*s.world, s.origin, s.velocity, kKeyLate * msec) &&
                    jump_flies(p, s, msec, T);
  const bool on_run = along < 0 && lat_abs <= kOnLine && cosv >= kJumpAim && !late;
  const int held_ms = p.lip_brake_ms;  // the brake's keys held at a lip up to now
  p.lip_brake_ms = 0;
  const auto brake = [&] {
    const double rs =
        static_cast<double>(heading(-s.velocity.x, -s.velocity.y) - p.yaw) * (core::kPi / 180);
    p.mode = PilotMode::run_up;
    p.best = 1e30f;
    p.lip_brake_ms = held_ms + msec;
    w.forward = static_cast<float>(core::libm::cos(rs));
    w.side = static_cast<float>(-core::libm::sin(rs));
    w.jump = false;
  };
  if (plain && !on_run && p.set.lip_jump && s.onground && !p.jump_pressed && p.deep_jump &&
      speed > kBraked && s.world != nullptr && last_stop(p, s, msec, T)) {
    brake();
    because = "a jump's run short of its speed at a deep lip: brake";
    return false;
  }
  if (plain && !on_run && p.set.lip_jump && s.onground && !p.jump_pressed &&
      (speed > kBraked || (p.set.lava_lip && p.harm_jump)) && s.world != nullptr &&
      shot_view_ready(p) &&
      lip_ahead(*s.world, s.origin, s.velocity,
                speed < kStopsAtLip || p.harm_jump ? kBrakesAhead * msec : msec)) {
    // Over lava or slime, a run that came in off the jump's line (a route planned again at the
    // lip, the run still carrying the last one's way) jumps only when its flight lands by T, and
    // otherwise brakes at the lip: dm4's jump to the ledge over its lava, taken by every bot right
    // after a new plan, heading 30 degrees off, fell short into the lava each time. Over any pit,
    // so does one slow enough to stop there (e4m6's slabs: jumped at 170 units/s, 80 short).
    // And over any pit, so does one running well off the jump's way (e4m2's two ledges: landed on
    // the first still running past it, jumped at once and flew by the second).
    // Too fast to stop on what floor is left, and running about the jump's way, he jumps all the
    // same, steering in the air: braking only slid him off (boss1's last button, over its lava).
    const float ty = yaw_at(s.origin, T);
    const float off_way = speed > 1 ? wrap(heading(s.velocity.x, s.velocity.y) - ty) : 0.0f;
    const bool turning = off_way > kLipTurn || off_way < -kLipTurn;
    // Slower than the jump's own speed with floor left to stop on, only a flight with room to spare
    // counts (`ledgestop`): the keys that were braking come up late, and mine4's pit took the leap
    // begun at 100 units/s that a model with no such hands lands.
    const bool stops = stops_here(p, s, msec, held_ms);
    const bool unsure = p.set.ledge_stop && p.deep_jump && stops && along_v < kJumpAlong * v &&
                        !slow_jump_flies(p, s, msec, T);
    if ((p.harm_jump || speed < kStopsAtLip || turning) &&
        (unsure || (!jump_flies(p, s, msec, T) && !jump_crosses(p, s, msec, T) &&
                    (off_way > kLipLeap || off_way < -kLipLeap || stops)))) {
      p.mode = PilotMode::run_up;
      p.best = 1e30f;
      // Braked to a stand, he walks back to the run-up's start below (e2m5's stair over the slime:
      // stopped on a step's edge, he stood there to the end of the run).
      if (speed > kBraked) {
        brake();
        because = "a jump's run at a lip over lava, off its line: brake";
        return false;
      }
    } else {
      p.mode = PilotMode::jump;
      w.jump = true;
      w.forward = 1;
      w.side = 0;
      w.yaw = unwrap(yaw_at(s.origin, T), p.yaw);
      p.stats.lip_jumps++;
      because = "a jump's run at a lip: jump";
      return true;
    }
  }
  // FLOWN FROM HERE (`jumpfly`, a plain jump): near the start and not on its line at its speed, a
  // jump whose flight from here lands by T is taken as it is.
  bool flown = false;
  if (p.mode == PilotMode::jump && plain && p.set.jump_fly && s.onground && !p.jump_pressed &&
      along >= (over_floor(s) > kProudLeast ? -kFlyFromProud : -kFlyFrom) && along <= kPastStart &&
      shot_view_ready(p)) {
    const bool strict = along >= -2 && lat_abs <= kOnLine && along_v >= kJumpAlong * v &&
                        along_v <= kJumpOver * v + 16 && cosv >= kJumpAim;
    // Over lava or slime, only on the proof's own line and speed: a flight guessed from off it (a
    // knock, a fight's keys, a route planned again at the lip) that lands short ends in the pit
    // (mintro's ledge over its lava; dm4's ledge over its lava, where the guess flew into the
    // ledge's side and fell in every time, under the capped air's keys as under the open one's).
    // On its line at its speed but a stride short of its start it is the proof's own flight
    // (boss1's button by the lava: a small step down before the start had him in the air as he
    // passed it).
    const bool own = lat_abs <= kOnLine && along_v >= kJumpAlong * v &&
                     along_v <= kJumpOver * v + 16 && cosv >= kJumpAim;
    flown = !strict && (!p.harm_jump || own) && jump_flies(p, s, msec, T) &&
            (!p.set.ledge_stop || along_v >= kJumpAlong * v || slow_jump_flies(p, s, msec, T));
  }
  if (p.mode == PilotMode::jump && !flown) {
    // Off the line at the start (the run steers back onto it before), or past it without the
    // speed: run up again.
    const bool off_line = along > -2 && (lat_abs > kOnLine || (speed > kSlow && cosv < kJumpAim));
    const bool overran = along > kPastStart || (along > 2 && (along_v < kJumpAlong * v));
    if (off_line || overran) {
      p.mode = PilotMode::run_up;
      p.stats.run_ups++;
      p.best = 1e30f;
    }
  }
  // Of a longer run-up (`long_run`), whether the floor left before the start brings him to the
  // speed all of it would: begun two strides short of it he came to e2m5's ledge at 285 of the 305
  // units/s its far side takes, three times in four, each miss most of a minute's way round.
  const bool fast_by_start =
      p.long_run <= run_up ||
      run_after(p.g->move, s.maxspeed, along_v, -along) >=
          kRunShare * run_after(p.g->move, s.maxspeed, 0, back_up - p.set.arrive);
  // THE RUN ON (`backstep`): moving down the jump's line behind its start, it runs on from here.
  if (p.mode == PilotMode::run_up && !p.jump_held && p.set.backstep && !flip && s.onground &&
      along < -kRunOnFrom && along > -(back_up + p.set.look) && lat_abs <= kOnLine &&
      speed > kSlow && cosv >= kJumpAim && along_v <= kJumpOver * v + 16 && fast_by_start) {
    p.mode = PilotMode::jump;
    p.best = 1e30f;
  }
  if (p.mode == PilotMode::run_up && plain && p.set.step_hop && s.onground && !p.jump_pressed &&
      shot_view_ready(p) && !p.harm_jump && step_hops(p, s, msec, T)) {
    p.mode = PilotMode::jump;
    w.jump = true;
    w.forward = 1;
    w.side = 0;
    w.yaw = unwrap(yaw_at(s.origin, T), p.yaw);
    p.stats.jumps_flown++;
    because = "a step up beside him: hop onto it";
    return true;
  }
  if (p.mode == PilotMode::run_up) {
    target = P;
    const float d = across(s.origin, P);
    // Stood short of the run-up's start, a lip beside him keeping him from it (boss1's button over
    // its lava, pushed at for a minute): of a longer run-up the proof's own is enough, and of that
    // one the floor he stands on, when he is near enough the jump's line to come onto it.
    const bool harm = p.set.lip_walk > 0 && plain && (p.harm_jump || p.deep_jump);
    const bool held_off = harm && d > p.set.arrive && speed < kSlow;
    p.long_held_ms = held_off ? p.long_held_ms + msec : 0;
    if (p.long_held_ms > kLongHeld_ms) {
      p.long_held_ms = 0;
      if (p.long_run > run_up) {
        p.long_run = 0;
      } else if (along < -run_up * kHeldRun && lat_abs < 2 * kOnLine && !p.jump_held) {
        p.mode = PilotMode::jump;
        p.best = 1e30f;
        because = "held short of the run-up: from where he stands";
        return false;
      }
    }
    p.shot_in_s = 1e9f;                        // lining up: no shot soon
    const float down = heading(dir.x, dir.y);  // the view down the jump
    const bool careful = p.harm_jump || p.deep_jump;
    if (harm && d < kLongRun && std::fabs(wrap(p.yaw - down)) > 2 * kFacing) {
      // Beside a pit he turns first, then steps back: a key held while the view swings round is a
      // run another way (the same button: 170 units/s along it, and off its end).
      w.yaw = unwrap(down, p.yaw);
      w.forward = 0;
      w.side = 0;
    } else if (p.set.backstep && !flip && d > p.set.arrive) {
      step_back(p, s, P, down, msec, careful, w);
    } else if (d > p.set.look * 0.25f) {
      // Slowing into the run-up point, so the run at the start is a run, not a turn.
      w.yaw = unwrap(yaw_at(s.origin, P), p.yaw);
      w.forward = d > 2 * p.set.look ? 1 : d / (2 * p.set.look);
      // Turning before running: the share of the way the view already faces (a run at a point
      // behind sweeps a wide circle round it under late hands).
      w.forward *= facing(w.yaw, p.yaw);
    } else {
      // At the point: stand, turned down the jump (late hands circle a point aimed at).
      w.yaw = unwrap(down, p.yaw);
      w.forward = 0;
    }
    because = "lining up behind the jump";
    const float off = wrap(p.yaw - down);
    if (d <= 2 * p.set.arrive && fast_by_start && speed < (careful ? kStillJump : kSlow) &&
        off < kFacing && off > -kFacing) {
      if (p.jump_held) {
        because = kHeldTill;
        return false;
      }
      p.mode = PilotMode::jump;
      p.best = 1e30f;
    }
    return false;
  }
  // On the line: run through S at the jump's speed, the view along the way.
  target = S;
  const Vec3f aim = along < -(back_up + p.set.arrive) ? P : S + dir * p.set.look;
  w.yaw = unwrap(yaw_at(s.origin, aim), p.yaw);
  // Down to the jump's speed before the run-up: friction takes about a quarter second.
  w.forward = along > -(run_up + p.set.corner + speed * kSlowing_s) ? v / s.maxspeed : 1;
  bool behind = true;
  if (flip && along > -(v * flip_lead_s(p) + 2)) {
    // The flip: turning round into the jump, strafing through the turn.
    const float way = w.yaw, share = w.forward;
    const float back = heading(dir.x, dir.y) + 180;
    w.yaw = unwrap(back, p.yaw);
    flip_keys(way, view_when_keys_land(p, w.yaw, msec), w.forward, w.side);
    w.forward *= share;
    w.side *= share;
    const float off = wrap(p.yaw - back);
    behind = off < kFlipFacing && off > -kFlipFacing;
  } else if (flip) {
    behind = false;
  }
  // Onto a narrow top over a pit no faster than he can come down on it: the keys tap him up to a
  // full run whatever the jump asks (ware1's wall between the tracks, flown over by a unit).
  if (plain && s.onground && !p.jump_pressed && !late && along > -run_up &&
      (speed > platform_pace(p, s) ||
       ((p.harm_jump || p.deep_jump) && speed > narrow_pace(p.g->move, s, T)))) {
    w.forward = 0;
    because = "too fast for a narrow landing";
    return false;
  }
  // The shot at S: the run there at the speed along the way (at least the jump's own).
  p.shot_yaw = heading(dir.x, dir.y) + (flip ? 180 : 0);
  p.shot_in_s = along >= 0 ? 0 : -along / (along_v > v ? along_v : v);
  const bool fast = along_v >= kJumpAlong * v && along_v <= kJumpOver * v + 16 && cosv >= kJumpAim;
  // (Of a longer run-up over a drop, a little before it where the floor ends as the key comes down:
  // e2m5's ends three units past the start, and a press at the start came down over its edge.)
  const bool at_edge = p.long_run > run_up && s.world != nullptr &&
                       lip_ahead(*s.world, s.origin, s.velocity, msec / 2);
  if ((along >= -2 || at_edge) && lat_abs <= kOnLine && fast && behind && s.onground &&
      !p.jump_pressed && shot_view_ready(p)) {
    w.jump = true;
    because = "at the start at the jump's speed: jump";
    return true;
  }
  if (flown) {
    w.jump = true;
    w.yaw = unwrap(yaw_at(s.origin, T), p.yaw);
    because = "near the start, a jump from here lands: jump";
    p.stats.jumps_flown++;
    return true;
  }
  p.off_jump = s.onground && speed > kSlow && cosv < kOffJump;
  because = flip && behind ? "running at the flip, the view behind"
            : flip         ? "running at the flip, turning round"
                           : "running at the jump";
  return false;
}

// Whether the floor he stands on is on its way toward the landing of a jump along `dir`.
bool brought_on(const Pilot& p, const PilotSense& s, Vec3f dir) {
  constexpr float kBrings = 20;      // its speed along the jump, u/s
  constexpr double kStill_s = 0.15;  // not moved for this long it stands
  return std::ranges::any_of(p.movers_seen, [&](const Pilot::MoverSeen& m) {
    return m.ent >= 0 && p.clock_s - m.at_s < kStill_s && dot(m.vel, dir) > kBrings &&
           aboard(p, s, m.ent);
  });
}

// The foot of a standing jump off a platform, moved on from its middle to near its rim: as much
// less to fly over.
Vec3f foot_at_rim(const MoveWorld& world, Vec3f S, Vec3f dir) {
  constexpr float kMost = 48, kLook = 4;
  constexpr float kKept = 8;  // of the floor under him, short of where he would be off it
  const auto floored = [&](Vec3f at) {
    const HullTrace tr = player_trace(world, at, {at.x, at.y, at.z - kStepHeight - 2});
    return !tr.startsolid && tr.fraction < 1;
  };
  float on = 0;
  while (on < kMost && floored(S + dir * (on + kLook)) &&
         player_trace(world, S, S + dir * (on + kLook)).fraction >= 1)
    on += kLook;
  return S + dir * std::max(0.f, on - kKept);
}

}  // namespace

bool approach_jump(Pilot& p, const PilotSense& s, Vec3f S, Vec3f T, float v, Want& w, Vec3f& target,
                   const char*& because, bool flip, int msec, bool plain, bool still) {
  // Off a moving platform or onto one: the world he looks for a lip and flies the jump in holds it
  // where it stands now. Without it all of a raft read as the lip (e4m4: jumped into the sea while
  // still lining up), no flight onto a ferry landed, and off one he ran with no jump (boss1). The
  // lift he stands on as well (e4m8's shaft: its top read as the lip, he jumped from its middle at
  // a walk, fell to the bottom and rode up again, for the whole map).
  int32_t on[4] = {-1, -1, -1, -1};
  int32_t foot_on = -1;  // and the one the jump leaves from
  int n = 0;
  for (size_t j = p.k > 0 ? p.k - 1 : 0; j <= p.k + 2 && j < p.route.size(); j++) {
    const NavNode& at = p.g->nodes[static_cast<size_t>(p.route[j])];
    if (at.mover >= 0 && at.origin == S) foot_on = at.mover;
    if (at.mover >= 0 && std::ranges::find(on, at.mover) == std::end(on)) on[n++] = at.mover;
  }
  PilotSense seen = s;
  MoveWorld with;
  if (s.world != nullptr && n > 0) {
    with = *s.world;
    for (int k = 0; k < n && with.count < kMaxSolids; k++) {
      const NavMover *rest = mover_of(p.g->movers, on[k]), *now = mover_of(s.movers, on[k]);
      if (rest != nullptr && now != nullptr && (moving_platform(*rest) || aboard(p, s, on[k])))
        with.solids[with.count++] = mover_solid(*rest, platform_at(*rest, *now));
    }
    seen.world = &with;
  }
  // A standing jump off a moving platform: from its rim, and not while it is still on its way
  // toward the landing (hangar2's over the cellar: jumped from its middle as it came in, he fell
  // that much short of the button's ledge, into a cellar with no way out but that button's).
  const NavMover* under = foot_on >= 0 ? mover_of(p.g->movers, foot_on) : nullptr;
  const bool off_platform = v <= kHopRun && !still && !flip && seen.world != nullptr &&
                            across(S, T) > 1 && under != nullptr && moving_platform(*under) &&
                            !elevator(*under) && aboard(p, s, foot_on);
  Vec3f dir{T.x - S.x, T.y - S.y, 0};
  normalize(dir);
  if (off_platform) S = foot_at_rim(*seen.world, S, dir);
  const bool jumps =
      approach_jump_in(p, seen, S, T, v, w, target, because, flip, msec, plain, still);
  if (!jumps || !off_platform || !brought_on(p, s, dir)) return jumps;
  w.jump = false;
  w.forward = w.side = 0;
  because = "carried on toward the landing of a jump";
  return false;
}

}  // namespace ge::shooterbots::pilot_parts

namespace ge::shooterbots {

using namespace pilot_parts;

void pilot_give_up_step(Pilot& p) {
  if (p.k + 1 >= p.route.size()) return;
  size_t k = p.k;
  const auto kind = [&](size_t i) {
    const NavLink* l = i + 1 < p.route.size() ? link_of(*p.g, p.route[i], p.route[i + 1]) : nullptr;
    return l != nullptr ? l->kind : NavKind::walk;
  };
  if (kind(k) == NavKind::walk && kind(k + 1) != NavKind::walk) k++;
  const NavLink* l = link_of(*p.g, p.route[k], p.route[k + 1]);
  if (l == nullptr) return;
  const NavExtraLink e{p.route[k], p.route[k + 1], l->kind, l->time_s};
  missed_jump(p, e);
  missed_jump(p, e);
  p.route.clear();
  p.k = 0;
  p.mode = PilotMode::idle;
}

void pilot_forgive(Pilot& p, int32_t from, int32_t goal) {
  std::vector<NavExtraLink> last;
  if (!p.failed.empty()) {
    const Vec3f a = node(*p.g, p.failed.back().from).origin;
    const Vec3f b = node(*p.g, p.failed.back().to).origin;
    for (const NavExtraLink& e : p.failed)
      if (across(node(*p.g, e.from).origin, a) <= 2 * kGiveUpFromKin &&
          across(node(*p.g, e.to).origin, b) <= 2 * kJumpKin)
        last.push_back(e);
  }
  p.short_jumps.clear();
  for (int32_t& d : p.barred) d = -1;
  p.failed = last;
  p.cut = last;
  if (last.empty() || (from >= 0 && !pilot_way(p, from, goal).nodes.empty())) return;
  p.failed.clear();
  p.cut.clear();
}

}  // namespace ge::shooterbots
