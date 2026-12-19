// The client's game module table's lookups (client_module.hpp).
//
// ge:summary The client's game module table's lookups: a row by its game's id
// ge:keywords client-module client_module module-table map_version
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/client_module.hpp"

namespace shooters_edge::client {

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

}  // namespace shooters_edge::client
