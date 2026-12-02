// The game module table's lookups (game_module.hpp); the rows are game_modules.cpp's.
//
// ge:summary The game module table's lookups by id and by map
// ge:keywords game-module module-table game_module module_for_map
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

const GameModule* game_module(std::string_view id) {
  for (const GameModule* m : game_modules())
    if (id == m->id) return m;
  return nullptr;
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
