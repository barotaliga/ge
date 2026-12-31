// Return to Castle Wolfenstein's character blocked on its way: a copy's run (stopped, reached or
// run out), which of the things touched blocks, the look over the frames (still, past the goal,
// the script taking it, stepping aside, the rest) and the search's one character a frame.
//
// ge:summary Tests of Return to Castle Wolfenstein's character blocked on its way
// ge:keywords rtcw cast blocked avoid step-aside test
// ge:skill shooter
#include <array>
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_block.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
using ge::shooter::Vec3f;
using Kind = sv::RtcwBlockHost::Blocker::Kind;

// A floor at height 0 and one wall across x at `wall_x`, answered as entity `wall`; every entity
// stops a run. What each entity is as a blocker, and what the ear and the asked answer.
struct Field {
  float wall_x = 1e9f;
  int32_t wall = gc::kRtcwEntityWorld;
  std::array<sv::RtcwBlockHost::Blocker, 128> blockers{};
  sv::RtcwBlock other;  // the character in slot 5
  bool takes = false;   // the script takes `blocked`
  bool finds = false;   // an asked character finds somewhere to go
  int32_t heard = 0, asked = 0;

  static gc::RtcwTrace trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t,
                             int32_t) {
    const auto& f = *static_cast<const Field*>(ctx);
    gc::RtcwTrace t;
    const Vec3f run = end - start;
    if (start.z + mins.z + run.z < 0 && run.z < 0) {
      t.fraction = (start.z + mins.z) / -run.z;
      t.normal = {0, 0, 1};
      t.entity = gc::kRtcwEntityWorld;
    }
    const float front = f.wall_x - maxs.x;
    if (run.x > 0 && start.x <= front && start.x + run.x > front) {
      const float at = (front - start.x) / run.x;
      if (at < t.fraction) {
        t.fraction = at;
        t.normal = {-1, 0, 0};
        t.entity = f.wall;
      }
    }
    t.fraction = t.fraction < 0 ? 0 : t.fraction;
    t.end = start + run * t.fraction;
    return t;
  }
  static int32_t contents(void*, Vec3f, int32_t) { return 0; }
  static bool stops(void*, int32_t) { return true; }
  static gc::RtcwCommand command(void*, Vec3f, float) { return {}; }
  static int32_t travel(void*, Vec3f) { return 0; }
  static sv::RtcwBlockHost::Blocker blocker(void* ctx, int32_t entity) {
    auto& f = *static_cast<Field*>(ctx);
    sv::RtcwBlockHost::Blocker b = f.blockers[static_cast<size_t>(entity % 128)];
    if (b.kind == Kind::kCharacter) b.block = &f.other;
    return b;
  }
  static bool ask(void* ctx, int32_t, Vec3f& at) {
    auto& f = *static_cast<Field*>(ctx);
    ++f.asked;
    at = {0, 100, 24};
    return f.finds;
  }
  static bool hear(void* ctx, int32_t) {
    auto& f = *static_cast<Field*>(ctx);
    ++f.heard;
    return f.takes;
  }
};

sv::RtcwBlockHost host_of(Field& f) {
  return {&f,
          {&f, {&f, Field::trace, Field::contents}, Field::stops, Field::command},
          Field::travel,
          Field::blocker,
          Field::ask,
          Field::hear};
}

gc::RtcwCommand forward() {
  gc::RtcwCommand cmd;
  cmd.forward_move = 127;
  return cmd;
}

// A body standing on the floor at the origin, walking towards +x at the wall.
sv::RtcwBlockNow walking(int32_t now) {
  sv::RtcwBlockNow n;
  n.ps = gc::rtcw_spawn_state({0, 0, 24});
  n.ps.ground_entity = gc::kRtcwEntityWorld;
  n.cmd = forward();
  n.last_cmd = forward();
  n.now = now;
  n.self = 3;
  n.has_goal = true;
  n.goal = {300, 0, 24};
  return n;
}

}  // namespace

TEST(rtcw_cast_block_predict_stops_reaches_or_runs_out) {
  const gc::RtcwPlayerState ps = gc::rtcw_spawn_state({0, 0, 24});
  struct Step {
    int32_t wall, hit;
    sv::RtcwRunStop stop;
  };
  const Step steps[] = {
      {5, 3, sv::RtcwRunStop::kStopped},  // something else in the way
      {5, 5, sv::RtcwRunStop::kReached},  // what it heads for
      {5, -1, sv::RtcwRunStop::kNone},    // no stop asked: it slides on
  };
  for (const Step& st : steps) {
    Field f;
    f.wall_x = 40;
    f.wall = st.wall;
    const sv::RtcwPredict p = sv::rtcw_cast_predict(ps, forward(), 5, 400, st.hit, host_of(f).run);
    CHECK_MSG(p.stop == st.stop, std::to_string(st.hit));
    CHECK(p.end.x < 40.0f);
    CHECK(p.ground == gc::kRtcwEntityWorld);
  }
}

