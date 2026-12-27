// A recording copied to be shared (demo_share.hpp).
//
// ge:summary A recording copied under a proper name for sharing, from a folder or the packs
// ge:keywords demo-share share export copy recording share_demo
// ge:skill replay
// ge:test tests/shooters_edge_demo_net_test.cpp
#include "shooters_edge/client/demo_share.hpp"

#include <cstdint>
#include <fstream>
#include <system_error>
#include <vector>

#include "replay/demo_name.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "vfs/browse.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;

std::string recording_ending(std::string_view name) {
  name = name.substr(name.find_last_of("/\\") + 1);
  size_t dot = name.rfind('.');
  if (dot == std::string_view::npos) return {};
  if (dot > 0 && ge::vfs::wrapper_extension(name.substr(dot)))
    if (const size_t inner = name.rfind('.', dot - 1); inner != std::string_view::npos) dot = inner;
  return std::string(name.substr(dot));
}

std::string share_demo(const menu::DemosShare& share, const ge::vfs::SearchPath& files,
                       const fs::path& folder, std::string& why) {
  std::error_code ec;
  fs::create_directories(folder, ec);
  const std::string ending = recording_ending(share.path);
  const fs::path to = folder / (ge::replay::free_demo_name(folder, share.name, {ending}) + ending);
  if (!share.packed) {
    fs::copy_file(share.path, to, ec);
    if (!ec) return to.string();
    why = "The copy could not be made: " + ec.message() + ".";
    return {};
  }
  std::vector<uint8_t> bytes;
  const ge::vfs::FileRef* f = ge::vfs::find(files, share.path);
  if (f == nullptr || !ge::vfs::read(files, *f, &bytes, &why)) {
    why = "The copy could not be made: the demo is no longer in the game's files.";
    return {};
  }
  std::ofstream out(to, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  out.close();
  if (out) return to.string();
  fs::remove(to, ec);
  why = "The copy could not be made: there is no room for it on this disk.";
  return {};
}

}  // namespace shooters_edge::client
