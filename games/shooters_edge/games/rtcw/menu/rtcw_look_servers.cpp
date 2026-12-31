// Return to Castle Wolfenstein's menu look, the server list (rtcw_look.hpp): the shared page over
// the whole window (menu/servers_letters.hpp) in the game's menu letters before its wall, with the
// picture of the chosen server's map, and the original's words along the foot: BACK, an
// address typed, a server of one's own, ACCEPT.
//
// ge:summary Return to Castle Wolfenstein's menu look: the server list over the whole window
// ge:keywords rtcw menu server-browser join-a-game servers full-screen map-picture letters
// ge:keywords rtcw_look_servers friendly-fire maxlives tourney antilag
// ge:keywords rtcw_look_server server-preview board space
// ge:skill ui gen3
// ge:test tests/rtcw_look_servers_test.cpp
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_sheet.hpp"
#include "shooters_edge/menu/server_preview.hpp"
#include "shooters_edge/menu/servers_letters.hpp"

namespace shooters_edge::menu {

void rtcw_look_servers(ge::ui::DrawList& list, ServersPage& page, const ge::gen3::MenuFonts& fonts,
                       const OwnLookFrame& frame, const RtcwPut& put,
                       const RtcwMapPicture& picture) {
  using ge::serverlist::Press;
  rtcw_backdrop(put, frame);
  ServersSheet sheet;
  sheet.letters = rtcw_letters(fonts, frame, put);
  sheet.title = "JOIN SERVER";
  sheet.picture = [&picture, plain = sheet.letters.plain](const ge::net::ServerInfo& info,
                                                          const ge::ui::Rect& box) {
    return picture && picture(plain(info.map), box);
  };
  const bool picked = page.selected() < static_cast<int>(page.rows().size());
  const struct {
    std::string_view word, door;
    RtcwFoot place{};
    Press press{};
    bool lit = true;
  } words[] = {{"BACK", {}, RtcwFoot::left, Press::leave},
               {"SPECIFY", kSpecifyDoor, RtcwFoot::left_inner, Press::door},
               {"CREATE SERVER", kCreateDoor, RtcwFoot::right_inner, Press::door},
               {"ACCEPT", {}, RtcwFoot::right, Press::join, picked}};
  for (const auto& w : words)
    sheet.more.push_back({.press = w.press,
                          .box = rtcw_foot_word(fonts, frame, put, w.word, w.place, w.lit),
                          .door = std::string(w.door),
                          .filter = -1});
  draw_servers_letters(list, page, std::move(sheet), frame.width, frame.height);
}

void rtcw_look_server(ge::ui::DrawList& list, ServersPage& page, const ge::gen3::MenuFonts& fonts,
                      const OwnLookFrame& frame, const RtcwPut& put) {
  LetterKit letters = rtcw_letters(fonts, frame, put);
  letters.foot_side = letters.foot_h = 0;  // none of the list's buttons stand at its foot
  draw_server_preview(list, page, letters, frame.width, frame.height);
}

}  // namespace shooters_edge::menu
