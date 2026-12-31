// THE PAGE A MULTIPLAYER MATCH IS STARTED FROM: the map, the kind of match and its settings, the
// bots and the server's name and password. START hands them all to the game's own server
// (`hostdedicated`), which plays the match and is joined at once.
//
// ge:summary Return to Castle Wolfenstein's page to start a multiplayer match: its rows, the line
// ge:keywords rtcw host-page start-server new-game hostdedicated bots reinforcements password
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kRtcwHostPage = "match";
// The same page in the modern menu (rtcw_modern.cpp): the same rows and values under its names.
inline constexpr std::string_view kRtcwModernHostPage = "hostmatch";
constexpr bool rtcw_host_page(std::string_view page) {
  return page == kRtcwHostPage || page == kRtcwModernHostPage;
}

std::span<const Entry> rtcw_host_rows();
// The page's maps: the multiplayer packs' own.
void rtcw_fill_host_page(const Host& host, ge::ui::Page& page);
// The console line that starts the match as the page stands; "" where no map can be played.
std::string rtcw_host_line(const ge::ui::Page& page);

}  // namespace shooters_edge::menu
