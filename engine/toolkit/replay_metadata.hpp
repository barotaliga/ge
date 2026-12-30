// The bodies of `replay metadata` and `replay index` (replay.hpp lists them).
//
// ge:summary The two commands that write demo metadata: a demo's own file, a folder's index
// ge:keywords toolkit replay metadata index run_metadata run_index
// ge:skill agent-interface replay
// ge:test tests/toolkit_replay_metadata_test.cpp
#pragma once

#include "toolkit/call.hpp"

namespace ge::toolkit {

Outcome run_metadata(const Call& call);
Outcome run_index(const Call& call);

}  // namespace ge::toolkit
