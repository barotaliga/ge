// Another game's items lying in this game's places: which stands for which, and what each gives.
//
// ge:summary Tests: Quake's, Quake II's and Quake III Arena's items taken at their own numbers
// ge:keywords rtcw classic-remix worn-items health armour ammo-box pickup test
// ge:skill classic shooter
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"

namespace gc = ge::classic;
using Gift = gc::RtcwWornGift;

namespace {

int32_t row_named(gc::RtcwRelease release, std::string_view name) {
  const auto rows = release == gc::RtcwRelease::kSingle ? gc::rtcw_sp_items() : gc::rtcw_mp_items();
  for (size_t i = 1; i < rows.size(); ++i)
    if (rows[i].class_name == name) return int32_t(i);
  return 0;
}

// One player, hurt and with nothing, among the items of a game worn.
struct Taker {
  gc::RtcwRelease release;
  const gc::RtcwWorn* worn;
  gc::RtcwPlayerState ps{};
  ge::core::Rng dice{7};

  explicit Taker(std::string_view game, gc::RtcwRelease of = gc::RtcwRelease::kSingle)
      : release(of), worn(gc::rtcw_worn(game, of)) {
    CHECK(worn != nullptr);
    ps.stats[gc::kRtcwStatMaxHealth] = 100;
    ps.stats[gc::kRtcwStatHealth] = 40;
  }
  const gc::RtcwWornItem* row(std::string_view name) const {
    return gc::rtcw_worn_item(worn, row_named(release, name));
  }
  bool take(std::string_view name) {
    CHECK_MSG(row(name) != nullptr, std::string(name));
    return gc::rtcw_worn_take({.worn = worn, .row = row_named(release, name), .now = 1000}, ps,
                              dice);
  }
  int32_t health() const { return ps.stats[gc::kRtcwStatHealth]; }
  int32_t armour() const { return ps.stats[gc::kRtcwStatArmor]; }
  int32_t rounds(int32_t weapon) const { return gc::rtcw_worn_rounds(ps, weapon, release); }
};

}  // namespace

TEST(health_heals_by_the_worn_games_points) {
  struct Case {
    const char* game;
    int32_t small, plain, large;
  };
  for (const Case& c : {Case{"q1", 15, 25, 25}, Case{"q2", 2, 10, 25}, Case{"q3", 5, 25, 50}}) {
    Taker t(c.game);
    CHECK(t.take("item_health_small"));
    CHECK_MSG(t.health() == 40 + c.small, std::to_string(t.health()));
    t.ps.stats[gc::kRtcwStatHealth] = 40;
    CHECK(t.take("item_health"));
    CHECK_MSG(t.health() == 40 + c.plain, std::to_string(t.health()));
    t.ps.stats[gc::kRtcwStatHealth] = 40;
    CHECK(t.take("item_health_large"));
    CHECK_MSG(t.health() == 40 + c.large, std::to_string(t.health()));
    t.ps.stats[gc::kRtcwStatHealth] = 100;
    CHECK(!t.take("item_health_large"));
    CHECK_MSG(t.take("item_health_small") == (std::string_view(c.game) != "q1"),
              std::to_string(t.take("item_health_small")));
  }
}

