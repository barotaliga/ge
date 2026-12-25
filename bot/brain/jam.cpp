// A train jammed by a dead body, and the body shot apart (jam.hpp).
//
// ge:summary The jammed train's body found off the train's box, and the shot at it
// ge:keywords jam jammed-train corpse gib find_jam shoot_jam train_passing
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_gates_test.cpp
#include "bot/brain/jam.hpp"

#include <cmath>
#include <cstdint>

#include "bot/brain/water.hpp"
#include "bot/brain/way_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kJamReach = 600;     // a body farther off is not seen to jam anything, units
constexpr float kJamTouch = 6;       // a body this near the train's box is against it
constexpr double kJamStill_s = 1.5;  // a train still this long off its stops is jammed
constexpr double kCartStill_s = 6;   // a cart he waits for, stopped longer than at any stop
constexpr double kJamFor_s = 12;     // a body not apart after this long is let be
constexpr const char* kMonsters = "models/monsters/";  // where the monsters' models lie
constexpr float kBodyHigh = 12;  // the middle of a body lying down, over the floor

// The dead body against (or on) `train`, near enough to player `me` to be seen: -1 for none.
int body_against(const ge::shooterbots::BotView& s, int me, const sh::WorldEntity& train) {
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  const sh::Vec3f lo = train.absmin, hi = train.absmax;
  for (int e = s.sv.set.maxclients + 1; e < static_cast<int>(s.world.entities.size()); e++) {
    const sh::WorldEntity& b = s.world.entities[static_cast<size_t>(e)];
    const bool body = !b.free && b.health <= 0 && b.modelindex > 0 &&
                      static_cast<size_t>(b.modelindex) < s.models.size() &&
                      s.models[static_cast<size_t>(b.modelindex)].starts_with(kMonsters);
    if (!body || way_parts::dist(b.origin, self) > kJamReach) continue;
    if (b.origin.x + 16 + kJamTouch < lo.x || b.origin.x - 16 - kJamTouch > hi.x ||
        b.origin.y + 16 + kJamTouch < lo.y || b.origin.y - 16 - kJamTouch > hi.y ||
        b.origin.z + 32 < lo.z || b.origin.z - 24 > hi.z)
      continue;
    return e;
  }
  return -1;
}

}  // namespace

void find_jam(WayThrough& w, Fighter& f, const ge::shooterbots::BotView& s, int me, double t) {
  f.jam_body = -1;
  for (WayThrough::Passing& p : w.passing) {
    const sh::WorldEntity& train = s.world.entities[static_cast<size_t>(p.train)];
    if (way_parts::dist(train.origin, p.at) > 1) {
      p.at = train.origin;
      p.still_since = t;
      continue;
    }
    const double still = t - p.still_since;
    if (!way_parts::off_its_stops(s, p) || still < kJamStill_s || still > kJamStill_s + kJamFor_s)
      continue;
    f.jam_body = body_against(s, me, train);
    if (f.jam_body >= 0) return;
  }
  // The cart he waits to ride, stood still all the while he has waited (ware1's, that a dead
  // soldier on its track held up for good, and the way out over it).
  const ge::shooterbots::Pilot& pilot = f.bot.pilot.pilot;
  WayThrough::Passing& cart = w.cart;
  if (pilot.mode != ge::shooterbots::PilotMode::wait || w.wait_lift < 0 || !w.wait_cart ||
      static_cast<size_t>(w.wait_lift) >= s.world.entities.size()) {
    cart.train = -1;
    return;
  }
  const sh::WorldEntity& train = s.world.entities[static_cast<size_t>(w.wait_lift)];
  if (cart.train != w.wait_lift || way_parts::dist(train.origin, cart.at) > 1) {
    cart.train = w.wait_lift;
    cart.at = train.origin;
    cart.still_since = t;
    return;
  }
  const double still = t - cart.still_since;
  if (still > kCartStill_s && still < kCartStill_s + kJamFor_s)
    f.jam_body = body_against(s, me, train);
}

bool shoot_jam(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, sh::MoveCmd& cmd) {
  if (f.jam_body < 0 || (cmd.buttons & sh::kButtonAttack) != 0) return false;
  const sh::Vec3f o = s.world.entities[static_cast<size_t>(me)].origin;
  const sh::Vec3f eye = o + sh::Vec3f{0, 0, f.bot.senses.set.view_height};
  const sh::Vec3f at =
      s.world.entities[static_cast<size_t>(f.jam_body)].origin + sh::Vec3f{0, 0, kBodyHigh - 24};
  const sh::HullTrace tr = sh::trace_move(s.sv, eye, {}, {}, at, sh::kTraceNoMonsters, me);
  if (tr.fraction < 0.95f) return false;
  if (!gun_for_close(f, s, me, t, cmd)) return false;
  const sh::Vec3f d = at - eye;
  const double flat = std::sqrt(d.x * d.x + d.y * d.y);
  cmd.angles.y = static_cast<float>(core::libm::atan2(d.y, d.x) * (180.0 / core::kPi));
  cmd.angles.x = static_cast<float>(-core::libm::atan2(d.z, flat) * (180.0 / core::kPi));
  cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
  return true;
}

}  // namespace ge::shooterbots
