// The grapple's cable every game draws (client/effects/hook_cable.hpp): kept a fifth of a second
// after it was last told, by its holder or, unnamed, by its hook; laid as links from the hand to
// the hook, the player's own from the weapon he sees, or from him as he is drawn.
//
// ge:summary Tests the grapple's cable: kept by holder or hook, laid as links, the player's own
// ge:keywords test watch_hook held-hook grapple cable hook-cable take_hook_cable
// ge:keywords draw_hook_cables links
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <string>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/held/held_hook.hpp"
#include "shooters_edge/client/world/world_things.hpp"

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
  eye.eye.x = 57 * ge::bsp::kUnitM;
  cl::carry_own_muzzle(s, eye);
  CHECK(ge::shooter::length(s.gun_end.at - V{57, 30, -8}) < 0.01f);
  eye.yaw = 1.5707963267948966;  // clockwise from above: along the map's x
  cl::carry_own_muzzle(s, eye);
  CHECK(ge::shooter::length(s.gun_end.at - V{87, 0, -8}) < 0.01f);
  // A weapon the game draws tells its end a frame late: brought up to this eye. One the window's
  // own hand told this frame stands.
  cl::OwnHandFire hand;
  cl::ThingsMuzzle gun;
  gun.end_drawn = true;
  gun.end[0] = 57, gun.end[1] = 30, gun.end[2] = -8;
  cl::FxFrame out;
  s.gun_end.by_hand = true;
  cl::own_muzzle_fx(hand, cl::no_fx(), gun, {}, s, out);
  CHECK(ge::shooter::length(s.gun_end.at - V{87, 0, -8}) < 0.01f);
  cl::own_muzzle_fx(hand, cl::no_fx(), gun, {}, s, out);
  CHECK(ge::shooter::length(s.gun_end.at - V{87, 0, -8}) < 0.01f);
  CHECK(!s.gun_end.by_hand);
}

// The hand is stepped after the effects: his cable is laid again from where it holds the gun now,
// the same links with nothing else moved.
TEST(his_cable_is_laid_again_from_the_gun_as_it_is_now) {
  for (const V gun : {V{40, 30, 0}, V{200, 0, 0}, V{0, -60, 0}}) {
    cl::FxState now, late;  // the gun known in time, and a frame late
    cl::FxFrame right, out;
    out.models.resize(3);
    for (cl::FxState* s : {&now, &late}) {
      s->on.own_things = true;
      CHECK(cl::take_hook_cable(*s, told(1, {10, 0, 0}, {400, 0, 0}, {10, 0, 0}), 1));
    }
    now.gun_end = {.drawn = true, .at = gun};
    cl::draw_hook_cables(now, 77, {0, 0, 0}, 1, 1, right);
    late.gun_end = {.drawn = true, .at = {40, 0, 0}};
    cl::draw_hook_cables(late, 77, {0, 0, 0}, 1, 1, out);
    out.models.emplace_back().modelindex = 5;  // his own figure, added since
    late.gun_end.at = gun;
    cl::lay_own_cable_again(late, out.models);
    CHECK(out.models.size() == right.models.size() + 4);
    std::erase_if(out.models, [](const cl::Placed& m) { return m.modelindex != 77; });
    CHECK(out.models.size() == right.models.size());
    for (size_t i = 0; i < right.models.size() && i < out.models.size(); ++i)
      CHECK(ge::shooter::length(out.models[i].origin - right.models[i].origin) < 0.01f);
    out.models.clear();
    cl::lay_own_cable_again(late, out.models);  // once a frame
    CHECK(out.models.empty());
  }
}

