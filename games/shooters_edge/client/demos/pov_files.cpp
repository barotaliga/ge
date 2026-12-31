// Every player's own recording as files (pov_files.hpp).
//
// ge:summary Every player's own recording as files: names, the pov folder, the demo master's queue
// ge:keywords sv_demo_pov pov per-player file-name demo-master demo_name_pov
// ge:skill replay shooter
// ge:test tests/shooters_edge_q2_pov_record_test.cpp
#include "shooters_edge/client/demos/pov_files.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <utility>

namespace shooters_edge::client {

std::string pov_plain(const std::string& name) {
  std::string out;
  for (const char ch : name) {
    const auto u = static_cast<unsigned char>(ch & 0x7f);
    if (u >= ' ' && u < 0x7f) out += static_cast<char>(u);
  }
  return out;
}

void pov_add_side(ge::replay::DemoNameFacts& facts, const std::string& player,
                  const std::string& team) {
  const std::string side = facts.teams && !team.empty() ? team : player;
  for (ge::replay::DemoSide& d : facts.sides)
    if (d.name == side) {
      d.players.push_back(player);
      return;
    }
  facts.sides.push_back({side, {player}});
}

void pov_left(std::vector<PovLeft>& left, const std::string& player, const std::string& team,
              int64_t now_s) {
  std::erase_if(left, [now_s](const PovLeft& l) { return now_s - l.unix_s > kPovTogetherS; });
  left.push_back({player, team, now_s});
}

void pov_add_left(ge::replay::DemoNameFacts& facts, const std::vector<PovLeft>& left,
                  int64_t since_s, int64_t now_s) {
  for (const PovLeft& l : left) {
    if (l.unix_s < since_s || now_s - l.unix_s > kPovTogetherS) continue;
    bool named = false;
    for (const ge::replay::DemoSide& d : facts.sides)
      named = named || std::find(d.players.begin(), d.players.end(), l.player) != d.players.end();
    if (!named) pov_add_side(facts, l.player, l.team);
  }
}

std::string pov_stem(const PovFiles& f, const ge::replay::DemoNameFacts& facts) {
  const std::string tmpl =
      f.name_template.empty() ? std::string(ge::replay::kDemoNamePov) : f.name_template;
  return ge::replay::fill_demo_name(tmpl, facts);
}

void pov_files_write(PovFiles& f, int slot, const std::string& stem, const std::string& ext,
                     std::vector<uint8_t> bytes) {
  namespace fs = std::filesystem;
  f.files++;
  f.bytes += static_cast<int64_t>(bytes.size());
  if (f.dir.empty()) {
    f.finished.push_back({stem + ext, slot, std::move(bytes)});
    return;
  }
  std::error_code ec;
  fs::create_directories(f.dir, ec);
  fs::path path = fs::path(f.dir) / (stem + ext);
  for (int k = 2; fs::exists(path, ec); k++) {  // a name taken: _2, _3, ...
    std::string name = stem;
    name += '_';
    name += std::to_string(k);
    name += ext;
    path = fs::path(f.dir) / name;
  }
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  out.close();
  if (!out) {
    f.errors.push_back(path.string() +
                       ": could not be written; check the folder's space and rights");
    return;
  }
  if (std::string line; !demo_done_close(f.done, path.string(), line)) f.errors.push_back(line);
}

bool pov_files_take(PovFiles& f, std::string& path) { return demo_done_take(f.done, path); }

}  // namespace shooters_edge::client
