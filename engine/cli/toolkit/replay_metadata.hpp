// The bodies of `replay metadata`, `replay index` and `replay find` (replay.hpp lists them).
//
// ge:summary Demo metadata commands: a demo's own, a folder's index, demos found by it
// ge:keywords toolkit replay metadata index find search run_metadata run_index run_find
// ge:skill agent-interface replay
// ge:test tests/toolkit_replay_metadata_test.cpp
#pragma once

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

Outcome run_metadata(const Call& call);
Outcome run_index(const Call& call);
Outcome run_find(const Call& call);

}  // namespace ge::toolkit
