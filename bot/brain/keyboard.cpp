// A fighter's keyboard (keyboard.hpp): the bindings and times by skill, the wish as a key set, the
// command built from the keys held.
//
// ge:summary A fighter's keyboard: bindings by skill, the key set, the command from the keys
// ge:keywords keyboard keys key-set bindings weapon-key tap fighter_keyboard
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_footwork_test.cpp
#include "bot/brain/keyboard.hpp"

#include <cmath>

#include "ai/keys.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/usercmd.hpp"
#include "shooter/world.hpp"
#include "shooterbots/traits.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

namespace ai = ge::ai;

// The actions: the four move keys, the jump, the weapons 1 to 8 (impulse = action - kWeapon1 + 1).
enum Act : uint8_t { kFwd, kBack, kLeft, kRight, kJump, kWeapon1 };
constexpr float kAirKeysFrom = 100;  // the keys in the air: at this speed or more, units/s
constexpr double kAirBrake = 100;    // a wish further off the velocity than this brakes, degrees
constexpr float kPressMin = 0.3f;    // in the air, a wish under this share of a run: no key
constexpr float kCreep = 0.03f;      // on the ground, a wish under this share: no key
constexpr double kHold = 4;          // the set held until the wish is this far past its edge, deg
constexpr float kKeySpeed = 400;     // a key's axis, units/s (cl_forwardspeed)
constexpr double kFull = 0.9;        // a wish of this share of a run or more is held, not feathered
constexpr double kBand = 12;         // feathering's band round the speed wished, units/s
constexpr double kSlide = 40;        // and the whole speed past the wished by this lets go, units/s
constexpr double kJumpLatch_s = 0.15;  // a jump asked for is wanted this long until its key lands
constexpr double kCounterOn = 60;    // `counter`: the body this far off the velocity wished presses
constexpr double kCounterOff = 25;   // and this near it lets go, units/s
constexpr double kSteer = 0.02;      // the steering's tally past this changes the set, set-seconds
constexpr double kSteerEdge = 0.08;  // a wish this near a set (a share of 45 degrees) is that set
constexpr double kCurveView = 20;    // a pilot's curve held while the view is this near its, deg
constexpr double kMashView =
    25;  // (`walkmash`) the mash pressed while the view is this near the run, deg
constexpr double kMashFrom = 100;  // and the run at least this fast, units/s
// `brinkkeys`: looked for within this of a harm node lower down (units); a key's step (units: a
// fifth of a second at a run, the box past an edge by its half-width from 48 back);
// the run looked along this long (s), no further than this (units), from this speed (units/s).
constexpr float kBrinkNear = 192;
constexpr float kBrinkStep = 64;
// Held off every key of his way this long, standing (s): he looks and goes on in steps this short
// for a while (units, s). City1's way over its trap floor turns onto a ledge down beside the pit:
// he stood at the rim for minutes, a whole step from it ending in the pit.
constexpr double kBrinkHeld_s = 1;
constexpr double kBrinkInch_s = 2;
constexpr float kBrinkStands = 20;  // slower than this he stands, units/s
constexpr float kBrinkInch = 32;
constexpr float kBrinkMoat = 40;   // a step longer than this is looked along too, units
constexpr float kBrinkProbe = 8;   // every this far
constexpr float kBrinkCrack = 16;  // and a crack this wide is walked over
constexpr float kBrinkRun_s = 0.25f;
constexpr float kBrinkRunMost = 80;
constexpr float kBrinkRunMin = 60;
constexpr double kWeaponWait_s = 0.8;  // a weapon's key waits this long at most by an edge, s

uint32_t bit(int a) { return 1u << static_cast<uint32_t>(a); }

