// Quake's monsters' attacks in this campaign (rtcw_guest_acts.hpp).
//
// ge:summary Quake's shared monster attack steps run by a guest here: its lines, blows and throws
// ge:keywords rtcw classic-remix sv_monsters guest q1_acts knight ogre fiend shambler zombie hound
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/q1/defs/q1_built.hpp"
#include "shooters_edge/rtcw/server/rtcw_guest_acts.hpp"

#if SE_BUILT_Q1
#include "gen3/angles.hpp"
#include "shooters_edge/q1/defs/q1_arms.hpp"
#include "shooters_edge/q1/defs/q1_monster_attacks.hpp"
#include "shooters_edge/q1/defs/q1_muzzles.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q1

namespace {

namespace acts = gc::q1_acts;
using Shot = RtcwGuestShot;

constexpr float kStrikesWithin = 60;  // a blow, and as near as it goes for one
constexpr float kStridesASecond = 10;

acts::Slot slot_of(int32_t attack) {
  if (attack == gc::kRtcwGuestCharge) return acts::Slot::charge;
  return attack < gc::kRtcwGuestBlows ? acts::Slot::melee : acts::Slot::missile;
}

struct InWolfenstein {
  const RtcwGuestActor& who;

  sh::Vec3f from(int n) const {
    const gc::Q1Muzzle at = gc::q1_muzzle(who.row().name, n).at;
    return who.gun(at.ahead, at.right, at.up);
  }
  sh::Vec3f at_him(sh::Vec3f from) const {
    sh::Vec3f way = who.enemy->eye - from;
    sh::normalize(way);
    return way;
  }
  bool strikes() const { return who.to_enemy() <= kStrikesWithin && who.clear(); }

  float roll() { return static_cast<float>(ge::core::next(who.c.rng)); }
  float foe_dist() const { return who.to_enemy(); }
  bool sees_foe() const { return who.clear(); }
  void aim() { who.turn_to_enemy(); }
  void charge(float stride) {
    who.turn_to_enemy();
    who.mine().strides = stride * kStridesASecond;
  }
  void say(acts::Voice, std::string_view name) { who.heard(name); }
  void flash(bool) {}

  void pellets(int count, float points, float spread) {
    if (who.enemy == nullptr) return;
    Shot one;
    one.from = from(0);
    one.damage = static_cast<int32_t>(points);
    one.reach = gc::kQ1PelletReach;
    const sh::Vec3f straight = at_him(one.from);
    const sh::ViewAxes round = sh::angle_vectors(ge::gen3::to_angles(straight));
    while (count-- > 0) {
      const float aside = 2 * roll() - 1, over = 2 * roll() - 1;
      one.way = straight + round.right * (aside * spread) + round.up * (over * spread);
      who.lets_go(one);
    }
  }
  void claws(float points) {
    if (who.enemy != nullptr) who.hurts(static_cast<int32_t>(points), at_him(who.eye()));
  }
  void blow(int draws, float factor) {
    if (who.enemy == nullptr || !strikes()) return;
    float drawn = 0.5F / factor;  // to the nearest whole point
    while (draws-- > 0) drawn += roll();
    claws(drawn * factor);
  }
  void hurl(const acts::Thrown& what, int n, float aside) {
    if (who.enemy == nullptr) return;
    Shot sent;
    sent.what = Shot::What::kSent;
    sent.attack = who.mine().attack;
    sent.from = from(n);
    // what falls is aimed as from its eye, level with its hand
    const float over = what.lob > 0 ? sent.from.z - who.eye().z : 0;
    sent.way = at_him(sent.from - sh::Vec3f{0, 0, over});
    sent.way = sent.way + sh::angle_vectors(ge::gen3::to_angles(sent.way)).right * aside;
    sh::normalize(sent.way);
    who.lets_go(sent);
  }
  void stroke(float reach, float points) {
    if (who.enemy == nullptr) return;
    Shot bolt;
    bolt.what = Shot::What::kStroke;
    bolt.from = from(0);
    bolt.way = at_him(bolt.from);
    bolt.reach = reach;
    bolt.damage = static_cast<int32_t>(points);
    who.lets_go(bolt);
  }
  // The shambler's, kept in its rounds, which none of Quake's go.
  float claw() const { return static_cast<float>(who.mine().loops); }
  void set_claw(float factor) { who.mine().loops = static_cast<int32_t>(factor); }
};

acts::Leap leap_by(const RtcwGuestActor& who) {
  return who.mine().attack == gc::kRtcwGuestBlows ? acts::leap_of(who.row().name) : acts::Leap{};
}

}  // namespace

void rtcw_quake_guest_begins(const RtcwGuestActor& who, int32_t attack) {
  RtcwGuestNow& g = who.mine();
  g.attack = attack;
  g.burst_frame = g.loops = 0;
  g.burst_until = 0;
  const acts::Leap leap = leap_by(who);
  if (!leap.leaps()) {
    rtcw_quake_guest_steps(who);
    return;
  }
  who.turn_to_enemy();
  who.turn(who.c.drives[who.at()].ideal.y, true);
  who.jumps(sh::angle_vectors({0, who.facing(), 0}).forward * leap.along +
            sh::Vec3f{0, 0, leap.up});
  who.heard(leap.goes);
}

bool rtcw_quake_guest_steps(const RtcwGuestActor& who) {
  RtcwGuestNow& g = who.mine();
  g.strides = 0;
  if (who.enemy == nullptr || leap_by(who).leaps()) return false;  // down again, a leap is done
  InWolfenstein here{who};
  return acts::step(here, who.row().name, slot_of(g.attack), ++g.burst_frame);
}

RtcwGuestLeap rtcw_quake_guest_leap(const RtcwGuestActor& who) {
  const acts::Leap leap = leap_by(who);
  RtcwGuestLeap to{0, leap.strikes, leap.lands, 0};
  const float* v = who.ps().velocity;
  if (sh::length({v[0], v[1], v[2]}) > leap.fast)
    to.hurts = static_cast<int32_t>(leap.hit +
                                    leap.hit_more * static_cast<float>(ge::core::next(who.c.rng)));
  return to;
}

#else

void rtcw_quake_guest_begins(const RtcwGuestActor&, int32_t) {}
bool rtcw_quake_guest_steps(const RtcwGuestActor&) { return false; }
RtcwGuestLeap rtcw_quake_guest_leap(const RtcwGuestActor&) { return {}; }

#endif

}  // namespace shooters_edge::server
