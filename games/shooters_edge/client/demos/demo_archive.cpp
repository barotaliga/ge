// demo_archive.hpp's lookups over the module rows SE_GAMES built.
//
// ge:summary The built modules' archives of recordings found by their first bytes or ending
// ge:keywords demo-archive demo_archive_of demo_archive_by_ending module-rows
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/demos/demo_archive.hpp"

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

const DemoArchive* demo_archive_of(std::span<const uint8_t> bytes) {
  for (const ClientModule* m : client_modules())
    if (m->archive != nullptr && m->archive->is(bytes)) return m->archive;
  return nullptr;
}

const DemoArchive* demo_archive_by_ending(std::string_view ending) {
  for (const ClientModule* m : client_modules())
    if (m->archive != nullptr && ending == m->archive->ending) return m->archive;
  return nullptr;
}

}  // namespace shooters_edge::client
