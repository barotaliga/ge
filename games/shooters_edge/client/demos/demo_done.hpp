// A RECORDING THE GAME CLOSED ITSELF, HANDED TO THE DEMO MASTER (docs/goals/M89b.md): a player's
// own recording the server wrote for him (`sv_demo_pov`), a Quake II multiview recording, packed
// as a version 2 replay file beside it (`<name>.ged`, demo_v2.hpp's `pack_demo`, the hub's words
// filled from the recording by `demo_hub_meta`) and queued for the server core, which polls the
// game's `ServerGame::recording_done` after every frame and takes one path a call. A file the
// pack refuses is skipped with one line saying which and why; the game's own file stays as it is.
//
//   demo_done_close(d, path, line)   the recording at `path` closed: packed and queued
//   demo_done_take(d, path)          the next packed file (false: none)
//
// ge:summary The classic games' own closed recordings packed as .ged and queued for the demo master
// ge:keywords demo-master recording_done pack ged queue closed-recording mvd2 qwd pov
// ge:skill replay shooter
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <string>

namespace shooters_edge::client {

struct DemoDone {
  std::deque<std::string> ready;  // packed files not yet taken
  int64_t packed = 0, refused = 0;
};

// The recording at `path` (plain, or `.gz`) packed into `<name>.ged` beside it and queued. False
// with `line` the one console line saying which file was skipped and why.
bool demo_done_close(DemoDone& d, const std::string& path, std::string& line);
// The oldest packed file not yet taken; false when none.
bool demo_done_take(DemoDone& d, std::string& path);

}  // namespace shooters_edge::client
