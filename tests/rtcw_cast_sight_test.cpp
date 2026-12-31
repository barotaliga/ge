// Return to Castle Wolfenstein's character sight: the view's width by mood, the view's window,
// the lines of sight past walls, the gate and liquids, and the whole check.
//
// ge:summary Tests of Return to Castle Wolfenstein's character sight
// ge:keywords rtcw cast sight field-of-view line-of-sight test
// ge:skill shooter
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_sight.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
using ge::shooter::Vec3f;

// A test world: walls across x (from x0 to x1, up to a top) of some contents; a line is stopped
// by the first wall its mask names that it passes below the top of.
struct Wall {
  float x0, x1, top;
  int32_t contents;
};
struct Room {
  std::vector<Wall> walls;
  bool joined = true;
  mutable std::vector<Vec3f> starts;  // where each trace began
};

bool inside(const Wall& w, Vec3f p) { return p.x >= w.x0 && p.x <= w.x1 && p.z <= w.top; }

bool under_top(const Wall& w, Vec3f a, Vec3f b) {
  if (a.x == b.x) return inside(w, a) || inside(w, b);
  const float run = b.x - a.x;
  float enter = (w.x0 - a.x) / run, leave = (w.x1 - a.x) / run;
  if (enter > leave) std::swap(enter, leave);
  enter = enter < 0 ? 0 : enter;
  leave = leave > 1 ? 1 : leave;
  if (enter > leave) return false;
  const float low = std::min(a.z + (b.z - a.z) * enter, a.z + (b.z - a.z) * leave);
  return low <= w.top;
}

sv::RtcwSightWorld world_of(const Room& room) {
  sv::RtcwSightWorld w;
  w.ctx = &room;
  w.trace = [](const void* ctx, Vec3f a, Vec3f b, int32_t, int32_t mask) {
    const auto& r = *static_cast<const Room*>(ctx);
    r.starts.push_back(a);
    sv::RtcwTrace t;
    t.end = b;
    for (const Wall& wall : r.walls) {
      if ((wall.contents & mask) != 0 && under_top(wall, a, b)) {
        t.fraction = 0.5f;
        t.contents = wall.contents;
        t.entity = gc::kRtcwEntityWorld;
      }
    }
    return t;
  };
  w.contents = [](const void* ctx, Vec3f p, int32_t) {
    int32_t c = 0;
    for (const Wall& wall : static_cast<const Room*>(ctx)->walls) {
      if (inside(wall, p)) c |= wall.contents;
    }
    return c;
  };
  w.joined = [](const void* ctx, Vec3f, Vec3f) { return static_cast<const Room*>(ctx)->joined; };
  return w;
}

sv::RtcwSightBody body(int32_t number, Vec3f origin) {
  sv::RtcwSightBody b;
  b.number = number;
  b.origin = origin;
  b.mins = {-18, -18, -24};
  b.maxs = {18, 18, 32};
  b.view_height = 40;
  return b;
}

}  // namespace

TEST(rtcw_cast_sight_width_follows_the_mood) {
  struct Case {
    sv::RtcwSightMood mood;
    float width;
  };
  using S = gc::RtcwCastState;
  const Case cases[] = {
      {{90, S::kRelaxed, false, false, false}, 90},
      {{90, S::kQuery, false, false, false}, 135},
      {{90, S::kCombat, false, false, false}, 180},
      {{0, S::kRelaxed, false, false, false}, 180},  // the player
      {{90, S::kRelaxed, true, true, false}, 72},    // zoomed: narrower, the fight ignored
      {{90, S::kRelaxed, false, true, false}, 270},  // fought before
      {{90, S::kAlert, false, false, true}, 360},    // alert and seen last time
      {{90, S::kRelaxed, false, false, true}, 90},   // relaxed: seen last time does not widen
  };
  for (const Case& c : cases) CHECK(sv::rtcw_sight_width(c.mood) == c.width);
}

