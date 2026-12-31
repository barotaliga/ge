// demo_archive.hpp's lookups over the module rows SE_GAMES built.
//
// ge:summary The built modules' archives of recordings found by their first bytes or ending
// ge:keywords demo-archive demo_archive_of demo_archive_by_ending module-rows
// ge:keywords demo-packing demo_packing_of demo_packing_by_ending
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

const DemoPacking* demo_packing_of(std::span<const uint8_t> bytes) {
  for (const ClientModule* m : client_modules())
    if (m->packing != nullptr && m->packing->is(bytes)) return m->packing;
  return nullptr;
}

const DemoPacking* demo_packing_by_ending(std::string_view ending) {
  for (const ClientModule* m : client_modules())
    if (m->packing != nullptr && ending == m->packing->ending) return m->packing;
  return nullptr;
}

}  // namespace shooters_edge::client
