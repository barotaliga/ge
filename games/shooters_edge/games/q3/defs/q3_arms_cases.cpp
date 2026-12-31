// The recorded cases of Quake III Arena's weapons and items (q3_arms_cases.hpp): the seeded
// questions, the steps that answer them, the recording.
//
// ge:summary Quake III Arena's weapons' and items' recorded cases: generator, runner, recording
// ge:keywords q3 q3-arms q3-body cases recording generator runner seeded
// ge:skill classic shooter testing
// ge:test tests/classic_q3_arms_test.cpp
#include "shooters_edge/games/q3/defs/q3_arms_cases.hpp"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string_view>

#include "core/prng.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace ge::classic {

namespace {

Vec3f vec_at(const float* f) { return {f[0], f[1], f[2]}; }

void put(float* f, Vec3f v) {
  f[0] = v.x;
  f[1] = v.y;
  f[2] = v.z;
}

Q3Trajectory trajectory_at(const int32_t* i, const float* f) {
  Q3Trajectory tr{};
  tr.kind = i[0];
  tr.time = i[1];
  tr.duration = i[2];
  for (int k = 0; k < 3; ++k) {
    tr.base[k] = f[k];
    tr.delta[k] = f[3 + k];
  }
  return tr;
}

void put(int32_t* i, float* f, const Q3Trajectory& tr) {
  i[0] = tr.kind;
  i[1] = tr.time;
  i[2] = tr.duration;
  for (int k = 0; k < 3; ++k) {
    f[k] = tr.base[k];
    f[3 + k] = tr.delta[k];
  }
}

// The seeded questions.
struct Gen {
  core::Rng rng = core::make_rng(0x51a3);
  std::vector<Q3ArmsCase> out;

  float f(double lo, double hi) { return static_cast<float>(core::range(rng, lo, hi)); }
  int32_t i(int32_t lo, int32_t hi) { return core::int_in(rng, lo, hi); }
  bool chance(double p) { return core::chance(rng, p); }
  template <size_t N>
  int32_t pick(const int32_t (&from)[N]) {
    return from[static_cast<size_t>(i(0, static_cast<int32_t>(N) - 1))];
  }

  Q3ArmsCase& add(int32_t kind) {
    out.emplace_back();
    out.back().kind = kind;
    out.back().ps = q3_spawn_state({0, 0, 0});
    return out.back();
  }

  void vec(float* at, double lo, double hi) {
    for (int k = 0; k < 3; ++k) at[k] = f(lo, hi);
  }
  // A place: sometimes on whole units, as a place a client is told is.
  void place(float* at) {
    vec(at, -4000, 4000);
    if (chance(0.3))
      for (int k = 0; k < 3; ++k) at[k] = q3_whole(at[k]);
  }
  // A view: pitch, yaw, roll.
  void view(float* angles) {
    angles[0] = f(-89, 89);
    angles[1] = f(-180, 180);
    angles[2] = chance(0.2) ? f(-40, 40) : 0;
    if (chance(0.1)) angles[0] = angles[1] = 0;
    if (chance(0.05)) angles[0] = chance(0.5) ? 90.0f : -90.0f;
  }
  // A unit vector.
  Vec3f dir() {
    float angles[3];
    view(angles);
    return q3_view_axes(angles).forward;
  }

  // A player's body: its most health (a handicap lowers it), health, armour, ammunition, what
  // it holds, its team and its powers.
  void body(Q3PlayerState& ps) {
    static const int32_t kMost[] = {100, 100, 100, 100, 75, 50, 5, 37};
    const int32_t most = pick(kMost);
    ps.stats[kQ3StatMaxHealth] = most;
    const int32_t levels[] = {1,        most - 1,     most,         most + 1,
                              most * 2, most * 2 - 1, most * 2 + 3, i(1, 250)};
    ps.stats[kQ3StatHealth] = pick(levels);
    const int32_t armours[] = {0, 0, 1, most, most + 1, most * 2 - 1, most * 2, i(0, 220)};
    ps.stats[kQ3StatArmor] = pick(armours);
    for (int w = kQ3Machinegun; w < kQ3WeaponCount; ++w) {
      const int32_t rounds[] = {0, 0, 1, 9, 10, 11, 49, 50, 199, 200, i(0, 200)};
      ps.ammo[w] = pick(rounds);
    }
    ps.stats[kQ3StatHoldable] = chance(0.3) ? i(26, 27) : 0;
    ps.persistant[kQ3PersTeam] = i(kQ3TeamFree, kQ3TeamSpectator);
    for (int p = kQ3PowerQuad; p <= kQ3PowerBlueFlag; ++p)
      ps.powerups[p] = chance(0.2) ? i(1000, 90000) : 0;
  }

