// Tests: the campaign's characters' bodies played
// (games/shooters_edge/games/rtcw/server/rtcw_campaign_anims.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's campaign pain, death and scripted clips
// ge:keywords rtcw campaign animation pain death playanim clearanim anim_condition resetscript
// ge:skill shooter testing
#include <algorithm>
#include <string>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "rtcw_test_figure.hpp"

namespace {

using rtcw_crowd::Crowd;
using namespace rtcw_figure;

const std::vector<sv::RtcwSpawnPairs> kHall = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "2000 0 0"}, {"angle", "0"}},
    {{"classname", "info_player_start"}, {"origin", "1000 0 0"}},
    {{"classname", "path_corner"}, {"targetname", "clock"}, {"origin", "2000 500 9"}},
};

// hans, whose script runs `orders` as he joins and then counts; his timers run down as his moves
// would count them.
struct Hall : Crowd {
  explicit Hall(const std::string& orders = "")
      : Crowd(kHall, ("hans\n{\nspawn\n{\n" + orders + "accum 0 inc 1\n}\n}\n").c_str(),
              {1000, 0, 0}, rtcw_crowd::open_level(), files()) {}

  gc::RtcwPlayerState& hans() { return game.clients[1]; }
  void step() {
    constexpr int32_t kFrame = 50;
    frame(game.level_time + kFrame);
    for (int32_t* t : {&hans().legs_timer, &hans().torso_timer}) *t = std::max(*t - kFrame, 0);
  }
  void steps(int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end;) step();
  }
  sv::RtcwHurt hurt(int32_t take) {
    sv::RtcwHurt h;
    h.slot = 1;
    h.take = take;
    hans().stats[gc::kRtcwStatHealth] -= take;
    return h;
  }
  int32_t counted() const {
    return c.scripts[static_cast<size_t>(c.casts[0].script)].script.counters[0];
  }
};

}  // namespace

TEST(pain_holds_it_while_it_plays) {
  Hall w;
  for (const std::string& fault : w.game.anims.faults)
    CHECK_MSG(fault.find("wolfanim") == std::string::npos, fault);  // it has clips, and no mesh
  w.hans().legs_timer = w.hans().torso_timer = 0;
  sv::RtcwHurt h = w.hurt(1);
  sv::rtcw_campaign_hurt(w.game, w.c, h);
  CHECK(clip(w.hans().legs_anim) != kFlinch);
  h = w.hurt(29);
  sv::rtcw_campaign_hurt(w.game, w.c, h);
  CHECK(clip(w.hans().legs_anim) == kFlinch || clip(w.hans().legs_anim) == kStagger);
  const int32_t now = w.game.level_time;
  const int32_t over = w.c.moods[1].pause_until;
  CHECK(over > now + 600 && w.c.fights[1].released_until == over);
  CHECK(w.c.acting[1].view_held_until == over && w.c.acting[1].pain.free_at > over);
  const auto toggled = w.hans().legs_anim;
  h = w.hurt(29);
  sv::rtcw_campaign_hurt(w.game, w.c, h);  // too soon
  CHECK(w.hans().legs_anim == toggled);
  const float yaw = w.c.drives[1].view.y;
  w.c.drives[1].ideal.y = yaw + 90;
  w.step();
  CHECK(w.c.drives[1].view.y == yaw);
  w.steps(2500);
  CHECK(w.c.drives[1].view.y != yaw);
}

TEST(it_dies_away_from_who_killed_it) {
  const struct {
    float yaw;
    Clip falls;
  } rows[] = {{180, kFallBack}, {0, kFallAhead}};  // the player stands at yaw 180 of it
  for (const auto& r : rows) {
    Hall w;
    w.hans().view_angles[1] = r.yaw;
    const sv::RtcwHurt h = w.hurt(110);
    CHECK(sv::rtcw_campaign_died(w.game, w.c, h) == sv::RtcwFall::kLies);
    CHECK_MSG(clip(w.hans().legs_anim) == r.falls, std::to_string(r.yaw));
  }
}

TEST(its_mind_is_told_to_its_body) {
  Hall w;
  const auto held = [&](int32_t cond) {
    return w.game.anims.now[1].value[static_cast<size_t>(cond)][0];
  };
  w.step();
  CHECK(held(gc::kRtcwCondHealthLevel) == 0 && held(gc::kRtcwCondSecondLife) == 0);
  CHECK(w.hans().ai_state == static_cast<int32_t>(w.c.minds[1].state));
  int32_t& health = w.hans().stats[gc::kRtcwStatHealth];
  const auto first = static_cast<int32_t>(
      w.c.casts[0].setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kStartingHealth)]);
  for (const auto& [left, level] : {std::pair{first / 2, 1U}, std::pair{first / 4, 2U}}) {
    health = left;
    w.step();
    CHECK(held(gc::kRtcwCondHealthLevel) == level);
  }
}

TEST(a_scripted_clip_holds_the_script_and_the_character) {
  Hall w("playanim Salute both\n");
  CHECK(clip(w.hans().legs_anim) == kSalute && w.hans().legs_timer > 0);
  CHECK(w.counted() == 0 && w.c.holds[1].still_until > w.game.level_time);
  w.steps(1000);
  CHECK(w.counted() == 1 && w.c.holds[1].still_until <= w.game.level_time);
}

TEST(clips_repeated_turned_and_forever) {
  Hall thrice("playanim salute both 3\n");
  Hall once("playanim salute both 1 clock\n");
  CHECK(thrice.hans().legs_timer > once.hans().legs_timer + 1000);
  CHECK(once.c.drives[1].ideal.y > 80 && once.c.drives[1].ideal.y < 100);
  Hall always("playanim salute legs forever\n");
  always.steps(5000);
  CHECK(always.counted() == 0 && always.hans().legs_timer > 9000 && always.hans().torso_timer == 0);
  Hall held("playanim salute both holdframe\nplayanim stagger both\n");
  held.steps(500);
  CHECK(held.hans().legs_timer >= 350);
  // the torso alone holds nothing
  Hall torso("playanim salute torso\n");
  torso.steps(100);
  CHECK(torso.counted() == 1 && torso.c.holds[1].still_until <= torso.game.level_time);
}

TEST(clips_stopped_and_conditions_told) {
  Hall cleared("playanim salute torso\nclearanim\n");
  cleared.step();
  CHECK(cleared.hans().torso_timer == 0 && cleared.counted() == 1);
  Hall reset("playanim salute torso\nresetscript\n");
  reset.steps(100);
  CHECK(reset.hans().torso_timer == 0 && reset.counted() == 1);
  Hall told("anim_condition special_condition vill1_karl\n");
  CHECK(told.game.anims.now[1].value[gc::kRtcwCondSpecialCondition][0] == 2);
  const struct {
    const char* orders;
    const char* says;
  } wrong[] = {
      {"playanim moonwalk both\n", "no clip named"},
      {"playanim salute arms\n", "legs, torso or both"},
      {"playanim salute both 1 nowhere\n", "nothing is named"},
      {"anim_condition special_condition moon\n", "one of its values"},
  };
  for (const auto& r : wrong) {
    const Hall w(r.orders);
    CHECK_MSG(w.c.faults.size() == 1 && w.c.faults[0].find(r.says) != std::string::npos,
              std::string(r.orders));
    CHECK(w.counted() == 1);
  }
}