TEST(rtcw_cast_block_the_blocker_among_what_it_touched) {
  struct Step {
    Vec3f end, other_velocity;
    int32_t other_aside;  // ms
    Kind kind;
    bool keeps_place, finds, blocks;
  };
  const Step steps[] = {
      {{30, 0, 24}, {}, 0, Kind::kScriptMover, false, false, true},
      {{30, 0, 24}, {}, 0, Kind::kPlayer, false, false, true},
      {{30, 0, 24}, {}, 0, Kind::kEntity, false, false, false},  // it got on past it
      {{5, 0, 24}, {}, 0, Kind::kEntity, false, false, true},    // it hardly moved
      {{30, 0, 24}, {}, 0, Kind::kCharacter, false, false, false},
      {{30, 0, 24}, {}, 9800, Kind::kCharacter, false, false, true},  // asked lately, still there
      {{30, 0, 24}, {}, 0, Kind::kCharacter, true, true, false},      // keeps its place: asked
      {{30, 0, 24}, {}, 0, Kind::kCharacter, true, false, true},      // asked, nowhere to go
      {{30, 0, 24}, {50, 0, 0}, 9800, Kind::kCharacter, true, false, false},  // walking away
  };
  for (const Step& st : steps) {
    Field f;
    f.blockers[5].kind = st.kind;
    f.blockers[5].origin = {40, 0, 24};
    f.blockers[5].velocity = st.other_velocity;
    f.other.aside_until = st.other_aside;
    f.other.keeps_place = st.keeps_place;
    f.finds = st.finds;
    sv::RtcwPredict run;
    run.end = st.end;
    run.touch_count = 2;
    run.touch[0] = gc::kRtcwEntityWorld;
    run.touch[1] = 5;
    f.blockers[gc::kRtcwEntityWorld % 128].kind = Kind::kEntity;
    const int32_t found = sv::rtcw_cast_blocker(walking(10000), run, host_of(f));
    CHECK_MSG((found == 5) == st.blocks, std::to_string(static_cast<int>(st.kind)));
    if (st.keeps_place && st.other_velocity.x == 0)
      CHECK(f.other.aside_until == (st.finds ? 11000 : 9999));
  }
}

TEST(rtcw_cast_block_the_look_over_frames) {
  Field f;
  f.wall_x = 40;
  f.wall = 0;  // the player
  f.blockers[0].kind = Kind::kPlayer;
  f.blockers[0].origin = {56, 0, 24};
  f.blockers[0].named = true;
  sv::RtcwBlock b;
  sv::RtcwBlockShared shared;
  ge::core::Rng rng = ge::core::make_rng(7);
  Vec3f dir;

  // Standing still with no push: no look, a rest.
  sv::RtcwBlockNow still = walking(10000);
  still.last_cmd = {};
  CHECK(!sv::rtcw_cast_blocked(b, shared, still, host_of(f), rng, dir));
  CHECK(b.steer_until == 9999);
  // Resting through 0.3 s.
  CHECK(!sv::rtcw_cast_blocked(b, shared, walking(10250), host_of(f), rng, dir));
  CHECK(f.heard == 0);
  // The script takes `blocked player`: no step aside, and the look runs again next frame.
  f.takes = true;
  CHECK(!sv::rtcw_cast_blocked(b, shared, walking(10350), host_of(f), rng, dir));
  CHECK(f.heard == 1 && b.steer_until == 9999);
  // Not taken: it searches and steps aside for 0.3 to 0.7 s, at the side the half second gives.
  f.takes = false;
  CHECK(sv::rtcw_cast_blocked(b, shared, walking(10400), host_of(f), rng, dir));
  CHECK(f.heard == 2);
  CHECK_MSG(b.steer_until >= 10700 && b.steer_until < 11100, std::to_string(b.steer_until));
  CHECK_MSG(dir.y < 0.0f && dir.z == 0.0f, std::to_string(dir.y));
  // It goes on stepping aside the same way, with no new look.
  const Vec3f first = dir;
  CHECK(sv::rtcw_cast_blocked(b, shared, walking(10450), host_of(f), rng, dir));
  CHECK(dir.x == first.x && dir.y == first.y && f.heard == 2);
  // A run that went past its goal before it stopped is not blocked.
  sv::RtcwBlock past;
  sv::RtcwBlockNow near = walking(20000);
  near.goal = {10, 0, 24};
  CHECK(!sv::rtcw_cast_blocked(past, shared, near, host_of(f), rng, dir));
  CHECK(f.heard == 2 && past.steer_until == 19999);
}

