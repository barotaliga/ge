// The classic games' own closed recordings packed for the demo master (demo_done.hpp).
//
// ge:summary The classic games' own closed recordings packed as .ged and queued for the demo master
// ge:keywords demo-master recording_done pack ged queue
// ge:skill replay shooter
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#include "shooters_edge/client/demos/demo_done.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "core/file_time.hpp"
#include "core/inflate.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"

namespace shooters_edge::client {

bool demo_done_close(DemoDone& d, const std::string& path, std::string& line) {
  namespace fs = std::filesystem;
  const auto refuse = [&](const std::string& why) {
    d.refused++;
    line = "Demo master: skipped " + path + ": " + why;
    return false;
  };
  std::ifstream in(path, std::ios::binary);
  if (!in) return refuse("it could not be read");
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                             std::istreambuf_iterator<char>());
  fs::path ged = path;
  if (ged.extension() == ".gz") {
    const auto plain = ge::core::inflate_gzip(bytes);
    if (!plain) return refuse("its gzip does not unpack");
    bytes = *plain;
    ged.replace_extension();
  }
  std::vector<uint8_t> packed;
  std::string error;
  DemoPackOptions options;
  options.name = fs::path(path).filename().generic_string();
  std::error_code no_time;
  const fs::file_time_type closed = fs::last_write_time(path, no_time);
  if (!no_time) options.ended_s = ge::core::unix_seconds(closed);
  if (!pack_demo(bytes, packed, error, options)) return refuse(error);
  ged.replace_extension(".ged");
  std::ofstream out(ged, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(packed.data()),
            static_cast<std::streamsize>(packed.size()));
  if (!out) return refuse("its .ged could not be written beside it (the folder's space or rights)");
  d.ready.push_back(ged.string());
  d.packed++;
  return true;
}

bool demo_done_take(DemoDone& d, std::string& path) {
  if (d.ready.empty()) return false;
  path = std::move(d.ready.front());
  d.ready.pop_front();
  return true;
}

}  // namespace shooters_edge::client
