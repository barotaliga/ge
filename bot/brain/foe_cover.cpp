// The corner a bolt is waited out behind: rules and declarations in foe_cover.hpp.
//
// ge:summary The place behind a corner nearest him, the step to it and the wait for the bolt's end
// ge:keywords foe_cover out_of_line hide spot corner wind-up bolt
// ge:skill shooterbots bots
// ge:test tests/bot_foe_cover_test.cpp
#include "bot/brain/foe_cover.hpp"
#include "bot/brain/way_through.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr double kReact_s = 0.2;  // its arms are up this long before he moves
constexpr double kAgain_s = 0.5;  // a post is looked for again this often
constexpr float kDuck = 104;      // a place this near is one he gets behind in time, units
constexpr float kPost = 420;      // a post is looked for this far round him, units
constexpr float kClaws = 170;     // nearer than this its claws are the danger, units
constexpr float kBite = 110;      // its claws reach this far, units
constexpr float kRoomMore = 48;   // a run off it is worth this much more between them, units
constexpr float kThere = 10;      // standing on it, units
constexpr float kBoltFrom = 40;   // the bolt starts this high over its origin, units
constexpr float kEye = 22;
constexpr float kStepDown = 18;
constexpr float kRunOff = 280;  // run off until this far, units
constexpr float kKeys = 320;
constexpr double kPostNowhere_s = 12;  // seconds in its sight at a post, nothing told
constexpr int kWays = 16;

float flat(sh::Vec3f a, sh::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y;
  return std::sqrt(dx * dx + dy * dy);
}

// Whether he can walk straight from `at` to `to`: nothing in the way, a floor all along it.
bool walkable(const sh::Server& sv, sh::Vec3f at, sh::Vec3f to, int me) {
  constexpr float kEvery = 32;
  const sh::Vec3f up{0, 0, 2};
  if (sh::trace_move(sv, at + up, sh::kPlayerMins, sh::kPlayerMaxs, to + up, sh::kTraceNormal, me)
          .fraction < 1)
    return false;
  const int n = 1 + static_cast<int>(flat(at, to) / kEvery);
  for (int k = 1; k <= n; k++) {
    const sh::Vec3f o = at + (to - at) * (static_cast<float>(k) / static_cast<float>(n));
    const sh::HullTrace down =
        sh::trace_move(sv, o + up, sh::kPlayerMins, sh::kPlayerMaxs, o - sh::Vec3f{0, 0, kStepDown},
                       sh::kTraceNoMonsters, me);
    if (down.fraction >= 1) return false;
    if (sh::world_contents(sv, down.endpos - sh::Vec3f{0, 0, 20}) <= sh::kContentsWater)
      return false;
  }
  return true;
}

// The nearest place within a duck of `at` out of the line from `from`; false when there is none.
bool behind(const sh::Server& sv, sh::Vec3f at, sh::Vec3f from, int me, sh::Vec3f& spot) {
  for (int ring = 0;; ring++) {
    const float far = 24.0f + 20.0f * static_cast<float>(ring);
    if (far > kDuck) return false;
    float best = -1;
    for (int k = 0; k < kWays; k++) {
      const double h = k * (2 * ge::core::kPi / kWays);
      const sh::Vec3f to{at.x + static_cast<float>(ge::core::libm::cos(h)) * far,
                         at.y + static_cast<float>(ge::core::libm::sin(h)) * far, at.z};
      if (!out_of_line(sv, from, to) || !walkable(sv, at, to, me)) continue;
      const float off = flat(from, to);  // of two as near, the one further from it
      if (off <= best) continue;
      best = off;
      spot = to;
    }
    if (best >= 0) return true;
  }
}

void keys_to(sh::Vec3f at, sh::Vec3f to, float yaw, sh::MoveCmd& cmd) {
  cmd.forward = 0;
  cmd.side = 0;
  if (flat(at, to) < kThere) return;
  const double h =
      ge::core::libm::atan2(static_cast<double>(to.y - at.y), static_cast<double>(to.x - at.x));
  const double rel = h - static_cast<double>(yaw) * (ge::core::kPi / 180.0);
  const float fwd = static_cast<float>(ge::core::libm::cos(rel));
  const float right = static_cast<float>(-ge::core::libm::sin(rel));
  cmd.forward = sh::quantize_axis(fwd > 0.38f ? kKeys : fwd < -0.38f ? -kKeys : 0.0f);
  cmd.side = sh::quantize_axis(right > 0.38f ? kKeys : right < -0.38f ? -kKeys : 0.0f);
}

// The nearest node about him with the monster in its sight and a corner beside it.
bool find_post(const Fighter& f, const BotView& s, sh::Vec3f at, sh::Vec3f from, int me,
               sh::Vec3f& post) {
  if (f.bot.pilot.pilot.g == nullptr) return false;
  float best = kPost;
  for (const NavNode& n : f.bot.pilot.pilot.g->nodes) {
    const float far = flat(n.origin, at);
    if (far >= best || std::fabs(n.origin.z - at.z) > 24 || flat(n.origin, from) < 2 * kClaws)
      continue;
    sh::Vec3f spot;
    if (out_of_line(s.sv, from, n.origin) || !walkable(s.sv, at, n.origin, me) ||
        !behind(s.sv, n.origin, from, me, spot))
      continue;
    best = far;
    post = n.origin;
  }
  return best < kPost;
}