  void items() {
    add(kQ3CaseItemCount);
    const auto count = static_cast<int32_t>(q3_items().size());
    for (int32_t row = 0; row < count; ++row) add(kQ3CaseItem).in_i[0] = row;
  }

  void grabs() {
    static const int32_t kGames[] = {kQ3GameFreeForAll, kQ3GameTournament, kQ3GameTeam,
                                     kQ3GameCaptureTheFlag, kQ3GameCaptureTheFlag};
    const auto count = static_cast<int32_t>(q3_items().size());
    for (int32_t row = 1; row < count; ++row)
      for (int n = 0; n < 24; ++n) {
        Q3ArmsCase& c = add(kQ3CaseGrab);
        body(c.ps);
        c.in_i[0] = pick(kGames);
        c.in_i[1] = row;
        c.in_i[2] = chance(0.4);
      }
  }

  void touches() {
    // The box's own edges, and a hair either side of each.
    static const float kEdge[] = {44, -50, 36, -36, 36, -36};
    for (int axis = 0; axis < 3; ++axis)
      for (int side = 0; side < 2; ++side)
        for (int hair = -1; hair <= 1; ++hair) {
          Q3ArmsCase& c = add(kQ3CaseTouch);
          vec(c.ps.origin, -500, 500);
          for (int k = 0; k < 3; ++k) c.ps.origin[k] = q3_whole(c.ps.origin[k]);
          put(c.in_f, vec_at(c.ps.origin));
          c.in_f[axis] -= kEdge[axis * 2 + side] + static_cast<float>(hair) * 0.25f;
        }
    for (int n = 0; n < 200; ++n) {
      Q3ArmsCase& c = add(kQ3CaseTouch);
      vec(c.ps.origin, -500, 500);
      for (int k = 0; k < 3; ++k) c.in_f[k] = c.ps.origin[k] + f(-70, 70);
    }
  }

  void trajectories() {
    for (int kind = kQ3TrStationary; kind <= kQ3TrGravity; ++kind)
      for (int n = 0; n < 60; ++n) {
        Q3ArmsCase& c = add(kQ3CaseTrajectory);
        c.in_i[0] = kind;
        c.in_i[1] = i(0, 600000);
        c.in_i[2] = i(1, 8000);
        c.in_i[3] = c.in_i[1] + i(-2000, 12000);
        if (chance(0.1)) c.in_i[3] = c.in_i[1] + c.in_i[2];
        place(c.in_f);
        vec(c.in_f + 3, -2000, 2000);
        if (chance(0.3))
          for (int k = 3; k < 6; ++k) c.in_f[k] = q3_whole(c.in_f[k]);
      }
  }

  void muzzles() {
    for (int n = 0; n < 200; ++n) {
      Q3ArmsCase& c = add(kQ3CaseMuzzle);
      view(c.ps.view_angles);
      c.ps.view_height = chance(0.25) ? 12 : 26;
      place(c.in_f);
    }
  }

  void bullets() {
    for (int n = 0; n < 240; ++n) {
      Q3ArmsCase& c = add(kQ3CaseBullet);
      view(c.ps.view_angles);
      c.in_i[0] = chance(0.1) ? n : i(-2000000000, 2000000000);
      c.in_f[0] = chance(0.8) ? kQ3BulletSpread : f(0, 900);
      place(c.in_f + 1);
    }
  }

