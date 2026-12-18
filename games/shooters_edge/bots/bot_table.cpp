// The bots' tables (bot_table.hpp): the weapon row every game's arsenal builds, and every built
// game's map book and fire sounds read as one.
//
// ge:summary The bots' tables: the weapon row and every built game's map book and fire sounds
// ge:keywords bot-table make_weapon_row built_map_book built_fire_sounds map-book fire-sounds
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/bots/bot_table.hpp"

#include <string_view>
#include <vector>

namespace shooters_edge::bots {

BotWeapon make_weapon_row(int32_t bit, int number, const char* name, int ammo, float cost,
                          float shot_speed, float aim_dz, float width, float range, float refire_s,
                          bool stream, bool blast, WeaponCurve curve, float worth, float arms) {
  BotWeapon w;
  w.bit = bit;
  w.number = number;
  w.name = name;
  w.ammo = ammo;
  w.cost = cost;
  w.shot_speed = shot_speed;
  w.aim_dz = aim_dz;
  w.width = width;
  w.range = range;
  w.refire_s = refire_s;
  w.stream = stream;
  w.blast = blast;
  w.curve = curve;
  w.worth = worth;
  w.arms = arms;
  return w;
}

namespace {

// A map's rows of one table from the first built game's book that has any.
template <typename Row>
std::span<const Row> first_rows(std::span<const Row> (*MapBook::*table)(std::string_view),
                                std::string_view map) {
  for (const BotTable* t : bot_tables()) {
    const MapBook& book = t->maps();
    if (book.*table == nullptr) continue;
    const std::span<const Row> rows = (book.*table)(map);
    if (!rows.empty()) return rows;
  }
  return {};
}

std::span<const RocketTrick> any_rocket_tricks(std::string_view map) {
  return first_rows(&MapBook::rocket_tricks, map);
}
std::span<const GapTrick> any_gap_tricks(std::string_view map) {
  return first_rows(&MapBook::gap_tricks, map);
}
std::span<const ItemRoute> any_item_routes(std::string_view map) {
  return first_rows(&MapBook::item_routes, map);
}
std::span<const ItemRule> any_item_rules(std::string_view map) {
  return first_rows(&MapBook::item_rules, map);
}
std::span<const ItemWorth> any_item_worths(std::string_view map) {
  return first_rows(&MapBook::item_worths, map);
}

}  // namespace

const MapBook& built_map_book() {
  static const MapBook book{&any_rocket_tricks, &any_gap_tricks, &any_item_routes, &any_item_rules,
                            &any_item_worths};
  return book;
}

std::span<const BotFireSound> built_fire_sounds() {
  static const std::vector<BotFireSound> all = [] {
    std::vector<BotFireSound> out;
    for (const BotTable* t : bot_tables())
      for (const BotFireSound& s : t->fire_sounds()) out.push_back(s);
    return out;
  }();
  return all;
}

}  // namespace shooters_edge::bots
