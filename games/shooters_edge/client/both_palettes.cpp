// Quake's and Quake II's palettes read (client/both_palettes.hpp).
//
// ge:summary The palettes of both paletted games off a remix's files; none where only one is there
// ge:keywords both-palettes palette remix
// ge:skill render classic
// ge:test tests/shooters_edge_both_palettes_test.cpp
#include "shooters_edge/client/both_palettes.hpp"

#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::client {

BothPalettes read_both_palettes(const SearchPath& files) {
  namespace content = ge::classic::content;
  const auto palette = [&](std::string_view game) -> std::vector<uint8_t> {
    const content::Profile* row = content::find_profile(game);
    if (row == nullptr) return {};
    std::vector<uint8_t> store;
    const std::span<const uint8_t> found = content::game_palette(files, store, *row);
    return {found.begin(), found.end()};
  };
  BothPalettes both{palette("q1"), palette("q2")};
  if (both.first.empty() || both.second.empty()) return {};
  return both;
}

}  // namespace shooters_edge::client