  void pellets() {
    for (int seed = 0; seed < 256; ++seed) {
      Q3ArmsCase& c = add(kQ3CasePellets);
      c.in_i[0] = seed;
      place(c.in_f);
      put(c.in_f + 3, dir());
    }
  }

  void launches() {
    static const int32_t kLaunchers[] = {kQ3GrenadeLauncher, kQ3RocketLauncher, kQ3PlasmaGun,
                                         kQ3Bfg, kQ3GrapplingHook};
    for (int32_t weapon : kLaunchers)
      for (int n = 0; n < 60; ++n) {
        Q3ArmsCase& c = add(kQ3CaseLaunch);
        c.in_i[0] = weapon;
        c.in_i[1] = i(0, 900000);
        place(c.in_f);
        put(c.in_f + 3, dir());
      }
  }

  void bounces() {
    for (int n = 0; n < 400; ++n) {
      Q3ArmsCase& c = add(kQ3CaseBounce);
      const bool grenade = chance(0.7);
      c.in_i[0] = grenade ? kQ3TrGravity : kQ3TrLinear;
      c.in_i[4] = i(1000, 900000);        // now
      c.in_i[3] = c.in_i[4] - i(1, 100);  // the frame before
      // Slow ones just restarted too, so some come to rest.
      const bool slow = chance(0.3);
      c.in_i[1] = c.in_i[3] - (slow ? i(0, 30) : i(0, 2500));  // launched, or last bounced
      c.in_i[2] = 0;
      c.in_i[5] = grenade ? kQ3EfBounceHalf : kQ3EfBounce;
      place(c.in_f);
      const double speed = slow ? 35 : chance(0.3) ? 120 : 900;
      vec(c.in_f + 3, -speed, speed);
      if (chance(0.5))
        for (int k = 3; k < 6; ++k) c.in_f[k] = q3_whole(c.in_f[k]);
      c.in_f[6] = chance(0.1) ? 0.0f : f(0, 1);
      place(c.in_f + 7);
      Vec3f normal = dir();
      if (chance(0.4)) normal = {0, 0, 1};
      if (chance(0.1)) normal = {1, 0, 0};
      put(c.in_f + 10, normal);
    }
  }

  void hurts() {
    static const int32_t kDamages[] = {0,  1,   2,   3,   5,   7,   8,   10,   15,    20,
                                       50, 100, 120, 199, 200, 201, 300, 1000, 100000};
    static const int32_t kMeans[] = {kQ3MeansRocket,  kQ3MeansRocketSplash, kQ3MeansFalling,
                                     kQ3MeansShotgun, kQ3MeansLava,         kQ3MeansTelefrag};
    for (int n = 0; n < 1200; ++n) {
      Q3ArmsCase& c = add(kQ3CaseHurt);
      body(c.ps);
      vec(c.ps.velocity, -600, 600);
      if (chance(0.3)) {
        c.ps.move_time = i(1, 300);
        c.ps.move_flags |= chance(0.5) ? kQ3MfTimeKnockback : 0;
      }
      c.in_i[0] = chance(0.5) ? pick(kDamages) : i(1, 260);
      c.in_i[1] = chance(0.5) ? i(0, 15) : (chance(0.5) ? kQ3BlowBlast : 0);
      c.in_i[2] = pick(kMeans);
      c.in_i[3] = chance(0.85);
      const int who = i(0, 3);  // the world, itself, another player (twice as often)
      c.in_i[4] = who == 1;
      c.in_i[5] = who >= 2;
      static const int32_t kHandicaps[] = {100, 100, 100, 75, 50, 5, 37};
      c.in_i[6] = pick(kHandicaps);
      c.in_i[7] = chance(0.03);
      c.in_i[8] = chance(0.08);
      c.in_i[9] = chance(0.1);
      // The blow's way, one time in five with a length (drawn first): each draw in a statement
      // of its own, so the recording does not turn on the order a compiler works a product's two
      // sides out in.
      const bool unit = chance(0.8);
      const float length = unit ? 1.0f : f(0.01, 900);
      const Vec3f way = dir();
      put(c.in_f, unit ? way : way * length);
      c.in_f[3] = chance(0.85) ? kQ3PushScale : f(0, 3000);
    }
  }

