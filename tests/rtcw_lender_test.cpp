// Which models Return to Castle Wolfenstein asks another game's own drawer for.
//
// ge:summary Tests: the models a lending game's drawer is asked for cover all that is worn
// ge:keywords rtcw classic-remix cr_items rtcwlender rtcw_lent_names lend_things test
// ge:skill render classic
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lender.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lent_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

TEST(a_lending_game_is_asked_for_all_that_is_worn_of_it) {
  for (const std::string_view id : cl::rtcw_worn_games()) {
    const std::vector<std::string> names = cl::rtcw_lent_names(id);
    CHECK_MSG(!names.empty() && names.front().empty(), std::string(id));
    const auto has = [&](const std::string& name) {
      return name.empty() || std::ranges::find(names, name) != names.end();
    };
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id))
      CHECK_MSG(has(look.held) && has(look.missile), std::string(look.arm));
    std::vector<std::string> once = names;
    std::ranges::sort(once);
    CHECK_MSG(std::ranges::adjacent_find(once) == once.end(), std::string(id));
  }
}

namespace {

const cl::RtcwWornLook& worn(std::string_view game, std::string_view missile_has, bool line) {
  for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(game))
    if (look.missile.find(missile_has) != std::string_view::npos && !look.missile.empty() &&
        (look.line != cl::RtcwWornLine::kNone) == line)
      return look;
  CHECK_MSG(false, std::string(missile_has));
  return cl::rtcw_worn_looks(game).front();
}

}  // namespace

TEST(every_hit_of_a_borrowed_weapon_names_the_weapon) {
  for (const std::string_view id : cl::rtcw_worn_games())
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id)) {
      const cl::RtcwSceneHit wall{};
      CHECK_MSG(cl::rtcw_lent_end(wall, look, {}).hit.weapon == look.hand.id,
                std::string(look.arm));
      CHECK_MSG(look.hand.id != 0 || id != "q3", std::string(look.arm));
    }
}

TEST(a_borrowed_shot_is_shown_once_as_what_it_met) {
  using Kind = cl::LentHit::Kind;
  const cl::RtcwWornLook& rocket = worn("q3", "rocket", false);
  cl::RtcwSceneHit hit;
  hit.worn = 1, hit.body = 3;
  cl::RtcwLentEnd end = cl::rtcw_lent_end(hit, rocket, {});
  CHECK(!end.shared && end.count == 2);
  CHECK(end.kinds[0] == Kind::blast && end.kinds[1] == Kind::blood);
  end = cl::rtcw_lent_end(hit, rocket, {.blood = true});
  CHECK(end.count == 1 && end.kinds[0] == Kind::blast);
  hit = {};
  end = cl::rtcw_lent_end(hit, rocket, {});
  CHECK(end.count == 1 && end.kinds[0] == Kind::wall);
  CHECK(cl::rtcw_lent_end(hit, rocket, {.hits = true}).shared);
  hit.kind = cl::RtcwHitKind::kInBody, hit.body = 3;
  end = cl::rtcw_lent_end(hit, rocket, {});
  CHECK(end.count == 1 && end.kinds[0] == Kind::blood);
  CHECK(cl::rtcw_lent_end(hit, rocket, {.blood = true}).shared);
}

TEST(this_games_own_shot_is_drawn_by_the_weapon_told) {
  using Kind = cl::LentHit::Kind;
  using Is = cl::RtcwHitKind;
  // Told: neither the missile's model nor the weapon now in hand has a say.
  for (const bool model : {false, true}) {
    CHECK(cl::rtcw_lent_kind({.kind = Kind::blast, .weapon = gc::kRtcwWeaponPanzerfaust}, model,
                             0) == Is::kRocket);
    CHECK(cl::rtcw_lent_kind({.kind = Kind::blast, .weapon = gc::kRtcwWeaponGrenadeLauncher}, model,
                             0) == Is::kGrenade);
  }
  CHECK(cl::rtcw_lent_kind({.weapon = gc::kRtcwWeaponMp40, .own = true}, false,
                           gc::kRtcwWeaponKnife) == Is::kRound);
  CHECK(cl::rtcw_lent_kind({.weapon = gc::kRtcwWeaponKnife}, false, gc::kRtcwWeaponMp40) ==
        Is::kBlade);
  // Not told: worked out from both.
  CHECK(cl::rtcw_lent_kind({.kind = Kind::blast}, true, 0) == Is::kRocket);
  CHECK(cl::rtcw_lent_kind({.kind = Kind::blast}, false, 0) == Is::kGrenade);
  CHECK(cl::rtcw_lent_kind({.own = true}, false, gc::kRtcwWeaponKnife) == Is::kBlade);
  CHECK(cl::rtcw_lent_kind({}, false, gc::kRtcwWeaponKnife) == Is::kRound);
}

TEST(only_a_gun_fires_a_round) {
  for (const int32_t gun :
       {gc::kRtcwWeaponLuger, gc::kRtcwWeaponMp40, gc::kRtcwWeaponMauser, gc::kRtcwWeaponVenom})
    CHECK(cl::rtcw_round_name(gun) == "round.bullet");
  for (const int32_t other : {gc::kRtcwWeaponKnife, gc::kRtcwWeaponPanzerfaust,
                              gc::kRtcwWeaponFlamethrower, gc::kRtcwWeaponTesla})
    CHECK(cl::rtcw_round_name(other).empty());
}

TEST(this_game_lends_itself_nothing) { CHECK(cl::rtcw_lent_names("rtcw").size() <= 1); }