ai::KeyLayout layout_of(sb::AimSkill tier) {
  ai::KeyLayout l;
  l.bind[kFwd] = ai::Key::w;
  l.bind[kBack] = ai::Key::s;
  l.bind[kLeft] = ai::Key::a;
  l.bind[kRight] = ai::Key::d;
  l.bind[kJump] = ai::Key::space;
  l.home = {ai::Key::shift, ai::Key::a, ai::Key::w, ai::Key::d, ai::Key::space};
  constexpr ai::Key kRow[8] = {ai::Key::n1, ai::Key::n2, ai::Key::n3, ai::Key::n4,
                               ai::Key::n5, ai::Key::n6, ai::Key::n7, ai::Key::n8};
  for (size_t w = 0; w < 8; w++) l.bind[kWeapon1 + w] = kRow[w];
  if (tier == sb::AimSkill::novice) return l;
  // The nailguns, the launchers and the arc on the keys round the hand: 5 F, 6 R, 7 Q, 8 E.
  l.bind[kWeapon1 + 4] = ai::Key::f;
  l.bind[kWeapon1 + 5] = ai::Key::r;
  l.bind[kWeapon1 + 6] = ai::Key::q;
  l.bind[kWeapon1 + 7] = ai::Key::e;
  if (tier == sb::AimSkill::average) return l;
  l.bind[kJump] = ai::Key::mouse2;
  l.bind[kWeapon1 + 2] = ai::Key::space;
  return l;
}

ai::KeyTiming timing_of(double moves) {
  ai::KeyTiming t;
  t.press_lo = sb::scale(moves, {0.025, 0.015, 0.01, 0.008});
  t.press_hi = sb::scale(moves, {0.07, 0.045, 0.03, 0.025});
  t.release_lo = sb::scale(moves, {0.02, 0.012, 0.01, 0.008});
  t.release_hi = sb::scale(moves, {0.06, 0.04, 0.03, 0.025});
  t.long_p = sb::scale(moves, {0.05, 0.03, 0.02, 0.015});
  t.travel_s = sb::scale(moves, {0.08, 0.06, 0.05, 0.045});
  t.tap_s = sb::scale(moves, {0.09, 0.07, 0.06, 0.055});
  t.shift_s = sb::scale(moves, {0.25, 0.18, 0.15, 0.13});
  return t;
}

double wrap(double deg) {
  while (deg > 180) deg -= 360;
  while (deg < -180) deg += 360;
  return deg;
}

// THE KEYS IN THE AIR NEVER BRAKE a wish that does not: of the eight sets the one nearest a wish
// across the velocity can lie behind it (S with the side key), and a flight over a pit was stopped
// dead by it and fell in (e2m5's jump over the slime, 270 units/s to 30). The set a step nearer the
// velocity then, as a person in a strafe leaves S alone.
int air_set(int set, const sh::MoveCmd& cmd, sh::Vec3f velocity) {
  const float speed2 = velocity.x * velocity.x + velocity.y * velocity.y;
  if (speed2 < kAirKeysFrom * kAirKeysFrom) return set;
  const double deg = 180.0 / ge::core::kPi;
  // The velocity's way clockwise of the view, as the sets are counted.
  const double way = wrap(cmd.angles.y - ge::core::libm::atan2(velocity.y, velocity.x) * deg);
  const double wish = wrap(ge::core::libm::atan2(cmd.side, cmd.forward) * deg - way);
  const double off = wrap(set * 45.0 - way);
  if (std::fabs(wish) > kAirBrake || std::fabs(off) <= kAirBrake) return set;
  return (set + (off > 0 ? 7 : 1)) % 8;
}