  void blasts() {
    for (int n = 0; n < 400; ++n) {
      Q3ArmsCase& c = add(kQ3CaseBlast);
      place(c.in_f);
      // A player's box somewhere near.
      const double far = chance(0.3) ? 220 : 90;
      Vec3f at = vec_at(c.in_f) + Vec3f{f(-far, far), f(-far, far), f(-far, far)};
      if (chance(0.1)) at = vec_at(c.in_f);
      put(c.in_f + 3, at + Vec3f{-15, -15, -24});
      put(c.in_f + 6, at + Vec3f{15, 15, 32});
      static const int32_t kBlasts[] = {100, 100, 15, 120, 300, 45, 360};
      static const int32_t kRadii[] = {120, 150, 20, 0, 1, 200};
      c.in_f[9] = static_cast<float>(pick(kBlasts));
      c.in_f[10] = static_cast<float>(pick(kRadii));
    }
  }

  void pickups() {
    static const int32_t kGames[] = {kQ3GameFreeForAll, kQ3GameFreeForAll, kQ3GameTournament,
                                     kQ3GameTeam, kQ3GameCaptureTheFlag};
    static const int32_t kCounts[] = {0, 0, 0, 0, -1, 1, 5, 25, 150, 250};
    const auto count = static_cast<int32_t>(q3_items().size());
    for (int32_t row = 0; row < count; ++row)
      for (int n = 0; n < 30; ++n) {
        Q3ArmsCase& c = add(kQ3CasePickup);
        body(c.ps);
        c.in_i[0] = row;
        c.in_i[1] = pick(kCounts);
        c.in_i[2] = chance(0.3);
        c.in_i[3] = pick(kGames);
        c.in_i[4] = i(0, 1200000);
        c.in_i[5] = c.ps.stats[kQ3StatHealth];
      }
  }

  void seconds() {
    for (int n = 0; n < 400; ++n) {
      Q3ArmsCase& c = add(kQ3CaseSecond);
      body(c.ps);
      c.ps.powerups[kQ3PowerRegeneration] = chance(0.5) ? i(1000, 90000) : 0;
      c.in_i[0] = c.ps.stats[kQ3StatHealth];
    }
  }

  void snaps() {
    for (int n = 0; n < 200; ++n) {
      Q3ArmsCase& c = add(kQ3CaseSnapTowards);
      place(c.in_f);
      for (int k = 0; k < 3; ++k) c.in_f[3 + k] = c.in_f[k] + f(-3, 3);
      if (chance(0.2)) c.in_f[3 + i(0, 2)] = c.in_f[i(0, 2)];
    }
  }
};

const char* kind_name(int32_t kind) {
  switch (kind) {
    case kQ3CaseItemCount:
      return "items";
    case kQ3CaseItem:
      return "item";
    case kQ3CaseGrab:
      return "grab";
    case kQ3CaseTouch:
      return "touch";
    case kQ3CaseTrajectory:
      return "trajectory";
    case kQ3CaseMuzzle:
      return "muzzle";
    case kQ3CaseBullet:
      return "bullet";
    case kQ3CasePellets:
      return "pellets";
    case kQ3CaseLaunch:
      return "launch";
    case kQ3CaseBounce:
      return "bounce";
    case kQ3CaseHurt:
      return "hurt";
    case kQ3CaseBlast:
      return "blast";
    case kQ3CasePickup:
      return "pickup";
    case kQ3CaseSecond:
      return "second";
    case kQ3CaseSnapTowards:
      return "snap-towards";
    default:
      return "?";
  }
}

// How many of an answer's whole numbers and floats a kind's line carries.
struct Shape {
  int ints = 0, floats = 0;
};

Shape shape_of(int32_t kind) {
  switch (kind) {
    case kQ3CaseItem:
      return {3, 0};
    case kQ3CaseTrajectory:
      return {0, 6};
    case kQ3CaseMuzzle:
      return {0, 12};
    case kQ3CaseBullet:
      return {1, 3};
    case kQ3CasePellets:
      return {0, 3 + 3 * kQ3PelletCount};
    case kQ3CaseLaunch:
      return {3, 6};
    case kQ3CaseBounce:
      return {4, 6};
    case kQ3CaseHurt:
      return {5, 0};
    case kQ3CaseBlast:
      return {0, 1};
    case kQ3CasePickup:
    case kQ3CaseSecond:
      return {2, 0};
    case kQ3CaseSnapTowards:
      return {0, 3};
    default:
      return {};
  }
}

uint32_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}

