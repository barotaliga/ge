// The client's game module table's lookups (client_module.hpp).
//
// ge:summary The client's game module table's lookups: a row by its game's id
// ge:keywords client-module client_module module-table map_version
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/module/client_module.hpp"

#include <algorithm>

namespace shooters_edge::client {

const ClientModule* module_of_recordings(std::string_view game) {
  for (const ClientModule* m : client_modules())
    if (std::ranges::find(m->metadata_games, game) != m->metadata_games.end()) return m;
  return nullptr;
}

const ClientModule* client_module(std::string_view id) {
  for (const ClientModule* m : client_modules())
    if (id == m->id) return m;
  return nullptr;
}

const CampaignRow* home_campaign() {
  for (const ClientModule* m : client_modules())
    if (m->campaign != nullptr) return m->campaign;
  return nullptr;
}

std::vector<std::string> recording_extensions(std::vector<std::string> exts) {
  for (const ClientModule* m : client_modules())
    if (m->recording_extension != nullptr) exts.emplace_back(m->recording_extension);
  return exts;
}

std::string map_version(std::string_view stated, std::span<const uint8_t> file, bool server) {
  for (const ClientModule* m : client_modules())
    if (m->map_version != nullptr)
      if (std::string v = m->map_version(stated, file, server); !v.empty()) return v;
  return {};
}

bool shot_colour(std::string_view model, float rgb[3]) {
  if (model.empty()) return false;
  return std::ranges::any_of(client_modules(), [&](const ClientModule* m) {
    return m->shot_colour != nullptr && m->shot_colour(model, rgb);
  });
}

}  // namespace shooters_edge::client
