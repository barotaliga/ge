// What a broken thing comes apart into: bits by its stuff and mass, whose picture they wear, how
// they fall and when they go; furniture's shards; and what a map's own effect shows.
//
// ge:summary Tests: debris by stuff and mass, its flight and end, shards, a map's effects
// ge:keywords rtcw rtcw_debris debris shard breakable effect rubble test
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"

namespace {

namespace cl = shooters_edge::client;
using Kind = cl::RtcwHitKind;
using Piece = cl::RtcwHits::Piece;

// A floor at z 0.
struct Floor {
  cl::RtcwHits hits{};
  cl::RtcwTrails trails{};
  cl::RtcwHead head{};
  ge::core::Rng dice = ge::core::make_rng(3);
  void step(const cl::RtcwSceneHit& hit, int32_t now) {
    cl::RtcwHitWorld w;
    w.trace = [](const float(&from)[3], const float(&to)[3], bool) {
      cl::RtcwHitTrace t;
      if (from[2] >= 0 && to[2] < 0) t.fraction = from[2] / (from[2] - to[2]);
      for (size_t i = 0; i < 3; ++i) t.end[i] = from[i] + (to[i] - from[i]) * t.fraction;
      if (t.fraction < 1) t.end[2] = 0.03f, t.normal[2] = 1;
      return t;
    };
    w.head = head;
    w.wet = [](const float(&)[3]) { return false; };
    cl::step_rtcw_hits(hits, trails, std::span(&hit, 1), w, now, dice);
  }
  void play(const cl::RtcwSceneHit& hit, int32_t until) {
    for (int32_t now = hits.now_ms < 0 ? 1000 : hits.now_ms + 20; now <= until; now += 20)
      step(hit, now);
  }
};

cl::RtcwSceneHit broken(Kind kind, int32_t stuff, int32_t mass) {
  cl::RtcwSceneHit h{.entity = 80, .turn = 1, .kind = kind, .stuff = stuff, .mass = mass};
  h.at[2] = 60, h.way[2] = 1;
  return h;
}

constexpr int32_t kWood = 0, kGlass = 1, kFlesh = 3, kRock = 5, kFabric = 6;

}  // namespace

TEST(rtcw_a_crate_falls_apart_by_its_mass_and_its_bits_wear_its_picture) {
  Floor small, great;
  cl::RtcwSceneHit crate = broken(Kind::kApart, kWood, 30);
  crate.wears = 7;
  small.step(crate, 1000);
  CHECK(small.hits.pieces.size() == 6 + 3 + 2);
  for (const Piece& p : small.hits.pieces) CHECK(p.wears == 7 && p.model >= 0 && p.model < 6);
  great.step(broken(Kind::kApart, kWood, 260), 1000);
  CHECK(great.hits.pieces.size() == 10 + 10 + 10 + 7 + 3 + 1);
  Floor glass, flesh;
  glass.step(broken(Kind::kApart, kGlass, 50), 1000);
  CHECK(glass.hits.pieces.size() == 5 + 3);
  flesh.step(broken(Kind::kApart, kFlesh, 260), 1000);
  CHECK(flesh.hits.pieces.empty());
}

TEST(rtcw_debris_comes_to_rest_on_the_floor_and_goes) {
  Floor f;
  const cl::RtcwSceneHit rock = broken(Kind::kApart, kRock, 100);
  f.play(rock, 5000);
  const size_t lying = f.hits.pieces.size();
  CHECK(lying > 0);
  for (const Piece& p : f.hits.pieces)
    CHECK_MSG(p.at[2] < 1 && p.path.kind == ge::gen3::PathKind::still, std::to_string(p.at[2]));
  f.play(rock, 11100);
  CHECK(f.hits.pieces.empty());
}

TEST(rtcw_rock_is_heard_as_it_first_lands_and_wood_is_not) {
  const auto heard = [](int32_t stuff) {
    Floor f;
    const cl::RtcwSceneHit hit = broken(Kind::kApart, stuff, 100);
    std::vector<int32_t> when;
    size_t most = 0;
    for (int32_t now = 1000; now < 6000; now += 20) {
      f.step(hit, now);
      most = std::max(most, f.hits.pieces.size());
      for (const cl::RtcwEffectSound& s : f.hits.sounds) {
        CHECK(std::string_view(s.name).starts_with("sound/world/b") && s.at[2] < 1);
        when.push_back(now);
      }
    }
    return std::pair(when.size(), most);
  };
  const auto [rocks, pieces] = heard(kRock);
  CHECK_MSG(rocks > pieces / 4 && rocks < pieces, std::to_string(rocks));
  CHECK(heard(kWood).first == 0);
}

