// Quake II's grapple and techs in Return to Castle Wolfenstein's match (rtcw_flag_things.hpp): the
// hook's flight, bite, pull and end, what a move foresees of it, and what each tech does.
//
// ge:summary Test: Quake II's hook and techs played in Return to Castle Wolfenstein's match
// ge:keywords test rtcw grapple hook techs cr_grapple cr_techs classic-remix amplifier autodoc
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "rtcw_match_field.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_harm.hpp"

namespace {

#if SE_BUILT_Q2

using namespace rtcw_test;

enum : uint8_t { kShield = 1, kAmplifier, kAccel, kAutodoc };

constexpr std::string_view kStarts = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redspawn"
"spawnflags" "3"
"origin" "-1000 -1000 24"
}
{
"classname" "team_CTF_bluespawn"
"spawnflags" "3"
"origin" "-1000 1000 24"
}
)";

struct Match : RtcwMatchField {
  gc::RtcwCommand held[2] = {};
  Match(const char* grapple, const char* techs)
      : RtcwMatchField(kStarts, "r", "b",
                       [=](sv::RtcwRulesSettings& s) { s.grapple = grapple, s.techs = techs; },
                       {{{400, -400, 0}, {432, 400, 512}}}) {
    for (gc::RtcwCommand& c : held) c.weapon = gc::kRtcwMpWeaponMp40;
  }
  sv::RtcwGameRules& r() { return *rules; }
  void step(int count = 1) {
    for (int i = 0; i < count; ++i) {
      frames(50);
      for (int n = 0; n < 2; ++n) {
        held[n].server_time = now;
        sv::rtcw_rules_move(r(), n, held[n]);
      }
      keep();
    }
  }
  void place(int n, sh::Vec3f at, float yaw, float pitch = 0) {
    stand(n, at.x, at.y, at.z);
    std::ranges::fill(player(n).velocity, 0.0f);
    const float to[3] = {pitch, yaw, 0};
    sv::rtcw_turn_view(r(), n, to);
    std::ranges::fill(held[n].angles, 0);
  }
  int32_t& stat(int n, int which) { return player(n).stats[which]; }
  int32_t& tech(int n) { return stat(n, gc::kRtcwStatTech); }
  int32_t hook(int n) { return r().flag.players[size_t(n)].hook; }
  float speed(int n) {
    const float* v = player(n).velocity;
    return sh::length({v[0], v[1], v[2]});
  }
  const sv::RtcwTechLying* lies(int32_t tech) {
    const auto at = std::ranges::find(r().flag.lying, tech, &sv::RtcwTechLying::tech);
    return at == r().flag.lying.end() ? nullptr : &*at;
  }
  // The points of `damage` by player 0 that player 1 loses.
  int32_t takes(int32_t damage) {
    stat(1, gc::kRtcwStatHealth) = 150;
    sv::rtcw_match_harm(r(), {.target = 1, .attacker = 0, .damage = damage, .cause = 17});
    return 150 - stat(1, gc::kRtcwStatHealth);
  }
};

TEST(the_hook_draws_him_to_the_wall_at_its_own_speed_and_lets_go_when_told) {
  Match m("q2", "");
  m.step(4);
  m.place(0, {-400, 200, 24}, 0, -20);
  m.step();
  m.types(0, {"hook"});
  const int32_t hook = m.hook(0);
  CHECK(hook >= 0);
  const sv::RtcwEnt& e = m.r().game.ents[size_t(hook)];
  CHECK(e.s.model > 0 && e.s.other_entity == 0);
  const float* fast = e.s.pos.delta;
  CHECK(std::abs(sh::length({fast[0], fast[1], fast[2]}) - 650) < 1);
  int waited = 0;
  while (m.stat(0, gc::kRtcwStatHookSpeed) == 0 && ++waited < 60) m.step();
  CHECK_MSG(waited > 15 && waited < 40, std::to_string(waited));
  CHECK(m.stat(0, gc::kRtcwStatHookSpeed) == 650);
  CHECK(std::abs(m.stat(0, gc::kRtcwStatHookPoint) - 400) <= 1);
  m.step(4);
  CHECK_MSG(std::abs(m.speed(0) - 650) < 60, std::to_string(m.speed(0)));
  m.step(30);
  CHECK_MSG(m.player(0).origin[0] > 340, std::to_string(m.player(0).origin[0]));
  CHECK(m.hook(0) == hook);
  CHECK(m.stat(0, gc::kRtcwStatHealth) >= 100);
  m.types(0, {"unhook"});
  CHECK(m.hook(0) < 0 && m.stat(0, gc::kRtcwStatHookSpeed) == 0);
  CHECK(sv::rtcw_hook_softens(m.r(), 0));
  m.step(10);
  CHECK(!sv::rtcw_hook_softens(m.r(), 0));
}

