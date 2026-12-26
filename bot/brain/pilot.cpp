// ge:summary The pilot's step: the link's mode, waits, rides, swims, strafes, hops, the air
// ge:keywords pilot pilot_step pilot_go run-up strafe-jump wait ride stuck replan
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#include "bot/brain/pilot.hpp"

#include <algorithm>
#include <utility>

#include "bot/brain/escape.hpp"
#include "bot/brain/look_ahead.hpp"
#include "bot/brain/nav_script.hpp"
#include "bot/brain/pilot_gaps.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "bot/brain/pilot_recipes.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "bot/brain/swim.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/server.hpp"
#include "shooter/usercmd.hpp"
#include "shooterbots/nav_gaps.hpp"

namespace ge::shooterbots {

namespace {

// (`liftbrake`) The run's stop on the ground: ~v/4 under friction, the hands' lag on top, s; plus
// units.
constexpr float kLiftStop_s = 0.35f, kLiftStopPad = 16, kRimStopPad = 56;
constexpr float kStirs = 0.25f;  // the least share of a run that starts a body from a stand
constexpr float kOntoLine = 96, kSlowest = 0.1f;  // a step back onto the line: slowed inside this

using namespace pilot_parts;

constexpr float kFellIn = 48;  // in the water this far under his link's start: fell in

// Out of a pit (escape.hpp): the takeoff reached within this across, units; the rise to the
// surface from under it reckoned this long for the hand's stroke down, s; given up after this
// long no nearer the takeoff or never fired, s.
constexpr float kEscapeAt = 16;
constexpr float kEscapeDepth = 4;  // the swim to the takeoff rises to this under its height
constexpr float kEscapeRise_s = 0.3f;
constexpr float kEscapeGiveUp_s = 3;
constexpr float kEscapeAfloat_s =
    2;  // shot off this long ago and still afloat: it threw him nowhere
constexpr float kEscapeFlown_s = 4;  // no blast keeps him up this long: he floats (hangar1), s
constexpr float kSwimOver = 16;      // (`swimdown`) this near over a node under him: straight down
constexpr float kSwimRise = 16;      // the next node this much higher: jump held to rise, units
// A script's keys are pressed in full only with the view within ~14 degrees of the way (the cos).
constexpr double kScriptFacing = 0.97;
// A ladder is climbed looking this far up (the move climbs at 15 or more), degrees.
constexpr float kLadderPitch = 45;
constexpr float kLadderHangs_s = 0.3f;  // hung on it level with its floor this long: it goes on up
// A climber this far across the ladder from its foot node steps back in front of it, units.
constexpr float kScriptFell = 40;  // standing this far under a script's lowest step: fallen off
constexpr float kOffFloor = 12;    // a pool's floor swum over this far above its standing height
constexpr double kLipLiftOff_s = 0.05;  // a lip's jump is off the ground within this      //
                                        // `lipjump`: a lip's landing looked for this many links on
constexpr float kRunUpFallen = 40;  // `underway`: a run-up this far under its jump's start fell off
constexpr float kStrafeHold = 2;    // the strafe's side holds until the target is this far off, deg
// The last jump of a hop's stretch (`headroom`): one whose flight lands before the stretch ends
// (a climb, a mover, a lip, a jump of the route's), not on it: a flight's reach at the speed held.
constexpr float kLastJump_s = 0.55f;
constexpr float kHeadroom_s = 0.8f;  // a hop's jump's flight checked this far, or to its landing
constexpr float kSimpleSide = 3;     // the simple hop takes the side the route is this far off, deg
constexpr float kStrafeSpeed = 0.8f;  // a strafe starts moving at least this share of maxspeed
// `hop_chain`: a landing within this of a hop's air (s) chains into a hop at this speed or more.
constexpr double kChainLand_s = 0.05;
constexpr float kChainSpeed = 250;
// A gap trick (nav_gaps.hpp): a jump lands across when within this of its landing node; a gap
// flight come down within this of it landed.
constexpr float kGapLanded = 96;
constexpr double kLeapLiftOff_s = 0.15;  // a jump's lift-off waited for this long (`liftoff`)
constexpr double kGapLiftOff_s = 0.3;    // a gap's jump not off the ground this long after: none
constexpr float kMashStartSpeed = 370;   // (`mashstart`) a mashing walk hops from this fast, u/s
constexpr double kMashStart_s = 0.4;     // or once it has mashed this long
constexpr float kAimGround = 360;        // (`aimground`) an aimed hop jumps from this fast, u/s
// The hop's aim judged for `hop_tight` this far on in flight, s.
constexpr float kTightLook_s[] = {0.4f, 0.7f, 1.0f};
constexpr float kStraightWay =
    10;  // (`straightfly`) a way bending less than this ahead is straight, deg
constexpr float kStraightErr = 8;  // and the aim this near the run, deg
constexpr float kStraightTop =
    480;                        // and the run under this (faster, the weave is the air's gain), u/s
constexpr float kTryKin = 72;   // (`giveup`) a jump's run-ups counted together, ends this near
constexpr int kRunUpTries = 4;  // a jump lined up for this many times and never made is given up
constexpr float kClear = 4;     // a player waits this far clear of a mover's box, units
constexpr double kTouch_s = 1;  // a door at its rest waited at this long is walked into, s
constexpr float kCrushSlow =
    60;  // running out from under a mover slower than this is held, units/s
constexpr double kCrushHeld_s = 0.2;   // and held this long: out of its next side, s
constexpr double kUnderAgain_s = 1;    // on a car's lower deck, a plan off it holds this long, s
constexpr double kUnderStuck_s = 0.5;  // planned again under a raised lift this long: he stands, s
// In the air (`air`): the aim kAirPast past the target toward the node after it within kAirCorner
// of it, units; slower
// than kAirSlow across, or the aim more than kAirGiveUp off the velocity, forward at it (the
// proof's way); within kAirHold of it, no key; the side key full from kAirFull off, degrees.
constexpr float kAirCorner = 64, kAirPast = 24, kAirSlow = 100;
constexpr float kAirGiveUp = 100, kAirHold = 2, kAirFull = 12;
constexpr float kGrenadeStill = 30;  // a grenade jump fires only this slow, units/s
// A combo (nav.hpp `NavLink::combo`): the view this far down for the rocket on the jump, turned
// down this long before it.
constexpr float kComboPitch = 89;
constexpr float kComboLook_s = 0.5f;
constexpr float kGrenadeAim = 4;     // and with the view this near the target's way, deg
constexpr float kGrenadeNear = 32;   // and within this of its start, units
constexpr float kGrenadeSlow = 160;  // slowing into the start from this far, units
constexpr float kGrenadeStep = 4;    // the step to its stand: this times the way off, units/s

bool is_barred(const Pilot& p, int32_t m) {
  for (const int32_t b : p.barred)
    if (b == m) return true;
  return false;
}

// `liplook`: the walk's look grows with the run within this of a harm node lower down, units.
constexpr float kLipNear = 192;
// A campaign's walk mashes no keys with a pit this near: off a ramp's top the swing to the side
// carries on in the air (mine4's first ramp, down beside the lava: he landed 60 units off his line
// and slid in on half the runs).
constexpr float kMashClear = 384;

}  // namespace

const char* pilot_mode_name(PilotMode m) {
  switch (m) {
    case PilotMode::idle:
      return "idle";
    case PilotMode::walk:
      return "walk";
    case PilotMode::run_up:
      return "run_up";
    case PilotMode::jump:
      return "jump";
    case PilotMode::air:
      return "air";
    case PilotMode::wait:
      return "wait";
    case PilotMode::ride:
      return "ride";
    case PilotMode::strafe:
      return "strafe";
    case PilotMode::arrived:
      return "arrived";
    case PilotMode::hop:
      return "hop";
    case PilotMode::swim:
      return "swim";
    case PilotMode::grenade:
      return "grenade";
  }
  return "?";
}

std::vector<ai::AxisHands> pilot_hands(PilotHands profile) {
  std::vector<ai::AxisHands> h(4);
  for (ai::AxisHands& a : h) a.pass = true;
  h[0].lo = -1e9;
  h[0].hi = 1e9;
  if (profile == PilotHands::human) {
    // The view: a mouse's turn, a reaction late, settling with a little overshoot.
    h[0] = {false, 0.15, 0.8, 0.4, 0.08, 1, 900, -1e9, 1e9, 0};
    // A stick's thumb: late, settling over a tenth of a second, across its travel in a quarter.
    h[1] = {false, 0.18, 0, 0.5, 0.1, 1, 8, -1, 1, 0};
    h[2] = {false, 0.18, 0, 0.5, 0.1, 1, 8, -1, 1, 0};
  } else if (profile == PilotHands::practised) {
    // A movement drilled to habit: no reaction to wait for (the hand runs ahead of the eye, as a
    // recorded pro's view stays on his velocity while it turns 200 degrees a second), a little
    // wander, the view's turn and the keys' travel still a hand's.
    h[0] = {false, 0, 0.3, 0.4, 0, 1, 1800, -1e9, 1e9, 0};
    h[1] = {false, 0, 0, 0.5, 0, 1, 30, -1, 1, 0};
    h[2] = {false, 0, 0, 0.5, 0, 1, 30, -1, 1, 0};
  } else if (profile == PilotHands::steady) {
    // A movement known but not drilled: a little late (steered from that far ahead), a
    // wandering view, no spring (a spring this quick rings at the command rate).
    h[0] = {false, 0.03, 1.5, 0.6, 0, 1, 2400, -1e9, 1e9, 0};
    h[1] = {false, 0.03, 0, 0.5, 0, 1, 20, -1, 1, 0};
    h[2] = {false, 0.03, 0, 0.5, 0, 1, 20, -1, 1, 0};
  }
  return h;
}

float pilot_lead_s(PilotHands profile) {
  return profile == PilotHands::human ? 0.15f : profile == PilotHands::steady ? 0.03f : 0.0f;
}

void pilot_init(Pilot& p, const NavGraph& g, const PilotSettings& set,
                std::span<const ai::AxisHands> hands, double hz, uint32_t seed) {
  Pilot fresh;
  p = std::move(fresh);
  p.g = &g;
  p.set = set;
  p.hands = ai::Hands(hands, hz, seed);
  p.lane_rng = core::make_rng(seed * 2246822519u + 3266489917u);
  p.search.reset(g.nodes.size());
}

void pilot_face(Pilot& p, float yaw) {
  p.yaw = yaw;
  const double at[4] = {yaw, 0, 0, 0};
  p.hands.reset(std::span<const double>(at, p.hands.axes() < 4 ? p.hands.axes() : 4));
}

// TOO TIGHT FOR THE MOVE (recorded only; it decides nothing): the hop's aim along the route at
// `kTightLook_s` of flight (`hop_aim`, the line it steers by), each against the tightest circle the
// air turns the run on at this speed (the most it turns a command, `hop_turn_rate`: a radius of
// about v * v * dt / 30, 88 units at 450, 156 at 600). `hop_tight` is the worst point's radius
// allowed over the radius it needs (past 1: the way turns tighter than the flight can follow, so
// it runs on wide of it), recorded as the `turn` decision and a trace's `tight` column.
static void hop_turn_need(Pilot& p, const PilotSense& s, float vh, float speed, float dt,
                          ai::Why* why) {
  p.hop_tight = 0;
  if (speed < kSlow || dt <= 0 || p.strafe_end_node < 0) return;
  const float most = hop_turn_rate(speed, dt);  // degrees a second
  if (most <= 0) return;
  const float r_min = speed / (most * kDegToRad);
  for (const float look_s : kTightLook_s) {
    const float look = speed * look_s;
    const Vec3f at = hop_aim(p, s.origin, look, hop_end_node(p));
    const float d = across(s.origin, at);
    if (d < 1) continue;
    float off = wrap(yaw_at(s.origin, at) - vh);
    if (off < 0) off = -off;
    // A point `off` degrees and `d` units away lies on a circle from the run of radius
    // d / (2 sin off); past a quarter turn no circle of the run reaches it short of a loop.
    const float sine = off >= 90 ? 1.f : static_cast<float>(core::libm::sin(off * kDegToRad));
    if (sine <= 0) continue;
    const float ratio = r_min * 2 * sine / d;
    if (ratio > p.hop_tight) p.hop_tight = ratio;
  }
  if (why) {
    why->decide("turn");
    why->fact("speed", speed);
    why->fact("min_radius", r_min);
    why->fact("tight", p.hop_tight);
    why->choose(p.hop_tight > 1 ? "too-tight" : "ok",
                p.hop_tight > 1 ? "the way ahead turns tighter than the air turns at this speed"
                                : "the way ahead within the air's turn");
  }
}

// Whether a flight at `s` comes down to `B`'s height short of it across: the time to fall there
// under the move's gravity (the higher root), times the speed across.
static bool air_short(const MoveSettings& move, const PilotSense& s, Vec3f B) {
  const float g = move.gravity > 0 ? move.gravity : 800;
  const float dz = s.origin.z - B.z, vz = s.velocity.z;
  const float disc = vz * vz + 2 * g * dz;
  if (disc < 0) return true;  // never comes down to it: short
  const float t = (vz + root_of(disc)) / g;
  return across({}, s.velocity) * t < across(s.origin, B);
}

AirStrafe air_strafe(float vh, float err, float speed, float wish_cap) {
  AirStrafe st;
  st.side = err > 0 ? -1.f : 1.f;  // the right side turns the velocity clockwise
  const float err_abs = err < 0 ? -err : err;
  const float share = err_abs < kAirFull ? err_abs / kAirFull : 1.f;
  float across = 90 * share;  // the wish's angle off the velocity, degrees
  if (wish_cap > 0 && speed > 0) {
    double c = static_cast<double>(wish_cap * (1 - share) / speed);
    c = c < 0 ? 0 : c > 1 ? 1 : c;
    across = static_cast<float>(core::libm::acos(c) * (180 / core::kPi));
  }
  // The side key's wish lies 90 off the view: the view `90 - across` behind it toward the turn.
  st.yaw = wrap(vh + st.side * (90 - across));
  return st;
}

MoveCmd pilot_step(Pilot& p, const PilotSense& s, int msec, ai::Why* why) {
  const float dt = static_cast<float>(msec) * 0.001f;
  const float t = static_cast<float>(p.stats.time_s);
  p.stats.time_s += static_cast<double>(dt);
  p.clock_s += static_cast<double>(dt);
  p.circling_now = false;
  p.climbing = false;
  // A hop's landing this command (`hop_chain`): the hop was in the air on the last one.
  const bool chain =
      p.set.hop_chain && s.onground && p.hop_air_s >= 0 && p.clock_s - p.hop_air_s <= kChainLand_s;
  // (Carried through the whole flight: a hop's stretch that ended in the air still lands one.)
  if (!s.onground &&
      (p.mode == PilotMode::hop || (p.hop_air_s >= 0 && p.clock_s - p.hop_air_s <= kChainLand_s)))
    p.hop_air_s = p.clock_s;
  see_movers(p, s);
  if (!leaping_mode(p.mode)) p.harm_jump = false;
  p.ledge = false;
  p.crushing = over_him(p, s, kCrushNear) != nullptr;
  if (!p.crushing) {
    p.crush_try = 0;
    p.crush_slow_s = 0;
  }
  const NavGraph& g = *p.g;
  Want w;
  w.yaw = p.yaw;
  const char* because = "no route";
  p.shot_pitch = 0;
  p.shot_in_s = 0;
  p.brink_free = p.off_jump = p.no_jump = false;
  p.walk_air = p.lift_braked = false;
  p.curve_keys_last = p.curve_keys;
  p.curve_keys = kNoCurveKeys;
  if (p.gap_flight && !s.onground) p.gap_aloft = true;
  if (p.lip_pressed_s >= 0 && s.onground && p.clock_s - p.lip_pressed_s > kLipLiftOff_s)
    p.lip_pressed_s = -1;  // a lip's jump come down (or never off)
  if (p.gap_flight && s.onground && !p.gap_aloft && p.clock_s - p.gap_pressed_s > kGapLiftOff_s) {
    p.gap_flight = false;  // the jump never left the ground (a key held off): no flight to judge
  } else if (p.gap_flight && s.onground && p.gap_aloft) {
    // A gap trick's jump come down (whatever the mode now: the hop's stretch may end in its
    // flight): by its landing, or short (a miss: twice, never again).
    p.gap_flight = false;
    const Vec3f T = node(g, p.gap_link.to).origin;
    const float dz = s.origin.z - T.z;
    if (across(s.origin, T) <= kGapLanded && dz <= kGapUp && dz >= -kGapUp)
      p.stats.gap_landed++;
    else
      missed_jump(p, p.gap_link);
    // The gap is behind: the next in the hop's stretch, if any, is the one ahead now.
    p.gap_k = -1;
    for (size_t j = p.k; p.mode == PilotMode::hop && j + 1 < p.route.size(); j++) {
      if (p.route[j] != p.gap_link.from || p.route[j + 1] != p.gap_link.to) continue;
      p.gap_k = gap_in(p, p.strafe_end_node, j + 1);
      break;
    }
  }
  if (p.mode != PilotMode::hop) {
    p.gap_k = -1;
    if (p.recipe >= 0) p.stats.recipe_cuts++;
    p.recipe = -1;  // a start under way belongs to a hop (planned again: off)
    p.safe_flight = false;
  } else if (!s.onground && p.safe_flight) {
    p.brink_free = true;  // a flight the move proved lands safe: nothing brakes it
  }
  p.shot_now = false;
  p.escaping = false;
  const float speed = across({}, s.velocity);
  via_check(p, s, speed);
  // Where the player will be when the hands have caught up: the pilot steers from there.
  const Vec3f ahead = s.origin + s.velocity * p.set.lead_s;

  // Sent on by a teleporter whose trigger he touched short of its node: on from where it sends
  // (e3m4's, out at a run toward the well: the route still behind him, he ran on over the rim).
  for (size_t j = p.k; j < p.k + 3 && j + 1 < p.route.size(); j++) {
    const NavLink* tl = link_of(*p.g, p.route[j], p.route[j + 1]);
    if (tl == nullptr || !tl->teleport || !sent_there(p, s, j)) continue;
    while (p.k <= j) advance(p, s);
    break;
  }
  // Up on a lift over the floor his route follows: on from where he steps off its open side.
  if (p.mode == PilotMode::walk)
    for (const size_t to = off_raised_lift(p, s); p.k < to;) advance(p, s);
  // Through every node already passed (several in a command near a corner).
  for (int guard = 0; p.mode != PilotMode::idle && p.mode != PilotMode::arrived && guard < 8;
       guard++) {
    if (p.k + 1 >= p.route.size()) {
      p.mode = PilotMode::arrived;
      break;
    }
    if (p.mode == PilotMode::strafe || p.mode == PilotMode::hop) break;
    if (passed(p, s, p.k) || nearer_on(p, s)) {
      const NavLink* done = link_of(*p.g, p.route[p.k], p.route[p.k + 1]);
      const bool escaped = done != nullptr && done->escape >= 0 && p.airborne;
      if (escaped) p.stats.escapes_out++;
      advance(p, s);
      if (escaped || (done != nullptr && done->escape >= 0)) p.escape_on = -1;
      if (escaped && p.plan_on_landing) {
        p.plan_on_landing = false;
        replan(p, s);
      }
      continue;
    }
    break;
  }
  // A goal given in a jump's flight (`landfirst`), landed: planned now, from where he stands.
  if (p.plan_on_landing && p.escape_on < 0 && !p.airborne && s.onground) replan(p, s);
  // The guard can end the loop on the node it just passed, the goal: nothing is read past it.
  if (p.mode != PilotMode::idle && p.mode != PilotMode::arrived && p.k + 1 >= p.route.size())
    p.mode = PilotMode::arrived;
  if (p.mode == PilotMode::arrived) because = "at the goal";

  bool replanned = false;
  if (p.mode != PilotMode::idle && p.mode != PilotMode::arrived) {
    board_the_nearer(p, s);
    const int32_t a = p.route[p.k], b = p.route[p.k + 1];
    const NavLink* lp = link_of(g, a, b);
    const NavLink l = lp ? *lp : NavLink{b, NavKind::walk, 0, -1, 0};
    const Vec3f A = node(g, a).origin, B = slit_middle(g, a, b, s.origin);
    // The node after next, read once with the link to it: a hop's stretch moves `p.k` on within
    // this command, and the route read again there ran past its end.
    const int32_t after_next = p.k + 2 < p.route.size() ? p.route[p.k + 2] : -1;
    const NavLink* l2 = after_next >= 0 ? link_of(g, b, after_next) : nullptr;
    watch_platform(p, s, l.mover, dt);
    watch_gate(p, s, l, a, b);
    // (`swim_waits`) In the water with a lift over the node swum to (parked over the pool's floor
    // it is boarded from): waited for clear of it as a walker does, never swum round.
    const int32_t under = swum_under(p, s, b);
    const int32_t waited = under >= 0 ? under : l.mover;
    const bool wet_wait =
        under >= 0 || (p.set.swim_waits && s.waterlevel >= 2 && mover_in_way(p, s, l, a, b, true));
    // A teleporter's link: into its trigger, where the link starts (B is where it sends).
    // Past the edge of an open door's leaf that stands a little into the way.
    Vec3f target = l.teleport ? draft_middle(g, A)
                              : B + leaf_aside(s, g, l, a, b) + pillar_aside(p, s, l, a, b);

    // The hop's stretch (an expert's), entered on the ground on a walk moving near full speed.
    // Near a gap trick over water (`gap_circle`), slower: the hop's curve begun out from the lip,
    // as people curve into it from a walk.
    const bool near_gap = p.set.gap_circle && gap_curve_near(p, s);
    // People's hop start (`recipes`): slower than a run, a hop's stretch ahead with no gap in it.
    p.recipe_note = p.recipe >= 0                                           ? "playing"
                    : p.set.recipes.entries.empty() || !p.set.hop           ? "-"
                    : p.mode != PilotMode::walk                             ? "not walking"
                    : !s.onground                                           ? "in the air"
                    : speed >= kStrafeSpeed * s.maxspeed                    ? "running"
                    : p.clock_s < p.recipe_retry_s                          ? "waiting"
                    : chain                                                 ? "chaining"
                    : !(l.kind == NavKind::walk || l.kind == NavKind::drop) ? "not a walk"
                    : l.mover >= 0 || near_gap || (l2 && leaps(l2->kind))   ? "a mover, gap or jump"
                                                                            : "looked";
    if (p.recipe_note[0] == 'l' && s.world != nullptr) {
      const int32_t j = hop_stretch(p, s.origin);
      p.recipe_note = j < 0 ? "no hop stretch" : gap_in(p, j) >= 0 ? "a gap in it" : "none proven";
      if (j >= 0 && gap_in(p, j) < 0 &&
          recipe_choose(p, s, yaw_at(s.origin, hop_aim(p, s.origin, kRecipeLook, j)), j)) {
        p.recipe_note = "begun";
        p.mode = PilotMode::hop;
        p.hop_out = false;
        p.strafe_end_node = j;
        p.gap_k = -1;
        p.strafe_side = 0;
        p.circle_s = -1;
        p.circle_side = 0;
        p.best = 1e30f;
        p.best_s = t;
        p.stats.hops++;
      }
    }
    // (`hopjump`) A hop given a new route in the air (off its way, a new goal) hops on along it
    // from the flight, not from a walk's start once down.
    const bool rejoin = p.set.hop_jump_held && !s.onground && s.waterlevel == 0 && !p.airborne &&
                        p.hop_air_s >= 0 && p.clock_s - p.hop_air_s <= kChainLand_s &&
                        speed >= p.set.hop_slow * s.maxspeed;
    // (`mashstart`) A walk mashing its strafe keys builds its run before the hop's first jump:
    // held off until the run reaches `kMashStartSpeed`, or `kMashStart_s` of mashing has passed.
    const bool mash_building = p.set.mash_start && p.mode == PilotMode::walk && s.onground &&
                               !chain && !rejoin && !near_gap &&
                               p.curve_keys_last != kNoCurveKeys && speed < kMashStartSpeed &&
                               p.clock_s - p.mash_from < kMashStart_s;
    if (mash_building) p.stats.mash_starts++;
    if (p.set.hop && p.mode == PilotMode::walk && (s.onground || rejoin) && !mash_building &&
        (l.kind == NavKind::walk || l.kind == NavKind::drop || (l.gap && hops_gaps(p))) &&
        l.mover < 0 && !l.ladder &&
        (speed >= kStrafeSpeed * s.maxspeed || near_gap || (chain && speed >= kChainSpeed) ||
         rejoin) &&
        !(l2 && leaps(l2->kind) && !(l2->gap && hops_gaps(p)))) {
      const int32_t j = hop_stretch(p, s.origin);
      if (j >= 0 && (speed >= kStrafeSpeed * s.maxspeed || gap_in(p, j) >= 0 ||
                     (chain && speed >= kChainSpeed) || rejoin)) {
        p.mode = PilotMode::hop;
        p.hop_out = false;
        p.strafe_end_node = j;
        p.gap_k = gap_in(p, j);
        p.strafe_side = 0;
        // (A hop's landing chained: jumped again at once, no curve on the ground first.)
        p.circle_s = p.set.hop_circle && !chain && !rejoin ? 0.f : -1.f;
        p.circle_side = 0;
        p.best = 1e30f;
        p.best_s = t;
        p.stats.hops++;
      }
    }
    if (p.mode == PilotMode::walk && p.recipe_note[0] == 'r' && p.recipe_note[1] == 'u') {
      // Running and no hop begun: which of the hop's conditions held it off (for a trace).
      p.recipe_note =
          !s.onground ? "running: in the air"
          : !(l.kind == NavKind::walk || l.kind == NavKind::drop || (l.gap && hops_gaps(p)))
              ? "running: not a walk"
          : l.mover >= 0                                          ? "running: a mover"
          : (l2 && leaps(l2->kind) && !(l2->gap && hops_gaps(p))) ? "running: a leap next"
          : hop_stretch(p, s.origin) < 0                          ? hop_stretch_why(p, s.origin)
                                                                  : "running: not hopped";
    }
    float hop_left = 0;
    if (p.mode == PilotMode::hop && !p.set.hop) {
      // The hop turned off mid-stretch (a bot that took the view to aim): walk on from here.
      p.hop_end_why = "off";
      p.hop_end_at = "";
      p.hop_out = false;
      restart(p, s);
      p.mode = PilotMode::walk;
    }
    if (p.mode == PilotMode::hop) {
      hop_left = hop_follow(p, s.origin, hop_end_node(p));
      target = node(g, p.route[static_cast<size_t>(p.strafe_end_node)]).origin;
      const float off =
          off_segment(s.origin, node(g, p.route[p.k]).origin, node(g, p.route[p.k + 1]).origin);
      bool at_end = hop_left <= p.set.hop_end && !p.gap_flight;
      if (p.hop_out) {
        at_end = s.onground;  // (`airend`) flown to the landing, ended there
      } else if (at_end && p.set.hop_air_end && !s.onground && hop_end_flown(p)) {
        // (`airend`) The stretch ran out in the air at a climb, the goal or a plain link: the
        // hop's air flies it on to the landing (the walk would take the flight over, a glance its
        // view, and the turn at the end would not be flown).
        p.hop_out = true;
        p.hop_end_why = "end";
        p.hop_end_at = hop_stretch_end(p);
        at_end = false;
      }
      const bool slow =
          s.onground && speed < p.set.hop_slow * s.maxspeed && !p.jump_pressed && p.recipe < 0;
      if (at_end || slow ||
          (p.set.hop_headroom && s.onground && !p.jump_pressed && p.gap_k < 0 &&
           hop_left <= speed * kLastJump_s)) {
        if (!p.hop_out) {
          p.hop_end_why = at_end ? "end" : slow ? "slow" : "room";
          p.hop_end_at = at_end || !slow ? hop_stretch_end(p) : "";
        }
        p.hop_out = false;
        restart(p, s, RecipeEnd::hop_end);
        p.mode = PilotMode::walk;
      } else if (off > p.set.lost && !(p.lip_pressed_s >= 0 && !s.onground) && !p.hop_out) {
        // (A lip's jump flies the crossing, off the route's line: planned again once down, not
        // from over the pit, where no way starts.)
        p.stats.lost++;
        replanned = true;
        replan(p, s);
        because = "hopped off the way: plan again";
      } else if (hop_left < p.best - 0.5f) {
        p.best = hop_left;
        p.best_s = t;
      } else if (t - p.best_s > p.set.stuck_s) {
        p.stats.stuck++;
        // No nearer on the way to a jump (its run-up walled in): a miss of that jump.
        if (leaps(l.kind))
          missed_jump(p, {a, b, l.kind, l.time_s});
        else if (l2 && leaps(l2->kind))
          missed_jump(p, {b, after_next, l2->kind, l2->time_s});
        replanned = true;
        replan(p, s);
        because = "the hop is no nearer: plan again";
      }
    }

    // The strafe stretch, entered on a level walk moving near full speed.
    if (!p.set.hop && p.set.strafe && p.mode == PilotMode::walk && s.onground &&
        l.kind == NavKind::walk && l.mover < 0 && !l.ladder && speed >= kStrafeSpeed * s.maxspeed) {
      const int32_t j = strafe_stretch(p, s.origin);
      if (j >= 0) {
        p.mode = PilotMode::strafe;
        p.strafe_end_node = j;
        p.stats.strafes++;
      }
    }
    if (p.mode == PilotMode::strafe) {
      target = node(g, p.route[static_cast<size_t>(p.strafe_end_node)]).origin;
      if (across(s.origin, target) <= p.set.strafe_end) {
        p.k = static_cast<size_t>(p.strafe_end_node) - 1;
        restart(p, s);
        p.mode = PilotMode::walk;
      }
    }

    // A gap trick reached on foot, not out of a hop (nav_gaps.hpp): no run makes it. Round it
    // until the next goal.
    if (!replanned && p.mode != PilotMode::hop && !p.airborne && s.onground &&
        ((leaps(l.kind) && l.gap) || (l2 && l2->gap && leaps(l2->kind)))) {
      p.stats.gap_refused++;
      gap_off(p, l.gap ? NavExtraLink{a, b, l.kind, l.time_s}
                       : NavExtraLink{b, after_next, l2->kind, l2->time_s});
      replanned = true;
      replan(p, s);
      because = "a gap trick not hopped into: planned round it";
    }

    if (replanned) {
      // Planned again off the hop: this command coasts; the next one starts on the new route.
      w.yaw = p.yaw;
    } else if (p.mode == PilotMode::hop) {
      const float vh = speed > kSlow ? heading(s.velocity.x, s.velocity.y) : p.yaw;
      const float look = speed * p.set.hop_look_s > 64 ? speed * p.set.hop_look_s : 64;
      const Vec3f aim = via_aim(p, s, s.origin, look, hop_aim(p, s.origin, look, hop_end_node(p)));
      const float aim_yaw = yaw_at(s.origin, aim);
      p.hop_aim_yaw = aim_yaw;
      const float err = wrap(aim_yaw - vh);
      hop_turn_need(p, s, vh, speed, dt, why);
      p.arc_mine = -1;
      p.arc_other = -1;
      const bool turn_first = turn_in_flight(p, s, speed, vh);
      // (`aimland`) A fight's view: its air turns only with the mouse, so a flight straight on that
      // meets a wall is not jumped into.
      const bool aim_walled =
          p.set.aim_land_s > 0 && s.aimed && s.world != nullptr && !p.gap_flight && speed > kSlow &&
          arc_clear(*s.world, s.origin, s.velocity, 0, dt, p.set.aim_land_s) < p.set.aim_land_s;
      // The side the aim lies on (the right side turns the velocity clockwise), held until the
      // aim lies `hop_hold` the other way (`hop_air_hold` in the air): arcs that weave round the
      // route.
      p.side_s += dt;
      const float hold = s.onground ? p.set.hop_hold : p.set.hop_air_hold;
      const int8_t want = err > hold ? -1 : err < -hold ? 1 : 0;
      const float swing = err < 0 ? -err : err;
      p.hop_lead_on = false;
      // (`hoprhythm`) A swap in the air kept a moment before anything swaps it back.
      if (s.onground) p.hop_air_swapped = false;
      const bool held = p.hop_air_swapped && p.side_s < p.set.hop_air_keep_s;
      // (`swapground`) the aim's swap waits for the landing, unless the aim is far off
      const bool to_ground = p.set.hop_swap_ground && !s.onground && swing <= p.set.hop_swing;
      if (!p.set.hop_simple && p.set.hop_land) {
        hop_land_side(p, s, err, vh, speed, dt);
      } else if (!p.set.hop_simple &&
                 (p.strafe_side == 0 ||
                  (want != 0 && want != p.strafe_side && !(held && !s.onground) && !to_ground &&
                   (p.side_s >= p.set.hop_side_s || swing > p.set.hop_swing)))) {
        if (p.strafe_side != 0 && !s.onground) p.hop_air_swapped = true;
        if (p.strafe_side != 0) p.side_why = p.side_s >= p.set.hop_side_s ? "aim" : "swing";
        p.strafe_side = want != 0 ? want : 1;
        p.side_s = 0;
      }
      if (p.set.hop_simple && (s.onground || p.strafe_side == 0)) {
        // The simple hop: the side the route turns to, chosen at each jump and held through
        // the air (a swap of side swings the view 90 degrees, so it is not done in flight).
        p.strafe_side = err > kSimpleSide ? -1 : err < -kSimpleSide ? 1 : p.strafe_side;
        if (p.strafe_side == 0) p.strafe_side = 1;
      }
      // A wall in the arc: the other side at once, when its arc is the clearer (`hoprhythm`: or
      // the side held and flown straight, when straight on is clearer than both).
      if ((!p.set.hop_simple || p.set.hop_open) && s.world != nullptr &&
          (!s.onground || p.set.hop_wall_ground)) {
        // (`wallplan`) a flight ahead on the ground: the side set with the jump
        const float see =
            s.onground && p.set.hop_see_ground_s > 0 ? p.set.hop_see_ground_s : p.set.hop_see_s;
        const float mine = arc_clear(*s.world, s.origin, s.velocity, p.strafe_side, dt, see);
        p.arc_mine = mine;  // (recorded: a trace's `arcm`, `arco`)
        if (mine < see) {
          const float other = arc_clear(*s.world, s.origin, s.velocity, -p.strafe_side, dt, see);
          p.arc_other = other;
          const float straight =
              p.set.hop_straight ? arc_clear(*s.world, s.origin, s.velocity, 0, dt, see) : 0;
          if (straight > (mine > other ? mine : other)) {
            // Straight on is the clearest: the side held, the view set where the side key's wish
            // adds nothing across (bot.cpp's lead, `-asin(30 / v)` into the turn).
            const float v = speed > 30 ? speed : 30;
            p.hop_lead =
                -static_cast<float>(core::libm::asin(static_cast<double>(30 / v))) / kDegToRad;
            p.hop_lead_on = true;
          } else if (other > mine && !(held && other < see)) {
            p.hop_air_swapped = !s.onground;
            p.strafe_side = static_cast<int8_t>(-p.strafe_side);
            p.side_s = 0;
            p.side_why = s.onground ? "wall-jump" : "wall";
          }
        }
      }
      // (`straightfly`) A straight way ahead (the hop's aim at half a second and at a second of
      // flight within `kStraightWay` of each other) with the aim near the run: flown straight on,
      // the side held and the view where its wish adds nothing across, as people fly a corridor
      // (dm2's west corridor: their view 9 degrees off the run, turning 25 degrees a second, walls
      // 16 %; the bots' weave 71 degrees a second, walls 79 %).
      if (p.set.straight_fly && !s.onground && !p.hop_lead_on && p.strafe_end_node >= 0 &&
          speed > kSlow && speed < kStraightTop && err < kStraightErr && err > -kStraightErr) {
        const float near_yaw =
            yaw_at(s.origin, hop_aim(p, s.origin, speed * 0.5f, p.strafe_end_node));
        const float far_yaw = yaw_at(s.origin, hop_aim(p, s.origin, speed, p.strafe_end_node));
        const float bend = wrap(far_yaw - near_yaw);
        if (bend < kStraightWay && bend > -kStraightWay) {
          p.hop_lead =
              -static_cast<float>(core::libm::asin(static_cast<double>(30 / speed))) / kDegToRad;
          p.hop_lead_on = true;
          p.stats.straight_flies++;
        }
      }
      // The view on the velocity, wanted where it will have turned to when late hands get there:
      // the most turn the move gives at this speed, the way the side held turns it.
      const float rate = -static_cast<float>(p.strafe_side) * hop_turn_rate(speed, dt);
      float lead = rate * p.set.lead_s;  // (the simple hop leads by its own turn)
      if (lead > 45) lead = 45;
      if (lead < -45) lead = -45;
      w.side = static_cast<float>(p.strafe_side);
      if (p.set.hop_simple) {
        // Forward and the side key: their wish lies 45 degrees off the view toward the side. Its
        // angle off the velocity steers: at acos(30 / v) the air adds nothing, at 90 it adds 30
        // across (the most turn); between, the turn the route asks for (its error made good in
        // `hop_look_s`), and only as much speed as that turn brings: it keeps its speed on a
        // straight and gains in the curves (a gentle weave on a straight lost more to walls and
        // late hands than it gained, measured on the se-hop lab's trips).
        const double side = static_cast<double>(p.strafe_side);
        const double toward = -side * static_cast<double>(err) * (core::kPi / 180);
        double add = static_cast<double>(speed) * toward * static_cast<double>(dt) /
                     static_cast<double>(p.set.hop_look_s);
        add = add < 0 ? 0 : add > 30 ? 30 : add;
        double c = speed > 30 ? (30 - add) / static_cast<double>(speed) : 0;
        c = c < 0 ? 0 : c > 1 ? 1 : c;
        const double across = core::libm::acos(c) * (180 / core::kPi);
        const float rate_simple = static_cast<float>(add) / (speed > 1 ? speed : 1) / dt *
                                  static_cast<float>(180 / core::kPi);
        w.yaw = unwrap(vh - static_cast<float>(side * (across - 45)) -
                           static_cast<float>(side) * rate_simple * p.set.lead_s,
                       p.yaw);
        w.forward = 1;
      } else {
        w.yaw = unwrap(vh + lead, p.yaw);
        const float err_abs = err < 0 ? -err : err;
        if (err_abs > p.set.hop_brake && speed > s.maxspeed) w.forward = -1;
      }
      GapRun run;
      RecipeWant rw;
      // A gap's jump asked under a keyboard (`curve_keys`), its key not down yet: the keys and the
      // view held as it was asked with (a run re-planned meanwhile turned the takeoff away).
      const bool asked = p.set.curve_keys && s.onground && p.gap_flight && !p.gap_aloft;
      if (!asked && s.onground && p.gap_k >= 0 && static_cast<size_t>(p.gap_k) >= p.k &&
          !p.jump_pressed) {
        // Near a gap's lip with no jump from here landing across: run on to where one does,
        // straight or curving on the ground for speed (people's last steps into a gap).
        float e = 0;
        bool now = false;
        if (gap_curve(p, s, msec, e, now) && !now) run = gap_run(p, s, msec);
      }
      if (!run.found) p.gap_way = -1;
      if (asked) {
        w.forward = static_cast<float>(p.wanted[1]);
        w.side = static_cast<float>(p.wanted[2]);
        w.yaw = p.yaw;
        w.jump = true;
        p.brink_free = true;
        p.curve_keys = p.curve_keys_last;
        because = "a gap trick: its jump asked, the key on the way";
      } else if (run.found) {
        p.gap_way_i = run.way == p.gap_way ? p.gap_way_i + 1 : 1;
        p.gap_way = run.way;
        p.circle_s = -1;
        w.forward = 1;
        w.side = static_cast<float>(run.side);
        w.yaw = unwrap(run.yaw, p.yaw);
        w.jump = false;
        p.brink_free = true;
        p.curve_keys = run.side;
        because = run.side == 0  ? "a gap trick: running at its lip"
                  : run.flip > 0 ? "a gap trick: strafing side to side to its lip"
                                 : "a gap trick: curving on the ground to its lip";
      } else if (p.recipe >= 0 && recipe_play(p, s, dt, rw)) {
        w.yaw = unwrap(rw.yaw, p.yaw);
        w.forward = rw.forward;
        w.side = rw.side;
        w.jump = rw.jump;
        p.curve_keys = rw.curve;
        p.strafe_side = static_cast<int8_t>(rw.side > 0 ? 1 : rw.side < 0 ? -1 : p.strafe_side);
        because = rw.jump ? "a hop start copied: its jump" : "a hop start copied: its run";
      } else if (s.onground && !turn_first && circling(p, s, vh, speed, err, dt, msec, w)) {
        because = "a circle jump: curving into the hop";
      } else if (s.onground) {
        // The landing's own command: jump (before friction) and strafe on; with a gap trick
        // ahead, only a jump the move says lands safe (gap_takeoff).
        w.jump = !p.jump_pressed;
        because = "a landing: jump on it";
        p.safe_flight = false;
        if (w.jump && p.gap_k >= 0 && static_cast<size_t>(p.gap_k) >= p.k) {
          p.gap_back = false;
          w.jump = gap_takeoff(p, s, msec, because, replanned);
          if (replanned) replan(p, s);  // the gap given up: the goal planned round it
          if (w.jump && p.gap_flight && p.set.curve_keys && p.curve_keys_last != kNoCurveKeys) {
            // Asked out of a curve under a keyboard: its keys and view held (`gap_lands_late`
            // judged the jump on them).
            w.forward = 1;
            w.side = static_cast<float>(p.curve_keys_last);
            w.yaw = p.yaw;
            p.curve_keys = p.curve_keys_last;
          }
          if (!w.jump && !replanned) {
            // Running on to the lip: a run's keys along the route, not the air's side key.
            w.forward = 1;
            w.side = 0;
            w.yaw = unwrap(aim_yaw, p.yaw);
            // (`gapturn`) Backing off to the gap's curve: the run there, turned under the view.
            if (p.gap_back) w.yaw = unwrap(yaw_at(s.origin, p.gap_back_at), p.yaw);
          }
        }
        if (w.jump && turn_first) {
          // The way turns off within this jump's flight by more than the air can follow: run round.
          w.jump = false;
          w.forward = 1;
          w.side = 0;
          w.yaw = unwrap(aim_yaw, p.yaw);
          because = "a turn ahead: run round it";
        }
        if (w.jump && p.set.hop_headroom && s.world != nullptr &&
            jump_blocked(p, *s.world, s.origin, speed, kHeadroom_s)) {
          // A ceiling in the jump's way: run on under it along the route, jump later.
          w.jump = false;
          w.forward = 1;
          w.side = 0;
          w.yaw = unwrap(aim_yaw, p.yaw);
          because = "the jump's way is low: run on";
        }
        if (w.jump && p.set.hop_land_wall_s > 0 && s.world != nullptr && !p.gap_flight &&
            land_walled(*s.world, s.origin, s.velocity, dt, p.set.hop_land_wall_s)) {
          // A wall in the jump's way on every curve the air gives: run on along the route (the
          // ground slides along a wall at a run's speed; a flight into it lands at ~100), jump
          // once clear.
          w.jump = false;
          w.forward = 1;
          w.side = 0;
          w.yaw = unwrap(aim_yaw, p.yaw);
          because = "a wall in the jump's way: run on";
          p.stats.land_walls++;
        }
        if (w.jump && aim_walled) {
          // (`aimland`) A fight's view: the flight straight on meets a wall. Run on, as above.
          w.jump = false;
          w.forward = 1;
          w.side = 0;
          w.yaw = unwrap(aim_yaw, p.yaw);
          because = "a fight's view, a wall in the jump's way: run on";
          p.stats.aim_lands++;
        }
        if (w.jump && p.set.aim_ground && s.aimed && !p.gap_flight && speed < kAimGround) {
          // (`aimground`) A fight's view and a run under a hop's speed: the fight stays on the
          // ground (such flights lost ~48 units/s each, 42 % into a wall; people seldom jump slow).
          w.jump = false;
          because = "a fight's view, the run slow: no hop";
          p.stats.aim_grounds++;
        }
        if (w.jump) p.stats.hop_jumps++;
      } else if (p.gap_flight) {
        // A gap trick's jump in the air: flown as its takeoff's look flew it (nav_gaps.hpp
        // `fly_jump`), forward at the landing, so it comes down where that said.
        w.jump = false;
        w.forward = 1;
        w.side = 0;
        w.yaw = unwrap(yaw_at(s.origin, node(g, p.gap_link.to).origin), p.yaw);
        because = "a gap trick: flying at its landing";
        if (p.set.gap_strafe && speed > 1) {
          // `airgap`: strafed across as its forecast flew it (the view on the velocity, the side
          // key toward the landing).
          const float off_land = wrap(yaw_at(s.origin, node(g, p.gap_link.to).origin) - vh);
          w.yaw = unwrap(vh, p.yaw);
          w.forward = 0;
          w.side = off_land < -1  ? 1.0f
                   : off_land > 1 ? -1.0f
                                  : (p.strafe_side >= 0 ? -1.0f : 1.0f);
          p.strafe_side = static_cast<int8_t>(w.side > 0 ? 1 : -1);
          because = "a gap trick: strafing across to its landing";
        }
      } else if (p.lip_pressed_s >= 0 && speed > kSlow) {
        // A lip's jump: flown across at the far side, not woven.
        w.jump = false;
        strafe_across(p, vh, wrap(p.lip_yaw - vh), w, 0);
        because = "a lip's jump: strafing across the pit";
      } else {
        w.jump = false;  // let go in the air, so the landing's press is a fresh one
        because = "hopping: the side key, the view on the velocity";
        // (`hopjump`) Held on the way down, so it goes off on the landing frame; not for a landing
        // too slow to hop on (a run gains faster there), into a gap trick's lip (its takeoff is
        // judged on the ground) or under a ceiling over the way.
        if (p.set.hop_jump_held && s.velocity.z < 0 && speed >= p.set.hop_slow * s.maxspeed &&
            (!(p.gap_k >= 0 && static_cast<size_t>(p.gap_k) >= p.k) ||
             (p.set.gap_hold && gap_hold_jumps(p, s, msec))) &&
            !(p.set.hop_headroom && s.world != nullptr &&
              jump_blocked(p, *s.world, s.origin, speed, kHeadroom_s)) &&
            !aim_walled && !turn_first && !p.hop_out) {
          w.jump = true;
          because = "hopping: the jump held for the landing";
        }
      }
      if (p.set.hop_side_only && !p.gap_flight && p.lip_pressed_s < 0 && !run.found &&
          p.recipe < 0 && !asked && !p.circling_now && (!s.onground || w.jump))
        w.forward = 0;  // (`hopside`) the strafe key alone
    } else if (p.mode == PilotMode::strafe) {
      const float tb = yaw_at(s.origin, target);
      if (s.onground) {
        w.yaw = unwrap(tb, p.yaw);
        w.forward = 1;
        w.jump = !p.jump_pressed;
        because = "a landing: jump again";
      } else {
        const float vh = heading(s.velocity.x, s.velocity.y);
        const float err = wrap(tb - vh);
        // The right side turns the velocity clockwise: the side the target is on, held until
        // the target is kStrafeHold off the other way.
        if (err > kStrafeHold)
          p.strafe_side = -1;
        else if (err < -kStrafeHold || p.strafe_side == 0)
          p.strafe_side = 1;
        w.yaw = unwrap(vh, p.yaw);
        w.side = static_cast<float>(p.strafe_side);
        w.jump = !p.jump_pressed;  // pressed afresh every other command: a landing catches one
        because = "in the air: the wish across the velocity";
      }
    } else if (l.ladder) {
      // A LADDER (NavLink::ladder): faced into its face with the view up and forward held, which
      // climbs it (the jump held too, which climbs it as well and rises out of water at its
      // foot); once the feet are over its top, walked over to the top node. Down one the same,
      // off his ledge onto it with the view down, till he stands at its foot.
      const Vec3f me = s.origin;
      const bool down = B.z < A.z;
      // One that stands higher than the floor it leads to (ware1's, slid up out of the pit past the
      // edge above it): level with the floor he hangs on it still, so he climbs on over its top.
      if (p.ladder_from != a || p.ladder_to != b || s.onground) p.ladder_past = false;
      if (!down && me.z >= B.z - kLadderOver && !s.onground && t - p.best_s > kLadderHangs_s &&
          length(s.velocity) < kSlow)
        p.ladder_past = true;
      // One left sideways: let go of over the floor beside it, and that floor reached in the fall.
      if (l.leave_z != 0)
        p.ladder_past =
            me.z >= B.z - kLadderOver && (p.ladder_past || s.onground || me.z >= l.leave_z);
      const bool over = down ? (s.onground || s.waterlevel >= 2) && me.z <= B.z + kLadderFootNear
                             : me.z >= B.z - kLadderOver && p.ladder_past == (l.leave_z != 0);
      w.yaw = unwrap(over ? yaw_at(me, B) : l.face, p.yaw);
      w.pitch = over ? 0.f : down ? kLadderPitch : -kLadderPitch;
      w.forward = 1;
      w.jump = !over && !down;
      if (!over) ladder_line(s, A, l.face, w);
      p.mode = s.onground ? PilotMode::walk : PilotMode::air;
      because = over   ? down ? "a ladder: at its foot" : "a ladder: over its top"
                : down ? "a ladder: climbing down"
                       : "a ladder: climbing";
      p.climbing = !over;
      p.brink_free = down && !over;  // off the ledge is the way
      const float d3 = length(me - B);
      // (A climb begun again from its foot is a new one: held against the height he once fell from,
      // he let go of Quake II's fact1 ladder two thirds up, climbing as fast as ever.)
      if (p.ladder_from != a || p.ladder_to != b || d3 > p.best + kLadderAgain) {
        p.ladder_from = a;
        p.ladder_to = b;
        p.best = 1e30f;
        p.best_s = t;
      }
      if (d3 < p.best - 0.5f) {
        p.best = d3;
        p.best_s = t;
      } else if (t - p.best_s > 2 * p.set.stuck_s) {
        // No higher for long: missed (twice: not taken again).
        int times = 0;
        for (const NavExtraLink& e : p.short_jumps) times += e.from == a && e.to == b ? 1 : 0;
        const NavExtraLink e{a, b, l.kind, l.time_s};
        missed_jump(p, e);
        if (times >= 1) {
          p.failed.push_back(e);
          p.cut.push_back(e);
        }
        p.stats.stuck++;
        p.ladder_from = -1;
        replanned = true;
        replan(p, s);
        because = "a ladder: no higher, plan again";
      }
    } else if (l.escape >= 0 && static_cast<size_t>(l.escape) < g.escapes.size() && p.airborne &&
               (s.onground || (s.waterlevel >= 2 && t - p.escape_shot_s > kEscapeAfloat_s) ||
                t - p.escape_shot_s > kEscapeFlown_s)) {
      // Out of a pit, landed off the ledge's node (passed() takes it on it): out of the liquid,
      // or fallen back into it (missed: twice, never planned again), if only to the waist.
      const bool out = landed_out(p, s);
      if (out) {
        p.stats.escapes_out++;
      } else {
        missed_jump(p, {a, b, l.kind, l.time_s});
      }
      p.escape_on = -1;
      p.airborne = false;
      p.plan_on_landing = false;
      replanned = true;
      replan(p, s);
      because =
          out ? "out of the pit: landed beside the ledge's node" : "out of the pit: fell back";
    } else if (l.escape >= 0 && static_cast<size_t>(l.escape) < g.escapes.size() && p.airborne &&
               !s.onground) {
      // Out of a pit, in the flight (still in the liquid too, until the blast): the view held
      // away from the ledge and the back key, as the proof flew.
      const EscapeKeys k = escape_flight_keys(g.escapes[static_cast<size_t>(l.escape)]);
      p.escaping = true;
      p.mode = PilotMode::air;
      w.yaw = unwrap(k.yaw, p.yaw);
      w.forward = k.forward;
      because = "out of the pit: thrown back onto the ledge";
    } else if (l.escape >= 0 && static_cast<size_t>(l.escape) < g.escapes.size() && !p.airborne) {
      // OUT OF A PIT BY ROCKET (escape.hpp): swum to the takeoff under the ledge, then backed
      // against the wall with the view away from the ledge, swimming up, and the shot down as the
      // eyes come out (the launcher in hand and the view's hand there); its flight is `air`'s.
      const NavEscape& e = g.escapes[static_cast<size_t>(l.escape)];
      if (p.escape_on != l.escape) {
        p.escape_on = l.escape;
        p.escape_back_s = -1;
        p.best = 1e30f;
        p.best_s = t;
      }
      p.mode = PilotMode::swim;
      if (p.escape_back_s < 0) {
        // The view turned away from the ledge at once (the shot's heading), the takeoff swum to
        // by the keys in the view's frame, rising all the way: the liquid burns while he turns.
        const float d = across(s.origin, e.from);
        w.yaw = unwrap(e.yaw, p.yaw);
        const ViewAxes ax = angle_vectors({0, p.yaw, 0});
        const Vec3f to{e.from.x - s.origin.x, e.from.y - s.origin.y, 0};
        const float k = d > 1 ? (d < p.set.look ? d / p.set.look : 1) / d : 0;
        w.forward = dot(to, ax.forward) * k;
        w.side = dot(to, ax.right) * k;
        // At the takeoff's depth, eyes under (out early, the swimmer bobs and sinks back: the shot
        // must go on the rise from there, as its proof's).
        w.jump = s.origin.z < e.from.z - kEscapeDepth;
        because = "out of the pit: to the takeoff under the ledge";
        if (d < p.best - 0.5f) {
          p.best = d;
          p.best_s = t;
        }
        if (d <= kEscapeAt) {
          p.escape_back_s = 0;
          p.best_s = t;
        }
      }
      if (p.escape_back_s >= 0) {
        p.escaping = true;
        // The depth as the move works it out (the proof's), where the pilot sees the world.
        const int depth = s.world != nullptr ? water_level(*s.world, s.origin) : s.waterlevel;
        const EscapeKeys k = escape_back_keys(e, depth, s.velocity, p.escape_back_s);
        p.escape_back_s += dt;
        w.yaw = unwrap(k.yaw, p.yaw);
        w.pitch = k.pitch;
        w.forward = k.forward;
        w.jump = k.jump;
        p.shot_pitch = e.pitch;
        p.shot_yaw = e.yaw;
        p.shot_in_s =
            k.fire
                ? 0
                : (depth >= 3 ? kEscapeRise_s : 0) +
                      (p.escape_back_s < kEscapeBackMin_s ? kEscapeBackMin_s - p.escape_back_s : 0);
        because = "out of the pit: backing against the wall, swimming up";
        if (k.fire && s.rocket_ready && shot_view_ready(p)) {
          w.pitch = k.pitch;
          w.attack = true;
          p.shot_now = true;
          p.shot_in_s = 0;
          p.airborne = true;
          p.mode = PilotMode::air;
          p.escape_shot_s = t;
          p.stats.rocket_jumps++;
          p.stats.escapes++;
          because = "out of the pit: the rocket down as the eyes come out";
        } else if (k.fire) {
          because = s.rocket_ready ? "out of the pit: the view down for the shot"
                                   : "out of the pit: the launcher";
        }
      }
      // Never fired (the takeoff out of reach, the launcher never in hand): planned round.
      if (!p.airborne && t - p.best_s > kEscapeGiveUp_s) {
        missed_jump(p, {a, b, l.kind, l.time_s});
        missed_jump(p, {a, b, l.kind, l.time_s});
        p.escape_on = -1;
        replanned = true;
        replan(p, s);
        because = "out of the pit: never fired, planned round";
      }
    } else if (l.kind == NavKind::script && l.script >= 0 &&
               static_cast<size_t>(l.script) < g.scripts.size() && !mover_in_way(p, s, l, a, b)) {
      // A SCRIPTED WAY (nav_script.hpp): the script's own keys, as its proof flew them.
      const bool stale =
          p.set.script_fresh && p.clock_s - p.script_at > 2 * static_cast<double>(dt);
      p.script_at = p.clock_s;
      if (p.script_from != a || p.script_to != b || stale) {
        p.script_from = a;
        p.script_to = b;
        p.script_step = 0;
        p.script_seen = 0;
        p.script_done = false;
        p.best_s = t;
      }
      const NavScript& sc = g.scripts[static_cast<size_t>(l.script)];
      const ScriptKeys k = script_keys(sc, p.script_step, s.origin, s.velocity, s.onground,
                                       p.set.arrive, p.set.script_entry);
      p.mode = s.onground ? PilotMode::walk : PilotMode::air;
      if (p.script_step > p.script_seen) {
        p.script_seen = p.script_step;
        p.best_s = t;
      }
      float lowest = A.z;
      for (const ScriptStep& st : sc.steps) lowest = st.at.z < lowest ? st.at.z : lowest;
      if (k.done) {
        p.script_done = true;
        because = "a scripted way: its last step";
      } else if ((s.onground && s.origin.z < lowest - kScriptFell) ||
                 t - p.best_s > 2 * p.set.stuck_s) {
        // Fallen off it, or no step further for long: missed (twice: not taken again).
        int times = 0;
        for (const NavExtraLink& e : p.short_jumps) times += e.from == a && e.to == b ? 1 : 0;
        const NavExtraLink e{a, b, l.kind, l.time_s};
        missed_jump(p, e);
        if (times >= 1) {
          p.failed.push_back(e);
          p.cut.push_back(e);
        }
        p.stats.lost++;
        p.script_from = -1;
        replanned = true;
        replan(p, s);
        because = "a scripted way missed: plan again";
      } else {
        // As the proof keys it, but forward only as far as the view already faces the way and
        // the hop only facing it (the hands turn at a person's pace; the stairs are narrow).
        w.yaw = unwrap(k.yaw, p.yaw);
        const double c = core::libm::cos(static_cast<double>(w.yaw - p.yaw) * (core::kPi / 180));
        const float faces = c >= kScriptFacing ? 1.0f
                            : c > 0.5 ? static_cast<float>((c - 0.5) / (kScriptFacing - 0.5))
                                      : 0.0f;
        w.forward = k.forward * faces;
        w.jump = k.jump && c >= kScriptFacing && !p.jump_pressed;
        w.duck = k.duck;
        if (w.jump) p.stats.jumps++;
        because = k.jump ? "a scripted way: a hop up" : "a scripted way";
      }
    } else if (!wet_wait && (l.kind == NavKind::swim || node(g, b).swim ||
                             (s.waterlevel >= 2 && node(g, a).swim) ||
                             (p.set.floor_swim && s.waterlevel >= 2 && !s.onground && l.mover < 0 &&
                              pool_floor(node(g, a)) && pool_floor(node(g, b))))) {
      // Swimming: the view pitched at the next node, forward, and jump held to rise; out of the
      // water onto a dry node by the climb the nav proved; into it off a dry edge, walked. A
      // pool's floor swum over (`floor_swim`): level, off the floor (where its friction slows a
      // swimmer) and no more than `floor_swim_up` over it, while the way to the next node is
      // clear at that height; else down at the node (under a lintel at the floor's height).
      const Vec3f me = s.origin;
      const bool floor = pool_floor(node(g, b)) && l.kind != NavKind::swim;
      float aim_z = B.z;
      if (floor && p.set.floor_swim && s.world != nullptr) {
        const float z = std::clamp(me.z, B.z + kOffFloor, B.z + p.set.floor_swim_up);
        const HullTrace tr = player_trace(*s.world, me, {B.x, B.y, z});
        if (!tr.startsolid && tr.fraction >= 1) aim_z = z;
      }
      const float flat = floor ? std::max(across(me, B), p.set.look) : across(me, B);
      const float dz = aim_z - me.z;
      w.yaw = unwrap(yaw_at(me, B), p.yaw);
      w.forward = facing(w.yaw, p.yaw);
      if (!node(g, b).swim && !(floor && p.set.floor_swim) && s.waterlevel >= 1 &&
          dz > -kSwimRise) {
        MoveState ms;
        ms.origin = me;
        ms.waterlevel = s.waterlevel;
        const MoveCmd out = swim_out(ms, B, msec, &g.move);
        w.pitch = out.angles.x;
        w.jump = (out.buttons & kButtonJump) != 0;
        w.forward = 1;
        because = "climbing out of the water";
      } else if (s.waterlevel >= 2 || (!node(g, b).swim && s.waterlevel >= 1)) {
        // Through the water at the next node: a cell's centre, or a pool's floor under it.
        const double up = core::libm::atan2(static_cast<double>(dz), static_cast<double>(flat));
        float pitch = static_cast<float>(-up * (180.0 / core::kPi));
        pitch = pitch > kSwimPitch ? kSwimPitch : pitch < -kSwimPitch ? -kSwimPitch : pitch;
        w.pitch = pitch;
        w.jump = dz > kSwimRise;
        // (`swimdown`) Down as up is swum: with the down key, not the pitch alone. Pitched at
        // most kSwimPitch at a node under him, the view's level part carried a swimmer past it,
        // the yaw at it swung round, and he circled down q2ctf1's water well for half a minute.
        if (dz < -kSwimRise && flat < -dz) {
          w.duck = true;
          if (flat < kSwimOver) {
            w.yaw = p.yaw;
            w.forward = 0;
          }
        }
        because = "swimming the route";
      } else {
        because = "into the water";
        if (s.onground && carried_to_goal(p, s)) {
          w.forward = 0;
          because = "carried up to the goal";
        } else if (dz < -kStepHeight && s.onground && off_what_floats(p, s, B, w))
          because = "off what floats over it, into the water";
      }
      if (p.mode != PilotMode::swim) {
        p.mode = PilotMode::swim;
        p.best = 1e30f;
        p.best_s = t;
      }
      const Vec3f d = me - B;
      const float d3 = length(d);
      if (d3 < p.best - 0.5f) {
        p.best = d3;
        p.best_s = t;
      } else if (t - p.best_s > 2 * p.set.stuck_s) {
        p.stats.stuck++;
        replanned = true;
        replan(p, s);
        because = "no nearer in the water: plan again";
      }
    } else if (call_beside(p, s, w)) {
      because = "to the elevator's button beside it";
      p.best_s = t;
    } else if (lifted_soon(p, s, l, a, b, w)) {
      because = "over the platform's way, waiting for it";
    } else if (l.kind == NavKind::ride && off_platform(p, s, l.mover) && plan_from(p, s) != a) {
      replanned = true;
      replan(p, s);
      because = "the platform left without him: plan again";
    } else if (l.kind == NavKind::ride && !mover_in_way(p, s, l, a, b)) {
      if (p.mode != PilotMode::ride) p.stats.rides++;
      p.mode = PilotMode::ride;
      because = "carried up";
      if (const char* now = ride_along(p, s, l, B, w)) because = now;
    } else if (l.mover >= 0 && node(g, a).mover == l.mover && p.mode != PilotMode::air &&
               p.clock_s - p.under_s > kUnderAgain_s &&
               (under_raised(p, s, l.mover) || held_by_open_door(p, s, a)) &&
               plan_from(p, s) != a) {
      // A link across a raised plat's top with the player under it (carried past the node he
      // waited at): planned again from off it, never walked into its legs again and again. On the
      // lower deck of a car of two (e1m3's lift, raised, its lower floor level with the hall) the
      // new plan is walked for a while: he planned at every command and stood there. By an open
      // door the same (e4m8's hall, for as long as the map ran).
      replanned = true;
      replan(p, s);
      // The plan the same again (e4m8's shaft: the start he fell back from on every new plan, he
      // stood there and held the lift up): walked for a while too, out from under it. One that
      // steps straight back under it only once he has stood there planning.
      if (p.clock_s - p.under_last_s > kUnderStuck_s) p.under_from_s = p.clock_s;
      p.under_last_s = p.clock_s;
      const bool same = !p.route.empty() && p.route[0] == a;
      const bool stands = p.clock_s - p.under_from_s > kUnderStuck_s && leads_back(p.route, a);
      if (same || stands || on_car_floor(s, l.mover) || held_by_open_door(p, s, a))
        p.under_s = p.clock_s;
      because = "under a raised plat or on an open hatch: plan again from off it";
    } else if (!wet_wait && !node(g, a).swim && A.z - s.origin.z > kFellIn &&
               (s.waterlevel >= 2 || (p.set.lip_walk > 0 && s.onground && node(g, a).mover < 0 &&
                                      p.mode == PilotMode::wait && p.wait_s > 1)) &&
               p.mode != PilotMode::air && plan_from(p, s) != a) {
      // Fallen into the water off the link's start (knocked off e4m4's quay as he lined up for its
      // raft, he waited for it under the quay): planned again from where he swims. Off a ledge onto
      // the dry floor under it, as a platform left without him, the same (ware1's loader).
      replanned = true;
      replan(p, s);
      because = "fell off the way: plan again from down here";
    } else if (borne_past(p, s, l, a, b) && plan_from(p, s) != a) {
      replanned = true;
      replan(p, s);
      because = "borne past the stop he steps off at: plan again from this one";
    } else if (transfer_hop(p, s, l, a, b, msec, w)) {
      because = "the far platform stands beside him: hop across";
    } else if ((wet_wait || mover_in_way(p, s, l, a, b)) && p.mode != PilotMode::air) {
      if (p.mode != PilotMode::wait) {
        p.mode = PilotMode::wait;
        p.wait_s = 0;
        p.open_still_s = 0;
        p.stats.waits++;
        if (const NavMover* m0 = mover_of(s.movers, waited); m0 != nullptr) p.wait_at = m0->absmin;
      }
      p.wait_s += dt;
      w.yaw = unwrap(yaw_at(s.origin, B), p.yaw);
      because = "a mover in the way";
      // Waited for clear of the mover's box: a plat coming down on a player stops on him. (Or
      // another's coming down on him where he stands, `over_him`.)
      const NavMover* in = mover_of(g.movers, waited);
      const NavMover* crush = over_him(p, s, kCrushNear);
      // (Riding one platform till another is in reach, he keeps his place on the one.)
      if (crush == nullptr) wait_afloat(p, s, transfer(g, l, a) ? node(g, a).mover : waited, a, w);
      // For a platform to jump onto (boss1's ferry, at the ledge for a second or two): at the
      // jump's run-up, facing it, so that he goes as it stops. Lining up only then, it had left.
      if (crush == nullptr && l.kind == NavKind::jump && in != nullptr && moving_platform(*in) &&
          node(g, a).mover < 0)
        await_platform(p, s, A, B, l.speed, msec, w);
      if (crush == nullptr && transfer(g, l, a)) await_transfer(p, s, l, a, b, msec, w);
      if (crush != nullptr) in = crush;
      // A moving platform that rises and falls (boss1's pillar up to the boss) is waited for
      // clear of its whole way too: standing at the shaft's rim, his box over its edge, it rose
      // under that edge, lifted him into the lintel and stalled on him for good.
      Vec3f way_lo, way_hi;
      const bool lift = in != nullptr && crush == nullptr && moving_platform(*in) &&
                        rises(*in, s.origin, way_lo, way_hi);
      if (in != nullptr && crush == nullptr && !lift) {
        way_lo = in->absmin;
        way_hi = {in->absmax.x, in->absmax.y, in->absmax.z + in->travel.z};
      } else if (crush != nullptr) {
        way_lo = in->absmin;
        way_hi = in->absmax;
      }
      if (in != nullptr && (!moving_platform(*in) || lift) &&
          (crush != nullptr ||
           boxes_meet(s.origin + kPlayerMins - Vec3f{kClear, kClear, 0},
                      s.origin + kPlayerMaxs + Vec3f{kClear, kClear, 0}, way_lo, way_hi))) {
        const float clear = crush != nullptr ? kCrushNear : kClear;
        const Vec3f mid{(way_lo.x + way_hi.x) * 0.5f, (way_lo.y + way_hi.y) * 0.5f, s.origin.z};
        Vec3f away{s.origin.x - mid.x, s.origin.y - mid.y, 0};
        // Straight out of the box's nearer side.
        const float hx = (way_hi.x - way_lo.x) * 0.5f, hy = (way_hi.y - way_lo.y) * 0.5f;
        const float ox = (away.x < 0 ? -away.x : away.x) - hx,
                    oy = (away.y < 0 ? -away.y : away.y) - hy;
        if (ox > oy)
          away = {away.x < 0 ? -1.0f : 1.0f, 0, 0};
        else
          away = {0, away.y < 0 ? -1.0f : 1.0f, 0};
        if ((p.set.under_plat ||
             (p.set.ride_out_from_under && !sinks(g, l.mover) && under_raised(p, s, l.mover))) &&
            s.waterlevel < 2 && crush == nullptr) {
          // Toward the nearest node off it, outside its box (a plat in a shaft is walled on some
          // sides: under base2's raised lift to bunk1 he pressed the nearer side, a wall, and
          // standing in its field held it up for good; a trace from inside its box starts solid,
          // so the way out is the graph's).
          float best = 1e30f;
          for (size_t k = 0; k < g.nodes.size(); k++) {
            const NavNode& c = g.nodes[k];
            if (c.mover == l.mover || c.ride == l.mover || c.mover == in->ent ||
                c.ride == in->ent || c.swim)
              continue;
            const Vec3f d = c.origin - s.origin;
            if (d.z > kStepHeight || d.z < -kStepHeight) continue;
            if (c.origin.x + kPlayerMaxs.x > way_lo.x - clear &&
                c.origin.x + kPlayerMins.x < way_hi.x + clear &&
                c.origin.y + kPlayerMaxs.y > way_lo.y - clear &&
                c.origin.y + kPlayerMins.y < way_hi.y + clear)
              continue;
            const float dd = d.x * d.x + d.y * d.y;
            if (dd >= best) continue;
            // Not through a wall: bunk1's sinking floor fills a pit whose east side is a wall
            // with a node past it, the nearest; pressed into it under the floor sinking onto
            // him, he held it there for good.
            if (s.world != nullptr) {
              // Straight there, or a step's height up (a step on the way: the pit's floor 8 over
              // the floor the sunk floor fills); the mover's own legs in the way are walls too
              // (bunk1's floor stands on two: its way out through one pinned him). Started in a
              // solid both ways (the mover on his head), the way is not known: taken.
              const Vec3f up{0, 0, kStepHeight};
              const HullTrace lo = player_trace(*s.world, s.origin, c.origin);
              if (lo.startsolid || lo.fraction < 1) {
                const HullTrace hi = player_trace(*s.world, s.origin + up, c.origin + up);
                if (!(lo.startsolid && hi.startsolid) && (hi.startsolid || hi.fraction < 1))
                  continue;
              }
              // Nor over a pit: the nearest was past the corner of e3m4's well.
              if (!floor_all_along(s, d)) continue;
            }
            best = dd;
            away = {d.x, d.y, 0};
          }
        } else if ((p.set.floor_swim || crush != nullptr) && s.world != nullptr) {
          // Out of the side nearest the player that is open (a plat in a shaft is walled on
          // some sides): the four, by how far each is from his box's edge to the mover's. (One
          // coming down on him, too: the nearest node off it lay past one of the legs bunk1's
          // floor stands on, which the world's trace does not hold, and he was pinned there.)
          const Vec3f sides[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
          const float gaps[4] = {
              way_hi.x - (s.origin.x + kPlayerMins.x), (s.origin.x + kPlayerMaxs.x) - way_lo.x,
              way_hi.y - (s.origin.y + kPlayerMins.y), (s.origin.y + kPlayerMaxs.y) - way_lo.y};
          float best = 1e30f;
          for (int i = 0; i < 4; i++) {
            const float go = gaps[i] + kClear;
            if (go >= best) continue;
            // Never clear of it off an edge (e3m4's rim, stepped off into the well each time the
            // train came by).
            if (crush == nullptr && s.onground && !floor_all_along(s, sides[i] * go, kClearDrop))
              continue;
            const HullTrace tr = player_trace(*s.world, s.origin, s.origin + sides[i] * go);
            if (!tr.startsolid && tr.fraction >= 1) {
              best = go;
              away = sides[i];
            }
          }
        }
        w.yaw = unwrap(heading(away.x, away.y), p.yaw);
        w.forward = 0.5f;
        if (crush == nullptr) clear_on_floor(p, s, away, w);
        if (crush != nullptr) {
          // Coming down on him: run out at once whatever way he faces, the view held (turned
          // first, the keys still forward ran him on into it, facing the plat he had waited
          // for). Outside its box already (within kCrushNear), straight away from it.
          const NavMover* cn = mover_of(s.movers, crush->ent);
          if (cn != nullptr) {
            const float nx = std::clamp(s.origin.x, cn->absmin.x, cn->absmax.x);
            const float ny = std::clamp(s.origin.y, cn->absmin.y, cn->absmax.y);
            if (nx != s.origin.x || ny != s.origin.y) {
              away = {s.origin.x - nx, s.origin.y - ny, 0};
            } else {
              // Inside it: out of its sides nearest first, the next one each time he is held
              // where he is (its legs, which the world's trace does not hold, wedged him by one
              // of them under bunk1's floor).
              const Vec3f sides[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
              const float gaps[4] = {cn->absmax.x - s.origin.x, s.origin.x - cn->absmin.x,
                                     cn->absmax.y - s.origin.y, s.origin.y - cn->absmin.y};
              int order[4] = {0, 1, 2, 3};  // by gap, ties in side order (the same everywhere)
              for (int i = 1; i < 4; i++)
                for (int j = i; j > 0 && gaps[order[j]] < gaps[order[j - 1]]; j--)
                  std::swap(order[j], order[j - 1]);
              const float v2 = s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y;
              p.crush_slow_s = v2 < kCrushSlow * kCrushSlow ? p.crush_slow_s + dt : 0;
              if (p.crush_slow_s > kCrushHeld_s) {
                p.crush_try++;
                p.crush_slow_s = 0;
              }
              away = sides[order[p.crush_try % 4]];
              // Held once: down on his knees and out, as a person does (bunk1's floor stalled on
              // him in its pit, his head under it with less room than the pit's rim is high).
              w.duck = p.crush_try > 0;
            }
          }
          w.yaw = p.yaw;
          const double rel =
              static_cast<double>(heading(away.x, away.y) - p.yaw) * (core::kPi / 180);
          w.forward = static_cast<float>(core::libm::cos(rel));
          w.side = static_cast<float>(-core::libm::sin(rel));
        }
        // In a pit under it with a rim over a step high all round (e3m6's lift: he ran along the
        // pit's side to the end of the map, its field held touched): out over the rim.
        leave_pit(p, s, way_lo, way_hi, w);
        because = "a mover in the way: stepping clear of it";
      } else if (let_out(p, s, l.mover, w)) {
        because = "a mover in the way: room for the one under it";
      } else if (const NavMover* shut = mover_of(s.movers, l.mover);
                 in != nullptr && shut != nullptr && !ridden(*in) && p.wait_s > kTouch_s &&
                 shut->absmin.x == in->absmin.x && shut->absmin.y == in->absmin.y &&
                 shut->absmin.z == in->absmin.z) {
        // A door still at its rest a beat on: one with no field round it opens only to a touch
        // (Quake's key doors: hip2m2's gold door, its key held, stood him in front of it for two
        // minutes). Walked into; a door that opens to no touch is barred after the wait as ever.
        w.forward = 1;
        because = "a door at its rest: walked into for a touch";
      }
      if (crush == nullptr && to_call_field(p, s, waited, w))
        because = "to the field that calls it";
      const NavMover* rest = mover_of(g.movers, l.mover);
      const bool door = rest == nullptr || !ridden(*rest);
      // A door away from its rest is open and still in the way: the way planned through the rest
      // of the doorway.
      const NavMover* now_m = mover_of(s.movers, l.mover);
      const bool open = door && rest != nullptr && now_m != nullptr &&
                        (now_m->absmin.x != rest->absmin.x || now_m->absmin.y != rest->absmin.y ||
                         now_m->absmin.z != rest->absmin.z);
      if (open && round_open_leaf(p, *now_m, dt)) {
        p.stats.barred++;
        replanned = true;
        replan(p, s);
        because = "waited too long at an open door: round its leaf";
      } else if ((door ? p.wait_s > p.set.wait_s
                       : p.wait_s > still_waits(p, rest) * p.set.wait_s && now_m != nullptr &&
                             now_m->absmin.x == p.wait_at.x && now_m->absmin.y == p.wait_at.y &&
                             now_m->absmin.z == p.wait_at.z) &&
                 !is_barred(p, l.mover)) {
        // A ridden mover too, still all the long wait: hip1m5's sinking pillar opens to a shot
        // fired from beyond it, so he stood at it for minutes.
        for (int32_t& slot : p.barred)
          if (slot < 0) {
            slot = l.mover;
            break;
          }
        p.stats.barred++;
        replanned = true;
        replan(p, s);
        because = "waited too long: barred";
      }
    } else if (l.kind == NavKind::grenade && !p.airborne) {
      // The grenade jump's start (pilot.hpp `grenade`).
      if (p.mode != PilotMode::grenade) {
        p.mode = PilotMode::grenade;
        p.best_s = t;
      }
      const GrenadeJumpSpec gj;
      Vec3f dir{B.x - A.x, B.y - A.y, 0};
      normalize(dir);
      w.yaw = unwrap(yaw_at(s.origin, B), p.yaw);
      if (p.grenade_s < 0) {
        const float d = across(s.origin, A);
        const float v = root_of(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
        // Slowing into the start from `kGrenadeSlow` off, and still anywhere within `kGrenadeNear`
        // of it (late hands coming in at a run overshoot a point and circle it); the stand is
        // taken from where the grenade really lies.
        if (d > kGrenadeNear) {
          w.yaw = unwrap(yaw_at(s.origin, A), p.yaw);
          w.forward = facing(w.yaw, p.yaw) * (d < kGrenadeSlow ? d / kGrenadeSlow : 1);
          because = "to a grenade jump's start";
        } else {
          w.pitch = l.pitch > 0 ? l.pitch : gj.pitch;
          const float off = wrap(yaw_at(s.origin, B) - p.yaw);
          if (s.onground && v < kGrenadeStill && (off < 0 ? -off : off) < kGrenadeAim &&
              s.grenade_ready) {
            w.attack = true;
            p.grenade_s = 0;
            const Vec3f at = s.world ? grenade_at(*s.world, s.origin, {w.pitch, wrap(p.yaw), 0},
                                                  gj.fuse, gj, msec)
                                     : s.origin;
            p.grenade_stand = at + dir * l.lead;
            p.grenade_yaw = wrap(yaw_at(s.origin, B));
            p.stats.grenade_jumps++;
            because = "a grenade jump: the grenade at the feet";
          } else {
            because = s.grenade_ready ? "lining up a grenade jump" : "a grenade jump: the launcher";
          }
        }
        // Never fired (walled off its start, the launcher never in hand): planned round.
        if (t - p.best_s > 2 * p.set.stuck_s) {
          missed_jump(p, {a, b, l.kind, l.time_s});
          missed_jump(p, {a, b, l.kind, l.time_s});
          replanned = true;
          replan(p, s);
          because = "a grenade jump never fired: planned round";
        }
      } else {
        p.grenade_s += dt;
        if (p.grenade_s < gj.fuse - gj.jump_before_s) {
          // The view kept on the target, stepped to the stand with the keys in its frame (a
          // person does not turn to walk a few units; late hands turning to a point circle it).
          w.yaw = unwrap(p.grenade_yaw, p.yaw);
          // A combo's view down at the grenade in time for the rocket on the jump.
          if (l.combo && p.grenade_s >= gj.fuse - kComboLook_s) w.pitch = kComboPitch;
          const ViewAxes ax = angle_vectors({0, p.yaw, 0});
          const Vec3f d{p.grenade_stand.x - s.origin.x, p.grenade_stand.y - s.origin.y, 0};
          const auto key = [&](float along) {
            const float k = along * kGrenadeStep / s.maxspeed;
            return k > 1 ? 1.f : k < -1 ? -1.f : k;
          };
          w.forward = key(dot(d, ax.forward));
          w.side = key(dot(d, ax.right));
          because = "to the stand past the grenade, the fuse burning";
        } else {
          w.forward = 1;
          w.jump = true;
          p.airborne = true;
          p.leap_s = p.clock_s;
          p.stats.jumps++;
          because = "the grenade jump: jump as the fuse runs out";
          if (l.combo) {
            // The combo's rocket down at the grenade as it bursts (the launcher in hand by now,
            // or the jump goes on without it and lands short: missed, the way round planned).
            w.pitch = kComboPitch;
            w.attack = s.rocket_ready;
            p.stats.combos += s.rocket_ready;
            because = s.rocket_ready ? "the combo: jump and the rocket on the grenade"
                                     : "the combo: jump, the launcher not yet in hand";
          }
        }
      }
    } else if (flies(l.kind) && p.airborne) {
      // Down in water short of a dry target (a gap over a pool: base2's, its bridge there only in
      // deathmatch) is landed short: swimming, he is never on the ground to land.
      const bool fell_in = s.waterlevel >= 2 && !node(g, b).wet && s.origin.z < B.z - kStepHeight;
      if (!s.onground && !fell_in) {
        p.mode = PilotMode::air;
        // STEERED IN THE AIR (pilot.hpp `air`): the aim the target, or near it the node after it
        // when the route walks on from there (the momentum carried round the corner it turns).
        Vec3f aim = B;
        if (l2 && (l2->kind == NavKind::walk || l2->kind == NavKind::drop) &&
            across(s.origin, B) < kAirCorner) {
          // A point a little past the target toward the next node: the landing stays on the
          // target, the velocity already turning the route's way.
          Vec3f on = node(g, after_next).origin - B;
          on.z = 0;
          const float len = root_of(on.x * on.x + on.y * on.y);
          if (len > 1) aim = B + on * (kAirPast / len);
        }
        if (l.kind == NavKind::jump) round_the_wall(s, node(g, a).origin, B, aim);
        const float vh = heading(s.velocity.x, s.velocity.y);
        const float view_off = wrap(p.yaw - vh);
        const float err = wrap(yaw_at(s.origin, aim) - vh);
        const float err_abs = err < 0 ? -err : err;
        if (l2 && l2->kind == NavKind::jump &&
            lands_to_turn(p, s, B, node(g, after_next).origin, msec, w)) {
          because = "in the air: braking for the landing, the next jump turns off";
        } else if (l.kind == NavKind::rocket && l.back && (view_off > 90 || view_off < -90)) {
          // The flip's view turning back to the target, strafing round the other way.
          w.yaw = unwrap(yaw_at(s.origin, B), p.yaw);
          flip_keys(w.yaw, view_when_keys_land(p, w.yaw, msec), w.forward, w.side);
          because = "in the flip: the view back to the target";
        } else if (p.set.air_home && l.kind == NavKind::jump &&
                   (p.harm_far || p.deep_jump || small_platform(p)) &&
                   fly_home(g.move, p, s, mid_landing(s, B), w)) {
          because = "in the air: the keys bringing the landing onto the target";
        } else if (p.set.air_home && l.kind == NavKind::jump &&
                   (p.harm_far || p.deep_jump || p.drop_jump) &&
                   fly_back(g.move, p, s, B, msec, w)) {
          because = "in the air: braking, the landing is past the ledge";
        } else if (!p.set.air_steer || speed < kAirSlow || err_abs > kAirGiveUp) {
          // Slow (straight up off a standing jump), or the aim behind (passed over it): the view
          // at the aim and forward, as the proof flew.
          w.yaw = unwrap(yaw_at(s.origin, aim), p.yaw);
          w.forward = 1;
          because = "in the air: toward the target";
        } else if (err_abs <= kAirHold) {
          // On the line: the view along the velocity, no key (nothing taken off the speed); in
          // an air with no cap on the wish (Quake II's), forward while the flight lands short.
          w.yaw = unwrap(vh, p.yaw);
          because = "in the air: on the line";
          if (air_carries(g.move) && air_short(g.move, s, B)) {
            w.forward = 1;
            because = "in the air: on the line, short of the target";
          }
        } else {
          // Off the line: the side key toward the turn (`air_strafe`), the view where its wish
          // lies, a few degrees behind the turn, never ahead of it (led into the turn by late
          // hands' lead, the side key's wish lay past 90 off the velocity and braked: on e1m4 a
          // jump over the slime fell from 302 units/s to a stop and dropped into it). The late
          // hands' view does not change the wish: its keys are turned under it.
          const AirStrafe st = air_strafe(vh, err, speed, g.move.air_wish_cap);
          w.yaw = unwrap(st.yaw, p.yaw);
          w.side = st.side;
          because = aim.x == B.x && aim.y == B.y ? "in the air: strafing onto the target"
                                                 : "in the air: strafing round the corner";
        }
      } else if (p.set.lift_off && p.clock_s - p.leap_s <= kLeapLiftOff_s) {
        // (`liftoff`) Not off the ground yet: the jump's key still on its way down. The jump
        // asked again, the run held on the way (a flip's keys under the view behind).
        p.mode = PilotMode::air;
        w.jump = true;
        w.yaw = p.yaw;
        if (l.kind == NavKind::rocket && l.back)
          flip_keys(yaw_at(s.origin, B), p.yaw, w.forward, w.side);
        else
          w.forward = 1;
        because = "the jump not off the ground yet";
      } else {
        // Landed, and not on the target (passed() would have moved on): plan again. A jump
        // landed short twice is not one this player makes: never planned again.
        p.stats.lost++;
        missed_jump(p, {a, b, l.kind, l.time_s});
        replanned = true;
        replan(p, s);
        because = "landed short";
      }
    } else if (leaps(l.kind) || (l2 && leaps(l2->kind) && l2->escape < 0 &&
                                 l.kind != NavKind::drop && runs_past(p, s, l.mover) &&
                                 (l2->stop < 0 || !mover_in_way(p, s, *l2, b, after_next)))) {
      // A jump: from this link's start, or (a walk into a jump's start) from the next one's; one
      // onto a platform that is away is waited for at its start (e4m4's: jumped into the sea).
      const bool on_it = leaps(l.kind);
      const Vec3f S = on_it ? A : B;
      const Vec3f T = on_it ? B : node(g, after_next).origin;
      const float v = on_it ? l.speed : l2->speed;
      const NavExtraLink jl = on_it ? NavExtraLink{a, b, l.kind, l.time_s}
                                    : NavExtraLink{b, after_next, l2->kind, l2->time_s};
      // FALLEN OFF THE RUN-UP (`underway`): well under the jump's start, or in water, it is not
      // made from here: plan again (the jump itself is not to blame).
      const bool dry_start = !node(g, on_it ? a : b).wet;
      const bool fallen =
          p.set.under_way && (p.mode == PilotMode::run_up || p.mode == PilotMode::jump) &&
          ((dry_start && s.waterlevel >= 2) || (s.onground && s.origin.z < S.z - kRunUpFallen));
      if (fallen) {
        p.stats.lost++;
        replanned = true;
        replan(p, s);
        because = "fallen off the run-up: planned again";
      } else {
        // (`giveup`) The same jump from the node beside (a plan again starts it there): its end
        // and kind, not its exact link.
        const bool same_try =
            p.set.give_up && p.try_to >= 0 && p.try_kind == jl.kind &&
            across(node(g, jl.to).origin, node(g, p.try_to).origin) <= kTryKin &&
            std::fabs(node(g, jl.to).origin.z - node(g, p.try_to).origin.z) <= kTryKin;
        if (!same_try && (jl.from != p.try_from || jl.to != p.try_to)) {
          p.try_kind = jl.kind;
          p.try_from = jl.from;
          p.try_to = jl.to;
          p.tries = 0;
        }
        const int32_t run_ups = p.stats.run_ups;
        const NavLink& jumped = on_it ? l : *l2;
        const bool flip = jumped.kind == NavKind::rocket && jumped.back;
        const float shot_pitch = jumped.pitch > 0 ? jumped.pitch
                                 : flip           ? p.set.rocket_back_pitch
                                                  : p.set.rocket_pitch;
        if (jumped.kind == NavKind::rocket) p.shot_pitch = shot_pitch;
        p.jump_held =
            on_it ? jump_out_of_step(p, s, l, a, b) : jump_out_of_step(p, s, *l2, b, after_next);
        bool jumped_now = approach_jump(p, s, S, T, v, w, target, because, flip, msec,
                                        jumped.kind == NavKind::jump, jumped.updraft);
        if (jumped_now && jumped.kind == NavKind::rocket && p.set.rocket_wait && !s.rocket_ready) {
          // (`rjready`) The launcher not up (or not ready to fire): no jump; run on, line up again.
          jumped_now = false;
          w.jump = false;
          because = "a rocket jump: the launcher not ready";
        }
        if (const char* held = landing_held(p, s, T, dt, jumped_now, w)) because = held;
        if (jumped_now) {
          // A rocket jump: the shot at the feet with the jump (its blast does the rest); the flip's
          // behind, down at the floor it runs off.
          if (jumped.kind == NavKind::rocket) {
            w.pitch = shot_pitch;
            w.attack = true;
            p.shot_now = true;
            p.shot_in_s = 0;
            because = flip ? "a flip: the shot behind with the jump"
                           : "a rocket jump: the shot at the feet with the jump";
            p.stats.rocket_jumps++;
            if (flip) p.stats.flips++;
          }
          p.stats.jumps++;
          if (!on_it) advance(p, s);
          p.airborne = true;
          p.leap_s = p.clock_s;
          p.mode = PilotMode::air;
        } else if (p.stats.run_ups != run_ups && ++p.tries >= kRunUpTries) {
          // Lined up again and again and never off (walled in, the line never held): not his jump.
          missed_jump(p, jl);
          missed_jump(p, jl);
          p.tries = 0;
          replanned = true;
          replan(p, s);
          because = "a jump never made: planned round";
        }
      }
    } else {
      if (p.mode == PilotMode::wait || p.mode == PilotMode::run_up || p.mode == PilotMode::jump ||
          p.mode == PilotMode::swim)
        p.mode = PilotMode::walk;
      // (`board_free`) Onto a moving platform standing at its stop (no mover in the way): the walk
      // the move proved, crack and all, is left to the keys.
      if (p.set.board_free && (boards_platform(g, l, a, b) || leaves_platform(p, s, l, a, b)))
        p.brink_free = true;
      // The harm itself, where the nav kept the only way off (`nav_close_harm`): waded. The same
      // for a proved walk through slime at the ankles, from a step before it on: the guard held him
      // a step short of the one link that goes in (e4m5's lift in a slime pool: eight minutes).
      if (nav_harm_at(g, b) || wades_over(p, s, l, node(g, a).origin, B) ||
          (l2 != nullptr && across(s.origin, B) < kWadeNear &&
           wades_over(p, s, *l2, B, node(g, after_next).origin)) ||
          drop_clears_harm(p, s, l, node(g, a).origin, B) ||
          (l.teleport && across(draft_middle(g, A), A) > 0))  // (into the hole a draught rises by)
        p.brink_free = true;
      // (`liplook`) Near lava or slime the look runs `lip_look_s` ahead at the run's speed: a
      // corner by the edge turned early, inside it, not overshot over the edge.
      float look = p.set.look;
      if (p.set.lip_look_s > 0 && nav_harm_near(*p.g, s.origin, kLipNear)) {
        const float run = across({}, s.velocity) * p.set.lip_look_s;
        if (run > look) look = run;
      }
      const Vec3f aim = via_aim(p, s, ahead, look, pursue(p, ahead, look));
      target = lane_target(p, dt, t, aim);
      const bool foreseeing = p.set.ahead && s.world != nullptr && s.onground;
      if (foreseeing) target = aim_clear(p, *s.world, s.origin, ahead, aim, target);
      note_fall(p, s, l, l2);
      const float eased = eased_pace(p, s, l, l2);
      p.ledge = eased < 1 && p.set.fall_walk > 0;
      if (p.ledge && s.onground) p.ledge_s = p.clock_s;
      if (p.ledge)  // its corners turned at, not cut
        // (Where a ride or a jump goes to is no corner of the way: mine4's lift ends 736 off across
        // its pit; hangar2's jump off a ferry, walked at from the middle of it, over its side.)
        target = corner_target(s, B,
                               l2 != nullptr && l2->kind != NavKind::ride && !leaps(l2->kind)
                                   ? node(g, after_next).origin
                                   : B);
      if (p.set.rim_mid && s.onground && s.world != nullptr && l.kind == NavKind::walk)
        target = mid_floor(p, *s.world, s.origin, target);
      // At the lip of a way down past harm he looks where he comes down: with the view kept off the
      // lava the way was never proved from there, and the brink's guard held him (e1m8's top: two
      // minutes of every run).
      if (s.onground && l.kind == NavKind::drop && drop_by_harm(p, s, l, node(g, a).origin, B))
        target = B;
      // A player standing on the way (`ahead_bodies`): round him; no room: wait, then walk at him.
      Vec3f round;
      const bool body = foreseeing && p.set.ahead_bodies &&
                        body_on_way(*s.world, s.origin, target, s.others, round) &&
                        !walks_at_body(p, across(round, s.origin) < 1);
      const bool wait_body = body && across(round, s.origin) < 1;
      if (body && !wait_body) target = round;
      target = slid_with(p, s.origin, target);
      if (across(ahead, target) > 1) w.yaw = unwrap(yaw_at(ahead, target), p.yaw);
      w.forward = wait_body ? 0.f : facing(w.yaw, p.yaw);
      // Stepping back onto the line before a narrow mouth: slower the nearer, or the run takes him
      // past it, and back past it (jail5's doorway: 280 s to and fro before it).
      if (foreseeing && !body && onto_line(p, s.origin, ahead, target))
        w.forward *= std::clamp(across(s.origin, target) / kOntoLine, kSlowest, 1.f);
      bool fall_seen = false;
      const WalkWay seen = foreseeing && !p.floor_slides()
                               ? foresee(p, s, target, B, w, why, fall_seen)
                               : WalkWay::pursue;
      // Slowing into the goal (late hands run past a small top and off it, or orbit it).
      const float d = across(ahead, node(*p.g, p.route.back()).origin);
      if (d < p.set.look) w.forward *= d < p.set.look * kBrake ? kBrake : d / p.set.look;
      // (`liftbrake`) The next link boards a lift not there (away from its rest, or on its way):
      // the keys let go within the run's stop of its edge, so the pilot waits there, not in its
      // empty shaft (dm2's RA lift: run into at 390 units/s, ~4 % of the bots' time waited there,
      // in the shaft under it as it came down onto them and went back up).
      bool lift_brake = false;
      const bool rim = l2 != nullptr && drops_to_platform(p, *l2);
      if ((p.set.lift_brake || rim) && s.onground && l2 != nullptr && l2->mover >= 0 &&
          mover_in_way(p, s, *l2, b, after_next) && !leaves_platform(p, s, a, b)) {
        const float v = root_of(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
        // A moving platform stepped down onto off a rim (e2m4's ring over the pit) is waited for a
        // step back from it: at the rim the brink's guard sent him back, again and again.
        if (across(s.origin, B) < v * kLiftStop_s + (rim ? kRimStopPad : kLiftStopPad)) {
          w.forward = 0;
          w.side = 0;
          lift_brake = p.lift_braked = true;
        }
      }
      bool drop_home = false;
      if (!s.onground && s.waterlevel == 0 && !p.airborne) {
        // Down onto a narrow place beside lava: his speed reckoned with, not the way there alone.
        drop_home = p.set.air_home && l.kind == NavKind::drop && drops_by_harm(p, s, B) &&
                    fly_home(g.move, p, s, B, w);
        p.walk_air = !drop_home;
        p.walk_air_yaw = yaw_at(s.origin, target);
        if (p.walk_air) steer_off_harm(p, s, target, w);
      }
      because = drop_home                 ? "falling: the keys bringing the landing onto the target"
                : lift_brake              ? "a lift not there ahead: braking short of it"
                : wait_body               ? "a player standing in the way: waiting for him"
                : body                    ? "a player standing in the way: round him"
                : seen != WalkWay::pursue ? walk_way_because(seen, fall_seen)
                : l.kind == NavKind::drop ? "walking off the edge"
                                          : "walking the route";
      // (`lipwalk`) Along a lip, and onto one, at a walk's pace: a run cuts a beam's corners and
      // falls off.
      const bool lip_walk = eased < 1;
      w.forward *= eased * drop_pace(p, s, a, b) * drop_ahead(p, s, b, l2 ? after_next : -1);
      // Slowed for two reasons at once, or for one much, never under what moves a body from a
      // stand: the ground's friction holds a wish under some 60 units/s where it is (fact2's
      // ledge, a step back onto the line before a deep drop: he stood on it for five minutes).
      if (s.onground && w.forward > 0 && w.forward < kStirs && speed < kStirs * s.maxspeed)
        w.forward = kStirs;
      if (fall_onto(p, s, w)) because = "falling: onto the ledge below";
      if (hop_on(p, s, w)) because = "out of the pocket: onto its rim";
      if (hangs_on_ladder(s, B)) w.jump = true, because = "hanging on a ladder: up off it";
      // (`walkmash`) A full run on dry ground, nothing ahead to brake for: forward and a strafe
      // key swapped every `mash_s`, the wish 45 degrees off the run on either side, so the ground
      // builds the speed past the run's (people spend a quarter of their time on the ground at
      // 320-360 units/s, where forward alone holds 320).
      if (p.set.walk_mash && s.onground && s.waterlevel == 0 && w.forward >= 0.99f &&
          seen == WalkWay::pursue && !body && !lift_brake && !lip_walk && l.kind != NavKind::drop &&
          !nav_harm_near(*p.g, s.origin, p.set.lip_walk > 0 ? kMashClear : kLipNear)) {
        if (p.clock_s - p.mash_at >= p.set.mash_s) {
          p.mash_side = static_cast<int8_t>(-p.mash_side);
          p.mash_at = p.clock_s;
        }
        // The keys, not the wish: a keyboard presses W and this side whole while the view lies
        // along the run (shooterbots/keyboard.cpp); turned under a view off it, the wish would be
        // one strafe key alone.
        p.curve_keys = p.mash_side;
        if (p.curve_keys_last == kNoCurveKeys) p.mash_from = p.clock_s;  // (`mashstart`)
        p.stats.mashed++;
      }
      // A flip ahead within its turn: turning round into it already, strafing along the route.
      float back = 0;
      float flip_v = 0;
      if (flip_ahead(p, s, back, flip_v) && d_to_flip(p, s) <= flip_v * flip_lead_s(p) + 2) {
        const float way = w.yaw, share = w.forward;
        w.yaw = unwrap(back, p.yaw);
        flip_keys(way, view_when_keys_land(p, w.yaw, msec), w.forward, w.side);
        w.forward *= share;
        w.side *= share;
        because = "turning round into a flip";
      }
    }

    // STUCK and LOST, on the ground while moving under its own legs (or swimming a walk).
    const bool swimming_walk =
        p.set.floor_swim && s.waterlevel >= 2 && !s.onground && p.mode == PilotMode::walk;
    const bool fallen_walk = p.set.under_way && s.onground && p.mode == PilotMode::walk;
    if (!replanned && (swimming_walk || fallen_walk) && p.k + 1 < p.route.size() &&
        std::min(node(g, p.route[p.k]).origin.z, node(g, p.route[p.k + 1]).origin.z) - s.origin.z >
            p.set.lost_under) {
      p.stats.lost++;
      replanned = true;
      replan(p, s);
      because = swimming_walk ? "in the water under the way: plan again"
                              : "fallen under the way: plan again";
    }
    if (!replanned && (s.onground || swimming_walk) &&
        (p.mode == PilotMode::walk || p.mode == PilotMode::jump || p.mode == PilotMode::run_up)) {
      const float d = across(s.origin, target);
      if (d < p.best - 0.5f) {
        p.best = d;
        p.best_s = t;
      } else if (hop_out(p, s, t, w)) {
        because = "in a pocket under the way: jump out";
      } else if (t - p.best_s > p.set.stuck_s) {
        p.stats.stuck++;
        // No nearer on the way to a jump (its run-up walled in): a miss of that jump.
        if (leaps(l.kind))
          missed_jump(p, {a, b, l.kind, l.time_s});
        else if (l2 && leaps(l2->kind))
          missed_jump(p, {b, after_next, l2->kind, l2->time_s});
        replan(p, s);
        because = "no nearer: plan again";
      } else if (p.k + 1 < p.route.size() &&
                 off_segment(s.origin, node(g, p.route[p.k]).origin,
                             node(g, p.route[p.k + 1]).origin) > p.set.lost) {
        p.stats.lost++;
        replan(p, s);
        because = "off the way: plan again";
      }
    }
  }

  if (why) {
    why->decide("link");
    why->fact("k", static_cast<double>(p.k));
    why->fact("speed", static_cast<double>(speed));
    why->fact("onground", s.onground ? 1 : 0);
    if (p.k + 1 < p.route.size()) {
      const NavLink* l = link_of(g, p.route[p.k], p.route[p.k + 1]);
      why->fact("kind", l ? static_cast<double>(l->kind) : -1);
      why->fact("to", static_cast<double>(p.route[p.k + 1]));
      why->fact("dist", static_cast<double>(across(s.origin, node(g, p.route[p.k + 1]).origin)));
    }
    why->choose(pilot_mode_name(p.mode), because);
  }
  // A moving platform's link on the route's next steps: its lip is where the platform stops
  // (boarded at a step, waited for), never jumped off (dm2's high mega's ledge: a hop's lip jump
  // flew off it into the lava with the platform away).
  const bool was_jump = w.jump;
  bool platform_ahead = false;
  for (size_t q = p.k; q + 1 < p.route.size() && q < p.k + 8 && !platform_ahead; q++) {
    const NavLink* pl = link_of(g, p.route[q], p.route[q + 1]);
    platform_ahead = pl != nullptr && pl->stop >= 0;
  }
  if (wait_off_lip(p, s, w)) because = "waiting at a lip: stopped, and back from it";
  hold_rim(p, s, dt, w);
  if (lifted_off_his_way(p, s, dt)) {
    w.forward = w.side = 0;
    w.jump = false;
    because = "a lift going up under him, his way below: held";
  }
  if (land_brake_on(p, s, w)) because = "landed: braking on a short ledge";
  if (hop_the_belt(p, s, dt, platform_ahead, w)) because = "carried back by the ground: a hop";
  // AT A LIP (`lipjump`): a hop on the ground about to run off its floor jumps there: a person
  // never runs off a lip without the jump (it carries him furthest; on a trick map, across).
  if (platform_ahead && s.world != nullptr && p.mode == PilotMode::hop && s.onground && w.jump &&
      lip_ahead(*s.world, s.origin, s.velocity, msec)) {
    w.jump = false;
    because = "a moving platform's lip ahead: no jump off it";
  } else if (p.set.lip_jump && p.mode == PilotMode::hop && s.onground && !w.jump &&
             !p.jump_pressed && !platform_ahead && s.world != nullptr && speed > kLipSpeed &&
             lip_ahead(*s.world, s.origin, s.velocity, msec) && !deep_drop_here(p, s)) {
    w.jump = true;
    because = "at a lip: jump";
    p.stats.lip_jumps++;
    p.lip_pressed_s = p.clock_s;
    p.lip_yaw = lip_crossing(*s.world, s.origin, heading(s.velocity.x, s.velocity.y),
                             route_heading(p, s.origin, heading(s.velocity.x, s.velocity.y)));
  } else if (p.set.lip_jump && p.mode == PilotMode::hop && s.onground && w.jump &&
             !p.jump_pressed && !p.gap_flight && !p.forecasting && s.world != nullptr &&
             speed > kSlow) {
    // A HOP THAT FALLS: a hop's jump whose flight (forward along the run) comes down under the
    // floor it leaves, into a pit beside the way, is not pressed: run on (unless the lip is here).
    MoveSettings move = p.g->move;
    move.maxspeed = s.maxspeed;
    const Vec3f aim{s.origin.x + s.velocity.x, s.origin.y + s.velocity.y, s.origin.z};
    // `pilotcast`: flown by a copy of the pilot (its strafe, its view, its hands), not forward.
    const JumpFlight f = p.set.pilot_cast
                             ? hop_cast(p, s, msec)
                             : fly_jump(*s.world, move, s.origin, s.velocity, aim, msec);
    const bool drop = deep_drop_here(p, s);
    const bool lip = lip_ahead(*s.world, s.origin, s.velocity, msec) && !drop;
    if (drop) {
      w.jump = false;
      because = "the way's drop ahead: stepped off, not jumped";
    } else if ((!f.landed || f.end.z < s.origin.z - kStepHeight - 8) && !lip) {
      w.jump = false;
      because = "a hop that falls in a pit: run on";
    } else if (lip && speed > kLipSpeed) {
      // A hop's own jump at a lip: flown across the pit as a lip's jump is.
      p.lip_pressed_s = p.clock_s;
      p.lip_yaw = lip_crossing(*s.world, s.origin, heading(s.velocity.x, s.velocity.y),
                               route_heading(p, s.origin, heading(s.velocity.x, s.velocity.y)));
    }
  }
  if (p.set.hop_harm && w.jump && p.mode == PilotMode::hop && !p.gap_flight && !p.forecasting &&
      hop_into_harm(p, s, msec)) {
    w.jump = false;
    because = "a hop into lava or slime: run on";
  }
  // A hop's jump thought better of: its key too, wanted a while after it is asked for.
  p.no_jump = p.set.hop_harm && p.mode == PilotMode::hop && !w.jump && was_jump;
  // IN AN UPDRAFT: carried up on a jump into one faster than any jump rises (e3m5's air tube),
  // held over where the link starts (an updraft's middle, map_nav.cpp's `push_links`). Steered
  // for the landing at once, he rose by the tube's wall, and at its top the side draft over the
  // opening caught him below it and held him to the roof for the whole map: up out of it first.
  if (!s.onground && s.velocity.z > kUpdraft && p.mode != PilotMode::idle &&
      p.mode != PilotMode::arrived && p.k + 1 < p.route.size()) {
    const NavLink* ul = link_of(*p.g, p.route[p.k], p.route[p.k + 1]);
    if (ul != nullptr && ul->updraft) {
      const Vec3f a = node(*p.g, p.route[p.k]).origin;
      const float dx = a.x - s.origin.x, dy = a.y - s.origin.y;
      w.forward = 0;
      w.side = 0;
      if (dx * dx + dy * dy > kUpdraftHeld * kUpdraftHeld) {
        const double rel = static_cast<double>(heading(dx, dy) - p.yaw) * (core::kPi / 180);
        w.forward = static_cast<float>(core::libm::cos(rel));
        w.side = static_cast<float>(-core::libm::sin(rel));
      }
      because = "in an updraft: up first";
    }
  }
  p.because = because;

  // Through the hands.
  const double wanted[4] = {w.yaw, w.forward, w.side, w.jump ? 1.0 : 0.0};
  double pressed[4];
  static constexpr const char* kNames[3] = {"yaw", "forward", "side"};
  ai::record_intent(why, kNames, std::span<const double>(wanted, 3));
  p.hands.step(wanted, pressed);
  for (int i = 0; i < 3; i++) {
    p.wanted[i] = wanted[i];
    p.pressed[i] = pressed[i];
  }
  p.yaw = static_cast<float>(pressed[0]);
  MoveCmd c;
  c.msec = static_cast<uint8_t>(msec);
  c.angles = {quantize_angle(w.pitch), quantize_angle(wrap(p.yaw)), 0};
  c.forward = quantize_axis(static_cast<float>(pressed[1]) * s.maxspeed);
  c.side = quantize_axis(static_cast<float>(pressed[2]) * s.maxspeed);
  if (w.duck) c.up = quantize_axis(-s.maxspeed);  // down: ducked (a game that ducks)
  p.jump_pressed = pressed[3] > 0.5;
  c.buttons =
      static_cast<uint8_t>((p.jump_pressed ? kButtonJump : 0) | (w.attack ? kButtonAttack : 0));
  return c;
}

}  // namespace ge::shooterbots
