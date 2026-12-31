// Return to Castle Wolfenstein's campaign doors: the open place, a use and the wait, teams, locks,
// the swing away from the user, the blocked turn back and the door that stays open.
//
// ge:summary Tests of Return to Castle Wolfenstein's campaign doors
// ge:keywords rtcw door func_door func_door_rotating door-team door-key door-blocked test
// ge:skill shooter
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_doors.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace {

namespace sv = shooters_edge::server;

// A level of doors: entities by number, each given a brush's box.
struct Hall {
  std::vector<sv::RtcwEnt> ents = std::vector<sv::RtcwEnt>(16);
  std::vector<sv::RtcwSpawnPairs> pairs = std::vector<sv::RtcwSpawnPairs>(16);
  sv::RtcwDoors doors;

  void door(int32_t n, const sv::RtcwSpawnPairs& p, ge::shooter::Vec3f mins,
            ge::shooter::Vec3f maxs) {
    sv::RtcwEnt& e = ents[size_t(n)];
    e.s.number = n;
    e.r.mins = mins;
    e.r.maxs = maxs;
    e.r.absmin = mins;
    e.r.absmax = maxs;
    pairs[size_t(n)] = p;
    CHECK(sv::rtcw_door_spawn(doors, e, p));
  }
  void finish() {
    std::vector<const sv::RtcwSpawnPairs*> all;
    all.reserve(pairs.size());
    for (const sv::RtcwSpawnPairs& p : pairs) all.push_back(&p);
    sv::rtcw_doors_finish(doors, ents.data(), all, 0);
  }
  // The frame's order: the paths followed (each place written), then the doors' step.
  void frame(int32_t now) {
    for (sv::RtcwEnt& e : ents) {
      float at[3];
      sv::rtcw_path_at(e.s.apos, now, at);
      e.r.angles = {at[0], at[1], at[2]};
    }
    sv::rtcw_doors_frame(doors, ents.data(), now);
  }
  float x(int32_t n, int32_t now) const {
    float at[3];
    sv::rtcw_path_at(ents[size_t(n)].s.pos, now, at);
    return at[0];
  }
  sv::RtcwDoorState state(int32_t n) { return sv::rtcw_door_of(doors, n)->state; }
};

const float kNowhere[3] = {0, 0, 0};

bool opens(sv::RtcwDoors& doors, sv::RtcwEnt* ents, int32_t n, const float (&user)[3], int32_t keys,
           int32_t now) {
  return sv::rtcw_door_use(doors, ents, n, user, keys, sv::RtcwDoorManner::kPlain, now) ==
         sv::RtcwDoorUse::kOpens;
}

}  // namespace

TEST(rtcw_door_slides_its_size_less_the_lip_and_shuts_after_its_wait) {
  Hall h;
  h.door(1, {{"classname", "func_door"}, {"angle", "0"}, {"speed", "100"}}, {0, 0, 0}, {64, 8, 96});
  h.finish();
  const sv::RtcwDoorPart& p = *sv::rtcw_door_of(h.doors, 1);
  CHECK(p.open[0] == 56.0f);  // 64 wide, 8 of lip left
  CHECK(p.open_ms == 560);
  CHECK(opens(h.doors, h.ents.data(), 1, kNowhere, 0, 1000));
  CHECK(h.x(1, 1050) == 0.0f);  // starts 50 ms on
  CHECK(h.x(1, 1330) == 28.0f);
  struct Step {
    int32_t now;
    sv::RtcwDoorState state;
  };
  const Step steps[] = {{1600, sv::RtcwDoorState::kOpening},
                        {1610, sv::RtcwDoorState::kOpen},
                        {3600, sv::RtcwDoorState::kOpen},
                        {3610, sv::RtcwDoorState::kShutting},
                        {4170, sv::RtcwDoorState::kShut}};
  for (const Step& s : steps) {
    h.frame(s.now);
    CHECK(h.state(1) == s.state);
  }
  CHECK(h.doors.portals.size() == 2);
  CHECK(h.doors.portals[0].open && !h.doors.portals[1].open);
}

