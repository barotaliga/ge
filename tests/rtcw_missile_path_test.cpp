// A grenade's flight (rtcw_missile_path.hpp) over one flat floor: how it leaves a hand, bounces,
// comes to rest and bursts, what makes it never burst, and that looking ahead sees the flight the
// game's own steps give it.
//
// ge:summary Test: Return to Castle Wolfenstein's missiles fly, bounce, rest and are foreseen
// ge:keywords test rtcw missile grenade dynamite bounce throw underhand predict sky
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

#include <memory>
#include <string>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

// The world under z = 0 is solid; past x = `sky` its top swallows missiles.
struct Floor {
  float sky = 1e6F;

  static sv::RtcwTrace sweep(void* self, sh::Vec3f a, sh::Vec3f b, sh::Vec3f, sh::Vec3f, int32_t,
                             sh::Vec3f, sh::Vec3f, int32_t) {
    sv::RtcwTrace t{.end = b, .normal = {}};
    t.start_solid = a.z < 0;
    if (t.start_solid) {
      t.end = a;
      t.entity = gc::kRtcwEntityWorld;
    } else if (b.z < 0) {
      t.fraction = a.z / (a.z - b.z);
      t.end = a + (b - a) * t.fraction;
      t.end.z = 0;
      t.normal = {0, 0, 1};
      t.entity = gc::kRtcwEntityWorld;
      t.surface_flags = t.end.x > static_cast<Floor*>(self)->sky ? sv::kRtcwSurfaceSwallows : 0;
    }
    return t;
  }
};

struct Range {
  Floor floor;
  sv::RtcwGame game;
  std::unique_ptr<sv::RtcwSpace> space = std::make_unique<sv::RtcwSpace>();

  Range() {
    sv::rtcw_game_begin(game, gc::kRtcwGameSingle, 1);
    sv::RtcwCollide c = rtcw_crowd::open_level();
    c.ctx = &floor;
    c.sweep = &Floor::sweep;
    ge::gen3::space_clear(*space, c);
    game.space = space.get();
  }
  sv::RtcwFlight thrown(float pitch, int32_t weapon = gc::kRtcwWeaponGrenadeLauncher) const {
    return sv::rtcw_grenade_throw(game, {{0, 0, 24}, {pitch, 0, 0}, 40, 1}, weapon, 1000);
  }
  sv::RtcwMissileEnd end_of(const sv::RtcwFlight& f,
                            sv::RtcwForesee what = sv::RtcwForesee::kBurst) const {
    return sv::rtcw_missile_foresee(game, f, 1000, 1000 + sv::kRtcwGrenadeFuseMs, what);
  }
};

bool near(sh::Vec3f a, sh::Vec3f b, float by = 0.01F) { return sh::length(a - b) < by; }
sh::Vec3f speed(const sv::RtcwFlight& f) {
  return {f.path.delta[0], f.path.delta[1], f.path.delta[2]};
}

}  // namespace

TEST(a_level_throw_leaves_from_beside_the_eye) {
  const Range r;
  const sv::RtcwFlight f = r.thrown(0);
  CHECK(near(f.at, {0, -20, 64}));
  CHECK(near(speed(f), {392, 0, 78}));
  CHECK(f.path.time == 950 && f.owner == 1);
}

TEST(aimed_lower_it_goes_underhand_and_higher_harder) {
  const Range r;
  const sv::RtcwFlight low = r.thrown(20);
  CHECK(near(low.at, {15, -20, 40}));
  CHECK(near(speed(low), {312, 0, 0}, 1));
  const float up = sh::length(speed(r.thrown(-30)));
  CHECK_MSG(up > 637 && up <= 640, std::to_string(up));
  const float steep = sh::length(speed(r.thrown(-80))),
              pine = sh::length(speed(r.thrown(-80, gc::kRtcwWeaponGrenadePineapple)));
  CHECK_MSG(steep > 797 && steep <= 800, std::to_string(steep));
  CHECK_MSG(pine > 597 && pine <= 600, std::to_string(pine));
}

TEST(it_bounces_and_bursts_when_its_fuse_ends) {
  const Range r;
  const sv::RtcwMissileEnd e = r.end_of(r.thrown(0));
  CHECK(e.bursts && e.ms == 3500);
  const sv::RtcwMissileEnd first = r.end_of(r.thrown(0), sv::RtcwForesee::kFirstHit);
  CHECK(first.bursts && first.ms == 1500);
  CHECK_MSG(first.at.x > 190 && first.at.x < 215 && first.at.z == 0, std::to_string(first.at.x));
  CHECK_MSG(e.at.x > first.at.x + 100, std::to_string(e.at.x));
}

TEST(the_sky_and_a_start_in_a_wall_never_burst) {
  Range r;
  r.floor.sky = 100;
  CHECK(!r.end_of(r.thrown(0)).bursts);
  r.floor.sky = 1e6F;
  sv::RtcwFlight f = r.thrown(0);
  f.path.base[2] = -200;
  CHECK(!r.end_of(f).bursts);
}

TEST(a_bounce_keeps_part_of_its_speed_until_it_rests) {
  sv::RtcwTrace floor{.end = {50, 0, 0}, .normal = {0, 0, 1}};
  const auto falling = [](float down, int32_t flags) {
    sv::RtcwFlight f;
    f.path.kind = gc::kRtcwTrLinear;
    f.path.delta[0] = 100;
    f.path.delta[2] = -down;
    f.flags = flags;
    return f;
  };
  struct Step {
    int32_t flags;
    float keeps;
    bool wet;
  };
  constexpr Step kSteps[]{{sv::kRtcwMissileBounces, 1, false},
                          {sv::kRtcwMissileBouncesHalf, 0.65F, false},
                          {sv::kRtcwMissileBounceMask, 0.25F, false}};
  for (const Step& s : kSteps) {
    sv::RtcwFlight f = falling(300, s.flags);
    CHECK(sv::rtcw_missile_bounce(f, floor, {.hit_ms = 40, .now = 50, .under_water = s.wet}));
    CHECK_MSG(near(speed(f), {100 * s.keeps, 0, 300 * s.keeps}), std::to_string(s.keeps));
    CHECK(near(f.at, {50, 0, 1}) && f.path.time == 50);
  }
  sv::RtcwFlight slow = falling(10, sv::kRtcwMissileBounceMask);
  CHECK(!sv::rtcw_missile_bounce(slow, floor, {.hit_ms = 40, .now = 50, .under_water = false}));
  CHECK(slow.path.kind == gc::kRtcwTrStationary && near(slow.at, floor.end));
  sv::RtcwFlight wet = falling(300, sv::kRtcwMissileBouncesHalf);
  CHECK(!sv::rtcw_missile_bounce(wet, floor, {.hit_ms = 40, .now = 50, .under_water = true}));
}

TEST(looking_ahead_sees_the_flight_the_game_runs) {
  const Range r;
  sv::RtcwFlight f = r.thrown(-10);
  const sv::RtcwMissileEnd seen = r.end_of(f);
  int32_t now = 1000;
  for (bool moves = true; now < 3500 && moves;) {
    const int32_t next = now + 50;
    const sv::RtcwTrace hit = sv::rtcw_missile_advance(r.game, f, next);
    if (hit.fraction < 1)
      moves = sv::rtcw_missile_bounce(f, hit,
                                      {now + static_cast<int32_t>(50 * hit.fraction), next, false});
    now = next;
  }
  CHECK_MSG(near(f.at, seen.at, 60), std::to_string(sh::length(f.at - seen.at)));
}