// `brinkkeys`: the movement keys of `want` near lava or slime (keyboard.hpp `KeysNear`): one whose
// `step` under the view ends over it let go of; a run carried over it within a quarter second
// answered with the keys against the run (the set nearest its back).
uint32_t keys_off_brink(const KeysNear& n, const sh::MoveCmd& cmd, sh::Vec3f velocity,
                        uint32_t want, bool moats, float step) {
  if (n.world == nullptr || n.g == nullptr || !sb::nav_harm_near(*n.g, n.origin, kBrinkNear))
    return want;
  // Already in it (fallen in, knocked in): no brink left to keep off, every key a way out. Held
  // off the brink there, a bot in e1m4's slime pit pressed nothing for the last ten minutes.
  const int in = sh::water_contents(*n.world, {n.origin.x, n.origin.y, n.origin.z - 22});  // feet
  if (in == sh::kContentsSlime || in == sh::kContentsLava) return want;
  const double yaw = cmd.angles.y * (ge::core::kPi / 180.0);
  const float fx = static_cast<float>(ge::core::libm::cos(yaw)),
              fy = static_cast<float>(ge::core::libm::sin(yaw));
  const sh::Vec3f o = n.origin;
  const auto falls = [&](float dx, float dy, float d) {
    const sh::Vec3f to{o.x + dx * d, o.y + dy * d, o.z};
    if (sb::nav_falls_in_harm(*n.world, o, to) && !sb::nav_on_mover_top(n.movers, to)) return true;
    // (`thinfloor`) The far side of a moat stands dry: the pit before it. A crack no wider than
    // kBrinkCrack is walked over (e3m6's basin, two floors that meet at a corner).
    if (!moats || d <= kBrinkMoat) return false;
    int wet = 0;  // probes on end over the pit
    for (int k = 1; static_cast<float>(k) * kBrinkProbe < d; k++) {
      const float q = static_cast<float>(k) * kBrinkProbe;
      const sh::Vec3f at{o.x + dx * q, o.y + dy * q, o.z};
      const bool pit =
          sb::nav_falls_in_harm(*n.world, o, at) && !sb::nav_on_mover_top(n.movers, at);
      wet = pit ? wet + 1 : 0;
      if (static_cast<float>(wet) * kBrinkProbe > kBrinkCrack) return true;
    }
    return false;
  };
  // Each key's step: forward along the view, right a quarter turn clockwise of it.
  const struct {
    int act;
    float dx, dy;
  } steps[4] = {{kFwd, fx, fy}, {kBack, -fx, -fy}, {kRight, fy, -fx}, {kLeft, -fy, fx}};
  for (const auto& s : steps)
    if ((want & bit(s.act)) != 0 && falls(s.dx, s.dy, step)) want &= ~bit(s.act);
  const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
  if (speed > kBrinkRunMin) {
    const float ahead = speed * kBrinkRun_s < kBrinkRunMost ? speed * kBrinkRun_s : kBrinkRunMost;
    const float vx = velocity.x / speed, vy = velocity.y / speed;
    if (falls(vx, vy, ahead)) {
      // The back of the run under the view: its set (0 forward, clockwise by 45 degrees).
      const float bf = -(vx * fx + vy * fy), bs = -(vx * fy - vy * fx);
      double ang = ge::core::libm::atan2(bs, bf) * (180.0 / ge::core::kPi);
      if (ang < 0) ang += 360;
      const int set = static_cast<int>(std::floor(ang / 45 + 0.5)) % 8;
      want &= ~(bit(kFwd) | bit(kBack) | bit(kLeft) | bit(kRight));
      if (set == 7 || set == 0 || set == 1) want |= bit(kFwd);
      if (set >= 1 && set <= 3) want |= bit(kRight);
      if (set >= 3 && set <= 5) want |= bit(kBack);
      if (set >= 5 && set <= 7) want |= bit(kLeft);
    }
  }
  return want;
}

}  // namespace

void key_hand_init(KeyHand& k, uint8_t moves, uint32_t seed) {
  k.board =
      ai::Keyboard(layout_of(sb::tier_of(moves)), timing_of(moves), seed * 2654435789u + 4242u);
  k.set = -1;
}

void fighter_keyboard_init(Fighter& f, uint8_t moves, uint32_t seed) {
  key_hand_init(f.keys, moves, seed);
}