TEST(the_hook_hurts_a_player_and_comes_back) {
  Match m("q2", "");
  m.step(4);
  m.place(0, {-300, 200, 24}, 0);
  m.place(1, {0, 200, 24}, 180);
  m.step();
  m.stat(1, gc::kRtcwStatHealth) = 100;
  m.types(0, {"hook"});
  m.step(12);
  CHECK_MSG(m.stat(1, gc::kRtcwStatHealth) == 90, std::to_string(m.stat(1, gc::kRtcwStatHealth)));
  CHECK(m.hook(0) < 0);
}

TEST(one_tech_of_each_lies_in_the_match_and_one_goes_to_a_player) {
  Match m("", "q2");
  m.place(0, {0, 600, 24}, 0);
  m.place(1, {0, -600, 24}, 0);
  m.step(20);
  CHECK(m.r().flag.lying.empty());  // not in the first two seconds
  m.step(80);
  CHECK(m.r().flag.lying.size() == 4);
  const auto fetch = [&m](int32_t tech) {
    const sv::RtcwTechLying* t = m.lies(tech);
    CHECK(t != nullptr);
    if (t != nullptr)
      m.place(0, m.r().game.ents[size_t(t->entity)].r.origin + sh::Vec3f{0, 0, 10}, 0);
    m.step(2);
  };
  fetch(kAmplifier);
  const int32_t his = m.tech(0);
  CHECK(his != 0);
  CHECK(m.lies(his) == nullptr);
  fetch(his == kShield ? kAccel : kShield);
  CHECK(m.tech(0) == his);  // one at a time
  // Thrown, it lies again, and he is not handed it back at once.
  m.place(0, {0, 0, 24}, 90);
  m.types(0, {"drop", "tech"});
  CHECK(m.tech(0) == 0 && m.lies(his) != nullptr);
  m.step(3);
  CHECK(m.tech(0) == 0);
}

TEST(each_tech_does_what_it_says) {
  Match m("", "q2");
  m.step(4);
  m.place(0, {-200, 0, 24}, 0);
  m.place(1, {-200, 800, 24}, 0);
  m.step();
  CHECK(m.takes(40) == 40);
  m.tech(0) = kAmplifier;
  CHECK(m.takes(40) == 80);
  m.tech(1) = kShield;
  CHECK(m.takes(40) == 40);
  m.tech(0) = 0;
  CHECK(m.takes(40) == 20);
  // The AutoDoc: five points each half second, up to 150.
  m.tech(1) = kAutodoc;
  m.stat(1, gc::kRtcwStatHealth) = 100;
  m.step(20);
  const int32_t healed = m.stat(1, gc::kRtcwStatHealth);
  CHECK_MSG(healed >= 109 && healed <= 111, std::to_string(healed));
  // Time Accel: twice the rounds in the same time.
  const auto rounds = [&m](int32_t tech) {
    m.tech(0) = tech;
    gc::RtcwPlayerState& ps = m.player(0);
    ps.weapon = gc::kRtcwMpWeaponMp40;
    ps.weapon_state = 0, ps.weapon_time = ps.weapon_delay = 0;
    ps.ammo_clip[gc::kRtcwMpWeaponMp40] = 200;
    m.held[0].buttons = gc::kRtcwButtonAttack;
    m.step(20);
    m.held[0].buttons = 0;
    m.step(4);
    return 200 - ps.ammo_clip[gc::kRtcwMpWeaponMp40];
  };
  const int32_t alone = rounds(0), hurried = rounds(kAccel);
  CHECK_MSG(alone > 4 && hurried >= alone * 2 - 2 && hurried <= alone * 2 + 2,
            std::to_string(alone) + " then " + std::to_string(hurried));
}

TEST(a_tech_is_flung_when_its_owner_dies_or_leaves) {
  Match m("", "q2");
  m.step(4);
  m.tech(1) = kAccel;
  CHECK(m.takes(160) >= 150);
  CHECK(m.tech(1) == 0);
  CHECK(m.lies(kAccel) != nullptr);
  m.tech(0) = kShield;
  sv::rtcw_rules_gone(m.r(), 0);
  CHECK(m.lies(kShield) != nullptr);
}

TEST(a_match_without_them_has_neither) {
  Match m("", "");
  m.step(80);
  CHECK(m.r().flag.lying.empty());
  m.types(0, {"hook"});
  CHECK(m.hook(0) < 0);
  CHECK(m.told(0, "no grapple"));
}

#endif

}  // namespace
