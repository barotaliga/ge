// The grapple's cable every game draws (client/hook_cable.hpp): kept a fifth of a second after it
// was last told, by its holder or, unnamed, by its hook; laid as links from the hand to the hook,
// the player's own from the weapon he sees, or from him as he is drawn.
//
// ge:summary Tests the grapple's cable: kept by holder or hook, laid as links, the player's own
// ge:keywords test grapple cable hook-cable take_hook_cable draw_hook_cables links
// ge:skill shooter testing
#include <algorithm>
#include <string>

#include "brush/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/hook_cable.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_fx_internal.hpp"

namespace cl = shooters_edge::client;
using V = ge::shooter::Vec3f;

namespace {

cl::Effect told(int entity, V hand, V hook, V offset = {0, 0, 0}) {
  cl::Effect e;
  e.kind = cl::EffectKind::named_trail;
  e.name = cl::kHookCable;
  e.entity = entity;
  e.at = hand;
  e.end = hook;
  e.way = offset;
  return e;
}

// The links laid at `t`, and the lowest x of them (the hand's end of a cable along +x).
struct Laid {
  size_t links = 0;
  float from_x = 1e9f;
};
Laid laid(cl::FxState& s, double t, V me = {}, int me_entity = 0) {
  cl::FxFrame out;
  cl::draw_hook_cables(s, 77, me, me_entity, t, out);
  Laid l{.links = out.models.size()};
  for (const cl::Placed& p : out.models) {
    CHECK(p.modelindex == 77 && p.no_shadow);
    l.from_x = std::min(l.from_x, p.origin.x);
  }
  return l;
}

}  // namespace

TEST(a_cable_is_links_until_a_fifth_of_a_second_after_it_was_told) {
  cl::FxState s;
  cl::Effect other = told(3, {0, 0, 0}, {300, 0, 0});
  other.name = "te_railtrail";
  CHECK(!cl::take_hook_cable(s, other, 0) && s.hook_cables.empty());
  CHECK(cl::take_hook_cable(s, told(3, {0, 0, 0}, {300, 0, 0}), 1));
  const size_t links = laid(s, 1).links;
  CHECK_MSG(links >= 8 && links <= 12, std::to_string(links));
  CHECK(laid(s, 1.19).links == links && laid(s, 1.21).links == 0);
}

TEST(a_cable_is_its_holders_or_else_its_hooks) {
  cl::FxState s;
  cl::take_hook_cable(s, told(3, {0, 0, 0}, {300, 0, 0}), 1);
  cl::take_hook_cable(s, told(3, {0, 0, 0}, {900, 0, 0}), 1.1);
  cl::take_hook_cable(s, told(4, {0, 0, 0}, {900, 0, 0}), 1.1);
  CHECK(s.hook_cables.size() == 2);
  s.hook_cables.clear();
  cl::take_hook_cable(s, told(0, {0, 0, 0}, {300, 0, 0}), 1);
  cl::take_hook_cable(s, told(0, {0, 0, 0}, {365, 0, 0}), 1.1);  // it flew on
  CHECK(s.hook_cables.size() == 1);
  cl::take_hook_cable(s, told(0, {0, 0, 0}, {300, 400, 0}), 1.1);  // another's
  CHECK(s.hook_cables.size() == 2);
}

TEST(the_players_own_cable_starts_at_him_as_he_is_drawn) {
  cl::FxState s;
  cl::take_hook_cable(s, told(1, {20, 0, 0}, {600, 0, 0}, {20, 0, 0}), 1);
  const float still = laid(s, 1, {0, 0, 0}, 1).from_x;
  const float moved = laid(s, 1.05, {60, 0, 0}, 1).from_x;
  CHECK_MSG(moved > still + 40, std::to_string(still) + " " + std::to_string(moved));
  CHECK(laid(s, 1.05, {60, 0, 0}, 2).from_x < still + 20);  // another's stays as told
  // Unnamed, and its hand not told: his as it starts beside him.
  s.hook_cables.clear();
  cl::take_hook_cable(s, told(0, {20, 0, 0}, {600, 0, 0}), 1);
  const float at_first = laid(s, 1, {0, 0, 0}, 1).from_x;
  CHECK(laid(s, 1.05, {60, 0, 0}, 1).from_x > at_first + 40);
  s.hook_cables.clear();
  cl::take_hook_cable(s, told(0, {20, 300, 0}, {600, 300, 0}), 1);
  CHECK(laid(s, 1, {0, 0, 0}, 1).from_x < 40);
}

TEST(the_players_own_cable_starts_at_the_end_of_the_weapon_he_sees) {
  cl::FxState s;
  s.gun_end = {.drawn = true, .at = {90, 0, 0}};
  // From the weapon, and another's stays as told.
  cl::take_hook_cable(s, told(1, {20, 0, 0}, {600, 0, 0}), 1);
  CHECK(laid(s, 1, {0, 0, 0}, 1).from_x > 85);
  CHECK(laid(s, 1, {0, 0, 0}, 2).from_x < 40);
  // The hand told as well.
  cl::take_hook_cable(s, told(1, {20, 0, 0}, {600, 0, 0}, {20, 0, 0}), 1);
  CHECK(laid(s, 1, {0, 0, 0}, 1).from_x > 85);
  // No weapon in the picture.
  s.gun_end.drawn = false;
  CHECK(laid(s, 1, {0, 0, 0}, 1).from_x < 40);
}

// The muzzle is known from the frame before: it goes with the eye, moved and turned.
TEST(the_muzzle_a_frame_old_is_carried_with_the_eye) {
  cl::FxState s;
  ge::camera::Pose eye;
  cl::carry_own_muzzle(s, eye);
  const V ahead = {0, 30, -8};  // heading 0 looks along the map's y
  s.gun_end = {.drawn = true, .at = ahead};
  eye.eye.x = 57 * ge::brush::kUnitM;
  cl::carry_own_muzzle(s, eye);
  CHECK(ge::shooter::length(s.gun_end.at - V{57, 30, -8}) < 0.01f);
  eye.yaw = 1.5707963267948966;  // clockwise from above: along the map's x
  cl::carry_own_muzzle(s, eye);
  CHECK(ge::shooter::length(s.gun_end.at - V{87, 0, -8}) < 0.01f);
}