void fighter_keyboard(Fighter& f, sh::MoveCmd& cmd, sh::Vec3f velocity, bool onground, bool brinked,
                      sh::Vec3f origin) {
  const sb::Pilot& p = f.bot.pilot.pilot;
  int8_t curve = sb::kNoCurveKeys;
  // The pilot's curve, while the command is still the pilot's: a hop's (no aim takes the view in
  // one), its view the pilot's heading followed within a hand's lag, the brink guard not in it.
  if (p.curve_keys != sb::kNoCurveKeys && p.mode == sb::PilotMode::hop && !brinked &&
      std::fabs(wrap(static_cast<double>(cmd.angles.y) - p.yaw)) < kCurveView)
    curve = p.curve_keys;
  // (`walkmash`) A walk's mashed keys, either side of the way he wants to run, while he runs that
  // way: with the view along the run W and a side key, with it held off to a side (a doorway looked
  // through) the keys 45 degrees either side of the wish. W along the view then ran him off his
  // way (e1m5: 60 units, onto the plate his route went round). Not over keys that no longer run
  // on: backing off a fiend he was running at, he mashed W into its claws. Nor over the way out of
  // a mover's course: 45 degrees off it, mine4's exit was missed by a wall's width, the drill
  // behind.
  const double run = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
  // The wish, degrees clockwise off the view, and the key set it is nearest to.
  const double wish =
      ge::core::libm::atan2(static_cast<double>(cmd.side), cmd.forward) * (180.0 / ge::core::kPi);
  int about = 0;
  if (p.curve_keys != sb::kNoCurveKeys && p.set.walk_mash && !f.backing && !f.stepped_clear &&
      p.mode == sb::PilotMode::walk && !brinked && onground && run > kMashFrom &&
      std::fabs(wrap(static_cast<double>(cmd.angles.y) - wish -
                     ge::core::libm::atan2(velocity.y, velocity.x) * (180 / ge::core::kPi))) <
          kMashView) {
    curve = p.curve_keys;
    about = static_cast<int>(std::floor(wish / 45 + 0.5));
  }
  // The brink's keys on the ground, and in the air only where the feet are free (as the brink
  // guard's, fighter.cpp): a jump's flight is the pilot's own, and one over lava let go of its
  // keys lands in it (mintro's jump to the ledge over the pit fell short so). A capped air
  // (Quake's) is no exception: its cap is on the speed gained along the wish, not on the speed
  // lost, and the keys against the run braked hip2m3's jump over the lava cleft from 320 units/s to
  // a stop.
  const sb::PilotMode pm = p.mode;
  const bool free_feet = pm == sb::PilotMode::walk || pm == sb::PilotMode::strafe ||
                         pm == sb::PilotMode::hop || pm == sb::PilotMode::idle ||
                         pm == sb::PilotMode::arrived || pm == sb::PilotMode::wait;
  // Nor on a jump's run at its start (the nav proved it, over lava or not): the run at a jump over
  // a lava pit let go of W short of the start, and stood there for 50 s (Ground Zero's rmine1).
  // nor once the jump is asked for and its key still on the way down: the W let go of then cost the
  // run a fifth of its speed before it left the ground, and e2m5's jump over the slime fell short.
  bool at_jump = onground && (pm == sb::PilotMode::jump || pm == sb::PilotMode::air);
  // Nor on the walk's last steps to such a jump's start at the lip (a step of the guard's length
  // ends in the pit the jump crosses): e1m4's walk off the sunk gate t72 to the jump over the
  // slime let go of W there and walked to and fro on the gate to the end of the run.
  if (onground && pm == sb::PilotMode::walk && p.g != nullptr && p.k + 2 < p.route.size()) {
    const sb::NavLink* next = sb::pilot_parts::link_of(*p.g, p.route[p.k + 1], p.route[p.k + 2]);
    const sh::Vec3f st = p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].origin;
    const float dx = st.x - origin.x, dy = st.y - origin.y;
    if (next != nullptr && next->kind == sb::NavKind::jump &&
        dx * dx + dy * dy < kBrinkStep * kBrinkStep)
      at_jump = true;
  }
  // Nor on the last steps to the rim a moving platform standing under it is stepped down onto
  // from, and on that step (e2m4's ring over the pit: he let go of W there each time it came, till
  // it left).
  for (size_t k = p.k; onground && pm == sb::PilotMode::walk && p.g != nullptr && k < p.k + 2 &&
                       k + 1 < p.route.size();
       k++) {
    const sb::NavLink* l = sb::pilot_parts::link_of(*p.g, p.route[k], p.route[k + 1]);
    if (l == nullptr || l->kind != sb::NavKind::drop || l->mover < 0) continue;
    const sh::Vec3f rim = p.g->nodes[static_cast<size_t>(p.route[k])].origin;
    const float dx = rim.x - origin.x, dy = rim.y - origin.y;
    if (dx * dx + dy * dy < kBrinkStep * kBrinkStep &&
        sb::nav_on_mover_top(f.bot.pilot.now, p.g->nodes[static_cast<size_t>(l->to)].origin))
      at_jump = true;
  }
  if (p.no_jump) f.keys.jump_until = -1;
  // A CAMPAIGN'S WEAPON KEY WAITS while he moves by a pit's edge: the finger that lets go of S for
  // the launcher's key was a fifth of a second getting back to it, and mine4's shaft had him.
  const uint8_t asked = cmd.impulse;
  const bool by_edge = p.set.lip_walk > 0 && p.g != nullptr && run > kBrinkRunMin &&
                       (brinked || sb::nav_harm_near(*p.g, origin, kBrinkStep));
  if (asked >= 1 && asked <= 8) f.keys.weapon_later = asked;
  if (f.keys.weapon_later != 0) {
    const bool wait = by_edge && f.keys.weapon_held_s < kWeaponWait_s;
    f.keys.weapon_held_s = wait ? f.keys.weapon_held_s + cmd.msec / 1000.0 : 0;
    cmd.impulse = wait ? uint8_t{0} : f.keys.weapon_later;
    if (!wait) f.keys.weapon_later = 0;
  }
  const KeysNear near{f.bot.pilot.world, p.g, origin, f.bot.pilot.now};
  press_keys(f.keys, f.features, cmd, velocity, onground, curve,
             (onground || free_feet) && !p.brink_free && !at_jump ? &near : nullptr, about);
}

