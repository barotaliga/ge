// What hits leave: a blast's pictures and burn once a telling, chips that bounce and trail, sparks
// that die where they land, a round's streak, holes only near the eye, spray instead over water.
//
// ge:summary Tests: blasts heard once, chips and sparks stepped, streaks, holes near, water, earth
// ge:keywords rtcw rtcw_hits explosion bullet-hole spark tracer splash ripple mark
// ge:skill render testing

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surfaces.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

using Kind = cl::RtcwHitKind;

// A floor at z 0, of one surface, with water over it up to `deep`.
struct Floor {
  gc::RtcwRelease release = gc::RtcwRelease::kSingle;
  int32_t surface = 0;
  float deep = 0;
  float eye = 100;
  cl::RtcwHits hits{};
  cl::RtcwTrails trails{};
  ge::core::Rng dice = ge::core::make_rng(5);

  cl::RtcwHitWorld world() const {
    cl::RtcwHitWorld w;
    w.trace = [this](const float(&from)[3], const float(&to)[3], bool water) {
      cl::RtcwHitTrace t;
      const float level = water ? deep : 0;
      if (from[2] > level && to[2] < level) t.fraction = (from[2] - level) / (from[2] - to[2]);
      for (size_t i = 0; i < 3; ++i) t.end[i] = from[i] + (to[i] - from[i]) * t.fraction;
      if (t.fraction < 1) t.normal[2] = 1, t.surface = surface;
      return t;
    };
    w.wet = [this](const float(&at)[3]) { return at[2] < deep; };
    w.muzzle = [](int32_t entity, float(*at)[3]) {
      (*at)[0] = -1000, (*at)[1] = 0, (*at)[2] = 100;
      return entity == 3;
    };
    w.eye[2] = eye;
    return w;
  }
  // `hit` told on every frame of `ms`, 10 ms apart.
  void play(const cl::RtcwSceneHit& hit, int32_t ms) {
    hits.release = release;
    for (int32_t now = 1000; now <= 1000 + ms; now += 10) {
      cl::step_rtcw_trails(trails, {}, now, dice, [](const float(&)[3]) { return false; });
      cl::step_rtcw_hits(hits, trails, std::span(&hit, 1), world(), now, dice);
    }
  }
  size_t puffs(cl::RtcwPuffKind kind) const {
    return static_cast<size_t>(std::count_if(trails.puffs.begin(), trails.puffs.end(),
                                             [kind](const auto& p) { return p.kind == kind; }));
  }
  size_t ribbons() const {
    return static_cast<size_t>(std::count_if(trails.ribbons.begin(), trails.ribbons.end(),
                                             [](const auto& r) { return !r.joints.empty(); }));
  }
};

cl::RtcwSceneHit hit(Kind kind) {
  cl::RtcwSceneHit h{.entity = 80, .turn = 1, .kind = kind, .shooter = 3};
  h.at[2] = 1;
  h.way[2] = 1;
  return h;
}

constexpr gc::RtcwRelease kReleases[] = {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti};

}  // namespace

TEST(rtcw_a_blast_shows_once_for_each_telling) {
  Floor f;
  f.play(hit(Kind::kRocket), 100);
  CHECK(f.puffs(cl::RtcwPuffKind::kFire) == 3);
  CHECK(f.hits.thrown.size() >= 7);
  cl::RtcwSceneHit again = hit(Kind::kRocket);
  again.turn = 2;
  cl::step_rtcw_hits(f.hits, f.trails, std::span(&again, 1), f.world(), 1110, f.dice);
  CHECK(f.puffs(cl::RtcwPuffKind::kFire) == 6);
  CHECK(f.hits.marks.size() == 1);
  CHECK(f.hits.marks[0].kind == cl::RtcwMarkKind::kBurn);
}

TEST(rtcw_a_jump_in_time_leaves_nothing_in_the_air_and_keeps_the_settings) {
  Floor f;
  f.release = gc::RtcwRelease::kMulti;
  f.hits.effects.shadows = 2;
  f.play(hit(Kind::kRocket), 100);
  CHECK(!f.hits.thrown.empty());
  const int32_t now = f.hits.now_ms;
  cl::forget_rtcw_hits(f.hits);
  CHECK(f.hits.thrown.empty() && f.hits.pieces.empty() && f.hits.streaks.empty());
  CHECK(f.hits.now_ms == now && f.hits.release == gc::RtcwRelease::kMulti);
  CHECK(f.hits.effects.shadows == 2);
}

TEST(rtcw_every_blast_shows_something_and_is_over_in_the_end) {
  for (const gc::RtcwRelease release : kReleases)
    for (const Kind kind : {Kind::kGrenade, Kind::kRocket, Kind::kDynamite, Kind::kMortar,
                            Kind::kGreat, Kind::kSmall}) {
      Floor f{.release = release};
      f.play(hit(kind), 0);
      CHECK(!f.trails.puffs.empty());
      f.play(hit(kind), 12000);
      CHECK(f.trails.puffs.empty());
      CHECK(f.hits.thrown.empty());
      CHECK(f.ribbons() == 0);
    }
}

TEST(rtcw_an_alarm_box_goes_in_smoke_and_leaves_no_mark) {
  Floor f;
  f.play(hit(Kind::kAlarmGone), 0);
  CHECK(f.puffs(cl::RtcwPuffKind::kDim) == 5);
  CHECK(f.hits.thrown.size() >= 3);
  CHECK(f.hits.marks.empty());
}

