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
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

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

// A match with player 0 at a wall 800 units off, his hook just thrown a little upward.
struct Hooked : Match {
  int32_t thrown = -1;
  Hooked() : Match("q2", "") {
    step(4);
    place(0, {-400, 200, 24}, 0, -20);
    step();
    types(0, {"hook"});
    thrown = hook(0);
  }
  // How many steps until the hook has bitten, or `most`.
  int bites_after(int most) {
    for (int n = 0; n < most; ++n, step())
      if (stat(0, gc::kRtcwStatHookSpeed) != 0) return n;
    return most;
  }
};

TEST(a_hook_flies_as_a_thing_of_its_owners) {
  Hooked m;
  if (m.thrown < 0) return CHECK(false);
  const gc::RtcwEntityState& told = m.r().game.ents[size_t(m.thrown)].s;
  CHECK(told.other_entity == 0);
  CHECK(told.model > 0);
  const float* way = told.pos.delta;
  CHECK(std::abs(std::hypot(way[0], way[1], way[2]) - 650) < 1);
}

TEST(a_hook_that_bites_carries_him_to_the_wall_unhurt) {
  Hooked m;
  const int flown = m.bites_after(60);
  CHECK_MSG(flown > 15 && flown < 40, std::to_string(flown));
  CHECK(std::abs(m.stat(0, gc::kRtcwStatHookPoint) - 400) <= 1);  // told where: the wall
  float fastest = 0;
  for (int n = 0; n < 34; ++n, m.step()) fastest = std::max(fastest, m.speed(0));
  CHECK_MSG(fastest > 590 && fastest < 710, std::to_string(fastest));
  const float reached = m.player(0).origin[0];
  CHECK_MSG(reached > 340, std::to_string(reached));
  CHECK(m.hook(0) == m.thrown && m.stat(0, gc::kRtcwStatHealth) >= 100);
}

TEST(a_word_ends_the_hook_and_the_fall_after_it_is_soft_for_a_moment) {
  Hooked m;
  m.bites_after(60);
  m.types(0, {"unhook"});
  CHECK(m.stat(0, gc::kRtcwStatHookSpeed) == 0);
  CHECK(m.hook(0) == -1);
  std::string soft;
  for (int n = 0; n < 2; ++n, m.step(10))
    soft += sv::rtcw_hook_softens(m.r(), 0) ? "soft " : "hard ";
  CHECK_MSG(soft == "soft hard ", soft);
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

TEST(the_four_techs_come_out_two_seconds_in_one_of_each) {
  Match m("", "q2");
  m.place(0, {0, 600, 24}, 0);
  m.place(1, {0, -600, 24}, 0);
  std::vector<size_t> seen;
  for (const int more : {20, 80}) m.step(more), seen.push_back(m.r().flag.lying.size());
  CHECK(seen == std::vector<size_t>({0, 4}));
  for (int32_t tech = kShield; tech <= kAutodoc; ++tech)
    CHECK_MSG(m.lies(tech) != nullptr, "tech " + std::to_string(tech));
}

TEST(a_player_carries_one_tech_and_may_throw_it_away) {
  Match m("", "q2");
  m.place(1, {0, -600, 24}, 0);
  m.step(100);
  std::vector<int32_t> carried;
  // Over every one there is: the first he touches is the one he keeps.
  for (int32_t tech = kShield; tech <= kAutodoc; ++tech) {
    if (const sv::RtcwTechLying* there = m.lies(tech); there != nullptr) {
      sh::Vec3f at = m.r().game.ents[size_t(there->entity)].r.origin;
      at.z += 10;
      m.place(0, at, 0);
    }
    m.step(2);
    carried.push_back(m.tech(0));
  }
  const int32_t kept = carried.front();
  CHECK(kept != 0 && std::ranges::count(carried, kept) == 4);
  m.place(0, {0, 0, 24}, 90);
  m.types(0, {"drop", "tech"});
  m.step(3);  // it lies at his feet, and is not his again at once
  CHECK(m.tech(0) == 0 && m.r().flag.lying.size() == 4);
}

TEST(the_amplifier_doubles_a_blow_and_the_shield_halves_it) {
  Match m("", "q2");
  m.step(5);
  struct Row {
    int32_t his, theirs, lost;
  };
  for (const Row& row :
       {Row{0, 0, 40}, Row{kAmplifier, 0, 80}, Row{kAmplifier, kShield, 40}, Row{0, kShield, 20}}) {
    m.tech(0) = row.his, m.tech(1) = row.theirs;
    const int32_t lost = m.takes(40);
    CHECK_MSG(lost == row.lost, std::to_string(row.his) + "/" + std::to_string(row.theirs) +
                                    " took " + std::to_string(lost));
  }
}

TEST(the_autodoc_gives_ten_points_a_second) {
  Match m("", "q2");
  m.step(5);
  int32_t& health = m.stat(0, gc::kRtcwStatHealth);
  health = 100, m.tech(0) = kAutodoc;
  m.step(20);
  CHECK_MSG(std::abs(health - 110) <= 1, std::to_string(health));
}

TEST(the_accelerator_fires_twice_the_rounds) {
  int32_t left[2] = {};
  for (const bool hurried : {false, true}) {
    Match m("", "q2");
    m.place(0, {-200, 0, 24}, 0);
    m.step(5);
    m.tech(0) = hurried ? int32_t{kAccel} : 0;
    int32_t& clip = m.player(0).ammo_clip[gc::kRtcwMpWeaponMp40];
    clip = 200;
    m.held[0].buttons = gc::kRtcwButtonAttack;
    m.step(24);
    left[hurried] = clip;
  }
  const int32_t alone = 200 - left[0], quick = 200 - left[1];
  CHECK_MSG(alone > 4 && std::abs(quick - 2 * alone) <= 2,
            std::to_string(alone) + " then " + std::to_string(quick));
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