TEST(rtcw_door_team_moves_as_one_led_by_the_lowest_number) {
  Hall h;
  h.door(3, {{"classname", "func_door"}, {"team", "gate"}, {"angle", "90"}}, {0, 0, 0},
         {8, 64, 96});
  h.door(5, {{"classname", "func_door"}, {"team", "gate"}, {"angle", "270"}}, {0, 64, 0},
         {8, 128, 96});
  h.finish();
  CHECK(sv::rtcw_door_of(h.doors, 5)->lead == 3);
  CHECK(sv::rtcw_door_of(h.doors, 3)->next == 5);
  CHECK(opens(h.doors, h.ents.data(), 5, kNowhere, 0, 0));
  CHECK(h.state(3) == sv::RtcwDoorState::kOpening);
  CHECK(h.state(5) == sv::RtcwDoorState::kOpening);
  // The lead is in use now: another touch on it does nothing until it shuts.
  CHECK(!opens(h.doors, h.ents.data(), 3, kNowhere, 0, 10));
}

TEST(rtcw_door_team_takes_its_sliding_parts_name_and_leaves_a_swinging_ones) {
  for (const bool swings : {false, true}) {
    const char* kind = swings ? "func_door_rotating" : "func_door";
    Hall h;
    h.door(3, {{"classname", kind}, {"team", "gate"}}, {0, 0, 0}, {8, 64, 96});
    h.door(5, {{"classname", kind}, {"team", "gate"}, {"targetname", "g"}}, {0, 64, 0},
           {8, 128, 96});
    h.finish();
    CHECK(sv::rtcw_door_of(h.doors, 3)->name == "g");
    CHECK(sv::rtcw_door_of(h.doors, 5)->name == (swings ? "g" : ""));
  }
}

TEST(rtcw_door_named_by_a_trigger_is_locked_and_one_named_by_an_ai_door_is_not) {
  Hall h;
  h.door(1, {{"classname", "func_door"}, {"targetname", "d1"}}, {0, 0, 0}, {64, 8, 96});
  h.door(2, {{"classname", "func_door"}, {"targetname", "d2"}}, {100, 0, 0}, {164, 8, 96});
  h.door(4, {{"classname", "func_door"}, {"key", "1"}}, {200, 0, 0}, {264, 8, 96});
  h.door(6, {{"classname", "func_door"}, {"key", "-1"}}, {300, 0, 0}, {364, 8, 96});
  h.pairs[8] = {{"classname", "trigger_multiple"}, {"target", "d1"}};
  h.pairs[9] = {{"classname", "trigger_aidoor"}, {"target", "d2"}};
  h.finish();
  CHECK(!opens(h.doors, h.ents.data(), 1, kNowhere, 0, 0));
  CHECK(opens(h.doors, h.ents.data(), 2, kNowhere, 0, 0));
  CHECK(!opens(h.doors, h.ents.data(), 4, kNowhere, 0, 0));
  CHECK(opens(h.doors, h.ents.data(), 4, kNowhere, 1 << 1, 0));
  CHECK(!opens(h.doors, h.ents.data(), 6, kNowhere, ~0, 0));
  CHECK(h.doors.refused == 3);
}

TEST(rtcw_door_swings_away_from_its_user) {
  // Hinged at the origin, the leaf along +x; it turns +90 (toward +y) unless the user is there.
  for (const float user_y : {-40.0f, 40.0f}) {
    Hall h;
    h.door(1, {{"classname", "func_door_rotating"}}, {0, -4, -48}, {64, 4, 48});
    h.finish();
    const float user[3] = {32, user_y, 0};
    CHECK(opens(h.doors, h.ents.data(), 1, user, 0, 0));
    const sv::RtcwDoorPart& p = *sv::rtcw_door_of(h.doors, 1);
    CHECK(p.degrees == (user_y > 0 ? -90.0f : 90.0f));
    CHECK(p.open_ms == 1000);
  }
}

TEST(rtcw_door_blocked_turns_back_from_where_it_is_unless_it_crushes) {
  for (const bool crusher : {false, true}) {
    Hall h;
    h.door(1, {{"classname", "func_door"}, {"speed", "100"}, {"spawnflags", crusher ? "4" : "0"}},
           {0, 0, 0}, {64, 8, 96});
    h.finish();
    opens(h.doors, h.ents.data(), 1, kNowhere, 0, 0);
    // 200 ms into its 560 ms run (from 50), 20 units out.
    sv::rtcw_door_blocked(h.doors, h.ents.data(), 1, 250);
    if (crusher) {
      CHECK(h.state(1) == sv::RtcwDoorState::kOpening);
    } else {
      CHECK(h.state(1) == sv::RtcwDoorState::kShutting);
      CHECK(h.x(1, 250) == 20.0f);
      CHECK(h.x(1, 450) == 0.0f);
    }
  }
}