void press_keys(KeyHand& keys, const sb::Features& features, sh::MoveCmd& cmd, sh::Vec3f velocity,
                bool onground, int8_t curve, const KeysNear* near, int about) {
  // The wish's key set: 0 forward, clockwise by 45 degrees (side positive is right).
  const double fw = cmd.forward, sd = cmd.side;
  keys.wish_forward = cmd.forward;
  keys.wish_side = cmd.side;
  const double m = std::sqrt(fw * fw + sd * sd) / 320.0;
  int set = -1;
  const bool held_curve = features[sb::Feature::curvekeys] && curve != sb::kNoCurveKeys;
  if (held_curve) {
    set = (about + (curve > 0 ? 1 : curve < 0 ? -1 : 0) + 8) % 8;  // of 0: W+D, W+A, W
    keys.steer = 0;
  } else if (m >= (onground ? kCreep : kPressMin)) {
    double ang = ge::core::libm::atan2(sd, fw) * (180.0 / ge::core::kPi);
    if (ang < 0) ang += 360;
    if (features[sb::Feature::keysteer]) {
      // STEERED BY TAPS: the two sets either side of the wish, the further one tapped in for its
      // share of the time (a tally of the way wished less the way pressed: past `kSteer` the other
      // set), so the way pressed over a few taps is the wish's, as a person nudges W with D.
      const double lo_f = std::floor(ang / 45);
      const int lo = static_cast<int>(lo_f) % 8, hi = (lo + 1) % 8;
      double part = ang / 45 - lo_f;
      if (part < kSteerEdge) part = 0;
      if (part > 1 - kSteerEdge) part = 1;
      bool on_hi = keys.set == hi || (keys.set != lo && part >= 0.5);
      if (keys.set != lo && keys.set != hi) keys.steer = 0;
      keys.steer += (part - (on_hi ? 1.0 : 0.0)) * (cmd.msec / 1000.0);
      if (keys.steer > kSteer) on_hi = true;
      if (keys.steer < -kSteer) on_hi = false;
      keys.steer = std::fmax(-2 * kSteer, std::fmin(2 * kSteer, keys.steer));
      set = on_hi ? hi : lo;
    } else {
      set = static_cast<int>(std::floor(ang / 45 + 0.5)) % 8;
      if (keys.set >= 0 && std::fabs(wrap(ang - keys.set * 45.0)) <= 22.5 + kHold) set = keys.set;
    }
  }
  if (set >= 0 && !onground && !held_curve) set = air_set(set, cmd, velocity);
  keys.set = set;
  // Feathering a wish short of a run on the ground: on under the speed wished, off over it.
  if (set >= 0 && onground && m < kFull && !held_curve) {
    const double yaw = cmd.angles.y * (ge::core::kPi / 180.0);
    const double cy = ge::core::libm::cos(yaw), sy = ge::core::libm::sin(yaw);
    // The wish in the world: forward along the yaw, right a quarter turn clockwise of it.
    const double wx = fw * cy + sd * sy, wy = fw * sy - sd * cy;
    const double along = (velocity.x * wx + velocity.y * wy) / (m * 320.0);
    const double wished = m * 320.0;
    // The body's whole speed too: sliding off the wish (a set off the velocity gains speed across
    // it) the speed along it stays low while the body runs on, past the point it slows into.
    const double flat = std::sqrt(static_cast<double>(velocity.x) * velocity.x +
                                  static_cast<double>(velocity.y) * velocity.y);
    if (features[sb::Feature::counter]) {
      // COUNTERED: the keys toward the velocity wished while the body is off it by `kCounterOn`,
      // let go within `kCounterOff`: under the speed along the wish, the set along it; sliding
      // across it, the set back against the slide, as a person taps the keys against a slide to
      // stop on a point. Never braked along the wish (over the speed wished it coasts): the
      // walk's slowings are a person's easing off, not a stop.
      const double ux = wx / (m * 320.0), uy = wy / (m * 320.0);
      const double px = velocity.x - along * ux, py = velocity.y - along * uy;  // across it
      const double short_by = std::fmax(0.0, wished - along);
      const double cx = short_by * ux - px, cy2 = short_by * uy - py;
      const double miss = std::sqrt(cx * cx + cy2 * cy2);
      if (miss > kCounterOn) keys.feather = true;
      if (miss < kCounterOff) keys.feather = false;
      if (keys.feather) {
        // The correction under the view: forward along the yaw, right a quarter turn clockwise.
        const double cf = cx * cy + cy2 * sy, cs = cx * sy - cy2 * cy;
        double ang = ge::core::libm::atan2(cs, cf) * (180.0 / ge::core::kPi);
        if (ang < 0) ang += 360;
        set = static_cast<int>(std::floor(ang / 45 + 0.5)) % 8;
      } else {
        set = -1;
      }
    } else {
      if (along < wished - kBand && flat < wished + kSlide) keys.feather = true;
      if (along > wished + kBand || flat > wished + kSlide) keys.feather = false;
      if (!keys.feather) set = -1;
    }
  } else {
    keys.feather = true;
  }
  uint32_t want = 0;
  if (set == 7 || set == 0 || set == 1) want |= bit(kFwd);
  if (set >= 1 && set <= 3) want |= bit(kRight);
  if (set >= 3 && set <= 5) want |= bit(kBack);
  if (set >= 5 && set <= 7) want |= bit(kLeft);
  if (near != nullptr && features[sb::Feature::brinkkeys] && !keys.across)
    want = keys_off_brink(*near, cmd, velocity, want, features[sb::Feature::thinfloor],
                          keys.clock < keys.inch_until ? kBrinkInch : kBrinkStep);
  const bool stands =
      velocity.x * velocity.x + velocity.y * velocity.y < kBrinkStands * kBrinkStands;
  if (set < 0 || want != 0 || !stands || !onground)
    keys.held_off = -1;
  else if (keys.held_off < 0)
    keys.held_off = keys.clock;
  else if (keys.clock - keys.held_off > kBrinkHeld_s)
    keys.inch_until = keys.clock + kBrinkInch_s;
  // A JUMP ASKED FOR is pressed (`jumpkey`): wanted until its key goes down (`kJumpLatch_s` at
  // most), not only on the commands that ask (a pilot lets go between two asks, and a press
  // cancelled before the finger lands, ai/keys.hpp, never landed a jump under a novice's hand).
  keys.clock += cmd.msec / 1000.0;
  const bool jump_asked = (cmd.buttons & sh::kButtonJump) != 0;
  if (jump_asked) keys.jump_until = keys.clock + kJumpLatch_s;
  if (jump_asked || (features[sb::Feature::jumpkey] && keys.clock < keys.jump_until))
    want |= bit(kJump);
  uint32_t tap = 0;
  if (cmd.impulse >= 1 && cmd.impulse <= 8) tap = bit(kWeapon1 + cmd.impulse - 1);
  uint32_t tapped = 0;
  const uint32_t held = keys.board.step(cmd.msec / 1000.0, want, tap, &tapped);
  if ((held & bit(kJump)) && !jump_asked) keys.jump_until = -1;  // down: let go
  const auto axis = [&](int plus, int minus) {
    return sh::quantize_axis(
        kKeySpeed * static_cast<float>(((held & bit(plus)) != 0) - ((held & bit(minus)) != 0)));
  };
  cmd.forward = axis(kFwd, kBack);
  cmd.side = axis(kRight, kLeft);
  cmd.buttons = static_cast<uint8_t>((cmd.buttons & ~sh::kButtonJump) |
                                     ((held & bit(kJump)) ? sh::kButtonJump : 0));
  cmd.impulse = 0;
  for (int w = 0; w < 8; w++)
    if (tapped & bit(kWeapon1 + w)) cmd.impulse = static_cast<uint8_t>(w + 1);
}

}  // namespace ge::shooterbots
