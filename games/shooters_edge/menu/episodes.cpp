// The host page's episode and level lists (episodes.hpp).
//
// ge:summary An episode list's lookup: where a map stands, by episode and level
// ge:keywords episode level level_of
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/episodes.hpp"

namespace shooters_edge::menu {

bool level_of(std::span<const Episode> episodes, std::string_view map, int* episode, int* level) {
  for (size_t e = 0; e < episodes.size(); e++)
    for (size_t l = 0; l < episodes[e].levels.size(); l++)
      if (episodes[e].levels[l].map == map) {
        *episode = static_cast<int>(e);
        *level = static_cast<int>(l);
        return true;
      }
  return false;
}

}  // namespace shooters_edge::menu