TEST(rtcw_door_that_waits_minus_one_stays_open) {
  Hall h;
  h.door(1, {{"classname", "func_door"}, {"wait", "-1"}}, {0, 0, 0}, {64, 8, 96});
  h.finish();
  opens(h.doors, h.ents.data(), 1, kNowhere, 0, 0);
  for (int32_t now = 0; now <= 20000; now += 50) h.frame(now);
  CHECK(h.state(1) == sv::RtcwDoorState::kOpen);
}

TEST(rtcw_door_swings_by_how_it_is_used_unless_it_is_an_iron_one) {
  struct Case {
    sv::RtcwDoorManner manner;
    const char* type;
    int32_t open_ms, shut_ms;
  };
  constexpr Case kCases[] = {{sv::RtcwDoorManner::kPlain, "1", 1000, 1000},
                             {sv::RtcwDoorManner::kSoft, "1", 2000, 2000},
                             {sv::RtcwDoorManner::kKicked, "1", 500, 1000},
                             {sv::RtcwDoorManner::kSoft, "5", 1000, 1000}};
  for (const Case& c : kCases) {
    Hall h;
    h.door(1, {{"classname", "func_door_rotating"}, {"type", c.type}}, {0, -4, -48}, {64, 4, 48});
    h.finish();
    CHECK(sv::rtcw_door_use(h.doors, h.ents.data(), 1, kNowhere, 0, c.manner, 0) ==
          sv::RtcwDoorUse::kOpens);
    CHECK(h.ents[1].s.apos.duration == c.open_ms);
    for (int32_t now = 0; now < 20000 && h.state(1) != sv::RtcwDoorState::kShutting; now += 50)
      h.frame(now);
    CHECK(h.ents[1].s.apos.duration == c.shut_ms);
  }
}

TEST(rtcw_door_says_when_it_is_locked_and_when_a_use_did_nothing) {
  Hall h;
  h.door(1, {{"classname", "func_door"}, {"key", "-1"}}, {0, 0, 0}, {64, 8, 96});
  h.door(2, {{"classname", "func_door"}}, {0, 0, 0}, {64, 8, 96});
  h.finish();
  using By = sv::RtcwDoorBy;
  const auto use = [&](int32_t n, By by = By::kHand) {
    return sv::rtcw_door_use(h.doors, h.ents.data(), n, kNowhere, 0, sv::RtcwDoorManner::kPlain, 0,
                             by);
  };
  CHECK(use(1) == sv::RtcwDoorUse::kLocked);
  CHECK(use(1, By::kNamed) == sv::RtcwDoorUse::kLocked);
  CHECK(use(1, By::kNobody) == sv::RtcwDoorUse::kOpens);  // a level's script holds every key
  CHECK(use(2) == sv::RtcwDoorUse::kOpens);
  CHECK(use(2) == sv::RtcwDoorUse::kNothing);
  CHECK(use(3) == sv::RtcwDoorUse::kNothing);
}

TEST(rtcw_door_the_map_itself_uses_opens_whatever_its_lock_and_turns_back_under_way) {
  Hall h;
  h.door(1, {{"classname", "func_door"}, {"key", "-1"}, {"wait", "-1"}}, {0, 0, 0}, {64, 8, 96});
  h.finish();
  CHECK(sv::rtcw_door_by_map(h.doors, h.ents.data(), 1, kNowhere, 0));
  CHECK(h.state(1) == sv::RtcwDoorState::kOpening && h.doors.refused == 0);
  h.frame(100);
  CHECK(!sv::rtcw_door_by_map(h.doors, h.ents.data(), 1, kNowhere, 100));
  CHECK(h.state(1) == sv::RtcwDoorState::kShutting);
  CHECK(!sv::rtcw_door_by_map(h.doors, h.ents.data(), 9, kNowhere, 100));
}
