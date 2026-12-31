// SHOOTER'S EDGE'S HALF OF `replay export` AND `replay merge` (replay/export.hpp,
// replay/merge.hpp):
//
//   se_demo_formats()   a replay file cut into each player's own recording: a game module's
//                       replay file by the module's hook (`NetModule::demo_export`: one a player
//                       a level), then a multiview recording, packed or plain, through the
//                       converters (client/demos/demo_export.hpp: a client recording or a
//                       single-player demo, by the extension asked for)
//   se_view_readers()   one player's recording read as a view of a match: the recording packed
//                       as a replay file, its level and its timeline
//                       (client/demos/demo_timeline.hpp: the server's clock marks, printed lines
//                       and frags as events, every seen player's path)
//
// Each function of a format is asked of the same bytes in turn, so the last file's answer is
// kept and the work is done once.
//
// ge:summary Shooter's Edge's demo writers and view readers for replay export and merge
// ge:keywords demo-format view-reader se_demo_formats se_view_readers replay-export replay-merge
// ge:keywords single-view export merge timeline every-player level
// ge:skill agent-interface replay
// ge:test tests/shooters_edge_demo_formats_test.cpp
#pragma once

#include <vector>

#include "replay/export.hpp"
#include "replay/merge.hpp"

namespace shooters_edge::cli {

std::vector<ge::replay::DemoFormat> se_demo_formats();
std::vector<ge::replay::ViewReader> se_view_readers();

}  // namespace shooters_edge::cli