TEST(rtcw_debris_thins_out_before_it_goes_but_glass_does_not) {
  Floor wood, glass;
  wood.step(broken(Kind::kApart, kWood, 30), 1000);
  glass.step(broken(Kind::kApart, kGlass, 50), 1000);
  CHECK(!wood.hits.pieces.empty() && !glass.hits.pieces.empty());
  for (const Piece& p : wood.hits.pieces) {
    CHECK(cl::rtcw_piece_left(p, p.until_ms - 4000) == 1);
    CHECK(cl::rtcw_piece_left(p, p.until_ms - 1000) == 0.25);
    CHECK(cl::rtcw_piece_left(p, p.until_ms) == 0);
  }
  for (const Piece& p : glass.hits.pieces) CHECK(cl::rtcw_piece_left(p, p.until_ms) == 1);
}

TEST(rtcw_fabric_floats_down) {
  Floor f;
  const cl::RtcwSceneHit flag = broken(Kind::kApart, kFabric, 30);
  f.step(flag, 1000);
  CHECK(!f.hits.pieces.empty());
  for (const Piece& p : f.hits.pieces) CHECK(p.path.kind == ge::gen3::PathKind::floating);
}

TEST(rtcw_a_ceiling_falls_only_near_the_eye) {
  cl::RtcwSceneHit near = broken(Kind::kApart, kRock, 100), far = near;
  near.crushes = far.crushes = true;
  near.at[0] = 100, far.at[0] = 900;
  Floor a, b;
  a.step(near, 1000), b.step(far, 1000);
  CHECK(a.hits.pieces.size() == 22);
  CHECK(b.hits.pieces.empty());
}

TEST(rtcw_a_falling_stone_strikes_the_players_head_once) {
  const auto struck = [](bool crushes, float head_at) {
    Floor f;
    f.head = {.entity = 0, .least = {-200, -200, head_at - 32}, .most = {200, 200, head_at}};
    cl::RtcwSceneHit hit = broken(Kind::kApart, kRock, 100);
    hit.crushes = crushes, hit.at[2] = 200;
    int32_t blows = 0;
    size_t stones = 0;
    for (int32_t now = 1000; now < 4000; now += 20) {
      f.step(hit, now);
      blows += f.hits.struck;
      stones = std::max(stones, f.hits.pieces.size());
    }
    CHECK(blows <= static_cast<int32_t>(stones));
    return blows;
  };
  CHECK(struck(true, 72) > 0);
  CHECK(struck(false, 72) == 0);
  CHECK(struck(true, -100) == 0);
}

TEST(rtcw_a_chair_flies_to_as_many_shards_as_it_says) {
  Floor f;
  cl::RtcwSceneHit chair = broken(Kind::kShards, 1, 0);
  chair.count = 8;
  f.step(chair, 1000);
  CHECK(f.hits.pieces.size() == 8);
  for (const Piece& p : f.hits.pieces)
    CHECK(cl::kRtcwDebrisModels[static_cast<size_t>(p.model)].starts_with("models/shards/wood"));
}

TEST(rtcw_a_maps_effect_shows_what_it_asks_for) {
  const auto shown = [](int32_t words) {
    Floor f;
    cl::RtcwSceneHit h = broken(Kind::kEffect, kRock, 30);
    h.shows = words;
    f.step(h, 1000);
    return f;
  };
  constexpr int32_t kBlast = 2, kSmoke = 4, kRubble = 8, kLight = 32;
  const Floor blast = shown(kBlast), smoke = shown(kSmoke), rubble = shown(kRubble);
  CHECK(blast.trails.puffs.size() == 6 && blast.hits.marks.size() == 1);
  CHECK(smoke.trails.puffs.size() == 5 && smoke.hits.marks.empty());
  CHECK(rubble.trails.puffs.empty() && !rubble.hits.pieces.empty());
  CHECK(shown(kLight).trails.puffs.empty());
}