TEST(rtcw_cast_sight_view_window_wraps_round_the_turn) {
  struct Case {
    Vec3f view, toward;
    float width;
    bool seen;
  };
  const Case cases[] = {
      {{0, 0, 0}, {0, 40, 0}, 90, true},   {{0, 0, 0}, {0, 50, 0}, 90, false},
      {{0, 350, 0}, {0, 20, 0}, 90, true},  // across the turn's end
      {{0, 20, 0}, {0, 340, 0}, 90, true}, {{0, 0, 0}, {60, 0, 0}, 90, false},  // pitch counts too
      {{0, 0, 0}, {0, 180, 0}, 360, true},                                      // all round
  };
  for (const Case& c : cases) CHECK(sv::rtcw_sight_in_view(c.view, c.width, c.toward) == c.seen);
}

TEST(rtcw_cast_sight_lines_get_past_low_walls_only) {
  const sv::RtcwSightBody viewer = body(1, {0, 0, 0});
  const sv::RtcwSightBody target = body(0, {100, 0, 0});
  struct Case {
    float wall_top;
    int32_t wall_contents;
    bool joined;
    bool not_target;
    bool seen;
  };
  const Case cases[] = {
      {-100, gc::kRtcwSolid, true, false, true},      // no wall in the way
      {20, gc::kRtcwSolid, true, false, true},        // the top line clears it
      {200, gc::kRtcwSolid, true, false, false},      // a whole wall
      {200, gc::kRtcwAiNoSight, true, false, false},  // marked against sight
      {200, gc::kRtcwPlayerClip, true, false, true},  // clip does not stop sight
      {-100, gc::kRtcwSolid, false, false, false},    // not in the potential view
      {-100, gc::kRtcwSolid, true, true, false},      // not to be targeted
  };
  for (const Case& c : cases) {
    Room room;
    room.joined = c.joined;
    room.walls.push_back({40, 60, c.wall_top, c.wall_contents});
    sv::RtcwSightBody t = target;
    t.not_target = c.not_target;
    CHECK(sv::rtcw_sight_lines(world_of(room), viewer, t, true) == c.seen);
  }
}

TEST(rtcw_cast_sight_from_water_traces_back_from_the_target) {
  Room room;
  room.walls.push_back({-50, 20, 60, gc::kRtcwWater});  // the viewer stands in it
  const sv::RtcwSightBody viewer = body(1, {0, 0, 0});
  const sv::RtcwSightBody target = body(0, {100, 0, 0});
  CHECK(sv::rtcw_sight_lines(world_of(room), viewer, target, false));
  CHECK(!room.starts.empty() && room.starts[0].x == 100);  // from the target's middle
}

TEST(rtcw_cast_sight_check_limits_range_and_the_load_grace) {
  Room room;
  const sv::RtcwSightBody viewer = body(1, {0, 0, 0});
  const sv::RtcwSightBody target = body(0, {100, 0, 0});
  struct Case {
    float alertness;
    int32_t since_load_ms;
    bool ever_seen;
    float yaw;
    bool seen;
  };
  const Case cases[] = {
      {16000, -1, false, 0, true},    {50, -1, false, 0, false},  // out of range
      {16000, 500, false, 0, false},                              // just loaded, never seen
      {16000, 500, true, 0, true},                                // just loaded, but seen before
      {16000, 2500, false, 0, true},                              // the grace is over
      {16000, -1, false, 180, false},                             // facing away
  };
  for (const Case& c : cases) {
    sv::RtcwSightLook look;
    look.mood.fov = 90;
    look.eye = {0, 0, 40};
    look.view = {0, c.yaw, 0};
    look.alertness = c.alertness;
    look.target_is_player = true;
    look.target_ever_seen = c.ever_seen;
    look.since_load_ms = c.since_load_ms;
    CHECK(sv::rtcw_sight_check(world_of(room), look, viewer, target) == c.seen);
  }
}
