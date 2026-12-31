// Blood and bodies blown apart (shooters_edge/games/rtcw/client/rtcw_blood.cpp): spurts, stains and
// how often, the pieces' number, flight and rest, and the bone of the walking dead.
//
// ge:summary Blood spurts and stains and the pieces of bodies blown apart, over a flat floor
// ge:keywords rtcw rtcw_blood blood gib stain spurt pieces test
// ge:skill testing
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using Kind = cl::RtcwHitKind;

constexpr int32_t kBody = 7, kShooter = 3;

// A body at the origin over a floor at z -24, shot from the west, a wall to its east at `wall`.
struct Yard {
  float wall = 60;
  int32_t character = 1;
  bool own = false, hat = false, bare = false;
  bool alight = false, for_good = false;  // since 500; else till 2000
  cl::RtcwHits hits{};
  cl::RtcwTrails trails{};
  ge::core::Rng dice = ge::core::make_rng(9);
  int32_t now = 1000;
  size_t stains = 0;
  std::vector<std::string> heard{};

  cl::RtcwHitTrace trace(const float (&from)[3], const float (&to)[3]) const {
    cl::RtcwHitTrace t;
    constexpr float kFloor = -24;
    if (from[2] >= kFloor && to[2] < kFloor) {
      t.fraction = (from[2] - kFloor) / (from[2] - to[2]);
      t.normal[2] = 1;
    }
    if (from[0] <= wall && to[0] > wall) {
      if (const float f = (wall - from[0]) / (to[0] - from[0]); f < t.fraction)
        t = {.fraction = f, .normal = {-1, 0, 0}};
    }
    for (size_t i = 0; i < 3; ++i) t.end[i] = from[i] + (to[i] - from[i]) * t.fraction;
    if (t.normal[2] > 0) t.end[2] = kFloor;
    return t;
  }
  cl::RtcwHitWorld world() const {
    cl::RtcwHitWorld w;
    w.trace = [this](const float(&a)[3], const float(&b)[3], bool) { return trace(a, b); };
    w.wet = [](const float(&)[3]) { return false; };
    w.muzzle = [](int32_t entity, float(*at)[3]) {
      (*at)[0] = -300, (*at)[1] = 0, (*at)[2] = 20;
      return entity == kShooter;
    };
    w.body = [this](int32_t entity, cl::RtcwHitBody* out) {
      out->character = character;
      out->own = own;
      out->hat = hat, out->bare = bare;
      out->alight = alight, out->for_good = for_good;
      out->fire_from_ms = 500, out->fire_until_ms = for_good ? 0 : 2000;
      out->mouth[2] = 26;
      out->head[2] = 30;
      for (size_t n = 0; n < cl::kRtcwPieceJoints.size(); ++n) {
        cl::RtcwHitBody::Part& part = out->parts.emplace_back();
        part.at[1] = n % 2 == 0 ? 8.0f : -8.0f;
        part.at[2] = static_cast<float>(n) * 6 - 20;
        part.axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
      }
      return entity == kBody;
    };
    return w;
  }
  void run(std::span<const cl::RtcwSceneHit> told, int32_t ms) {
    for (const int32_t until = now + ms; now < until; now += 20) {
      cl::step_rtcw_trails(trails, {}, now, dice, [](const float(&)[3]) { return false; });
      cl::step_rtcw_hits(hits, trails, told, world(), now, dice);
      stains +=
          static_cast<size_t>(std::ranges::count_if(hits.marks, [](const cl::RtcwMarkAsked& m) {
            return m.kind >= cl::RtcwMarkKind::kBlood;
          }));
      for (const cl::RtcwEffectSound& s : hits.sounds) heard.emplace_back(s.name);
    }
  }
};

cl::RtcwSceneHit struck(Kind kind, int32_t turn) {
  cl::RtcwSceneHit h{.entity = 90, .turn = turn, .kind = kind, .shooter = kShooter, .body = kBody};
  h.at[0] = kind == Kind::kInPieces ? 0.0f : -10.0f;
  h.at[2] = 15;
  return h;
}