TEST(rtcw_what_is_broken_sputters_now_and_then_and_a_lamp_smokes_too) {
  Floor box, lamp;
  const cl::RtcwSceneWreck still{.way = {1, 0, 0}};
  const cl::RtcwSceneWreck smoking{.way = {1, 0, 0}, .smokes = true};
  for (int32_t now = 0; now <= 10000; now += 10) {
    cl::step_rtcw_wrecks(box.hits, box.trails, {&still, 1}, now, box.dice);
    cl::step_rtcw_wrecks(lamp.hits, lamp.trails, {&smoking, 1}, now, lamp.dice);
  }
  CHECK(box.puffs(cl::RtcwPuffKind::kHaze) == 0);
  CHECK(box.puffs(cl::RtcwPuffKind::kChip) % 4 == 0);
  CHECK(box.puffs(cl::RtcwPuffKind::kChip) > 20 && box.puffs(cl::RtcwPuffKind::kChip) < 160);
  CHECK(lamp.puffs(cl::RtcwPuffKind::kHaze) > 150 && lamp.puffs(cl::RtcwPuffKind::kHaze) < 450);
}

TEST(rtcw_chips_bounce_off_the_floor_and_trail_smoke) {
  Floor f;
  f.play(hit(Kind::kGrenade), 900);
  CHECK(!f.hits.thrown.empty());
  for (const cl::RtcwHits::Thrown& t : f.hits.thrown) CHECK(t.at[2] >= -0.01f);
  CHECK(f.ribbons() >= f.hits.thrown.size());
}

TEST(rtcw_a_blast_in_water_throws_spray_and_a_ring_instead) {
  Floor f{.release = gc::RtcwRelease::kMulti, .deep = 60};
  f.play(hit(Kind::kRocket), 0);
  CHECK(f.puffs(cl::RtcwPuffKind::kFire) == 0);
  CHECK(f.puffs(cl::RtcwPuffKind::kSpray) == 32);
  CHECK(f.hits.rings.size() == 1);
  CHECK(std::abs(f.hits.rings[0].at[2] - 60) < 0.1f);
}

TEST(rtcw_loose_ground_is_thrown_up) {
  Floor f{.release = gc::RtcwRelease::kMulti, .surface = gc::kRtcwSurfGrass};
  f.play(hit(Kind::kGrenade), 0);
  CHECK(f.puffs(cl::RtcwPuffKind::kEarth) == 11);
  Floor round{.surface = gc::kRtcwSurfGravel};
  round.play(hit(Kind::kRound), 0);
  CHECK(round.puffs(cl::RtcwPuffKind::kEarth) == 4);
  CHECK(round.puffs(cl::RtcwPuffKind::kHaze) == 0);
}

TEST(rtcw_a_round_marks_only_near_the_eye_or_through_a_scope) {
  Floor near{.surface = gc::kRtcwSurfWood}, far{.eye = 900}, scope{.eye = 900};
  near.play(hit(Kind::kRound), 0);
  far.play(hit(Kind::kRound), 0);
  cl::RtcwSceneHit aimed = hit(Kind::kRound);
  aimed.scoped = true;
  scope.play(aimed, 0);
  CHECK(near.hits.marks.size() == 1);
  CHECK(near.hits.marks[0].kind == cl::RtcwMarkKind::kWood);
  CHECK(near.hits.marks[0].half >= 2.5f);
  CHECK(far.hits.marks.empty());
  CHECK(scope.hits.marks.size() == 1);
}

TEST(rtcw_nothing_shows_where_a_round_leaves_for_the_sky) {
  Floor f{.surface = gc::kRtcwSurfSky};
  f.play(hit(Kind::kRound), 0);
  CHECK(f.trails.puffs.empty());
  CHECK(f.hits.marks.empty());
}

TEST(rtcw_a_streak_flies_to_the_wall_and_no_further) {
  Floor f;
  f.play(hit(Kind::kRound), 100);
  CHECK(f.hits.streaks.size() == 1);
  float corners[4][3];
  cl::RtcwGlowEye eye;
  eye.axes = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  cl::rtcw_streak_corners(f.hits.streaks[0], eye, 1100, corners);
  CHECK(corners[2][0] > -1000 + 400 && corners[0][0] < 0);
  CHECK(std::abs(corners[0][0] - corners[3][0] - 160) < 3);
  f.play(hit(Kind::kRound), 400);
  CHECK(f.hits.streaks.empty());
}

TEST(rtcw_a_round_from_nobody_seen_leaves_nothing) {
  Floor f;
  cl::RtcwSceneHit from_nowhere = hit(Kind::kRound);
  from_nowhere.shooter = 9;
  f.play(from_nowhere, 0);
  CHECK(f.trails.puffs.empty());
  CHECK(f.hits.streaks.empty());
}

TEST(rtcw_a_round_into_water_rings_and_makes_no_hole) {
  Floor f{.deep = 40};
  f.play(hit(Kind::kRound), 0);
  CHECK(f.hits.rings.size() == 1);
  CHECK(f.puffs(cl::RtcwPuffKind::kSpray) == 6);
  CHECK(f.hits.marks.empty());
}

TEST(rtcw_a_matchs_round_strings_bubbles_through_the_water_it_went) {
  for (const gc::RtcwRelease release : kReleases) {
    Floor f{.release = release, .deep = 40};
    f.play(hit(Kind::kRound), 0);  // from the air: some 396 units of it under water
    const bool match = release == gc::RtcwRelease::kMulti;
    CHECK(f.puffs(cl::RtcwPuffKind::kBubble) == (match ? 49u : 0u) ||
          (match && f.puffs(cl::RtcwPuffKind::kBubble) == 50));
    for (const cl::RtcwPuff& p : f.trails.puffs)
      if (p.kind == cl::RtcwPuffKind::kBubble) CHECK(p.at[2] <= 40.01f);

    Floor all_wet{.release = release, .deep = 500};
    all_wet.play(hit(Kind::kRound), 0);
    CHECK((all_wet.puffs(cl::RtcwPuffKind::kBubble) > 120) == match);
  }
}
