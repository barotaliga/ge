// A RECORDING COPIED TO BE SHARED (X on DEMOS, menu/demos_share.cpp): its bytes as they are, from
// its folder or the game's packs, into `folder` under the name that says who played, where and
// when; the ending it had is kept (`.mvd.gz` whole). A name taken already gets `_2`.
//
// ge:summary A recording copied under a proper name for sharing, from a folder or the packs
// ge:keywords demo-share share export copy recording proper-name share_demo shared-folder
// ge:skill replay
// ge:test tests/shooters_edge_demo_net_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace ge::vfs {
struct SearchPath;
}
namespace shooters_edge::menu {
struct DemosShare;
}

namespace shooters_edge::client {

// The ending of a recording's name, a packing's before it kept: ".mvd", ".mvd.gz".
std::string recording_ending(std::string_view name);
// The copy's file; "" with why.
std::string share_demo(const menu::DemosShare& share, const ge::vfs::SearchPath& files,
                       const std::filesystem::path& folder, std::string& why);

}  // namespace shooters_edge::client