uint64_t hash_of(const Q3PlayerState& ps) {
  uint64_t h = 0xcbf29ce484222325ull;
  const auto* p = reinterpret_cast<const uint8_t*>(&ps);
  for (size_t n = 0; n < sizeof ps; ++n) h = (h ^ p[n]) * 0x100000001b3ull;
  return h;
}

}  // namespace

std::vector<Q3ArmsCase> q3_arms_cases() {
  Gen g;
  g.items();
  g.grabs();
  g.touches();
  g.trajectories();
  g.muzzles();
  g.bullets();
  g.pellets();
  g.launches();
  g.bounces();
  g.hurts();
  g.blasts();
  g.pickups();
  g.seconds();
  g.snaps();
  return std::move(g.out);
}

void q3_arms_run(const Q3ArmsCase& c, Q3ArmsAnswer& a) {
  a = {};
  a.ps = c.ps;
  Q3PlayerState& ps = a.ps;
  const int32_t* in_i = c.in_i;
  const float* in_f = c.in_f;
  switch (c.kind) {
    case kQ3CaseItemCount:
      a.answer = static_cast<int32_t>(q3_items().size());
      break;
    case kQ3CaseItem: {
      const Q3Item& item = q3_items()[static_cast<size_t>(in_i[0])];
      a.out_i[0] = item.kind;
      a.out_i[1] = item.tag;
      a.out_i[2] = item.quantity;
      const std::string_view parts[] = {item.class_name, item.pickup_name, item.pickup_sound,
                                        item.icon,       item.models[0],   item.models[1],
                                        item.more_sounds};
      for (size_t n = 0; n < std::size(parts); ++n) {
        if (n) a.text += '|';
        a.text += parts[n];
      }
      break;
    }
    case kQ3CaseGrab:
      a.answer = q3_can_grab(in_i[0], in_i[1], in_i[2] != 0, ps);
      break;
    case kQ3CaseTouch:
      a.answer = q3_touches_item(ps, vec_at(in_f));
      break;
    case kQ3CaseTrajectory: {
      const Q3Trajectory tr = trajectory_at(in_i, in_f);
      put(a.out_f, q3_at(tr, in_i[3]));
      put(a.out_f + 3, q3_rate_at(tr, in_i[3]));
      break;
    }
    case kQ3CaseMuzzle: {
      const ge::shooter::ViewAxes axes = q3_view_axes(ps.view_angles);
      put(a.out_f, axes.forward);
      put(a.out_f + 3, axes.right);
      put(a.out_f + 6, axes.up);
      put(a.out_f + 9, q3_muzzle(vec_at(in_f), ps.view_height, axes.forward));
      break;
    }
    case kQ3CaseBullet: {
      Q3Rand rand{in_i[0]};
      put(a.out_f, q3_bullet_end(vec_at(in_f + 1), q3_view_axes(ps.view_angles), in_f[0], rand));
      a.out_i[0] = rand.next();
      break;
    }
    case kQ3CasePellets: {
      const Vec3f aim = q3_shot_event_aim(vec_at(in_f + 3));
      put(a.out_f, aim);
      const auto ends = q3_pellet_ends(vec_at(in_f), aim, in_i[0]);
      for (size_t n = 0; n < ends.size(); ++n) put(a.out_f + 3 + 3 * n, ends[n]);
      break;
    }
    case kQ3CaseLaunch:
      put(a.out_i, a.out_f, q3_launch(in_i[0], vec_at(in_f), vec_at(in_f + 3), in_i[1]));
      break;
    case kQ3CaseBounce: {
      const int32_t hit_ms = q3_hit_ms(in_i[3], in_i[4], in_f[6]);
      put(a.out_i, a.out_f,
          q3_bounce(trajectory_at(in_i, in_f), hit_ms, in_i[4], vec_at(in_f + 7), vec_at(in_f + 10),
                    (in_i[5] & kQ3EfBounceHalf) != 0));
      a.out_i[3] = hit_ms;
      break;
    }
    case kQ3CaseHurt: {
      Q3Blow blow;
      blow.damage = in_i[0];
      blow.flags = in_i[1];
      blow.means = in_i[2];
      blow.aimed = in_i[3] != 0;
      blow.dir = vec_at(in_f);
      blow.by_self = in_i[4] != 0;
      blow.by_other_player = in_i[5] != 0;
      blow.dealer_max_health = in_i[6];
      const Q3Hurt hurt = q3_hurt(ps, blow, {in_i[7] != 0, in_i[8] != 0, in_i[9] != 0}, in_f[3]);
      a.out_i[0] = hurt.take;
      a.out_i[1] = hurt.armour;
      a.out_i[2] = hurt.push;
      a.out_i[3] = hurt.suit;
      a.out_i[4] = hurt.landed;
      break;
    }
    case kQ3CaseBlast: {
      const float distance = q3_blast_distance(vec_at(in_f), vec_at(in_f + 3), vec_at(in_f + 6));
      a.out_f[0] = distance;
      a.answer = q3_blast_points(in_f[9], in_f[10], distance);
      break;
    }
    case kQ3CasePickup: {
      Q3Pickup how;
      how.count = in_i[1];
      how.dropped = in_i[2] != 0;
      how.game_type = in_i[3];
      how.now_ms = in_i[4];
      int32_t health = in_i[5];
      a.out_i[0] = q3_pick_up(ps, health, in_i[0], how);
      a.out_i[1] = health;
      break;
    }
    case kQ3CaseSecond: {
      int32_t health = in_i[0];
      a.out_i[1] = q3_second(ps, health);
      a.out_i[0] = health;
      break;
    }
    case kQ3CaseSnapTowards:
      put(a.out_f, q3_snap_towards(vec_at(in_f), vec_at(in_f + 3)));
      break;
    default:
      a.answer = -1;
      break;
  }
}