bool bleeds(const Yard& y) {
  return std::ranges::any_of(y.hits.thrown, [](const cl::RtcwHits::Thrown& t) {
    return t.look == cl::RtcwRibbonLook::kBlood;
  });
}

}  // namespace

TEST(rtcw_a_body_that_is_struck_spurts_but_not_the_viewers) {
  for (const bool own : {false, true}) {
    Yard y{.own = own};
    const cl::RtcwSceneHit hit = struck(Kind::kInBody, 1);
    y.run({&hit, 1}, 60);
    CHECK(bleeds(y) != own);
    CHECK(y.stains == 1);
    y.run({}, 1000);
    CHECK(!bleeds(y));
  }
}

TEST(rtcw_with_blood_off_no_body_bleeds_or_comes_apart) {
  Yard y{.hat = true};
  y.hits.effects.blood = false;
  const std::array<cl::RtcwSceneHit, 2> hits{struck(Kind::kInBody, 1), struck(Kind::kInPieces, 1)};
  for (const cl::RtcwSceneHit& hit : hits) y.run({&hit, 1}, 60);
  CHECK(!bleeds(y) && y.stains == 0 && y.hits.pieces.empty() && y.trails.puffs.empty());
}

TEST(rtcw_rounds_stain_twice_a_second_and_the_floor_less_often) {
  // A round every 100 ms for three seconds.
  for (const auto& [wall, least, most] :
       {std::array{60.0f, 5.0f, 6.0f}, std::array{5000.0f, 2.0f, 3.0f}}) {
    Yard y{.wall = wall};
    for (int32_t n = 0; n < 30; ++n) {
      const cl::RtcwSceneHit hit = struck(Kind::kInBody, n);
      y.run({&hit, 1}, 100);
    }
    CHECK_MSG(static_cast<float>(y.stains) >= least && static_cast<float>(y.stains) <= most,
              std::to_string(y.stains));
  }
}

TEST(rtcw_the_walking_dead_give_off_dust) {
  Yard y{.character = static_cast<int32_t>(gc::RtcwCastCharacter::kZombie)};
  const cl::RtcwSceneHit hit = struck(Kind::kInBody, 1);
  y.run({&hit, 1}, 60);
  CHECK(!bleeds(y));
  CHECK(std::ranges::any_of(
      y.trails.puffs, [](const cl::RtcwPuff& p) { return p.kind == cl::RtcwPuffKind::kGrave; }));
}

TEST(rtcw_a_body_blown_apart_leaves_its_pieces_on_the_floor) {
  Yard y;
  const cl::RtcwSceneHit hit = struck(Kind::kInPieces, 1);
  y.run({&hit, 1}, 20);
  CHECK(y.hits.pieces.size() == cl::kRtcwPieceJoints.size());
  CHECK(y.stains > 0);
  y.run({&hit, 1}, 8000);
  CHECK(y.hits.pieces.size() == cl::kRtcwPieceJoints.size());
  CHECK(std::ranges::all_of(y.hits.pieces, [](const cl::RtcwHits::Piece& p) {
    return p.path.kind == ge::gen3::PathKind::still && std::abs(p.at[2] + 24) < 0.1f;
  }));
  y.run({}, 20000);
  CHECK(y.hits.pieces.empty());
}

TEST(rtcw_pieces_are_heard_once_and_stop_bleeding_as_they_land) {
  const cl::RtcwSceneHit hit = struck(Kind::kInPieces, 1);
  Yard body, match, bones{.character = static_cast<int32_t>(gc::RtcwCastCharacter::kZombie)};
  match.hits.release = gc::RtcwRelease::kMulti;
  for (Yard* y : {&body, &match, &bones}) y->run({&hit, 1}, 8000);
  const auto all = [](const Yard& y, std::string_view name) {
    return std::ranges::all_of(y.heard,
                               [name](const std::string& s) { return s.starts_with(name); });
  };
  CHECK(!body.heard.empty() && body.heard.size() < body.hits.pieces.size());
  CHECK(all(body, "sound/player/gibimp"));
  CHECK(std::ranges::none_of(body.hits.pieces, &cl::RtcwHits::Piece::wet));
  CHECK(all(match, "sound/player/gibimp2"));
  // Every bone, as it first lands; what it breaks into lands unheard.
  CHECK(bones.heard.size() > cl::kRtcwPieceJoints.size());
  CHECK(bones.heard.size() < bones.hits.pieces.size() && all(bones, "sound/world/boardbreak"));
}

