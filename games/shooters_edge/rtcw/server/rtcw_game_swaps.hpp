// THE MAP'S SURFACES THAT CHANGE in Return to Castle Wolfenstein: whatever a map gives the keys
// `targetshadername` and `targetshadernewname` shows the second material everywhere in place of
// the first from the moment it uses its targets, whether or not it has any.
//
//   rtcw_swap_surfaces(rules, entity);  // as the entity uses its targets
//
// The swaps stand in one of the server's texts, "from=to:seconds@" each, the seconds those of the
// level's clock the new material counts from; a surface swapped again keeps its place in the text.
// No map of either release has the keys: they are for maps made since.
//
// ge:summary A Wolfenstein map's material swaps as the text every client draws them from
// ge:keywords rtcw rtcw_swap_surfaces targetshadername targetshadernewname remap material-swap
// ge:skill shooter
// ge:test tests/rtcw_game_swaps_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace shooters_edge::server {

struct RtcwGameRules;

void rtcw_swap_surfaces(RtcwGameRules& r, int32_t entity);

// `text` with `from` shown as `to` from `ms` on.
std::string rtcw_swapped(std::string_view text, std::string_view from, std::string_view to,
                         int32_t ms);

}  // namespace shooters_edge::server
