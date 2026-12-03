// A classic level string read (level_string.hpp).
//
// ge:summary A classic level string read into its shows, map, spawn spot and unit
// ge:keywords level-string level_string
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_campaign_test.cpp
#include "shooters_edge/classic/level_string.hpp"

namespace ge::classic {

LevelString level_string(const std::string& text) {
  LevelString out;
  size_t from = 0;
  while (from <= text.size()) {
    const size_t plus = std::min(text.find('+', from), text.size());
    std::string part = text.substr(from, plus - from);
    from = plus + 1;
    if (part.empty()) continue;
    // A `*` starts a new unit, on the map or on a show before it (`*ntro.cin+base1`).
    if (part.front() == '*') {
      out.unit = true;
      part.erase(0, 1);
    }
    if (part.ends_with(".cin") || part.ends_with(".pcx")) {
      out.shows += (out.shows.empty() ? "" : "+") + part;
      continue;
    }
    const size_t spot = part.find('$');
    out.spawn = spot == std::string::npos ? std::string() : part.substr(spot + 1);
    out.map = part.substr(0, spot);
  }
  return out;
}

}  // namespace ge::classic