TEST(armour_follows_the_worn_games_rule) {
  Taker q1("q1");
  CHECK(q1.take("item_armor_head"));
  CHECK_MSG(q1.armour() == 100, std::to_string(q1.armour()));
  CHECK_MSG(gc::rtcw_worn_armour_keeps(*q1.worn, q1.ps, 50) == 16,
            std::to_string(gc::rtcw_worn_armour_keeps(*q1.worn, q1.ps, 50)));
  // 0.3 of 50 is a hair over 15 in that game's numbers, and is rounded up.
  CHECK(q1.take("item_armor_body"));
  CHECK_MSG(q1.armour() == 200, std::to_string(q1.armour()));
  CHECK_MSG(gc::rtcw_worn_armour_keeps(*q1.worn, q1.ps, 50) == 40,
            std::to_string(gc::rtcw_worn_armour_keeps(*q1.worn, q1.ps, 50)));
  CHECK(!q1.take("item_armor_head"));  // worth less than what is worn

  Taker q2("q2");
  CHECK(q2.take("item_armor_body"));
  CHECK_MSG(q2.armour() == 100, std::to_string(q2.armour()));
  CHECK_MSG(gc::rtcw_worn_armour_keeps(*q2.worn, q2.ps, 50) == 40,
            std::to_string(gc::rtcw_worn_armour_keeps(*q2.worn, q2.ps, 50)));

  Taker q3("q3");
  CHECK(q3.take("item_armor_head"));
  CHECK(q3.take("item_armor_body"));
  CHECK_MSG(q3.armour() == 150, std::to_string(q3.armour()));
  CHECK(q3.take("item_armor_body"));
  CHECK_MSG(q3.armour() == 200, std::to_string(q3.armour()));
  CHECK(!q3.take("item_armor_head"));
  CHECK_MSG(gc::rtcw_worn_armour_keeps(*q3.worn, q3.ps, 50) == 33,
            std::to_string(gc::rtcw_worn_armour_keeps(*q3.worn, q3.ps, 50)));
  q3.ps.stats[gc::kRtcwStatArmor] = 7;
  CHECK_MSG(gc::rtcw_worn_armour_keeps(*q3.worn, q3.ps, 50) == 7,
            std::to_string(gc::rtcw_worn_armour_keeps(*q3.worn, q3.ps, 50)));
}

TEST(a_box_holds_the_worn_weapons_rounds) {
  for (const char* game : {"q1", "q2", "q3"}) {
    Taker t(game);
    const gc::RtcwWornItem* box = t.row("ammo_9mm");
    CHECK(box != nullptr && box->gift == Gift::kRounds);
    CHECK(t.take("ammo_9mm"));
    CHECK_MSG(t.rounds(gc::kRtcwWeaponMp40) == box->amount,
              std::to_string(t.rounds(gc::kRtcwWeaponMp40)));
    for (int i = 0; i < 100 && t.take("ammo_9mm"); ++i) {
    }
    CHECK_MSG(t.rounds(gc::kRtcwWeaponMp40) == box->most,
              std::to_string(t.rounds(gc::kRtcwWeaponMp40)));
  }
}

TEST(a_weapon_is_found_with_the_worn_games_rounds) {
  for (const char* game : {"q1", "q2", "q3"}) {
    Taker t(game);
    const gc::RtcwWornItem* gun = t.row("weapon_mp40");
    CHECK(gun != nullptr);
    if (gun == nullptr) continue;
    CHECK(gun->gift == Gift::kWeapon && gun->model.empty());
    CHECK(t.take("weapon_mp40"));
    CHECK((uint32_t(t.ps.weapons[0]) & (1U << gc::kRtcwWeaponMp40)) != 0);
    CHECK_MSG(t.rounds(gc::kRtcwWeaponMp40) == gun->amount,
              std::to_string(t.rounds(gc::kRtcwWeaponMp40)));
  }
}

TEST(what_the_other_game_has_no_like_of_stays_itself) {
  const Taker t("q1");
  CHECK(t.row("item_health_wall") == nullptr);
  CHECK(t.row("item_treasure") == nullptr);
  CHECK(gc::rtcw_worn_item(nullptr, 5) == nullptr);
  CHECK(gc::rtcw_worn_item(t.worn, 0) == nullptr);
  CHECK(gc::rtcw_worn_item(t.worn, 9999) == nullptr);
}

TEST(a_lieutenants_pack_is_a_box_for_each_gun) {
  Taker t("q3", gc::RtcwRelease::kMulti);
  t.ps.stats[gc::kRtcwStatPlayerClass] = 3;
  t.ps.weapons[0] |= 1 << gc::kRtcwMpWeaponMp40;
  const int32_t had = t.rounds(gc::kRtcwMpWeaponMp40);
  CHECK(t.take("weapon_magicammo"));
  const gc::RtcwWornItem* box = t.row("ammo_9mm");
  CHECK_MSG(t.rounds(gc::kRtcwMpWeaponMp40) - had == (box != nullptr ? box->amount : -1),
            std::to_string(t.rounds(gc::kRtcwMpWeaponMp40) - had));
}