std::vector<std::string> q3_arms_recording(Q3ArmsRunner runner) {
  const std::vector<Q3ArmsCase> cases = q3_arms_cases();
  std::vector<std::string> lines;
  lines.reserve(cases.size());
  Q3ArmsAnswer a;
  int32_t kind = 0, number = 0;
  for (const Q3ArmsCase& c : cases) {
    number = c.kind == kind ? number + 1 : 0;
    kind = c.kind;
    if (runner.run)
      runner.run(runner.ctx, c, a);
    else
      q3_arms_run(c, a);
    char buf[64];
    std::snprintf(buf, sizeof buf, "%s %d %d", kind_name(c.kind), number, a.answer);
    std::string line = buf;
    const Shape shape = shape_of(c.kind);
    for (int n = 0; n < shape.ints; ++n) {
      std::snprintf(buf, sizeof buf, " %d", a.out_i[n]);
      line += buf;
    }
    for (int n = 0; n < shape.floats; ++n) {
      std::snprintf(buf, sizeof buf, " %08x", bits(a.out_f[n]));
      line += buf;
    }
    if (!a.text.empty()) line += " " + a.text;
    std::snprintf(buf, sizeof buf, " ps %016llx", static_cast<unsigned long long>(hash_of(a.ps)));
    line += buf;
    lines.push_back(std::move(line));
  }
  return lines;
}

}  // namespace ge::classic
