// Quake III Arena's menu look, the server browser (q3_look.hpp): the page over the whole
// window (menu/servers_letters.hpp) in the game's letters, with its round buttons, and the fixture
// of sheets the look's tests draw with.
//
// ge:summary Quake III Arena's menu look: the server browser and the look's test fixture
// ge:keywords q3-menu server-browser arena-servers columns ping look-fixture
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_look_internal.hpp"
#include "shooters_edge/games/q3/menu/q3_sheet.hpp"
#include "shooters_edge/menu/servers_letters.hpp"

namespace shooters_edge::menu {

using namespace detail::q3_look;

namespace detail::q3_look {

// A server's words as the small letters write them: colour marks and control bytes dropped.
std::string plain(std::string_view said) {
  std::string out;
  for (size_t i = 0; i < said.size(); ++i) {
    const auto c = static_cast<unsigned char>(said[i] & 0x7f);
    if (c == '^' && i + 1 < said.size() && said[i + 1] != '^') {
      ++i;
      continue;
    }
    if (c >= 0x20 && c != 0x7f) out += static_cast<char>(c);
  }
  return out;
}

}  // namespace detail::q3_look

// The game column's words: the mod a server names, else its game type's short name; mods
// that once ran as their own game type numbers are told apart by number.
std::string q3_server_game(const ge::net::ServerInfo& info) {
  if (!info.game.empty()) return info.game;
  static constexpr std::string_view kShort[] = {"DM",       "1v1",          "SP",
                                                "Team DM",  "CTF",          "One Flag CTF",
                                                "OverLoad", "Harvester",    "Rocket Arena 3",
                                                "Q3F",      "Urban Terror", "OSP"};
  for (const auto& [key, value] : info.keys) {
    if (key != "g_gametype") continue;
    int type = 0;
    for (const char c : value) {
      if (c < '0' || c > '9') break;
      type = std::min(type * 10 + (c - '0'), 100);
    }
    return type < static_cast<int>(std::size(kShort)) ? std::string(kShort[type]) : "???";
  }
  return std::string(info.mode);
}

void draw_q3_server_preview(ui::DrawList& list, ServersPage& page, const Q3MenuArt& art,
                            const OwnLookFrame& frame) {
  const Q3Sheet sheet(list, art, frame);
  LetterKit letters = sheet.letters();
  letters.foot_h = 0;  // no round buttons under it
  draw_server_preview(list, page, letters, frame.width, frame.height);
}

void draw_q3_servers(ui::DrawList& list, ServersPage& page, const Q3MenuArt& art,
                     const OwnLookFrame& frame) {
  namespace br = ge::serverlist;
  const Q3Sheet sheet(list, art, frame);
  ServersSheet out;
  out.letters = sheet.letters();
  out.title = "ARENA SERVERS";
  out.mode = q3_server_game;
  out.picture = [&](const ge::net::ServerInfo& info, const ui::Rect& box) {
    const ui::Image* shot = art.shot(ascii_lower(plain(info.map)));
    if (shot == nullptr) shot = art.find("unknownmap");
    if (shot != nullptr) sheet.picture(*shot, box);
    return shot != nullptr;
  };
  // The round buttons: the way back, an address typed, the list asked again, a server hosted, the
  // selected server joined.
  const struct {
    std::string_view picture, words;
    br::Press press;
    std::string_view door = {};
  } round[] = {{"back", "BACK", br::Press::leave},
               {"specify", "SPECIFY", br::Press::door, kSpecifyDoor},
               {"refresh", "REFRESH", br::Press::refresh},
               {"create", "CREATE", br::Press::door, kCreateDoor},
               {"fight", "FIGHT", br::Press::join}};
  float along = 0;
  for (const auto& b : round) {
    out.more.push_back({b.press,
                        sheet.round_button(b.picture, b.words, along, b.press == br::Press::join),
                        std::string(b.door)});
    along += 0.25f;
  }
  draw_servers_letters(list, page, std::move(out), frame.width, frame.height);
}

std::map<std::string, std::vector<uint8_t>, std::less<>> q3_look_fixture() {
  const auto sheet = [](std::span<const Q3SheetRow> rows, int height, int least) {
    ge::assets::Image img;
    img.width = img.height = 256;
    img.rgba.assign(size_t{256} * 256 * 4, 0);
    for (const Q3SheetRow& row : rows) {
      int x = 2;
      for (size_t i = 0; i < row.letters.size(); ++i) {
        const int w = least + static_cast<int>(i % 4) * 2;
        for (int y = row.top + 1; y < row.top + height - 1; ++y)
          for (int k = x; k < x + w; ++k)
            for (int c = 0; c < 4; ++c)
              img.rgba[(static_cast<size_t>(y) * 256 + static_cast<size_t>(k)) * 4 +
                       static_cast<size_t>(c)] = 255;
        x += w + 4;
      }
    }
    return ge::assets::encode_tga(img);
  };
  std::map<std::string, std::vector<uint8_t>, std::less<>> out;
  out["menu/art/font1_prop.tga"] = sheet(kWordRows, kQ3WordHeight, 10);
  out["menu/art/font1_prop_glo.tga"] = out["menu/art/font1_prop.tga"];
  out["menu/art/font2_prop.tga"] = sheet(kBannerRows, kQ3BannerHeight, 22);
  ge::assets::Image small;
  small.width = small.height = 256;
  small.rgba.assign(size_t{256} * 256 * 4, 0);
  for (int code = 33; code < 128; ++code)
    for (int y = 3; y < 13; ++y)
      for (int x = 4; x < 12; ++x)
        for (int c = 0; c < 4; ++c)
          small.rgba[(static_cast<size_t>(code / 16 * 16 + y) * 256 +
                      static_cast<size_t>(code % 16 * 16 + x)) *
                         4 +
                     static_cast<size_t>(c)] = 255;
  out["gfx/2d/bigchars.tga"] = ge::assets::encode_tga(small);
  return out;
}

}  // namespace shooters_edge::menu