// Ours is a chain (`cr_items se`): its links lie still, one step apart from the gun, and end at the
// ring behind the hook.
TEST(our_chain_lies_still_and_ends_at_the_hooks_ring) {
  cl::FxState s;
  s.on.own_things = true;
  s.gun_end = {.drawn = true, .at = {10, 0, 0}};
  cl::take_hook_cable(s, told(1, {20, 0, 0}, {500, 0, 0}), 1);
  cl::FxFrame a, b;
  cl::draw_hook_cables(s, 77, {0, 0, 0}, 1, 1, a);
  cl::draw_hook_cables(s, 77, {0, 0, 0}, 1, 1.01, b);
  CHECK(a.models.size() > 10 && a.models.size() == b.models.size());
  float far = 0;
  for (size_t i = 0; i < a.models.size() && i < b.models.size(); ++i) {
    CHECK(a.models[i].angles.z == 0 && a.models[i].origin.x == b.models[i].origin.x);
    far = std::max(far, a.models[i].origin.x);
    if (i > 0 && i + 1 < a.models.size())
      CHECK(std::abs(a.models[i].origin.x - a.models[i - 1].origin.x - 30) < 0.01f);
  }
  CHECK_MSG(far > 465 && far < 480, std::to_string(far));  // the last link's middle
  // He hangs by it, a stride off: none is told, and the chain stays, its last link at the ring.
  s.hooks = {{0, {480, 0, 0}}};
  s.gun_end.at = {430, 0, 0};
  cl::FxFrame hangs, beside, home;
  cl::draw_hook_cables(s, 77, {440, 0, 0}, 1, 1.1, hangs);
  cl::draw_hook_cables(s, 77, {440, 0, 0}, 1, 5, hangs);
  CHECK(hangs.models.size() == 4 && std::abs(hangs.models[3].origin.x - 457) < 2);
  s.gun_end.at = {460, 0, 0};  // at the gun's mouth there is no room for one
  cl::draw_hook_cables(s, 77, {440, 0, 0}, 1, 5, beside);
  CHECK(beside.models.empty());
  // A few slow frames on, the hook is further than one step: the chain stays where it was told.
  s.gun_end.at = {430, 0, 0};
  s.hooks = {{0, {660, 0, 0}}};
  cl::FxFrame slow;
  cl::draw_hook_cables(s, 77, {440, 0, 0}, 1, 5.005, slow);
  CHECK(slow.models.size() == 2);
  s.hooks = {{1, {900, 0, 0}}};  // told as his: followed however far
  cl::FxFrame away;
  cl::draw_hook_cables(s, 77, {440, 0, 0}, 1, 5.006, away);
  CHECK(!away.models.empty() && away.models.back().origin.x > 860);
  s.hooks = {{2, {880, 0, 0}}};  // and goes with its hook, whatever another's does
  cl::draw_hook_cables(s, 77, {440, 0, 0}, 1, 5.01, home);
  CHECK(home.models.empty());
}

// The grapple in the hand: up while his hook is out, away for the game's gun when that fires.
TEST(the_hand_knows_his_hook_from_the_others) {
  cl::FxState s;
  cl::HeldHook h;
  h.place = 8;
  s.hook_me = 1;
  s.hook_me_at = {0, 0, 0};
  s.hooks = {{0, {400, 0, 0}}};  // another's, no cable of his told
  cl::watch_hook(h, s, 1);
  CHECK(!h.out && !cl::shows_hook(h, 1));
  cl::take_hook_cable(s, told(1, {16, 0, 0}, {120, 0, 0}), 1);
  s.hooks.push_back({0, {130, 0, 0}});
  cl::watch_hook(h, s, 1.02);
  CHECK(h.out && cl::shows_hook(h, 1.02) && h.runs == 1);
  // It bit, and he hangs by it: no cable is told, the hook stands where it was.
  cl::watch_hook(h, s, 2);
  CHECK(h.out && h.runs == 0);
  h.gun = true;
  CHECK(!cl::shows_hook(h, 2));
  h.gun = false;
  s.hooks.pop_back();
  cl::watch_hook(h, s, 2.1);
  CHECK(!h.out && cl::shows_hook(h, 2.1) && !cl::shows_hook(h, 3));
  // A game that says whose each is.
  s.hooks = {{2, {90, 0, 0}}, {1, {900, 0, 0}}};
  cl::watch_hook(h, s, 4);
  CHECK(h.out && h.at.x == 900);
  h.place = -1;  // no grapple of ours in this game's hand
  CHECK(!cl::shows_hook(h, 4));
}