TEST(rtcw_cast_block_one_search_a_frame_on_the_ground) {
  Field f;
  f.wall_x = 40;
  sv::RtcwBlockShared shared;
  ge::core::Rng rng = ge::core::make_rng(3);
  sv::RtcwAvoidAsk ask;
  ask.ps = walking(0).ps;
  ask.cmd = forward();
  ask.now = 5000;
  Vec3f at;
  sv::RtcwBlock first, second, air;
  CHECK(sv::rtcw_cast_avoid(first, shared, ask, host_of(f), rng, at));  // no goal: anywhere
  CHECK(first.search_after >= 5050 && first.search_after < 5550);
  CHECK(!sv::rtcw_cast_avoid(second, shared, ask, host_of(f), rng, at));  // the frame's one is gone
  ask.now = 5050;
  ask.ps.ground_entity = gc::kRtcwEntityNone;
  CHECK(!sv::rtcw_cast_avoid(air, shared, ask, host_of(f), rng, at));  // in the air
  CHECK(air.search_after == 0);
  // Water about its middle bears it as the ground does.
  sv::RtcwBlockHost afloat = host_of(f);
  afloat.run.depth = 1;
  CHECK(!sv::rtcw_cast_avoid(air, shared, ask, afloat, rng, at));
  afloat.run.depth = 2;
  CHECK(sv::rtcw_cast_avoid(air, shared, ask, afloat, rng, at));
}

TEST(rtcw_cast_block_after_a_move_sides_making_way_and_movers_used) {
  constexpr auto kAllies = static_cast<int32_t>(gc::RtcwCastTeam::kAllies);
  constexpr auto kNazi = static_cast<int32_t>(gc::RtcwCastTeam::kNazi);
  constexpr auto kNeutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
  struct Side {
    int32_t a, b;
    bool held, friends;
  };
  const Side sides[] = {{kNazi, kNazi, true, true},
                        {kNazi, kAllies, false, false},
                        {kNeutral, kAllies, false, true},
                        {kAllies, kNeutral, true, false}};
  for (const Side& st : sides) CHECK(sv::rtcw_cast_same_side(st.a, st.b, st.held) == st.friends);

  struct Way {
    float speed;
    int32_t aside_until;
    bool same, keeps, makes;
  };
  const Way ways[] = {{0, 0, true, false, true},     {4, 0, true, false, true},
                      {6, 0, true, false, false},    {0, 0, false, false, false},
                      {0, 0, true, true, false},     {0, 10099, true, false, true},
                      {0, 10100, true, false, false}};
  for (const Way& st : ways) {
    sv::RtcwBlock other;
    other.aside_until = st.aside_until;
    other.keeps_place = st.keeps;
    CHECK(sv::rtcw_cast_makes_way(other, st.same, st.speed, 10000) == st.makes);
  }

  struct Use {
    int32_t health;
    bool brush, fixed, prop, tram, uses;
  };
  const Use uses[] = {{0, true, false, false, false, true}, {0, false, false, false, false, false},
                      {0, true, true, false, false, false}, {0, true, false, true, false, false},
                      {0, true, false, false, true, false}, {500, true, false, false, true, false},
                      {999, true, false, false, true, true}};
  for (const Use& st : uses) {
    sv::RtcwTouchedMover m;
    m.brush = st.brush;
    m.fixed = st.fixed;
    m.prop = st.prop;
    m.tram = st.tram;
    m.health = st.health;
    CHECK(sv::rtcw_cast_uses(m) == st.uses);
  }
}

// One that can hit its enemy steps only where it still could.
TEST(rtcw_cast_block_keeps_its_enemy_in_its_sights) {
  Field f;
  f.wall_x = 40;
  sv::RtcwAvoidAsk ask;
  ask.ps = walking(0).ps;
  ask.cmd = forward();
  ask.now = 5000;
  const auto searched = [&](bool (*hits)(void*, Vec3f), Vec3f& at) {
    sv::RtcwBlock b;
    sv::RtcwBlockShared shared;
    ge::core::Rng rng = ge::core::make_rng(3);
    sv::RtcwBlockHost host = host_of(f);
    host.hits = hits;
    return sv::rtcw_cast_avoid(b, shared, ask, host, rng, at);
  };
  Vec3f at;
  CHECK(searched([](void*, Vec3f p) { return p.y > 20; }, at) && at.y > 20);
  CHECK(searched([](void*, Vec3f p) { return p.y < -20; }, at) && at.y < -20);
  CHECK(!searched([](void*, Vec3f) { return false; }, at));
}
