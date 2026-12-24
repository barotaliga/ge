// The game module table's lookups (game_module.hpp); the rows are game_modules.cpp's.
//
// ge:summary The game module table's lookups by id and by map
// ge:keywords game-module module-table game_module module_for_map lent_things lend_things
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/server/game_module.hpp"

#include <functional>
#include <map>
#include <string>

namespace shooters_edge::server {

namespace {

// The things lent in a module's place (`lend_things`), by its id.
std::map<std::string, const ge::classic::LentThings*, std::less<>>& stand_ins() {
  static std::map<std::string, const ge::classic::LentThings*, std::less<>> all;
  return all;
}

}  // namespace

const GameModule* game_module(std::string_view id) {
  for (const GameModule* m : game_modules())
    if (id == m->id) return m;
  return nullptr;
}

const ge::classic::LentThings* lent_things(std::string_view id) {
  if (const auto own = stand_ins().find(id); own != stand_ins().end()) return own->second;
  const GameModule* m = game_module(id);
  return m != nullptr ? m->lends_things : nullptr;
}

void lend_things(std::string_view id, const ge::classic::LentThings* things) {
  if (things != nullptr)
    stand_ins().insert_or_assign(std::string(id), things);
  else if (const auto own = stand_ins().find(id); own != stand_ins().end())
    stand_ins().erase(own);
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
