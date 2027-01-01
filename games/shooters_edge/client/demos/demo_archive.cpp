// demo_archive.hpp's lookups over the module rows SE_GAMES built.
//
// ge:summary The built modules' archives of recordings found by their first bytes or ending
// ge:keywords demo-archive demo_archive_of demo_archive_by_ending module-rows
// ge:keywords demo-packing demo_packing_of demo_packing_by_ending demo_packings_look_in
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/demos/demo_archive.hpp"

#include <utility>

#include "shooters_edge/client/content/installs.hpp"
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
    for (const DemoPacking& p : m->packings)
      if (p.is(bytes)) return &p;
  return nullptr;
}

const DemoPacking* demo_packing_by_ending(std::string_view ending) {
  for (const ClientModule* m : client_modules())
    for (const DemoPacking& p : m->packings)
      if (ending == p.ending) return &p;
  return nullptr;
}

void demo_packings_look_in(const BaseGame& base, const std::string& data) {
  for (const ClientModule* m : client_modules())
    for (const DemoPacking& p : m->packings) {
      if (p.look_in == nullptr) continue;
      std::vector<std::filesystem::path> folders;
      for (const std::string& f : {base.dir(m->id), data})
        if (!f.empty()) folders.emplace_back(f);
      p.look_in(std::move(folders));
    }
}

}  // namespace shooters_edge::client
