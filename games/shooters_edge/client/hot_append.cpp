// ge:summary sv_hotspots: reads a finished recording into the hot spot files of a folder
// ge:keywords hotspots sv_hotspots append_hotspots hot_recorded
// ge:skill shooterbots
// ge:test tests/shooters_edge_hot_append_test.cpp
#include "shooters_edge/client/hot_append.hpp"

#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>

#include "shooterbots/hotspots.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_hotspots.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace sb = ge::shooterbots;

namespace {

bool read_bytes(const fs::path& p, std::vector<uint8_t>& out) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

// Written beside the file and moved over it, so a reader never meets half a file.
bool write_text(const fs::path& p, const std::string& text) {
  fs::path part = p;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) return false;
  }
  std::error_code ec;
  fs::rename(part, p, ec);
  return !ec;
}

}  // namespace

bool is_hot_rule(std::string_view rule) {
  for (const ge::server::GameRule& r : kHotRules)
    if (rule == r.name) return true;
  return false;
}

bool append_hotspots(const fs::path& recording, const fs::path& dir, HotAppend& out,
                     std::string& error) {
  out = {};
  std::vector<uint8_t> bytes;
  Demo demo;
  if (!read_bytes(recording, bytes)) {
    error = "cannot read " + recording.string() + ": check that the recording is there";
    return false;
  }
  if (!open_demo(std::move(bytes), demo, error)) {
    error = recording.string() + " is not a recording: " + error;
    return false;
  }
  HotRead got;
  if (!demo_hotspots(demo, recording.filename().string(), got, error)) return false;
  std::error_code ec;
  fs::create_directories(dir, ec);
  for (sb::HotSpots& h : got.maps) {
    for (char& ch : h.map) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (h.map.empty() || h.map.find_first_of("/\\.") != std::string::npos) continue;
    out.maps++;
    const fs::path file = dir / (h.map + ".hot");
    sb::HotSpots into;
    std::vector<uint8_t> old;
    if (read_bytes(file, old) &&
        !sb::read_hotspots({reinterpret_cast<const char*>(old.data()), old.size()}, into, error)) {
      error.insert(0, file.string() + " does not read: ");
      error += " (delete it to start it again)";
      return false;
    }
    if (!into.game.empty() && into.game != h.game) {
      error = file.string() + " is " + into.game + "'s and the recording is " + h.game +
              "'s: keep each game's hot spots in its own folder";
      return false;
    }
    into.map = h.map;
    if (!sb::merge_hotspots(into, h)) continue;  // read before
    if (!write_text(file, sb::write_hotspots(into))) {
      error = "cannot write " + file.string() + ": check the folder and the disk";
      return false;
    }
    out.added++;
    out.events += static_cast<int>(h.events.size());
    if (!out.files.empty()) out.files += ", ";
    out.files += file.string();
  }
  return true;
}

std::string hot_recorded(const ge::server::ServerConfig& config, std::string_view folder,
                         const std::string& path) {
  const auto rule = config.rules.find(kHotRules[0].name);
  if (rule == config.rules.end() || rule->second.empty() || rule->second == "0") return {};
  HotAppend got;
  std::string error;
  const fs::path dir = fs::path(config.root) / folder / kHotFolder;
  if (!append_hotspots(path, dir, got, error)) return "sv_hotspots: " + error;
  if (got.added == 0)
    return "sv_hotspots: " + path + " added nothing (" +
           (got.maps == 0 ? "no map was played in it" : "it was read before") + ")";
  return "sv_hotspots: " + std::to_string(got.events) + " events of " + path + " added to " +
         got.files;
}

}  // namespace shooters_edge::client