// Room to run from its claws: the node straight ahead of him somewhere that puts the most between
// the two, no way there that goes by within its reach.
bool find_room(const Fighter& f, const BotView& s, sh::Vec3f at, sh::Vec3f from, int me,
               sh::Vec3f& room) {
  if (f.bot.pilot.pilot.g == nullptr) return false;
  const float now = flat(at, from);
  float best = now + kRoomMore;
  for (const NavNode& n : f.bot.pilot.pilot.g->nodes) {
    const float run = flat(n.origin, at), off = flat(n.origin, from);
    if (run > kPost || off <= best || std::fabs(n.origin.z - at.z) > 24) continue;
    // How near the straight way passes it.
    const float along =
        std::clamp(((from.x - at.x) * (n.origin.x - at.x) + (from.y - at.y) * (n.origin.y - at.y)) /
                       std::fmax(1.0f, run * run),
                   0.0f, 1.0f);
    if (flat(at + (n.origin - at) * along, from) < std::fmin(now - 8, kBite)) continue;
    if (!walkable(s.sv, at, n.origin, me)) continue;
    best = off;
    room = n.origin;
  }
  return best > now + kRoomMore;
}

}  // namespace

bool out_of_line(const sh::Server& sv, sh::Vec3f from, sh::Vec3f at) {
  const float far = std::fmax(1.0f, flat(from, at));
  const sh::Vec3f across{(at.y - from.y) / far * 16, (from.x - at.x) / far * 16, 0};
  for (const float side : {0.0f, 1.0f, -1.0f}) {
    const sh::Vec3f to = at + across * side + sh::Vec3f{0, 0, kEye};
    if (sh::trace_move(sv, from, {}, {}, to, sh::kTraceNoMonsters, -1).fraction >= 1) return false;
  }
  return true;
}

bool foe_cover(Fighter& f, const BotView& s, int me, float yaw, sh::MoveCmd& cmd) {
  if (f.arsenal->dance == nullptr) return false;
  FoeCover& c = f.cover;
  const double t = s.sv.time;
  const auto bolts = [&](int e, FoeDance& d) {
    if (e <= s.sv.set.maxclients || e >= s.sv.num_edicts) return false;
    const sh::Edict& k = s.sv.edicts[static_cast<size_t>(e)];
    if (k.free || k.modelindex <= 0 || static_cast<size_t>(k.modelindex) >= s.models.size())
      return false;
    d = f.arsenal->dance(s.models[static_cast<size_t>(k.modelindex)]);
    return d.bolt_reach > 0;
  };
  FoeDance d;
  int foe = -1;
  for (const Contact& k : f.bot.senses.contacts)
    if (k.visible && bolts(k.ent, d) && (foe < 0 || k.ent == f.bot.target)) foe = k.ent;
  const sh::Vec3f at = s.world.entities[static_cast<size_t>(me)].origin;
  if (foe < 0) {
    // Behind his corner: still until the bolt is over, whatever the route asks.
    if (t >= c.until) return false;
    keys_to(at, c.spot, yaw, cmd);
    f.press_note = "duck";
    return true;
  }
  const sh::Edict& k = s.sv.edicts[static_cast<size_t>(foe)];
  const sh::Vec3f from = k.origin + sh::Vec3f{0, 0, kBoltFrom};
  const float dist = flat(from, at);
  const int frame = s.world.entities[static_cast<size_t>(foe)].frame;
  const bool winding = frame >= d.wind_first && frame <= d.wind_last;
  if (!winding) c.wound_at = -1;
  if (winding && c.wound_at < 0) c.wound_at = t;
  if (winding && t - c.wound_at >= kReact_s && t >= c.until && dist < d.bolt_reach) {
    if (behind(s.sv, at, from, me, c.spot)) {
      c.until = c.wound_at + d.bolt_s;
      f.stats.ducked++;
    } else {
      f.stats.caught_open++;
    }
  }
  if (t < c.until) {
    keys_to(at, c.spot, yaw, cmd);
    f.press_note = "duck";
    f.backing = true;
    return true;
  }
  if (f.bot.target != foe) return false;
  // Nothing left but the axe: no room is made and no post kept for a fight he cannot win, he goes
  // where his way leads (e2m2: kept off, he ran round the hall for half a minute, past the button
  // that opens it).
  if (f.range_fall && f.bot.pilot.pilot.mode == PilotMode::walk &&
      way_dry(f, read_stats(s, me, *f.arsenal)))
    return false;
  if (dist < kClaws || (c.running && dist < kRunOff)) {
    if (t >= c.look_at || !c.running) {
      c.look_at = t + kAgain_s / 2;
      c.running = find_room(f, s, at, from, me, c.post);
    }
    c.at_post = c.to_post = false;
    if (!c.running) return false;
    keys_to(at, c.post, yaw, cmd);
    f.press_note = "make-room";
    f.backing = true;
    return true;
  }
  c.running = false;
  // A post from which the fight gets nowhere is left: the bolts no danger to him there, nor his
  // shots to it (command's tank in its doorway: the two stood so for thirteen minutes).
  if (f.nowhere_foe == foe && f.nowhere_s > kPostNowhere_s) {
    c.at_post = c.to_post = false;
    return false;
  }
  if (t >= c.look_at) {
    c.look_at = t + kAgain_s;
    sh::Vec3f spot;
    c.at_post = behind(s.sv, at, from, me, spot);
    c.to_post = !c.at_post && find_post(f, s, at, from, me, c.post);
  }
  if (c.at_post) {
    cmd.forward = 0;
    cmd.side = 0;
    f.press_note = "post";
  } else if (c.to_post) {
    keys_to(at, c.post, yaw, cmd);
    f.press_note = "to-post";
  } else {
    return false;
  }
  f.backing = true;
  return true;
}

}  // namespace ge::shooterbots
