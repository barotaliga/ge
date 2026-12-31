// Surfaces that change (rtcw_game_swaps.hpp).
//
// ge:summary A material swap put in the server's text, or changed where it stands there
// ge:keywords rtcw rtcw_swap_surfaces material-swap config-text
// ge:skill shooter
// ge:test tests/rtcw_game_swaps_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_swaps.hpp"

#include <algorithm>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

std::string rtcw_swapped(std::string_view text, std::string_view from, std::string_view to,
                         int32_t ms) {
  constexpr std::ptrdiff_t kMost = 128;
  constexpr char kEnds = '@';
  std::string swap(from);
  swap.append("=").append(to).append(":");
  swap.append(g3::write_float(static_cast<float>(ms) * 0.001f, 2, 2)) += kEnds;
  std::string out;
  bool stood = false;
  for (std::string_view left = text; !left.empty();) {
    const std::string_view one = left.substr(0, std::min(left.find(kEnds), left.size() - 1) + 1);
    left.remove_prefix(one.size());
    const bool same = g3::same_text(one.substr(0, one.find('=')), from);
    out.append(same ? std::string_view(swap) : one);
    stood = stood || same;
  }
  if (!stood && std::ranges::count(text, kEnds) < kMost) out += swap;
  return out;
}

void rtcw_swap_surfaces(RtcwGameRules& r, int32_t entity) {
  constexpr int32_t kTextSwaps = 24;
  if (entity < 0 || static_cast<size_t>(entity) >= r.game.sp.size()) return;
  const RtcwSpawnPairs& keys = r.game.sp[static_cast<size_t>(entity)].pairs;
  const std::string_view from = rtcw_sp_spawn_value(keys, "targetshadername");
  const std::string_view to = rtcw_sp_spawn_value(keys, "targetshadernewname");
  if (from.empty() || to.empty()) return;
  const int32_t at = r.game.single() ? kTextSwaps : gc::rtcw_mp_text(kTextSwaps);
  rtcw_set_text(r, at, rtcw_swapped(r.texts[static_cast<size_t>(at)], from, to, r.game.level_time));
}

}  // namespace shooters_edge::server
