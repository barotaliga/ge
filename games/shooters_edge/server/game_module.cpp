// The game module table's lookups (game_module.hpp); the rows are game_modules.cpp's.
//
// ge:summary The game module table's lookups by id and by map
// ge:keywords game-module module-table game_module module_for_map lent_things lend_things
// ge:keywords lent_monsters lend_monsters
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/server/game_module.hpp"

#include <functional>
#include <map>
#include <string>

namespace shooters_edge::server {

namespace {

// What is lent in a module's place (`lend_things`, `lend_monsters`), by its id.
template <class Lent>
std::map<std::string, const Lent*, std::less<>>& stand_ins() {
  static std::map<std::string, const Lent*, std::less<>> all;
  return all;
}

template <class Lent>
const Lent* lent(std::string_view id, const Lent* GameModule::*own) {
  const auto& all = stand_ins<Lent>();
  if (const auto stands = all.find(id); stands != all.end()) return stands->second;
  const GameModule* m = game_module(id);
  return m != nullptr ? m->*own : nullptr;
}

template <class Lent>
void lend(std::string_view id, const Lent* what) {
  auto& all = stand_ins<Lent>();
  if (what != nullptr)
    all.insert_or_assign(std::string(id), what);
  else if (const auto stands = all.find(id); stands != all.end())
    all.erase(stands);
}

}  // namespace

const GameModule* game_module(std::string_view id) {
  for (const GameModule* m : game_modules())
    if (id == m->id) return m;
  return nullptr;
}

const ge::classic::LentThings* lent_things(std::string_view id) {
  return lent(id, &GameModule::lends_things);
}
void lend_things(std::string_view id, const ge::classic::LentThings* things) { lend(id, things); }

const ge::classic::LentMonsters* lent_monsters(std::string_view id) {
  return lent(id, &GameModule::lends_monsters);
}
void lend_monsters(std::string_view id, const ge::classic::LentMonsters* monsters) {
  lend(id, monsters);
}

const GameModule* module_for_map(const MapSpec& map) {
  for (const GameModule* m : game_modules())
    if (m->own_map != nullptr && m->own_map(map)) return m;
  for (const GameModule* m : game_modules())
    if (m->takes_map(map)) return m;
  return nullptr;
}

const GameModule* folder_library(const std::string& folder, std::filesystem::path& lib) {
  if (folder.empty()) return nullptr;
  const std::filesystem::path at(folder);
  for (const GameModule* m : game_modules())
    if (m->find_library != nullptr &&
        m->find_library(at.parent_path(), at.filename().string(), "", lib) &&
        lib.parent_path() == at)
      return m;
  return nullptr;
}

const GameModule* rules_module(const RulesRunner& rules) {
  if (!rules) return nullptr;
  for (const GameModule* m : game_modules())
    if (m->runs != nullptr && m->runs(rules)) return m;
  return nullptr;
}

}  // namespace shooters_edge::server
