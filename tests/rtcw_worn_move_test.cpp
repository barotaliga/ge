// Another game's movement and box on this game's players (rtcw_worn_move.hpp): the rows are the
// ones that game lends every other, and a player on the course runs, jumps, lands, leans and
// crouches by them; a campaign character never does.
//
// ge:summary Tests: Quake's, Quake II's and Quake III Arena's movement and box on RtCW's players
// ge:keywords rtcw classic-remix worn-move sv_physics sv_body speed jump air-gain box crouch test
// ge:skill classic shooter move
// test-links: ge_classic
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

using namespace ge::classic;
namespace sh = ge::shooter;

namespace {

constexpr int kMsec = 8;

// One player on the course, stepped by commands of `kMsec`.
struct Player {
  std::unique_ptr<RtcwMoveCourse> course;
  RtcwRelease release;
  RtcwPlayerState ps;
  RtcwMoveKeep keep{};
  RtcwMove m{};
  RtcwCommand last{};
  const RtcwWornMove* physics;
  const sh::BodyBoxes* body;

  Player(std::string_view moves_as, std::string_view boxed_as, RtcwRelease of = RtcwRelease::kMulti,
         Vec3f at = {0, 0, 40})
      : release(of),
        ps(rtcw_spawn_state(at)),
        physics(rtcw_worn_move(moves_as)),
        body(sh::body_boxes(boxed_as)) {
    std::string why;
    course = rtcw_move_course(&why);
    CHECK_MSG(course != nullptr, why);
    rtcw_wear_body(ps, body);
    if (physics != nullptr) {
      ps.speed = physics->speed;
      course->tracer->set_rules(physics->collision().trace_rules);
    }
    last.server_time = ps.command_time;
    steps(100, {});
  }
  void step(RtcwCommand c) {
    c.server_time = last.server_time + kMsec;
    c.weapon = static_cast<uint8_t>(ps.weapon);
    m = {};
    m.physics = physics;
    m.body = body;
    m.cmd = c;
    m.old_cmd = last;
    rtcw_move(ps, keep, m, course->world(release), rtcw_move_rules(release));
    last = c;
  }
  void steps(int n, const RtcwCommand& c) {
    for (int i = 0; i < n; ++i) step(c);
  }
  bool grounded() const { return ps.ground_entity != kRtcwEntityNone; }
  float ground_speed() const { return std::hypot(ps.velocity[0], ps.velocity[1]); }
};

RtcwCommand keys(int forward, int up = 0, int32_t buttons = 0) {
  RtcwCommand c{};
  c.forward_move = static_cast<int8_t>(forward);
  c.up_move = static_cast<int8_t>(up);
  c.buttons = static_cast<uint8_t>(buttons);
  return c;
}

// The commands a grounded player waits, the jump pressed anew every other one, until he is off.
int waits_to_jump(Player& p) {
  for (int i = 0; i < 200; ++i) {
    p.step(keys(0, i % 2 == 0 ? 127 : 0));
    if (!p.grounded()) return i;
  }
  return -1;
}

}  // namespace

TEST(the_settings_name_three_games_and_nothing_else) {
  for (const char* id : {"q1", "q2", "q3"}) {
    CHECK(rtcw_worn_move(id) != nullptr);
    CHECK(sh::body_boxes(id) != nullptr);
  }
  for (const char* id : {"", "rtcw", "Q1"}) CHECK(rtcw_worn_move(id) == nullptr);
}

#if SE_BUILT_Q3
TEST(the_rows_are_what_those_games_lend_quake_iii_arena) {
  for (const char* id : {"q1", "q2"}) {
    const auto* lent = shooters_edge::profiles::q3_physics_as(id);
    if (lent == nullptr) continue;  // that game is not built
    const RtcwWornMove& ours = *rtcw_worn_move(id);
    CHECK(ours.speed == lent->speed);
    CHECK(ours.friction == lent->feel.friction);
    CHECK(ours.jump_adds == lent->feel.jump_adds);
    CHECK(sh::collision_number(&ours.collision()) == lent->collision);
  }
}
#endif

TEST(a_run_reaches_the_worn_games_speed_and_a_sprint_adds_nothing) {
  struct Case {
    const char* game;
    float speed;
  };
  for (const Case& c : {Case{"q1", 320}, Case{"q2", 300}, Case{"q3", 320}})
    for (const RtcwRelease release : {RtcwRelease::kSingle, RtcwRelease::kMulti}) {
      Player p(c.game, "", release);
      const int32_t rested = p.ps.sprint_time;
      p.steps(60, keys(127, 0, kRtcwButtonSprint));
      CHECK_MSG(std::fabs(p.ground_speed() - c.speed) < 1,
                std::string(c.game) + " runs at " + std::to_string(p.ground_speed()));
      CHECK(p.ps.sprint_time >= rested);
    }
}

