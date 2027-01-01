// THE RECORDING SETTINGS a player sets from the console: whether recordings are packed as they
// are written (`demo_pack`, on by default) and at which zstd level (`demo_pack_level`, 19 by
// default: the level the `se-demo-pack` lab chose, docs/goals/M23j.md). A recorder is started with
// `record_pack_level` of them (games/q1/net/qw_record.hpp's `record_start` and `mvd_start`): 0
// plain, else the level, so a recording is written as zstd frames unless the player says not.
//
// ge:summary The demo_pack and demo_pack_level cvars: recordings packed by default, at which level
// ge:keywords demo_pictures demo_pack demo_pack_level cvar record packed zstd level
// ge:keywords bind_record_cvars record_pack_level recording-settings
// ge:skill shooter console
// ge:test tests/shooters_edge_qw_record_test.cpp
#pragma once

namespace ge::console {
class Console;
}

namespace shooters_edge::client {

inline constexpr int kDefaultPackLevel = 19;

struct RecordSettings {
  int pack = 1;                   // demo_pack: 1 packed as written, 0 plain
  int level = kDefaultPackLevel;  // demo_pack_level: zstd's 1 (fastest) .. 22 (smallest)
  int pictures = 1;  // demo_pictures: 1 given pictures when they end (picture_jobs.hpp)
};

// The cvars bound to `s` on `console`.
void bind_record_cvars(ge::console::Console& console, RecordSettings& s);
// The level a recorder starts at: 0 when `demo_pack` is off, else `demo_pack_level`.
int record_pack_level(const RecordSettings& s);

}  // namespace shooters_edge::client