TEST(rtcw_bone_breaks_as_it_lands) {
  Yard y{.character = static_cast<int32_t>(gc::RtcwCastCharacter::kZombie)};
  const cl::RtcwSceneHit hit = struck(Kind::kInPieces, 1);
  y.run({&hit, 1}, 20);
  const size_t before = y.hits.pieces.size();
  CHECK(before > cl::kRtcwPieceJoints.size());
  y.run({&hit, 1}, 4000);
  CHECK(y.hits.pieces.size() > before);
  CHECK(std::ranges::all_of(
      y.hits.pieces, [](const cl::RtcwHits::Piece& p) { return p.size >= 0.7f && p.ribbon < 0; }));
}

TEST(rtcw_a_hat_leaves_a_head_once) {
  const auto hats = [](const Yard& y) {
    return std::ranges::count_if(
        y.hits.pieces, [](const cl::RtcwHits::Piece& p) { return p.piece == cl::kRtcwHatPiece; });
  };
  Yard plain;
  const cl::RtcwSceneHit off = struck(Kind::kHatOff, 1), apart = struck(Kind::kInPieces, 2);
  plain.run({&off, 1}, 20);
  CHECK(hats(plain) == 0);
  Yard y{.hat = true};
  y.run({&off, 1}, 20);
  CHECK(hats(y) == 1);
  CHECK(!bleeds(y));
  y.bare = true;
  y.run({&apart, 1}, 20);
  CHECK(hats(y) == 1);
  Yard whole{.hat = true};
  whole.run({&apart, 1}, 20);
  CHECK(hats(whole) == 1);
}

TEST(rtcw_what_comes_off_a_burning_body_burns_down) {
  for (const bool for_good : {false, true}) {
    Yard y{.hat = true, .alight = true, .for_good = for_good};
    const cl::RtcwSceneHit hit = struck(Kind::kInPieces, 1);
    y.run({&hit, 1}, 100);
    CHECK(!y.hits.pieces.empty());
    int32_t hats = 0;
    std::vector<int32_t> numbers;
    for (const cl::RtcwHits::Piece& p : y.hits.pieces) {
      numbers.push_back(p.number);
      const bool hat = p.piece == cl::kRtcwHatPiece;
      hats += hat ? 1 : 0;
      const float fire = cl::rtcw_piece_fire(p, y.now);
      CHECK(p.rise[2] < 0);  // on their way up, their flames are below them
      if (!hat) {
        CHECK(fire > 0.95f && cl::rtcw_piece_fire(p, p.until_ms) < 0.1f);
      } else if (for_good) {
        CHECK(fire == 0);  // nothing says when it would go out
      } else {
        CHECK(fire > 0.8f && cl::rtcw_piece_fire(p, 6001) == 0);
      }
    }
    CHECK(hats == 1);
    std::ranges::sort(numbers);
    CHECK(std::ranges::adjacent_find(numbers) == numbers.end());
    y.run({}, 6000);
    for (const cl::RtcwHits::Piece& p : y.hits.pieces)
      if (p.path.kind == ge::gen3::PathKind::still) CHECK(p.rise[2] == 1);
  }
}

TEST(rtcw_what_comes_off_a_body_not_alight_does_not_burn) {
  Yard y{.hat = true};
  const cl::RtcwSceneHit hit = struck(Kind::kInPieces, 1);
  y.run({&hit, 1}, 100);
  for (const cl::RtcwHits::Piece& p : y.hits.pieces) CHECK(cl::rtcw_piece_fire(p, y.now) == 0);
}
