// The recording settings' cvars bound (record_cvars.hpp).
//
// ge:summary Binds demo_pack and demo_pack_level to the recording settings
// ge:keywords demo_pack demo_pack_level cvar bind
// ge:skill shooter console
// ge:test tests/shooters_edge_qw_record_test.cpp
#include "shooters_edge/client/demos/record_cvars.hpp"

#include "console/console.hpp"

namespace shooters_edge::client {

void bind_record_cvars(ge::console::Console& console, RecordSettings& s) {
  console.cvars().bind(
      {.name = "demo_pack",
       .fallback = "1",
       .flags = ge::console::kArchive,
       .help = "Whether recordings are packed as they are written, about 9 times smaller.",
       .kind = ge::console::CvarKind::integer,
       .min = 0,
       .max = 1,
       .values = "0: plain; 1: packed (the default)"},
      &s.pack);
  console.cvars().bind({.name = "demo_pack_level",
                        .fallback = "19",
                        .flags = ge::console::kArchive,
                        .help = "How hard a packed recording is squeezed as it is written.",
                        .kind = ge::console::CvarKind::integer,
                        .min = 1,
                        .max = 22,
                        .values = "1..22: 1 fastest up to 22 smallest (19 the default)"},
                       &s.level);
}

int record_pack_level(const RecordSettings& s) { return s.pack != 0 ? s.level : 0; }

}  // namespace shooters_edge::client