TEST(a_jump_follows_a_landing_as_soon_as_the_worn_game_lets_it) {
  // A fall from a jump's height: Quake II's player waits, the other two do not.
  const auto waits = [](const char* game) {
    Player p(game, "", RtcwRelease::kSingle);
    p.step(keys(0, 127));
    CHECK(!p.grounded());
    for (int i = 0; i < 200 && !p.grounded(); ++i) p.step({});
    CHECK(p.grounded());
    return waits_to_jump(p) * kMsec;
  };
  CHECK_MSG(waits("q1") == 0, std::to_string(waits("q1")));
  CHECK_MSG(waits("q3") == 0, std::to_string(waits("q3")));
  CHECK_MSG(std::abs(waits("q2") - 144) <= 2 * kMsec, std::to_string(waits("q2")));
}

TEST(a_jump_costs_no_stamina_under_another_games_movement) {
  Player own("", "", RtcwRelease::kSingle), worn("q3", "", RtcwRelease::kSingle);
  const int32_t rested = worn.ps.sprint_time;
  for (Player* p : {&own, &worn}) p->step(keys(0, 127));
  CHECK(worn.ps.sprint_time == rested);
  CHECK(own.ps.sprint_time < rested);
}

TEST(quakes_air_turns_a_strafing_jump) {
  // Off the ground at a run, then sideways alone: Quake's player gains all he may (30 units a
  // second) at once, the others a little a command (2.56, which the wire rounds to 3).
  const auto across = [](const char* game) {
    Player p(game, "");
    p.steps(40, keys(127));
    p.step(keys(127, 127));
    RtcwCommand side{};
    side.right_move = 127;
    p.steps(5, side);
    CHECK(!p.grounded());
    return std::fabs(p.ps.velocity[1]);
  };
  CHECK_MSG(std::fabs(across("q1") - 30) < 0.5f, std::to_string(across("q1")));
  CHECK_MSG(std::fabs(across("q3") - 15) < 0.5f, std::to_string(across("q3")));
}

TEST(a_player_who_touches_a_wall_comes_free_of_it) {
  // The box's side exactly on the crate's: by the older rules inside it.
  for (const char* game : {"q1", "q2"}) {
    Player p(game, "q1", RtcwRelease::kMulti, {1200, 544, 40});
    p.steps(100, keys(127));  // up against the crate
    const float wall = std::round(p.ps.origin[0]);
    p.ps.origin[0] = wall;
    RtcwCommand side{};
    side.right_move = 127;
    p.steps(20, side);
    CHECK_MSG(p.ps.origin[1] < 540, std::string(game) + " at " + std::to_string(p.ps.origin[1]));
  }
}

TEST(the_box_is_the_worn_games_and_so_is_the_crouch) {
  struct Case {
    const char* game;
    float half, stand, crouched, speed;
  };
  for (const Case& c :
       {Case{"q1", 16, 32, 32, 226}, Case{"q2", 16, 32, 4, 100}, Case{"q3", 15, 32, 16, 80}}) {
    Player p("q3", c.game);
    CHECK(p.ps.maxs[0] == c.half && p.ps.maxs[2] == c.stand);
    p.steps(120, keys(127, -127));
    CHECK_MSG(p.m.maxs.z == c.crouched, std::string(c.game) + " " + std::to_string(p.m.maxs.z));
    CHECK_MSG(std::fabs(p.ground_speed() - c.speed) < 1,
              std::string(c.game) + " crouches at " + std::to_string(p.ground_speed()));
    // (A body that never crouches is slowed by the key held with another, as on any two keys.)
    CHECK(((p.ps.move_flags & kRtcwFlagDucked) != 0) == (c.crouched < c.stand));
  }
  // The game's own box put back is the spawned player's.
  RtcwPlayerState ps = rtcw_spawn_state({});
  const RtcwPlayerState own = ps;
  rtcw_wear_body(ps, sh::body_boxes("q2"));
  rtcw_wear_body(ps, nullptr);
  CHECK(std::equal(std::begin(own.maxs), std::end(own.maxs), std::begin(ps.maxs)));
  CHECK(ps.crouch_max_z == own.crouch_max_z && ps.view_height == own.view_height);
  CHECK(ps.stand_view_height == own.stand_view_height);
  CHECK(ps.crouch_view_height == own.crouch_view_height);
  CHECK(ps.dead_view_height == own.dead_view_height);
}

TEST(a_player_still_leans_and_a_character_keeps_its_own_movement) {
  Player p("q1", "q1");
  RtcwCommand lean{};
  lean.weapon_buttons = kRtcwWeaponLeanLeft;
  p.steps(60, lean);
  CHECK(p.ps.lean != 0);

  Player one("q1", ""), other("", "");
  one.course->tracer->set_rules(ge::bsp::TraceRules::q3);
  for (Player* c : {&one, &other}) {
    c->ps = rtcw_spawn_state({0, 0, 40});
    c->ps.ai_character = 1;
    c->keep = {};
    c->last = {};
    c->last.server_time = c->ps.command_time;
    c->steps(60, keys(127));
    c->step(keys(127, 127));
    c->steps(20, keys(127));
  }
  for (int k = 0; k < 3; ++k) {
    CHECK_BITS(one.ps.origin[k], other.ps.origin[k]);
    CHECK_BITS(one.ps.velocity[k], other.ps.velocity[k]);
  }
}
