// Spent cases and tubes (shooters_edge/games/rtcw/client/rtcw_spent.hpp).
//
// ge:summary Spent cases leave the shooter's right side once a shot and go; a tube smokes for long
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_spent brass shell-casing panzerfaust test
// ge:skill testing render
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_spent.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

struct Yard {
  cl::RtcwHits hits{};
  cl::RtcwTrails trails{};
  ge::core::Rng dice = ge::core::make_rng(5);
  bool water = false;

  void shoot(std::span<const cl::RtcwShooter> who, int32_t now) {
    cl::RtcwHitWorld world;
    world.trace = [](const float(&)[3], const float(&to)[3], bool) {
      cl::RtcwHitTrace t;
      std::copy_n(to, 3, t.end);
      return t;
    };
    world.wet = [this](const float(&)[3]) { return water; };
    cl::step_rtcw_hits(hits, trails, {}, world, now, dice);
    cl::spend_rtcw_cases(hits, trails, who, world.wet, now, dice);
  }
};

std::string_view model_of(const cl::RtcwHits::Piece& p) {
  return cl::kRtcwDebrisModels[static_cast<size_t>(p.model)];
}

}  // namespace

TEST(rtcw_a_case_leaves_to_the_right_and_up_and_goes_after_a_while) {
  Yard y;
  cl::RtcwShooter who;
  who.angles[1] = 90;  // faces +y: its right is +x
  y.shoot({&who, 1}, 1000);
  CHECK(y.hits.pieces.size() == size_t{1});
  if (y.hits.pieces.empty()) return;
  const cl::RtcwHits::Piece p = y.hits.pieces[0];
  CHECK(model_of(p).ends_with("m_shell.md3"));
  CHECK(p.path.delta.x >= 9 && p.path.delta.x <= 91 && p.path.delta.z >= 49);
  CHECK(p.at[1] > 19 && p.at[2] == 24);
  y.shoot({}, 2200);
  CHECK(y.hits.pieces.size() == size_t{1});
  y.shoot({}, 2600);
  CHECK(y.hits.pieces.empty());
}

TEST(rtcw_a_case_lies_as_long_as_the_player_has_set) {
  Yard y;
  const cl::RtcwShooter who;
  y.hits.effects.cases_ms = 0;
  y.shoot({&who, 1}, 1000);
  CHECK(y.hits.pieces.empty());
  y.hits.effects.cases_ms = 8000;
  y.shoot({&who, 1}, 1010);
  y.shoot({}, 9000);
  CHECK(y.hits.pieces.size() == size_t{1});
  y.shoot({}, 11100);
  CHECK(y.hits.pieces.empty());
}

TEST(rtcw_the_viewers_own_gun_throws_a_small_case_from_its_breech) {
  Yard y;
  cl::RtcwShooter who{.breech = std::array<float, 3>{7, 8, 9}};
  y.shoot({&who, 1}, 1000);
  CHECK(y.hits.pieces.size() == size_t{1} && y.hits.pieces[0].at[0] == 7 &&
        model_of(y.hits.pieces[0]).ends_with("sm_shell.md3"));
  who.mounted = true;  // the gun on the stand is no gun in the hand
  y.shoot({&who, 1}, 1010);
  CHECK(y.hits.pieces.size() == size_t{2} && y.hits.pieces[1].at[0] == 32);
}

TEST(rtcw_a_case_under_water_barely_moves) {
  Yard y;
  y.water = true;
  const cl::RtcwShooter who;
  y.shoot({&who, 1}, 1000);
  CHECK(y.hits.pieces.size() == size_t{1} && y.hits.pieces[0].path.delta.z <= 15);
}

TEST(rtcw_a_spent_tube_lies_smoking_less_and_less) {
  Yard y;
  const cl::RtcwShooter who{.throws = cl::RtcwSpent::kTube};
  y.shoot({&who, 1}, 1000);
  for (int32_t now = 1010; now < 10900; now += 10) y.shoot({}, now);
  CHECK(y.hits.pieces.size() == size_t{1} && model_of(y.hits.pieces[0]).ends_with("pf_shell.md3"));
  CHECK(y.trails.puffs.size() > size_t{50});
  CHECK(y.trails.puffs.front().colour[3] > y.trails.puffs.back().colour[3]);
  y.shoot({}, 12300);
  CHECK(y.hits.pieces.empty());
}

TEST(rtcw_a_match_throws_cases_out_of_its_classes_guns_only) {
  const auto campaign = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  const auto match = cl::rtcw_scene_held(gc::RtcwRelease::kMulti);
  CHECK(campaign[size_t{gc::kRtcwWeaponFg42}].spent == cl::RtcwSpent::kCase);
  CHECK(campaign[size_t{gc::kRtcwWeaponPanzerfaust}].spent == cl::RtcwSpent::kTube);
  CHECK(campaign[size_t{gc::kRtcwWeaponKnife}].spent == cl::RtcwSpent::kNone);
  CHECK(match[size_t{gc::kRtcwMpWeaponSten}].spent == cl::RtcwSpent::kCase);
  CHECK(match[size_t{gc::kRtcwMpWeaponFg42}].spent == cl::RtcwSpent::kNone);
}
