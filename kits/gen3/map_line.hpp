// THE LINE THAT NAMES A MAP, read: `map <name>` and `devmap <name>` (the cheats on), the single
// player's words `spmap` and `spdevmap`, and the settings with their values that may follow the
// name (`map q3dm17 fraglimit 20 cheats 1`), which are the match's from its start. The game does
// what the line asks: it may refuse it or change it first (a kind of match the map is not laid
// out for), then sets the settings and serves the map.
//
// THE ROTATION (`sv_maprotation`): names between spaces, asked for the next one when the game
// says a match is over for good; it never moves by itself.
//
// ge:summary The console line that names a map, read: its word, name and settings; the rotation
// ge:keywords map-line devmap spmap spdevmap map-change cheats settings-after-map
// ge:keywords sv_maprotation maprotation read_map_line map-rotation
// ge:skill gen3 console
// ge:test tests/gen3_server_desk_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"

namespace ge::gen3 {

struct MapLine {
  std::string name;     // empty: the word alone was typed
  bool dev = false;     // the cheats on: a `dev` word, or `cheats 1` after the name
  bool single = false;  // the single player's words
  std::vector<std::pair<std::string, std::string>> settings;  // in order, `cheats` left out
};

// `words` (a command already cut) read into `line`; false when its word names no map.
inline bool read_map_line(const std::vector<std::string>& words, MapLine& line) {
  line = {};
  if (words.empty()) return false;
  const std::string& word = words[0];
  line.single = same_word(word, "spmap") || same_word(word, "spdevmap");
  line.dev = same_word(word, "devmap") || same_word(word, "spdevmap");
  if (!line.single && !line.dev && !same_word(word, "map")) return false;
  if (words.size() < 2) return true;
  line.name = words[1];
  for (size_t i = 2; i + 1 < words.size(); i += 2) {
    if (same_word(words[i], "cheats"))
      line.dev = line.dev || words[i + 1] == "1";
    else
      line.settings.emplace_back(words[i], words[i + 1]);
  }
  return true;
}

struct MapRotation {
  std::vector<std::string> maps;
  size_t at = 0;
};

inline MapRotation read_rotation(std::string_view text) {
  MapRotation out;
  for (size_t at = 0; at < text.size();) {
    const size_t stop = std::min(text.find(' ', at), text.size());
    if (stop > at) out.maps.emplace_back(text.substr(at, stop - at));
    at = stop + 1;
  }
  return out;
}

// The next map, the first again after the last; "" with no rotation.
inline std::string rotation_next(MapRotation& rotation) {
  if (rotation.maps.empty()) return {};
  return rotation.maps[rotation.at++ % rotation.maps.size()];
}

}  // namespace ge::gen3
