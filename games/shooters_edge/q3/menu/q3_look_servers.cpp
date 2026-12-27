// Quake III Arena's menu look, the server browser (q3_look.hpp): the servers in the game's
// columns (name, map, players, game, ping), the questions asked, the state and the keys, and the
// fixture of sheets the look's tests draw with.
//
// ge:summary Quake III Arena's menu look: the server browser's columns and the look's test fixture
// ge:keywords q3-menu server-browser arena-servers columns ping look-fixture
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include "shooters_edge/q3/menu/q3_look.hpp"

#include "shooters_edge/q3/menu/q3_look_internal.hpp"

namespace shooters_edge::menu {

using namespace detail::q3_look;

namespace detail::q3_look {

// The server browser's places on the screen.
constexpr float kAskTop = 80, kAskLabelEnd = 312, kAskValue = 328;  // what is asked, a row each
constexpr float kPingLabelEnd = 512, kPingValue = 528;              // the ping's bound, beside
constexpr float kServersTop = kAskTop + 7 * kSmallH, kServersLeft = 40;  // under the map picture
constexpr int kServersFit = 10;
constexpr size_t kNameFit = 28, kMapFit = 12, kPlayersFit = 5, kModeFit = 10, kPingFit = 4;
constexpr size_t kServerFit = kNameFit + kMapFit + kPlayersFit + kModeFit + kPingFit + 4;
constexpr ui::Rect kArrows{551, 191, 64, 128};
constexpr float kStateTop = 352, kFactsTop = 368, kKeysTop = 392;
constexpr ui::Rect kSpecifyButton{128, 416, 128, 64}, kRefresh{256, 416, 128, 64},
    kCreate{384, 416, 128, 64}, kFight{512, 416, 128, 64};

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

// `text` in a column `n` letters wide: cut to it, padded on the right, or on the left to end it.
std::string column(std::string text, size_t n, bool ends) {
  if (text.size() > n) text.resize(n);
  const std::string pad(n - text.size(), ' ');
  return ends ? pad + text : text + pad;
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

void draw_q3_servers(ui::DrawList& list, ServersPage& page, const Q3MenuArt& art,
                     const OwnLookFrame& frame) {
  namespace gn = ge::net;
  namespace br = ge::browser;
  const Q3Layout l = screen_of(frame);
  const Q3Pen pen{list, l};
  std::vector<ui::Rect> rows;
  std::vector<br::LookButton> buttons;
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            frame.in_level ? shade(kBlack, 1, 0.6f) : kBlack);
  constexpr std::string_view kTitle = "ARENA SERVERS";
  const bool plate = art.banner.ready() && art.banner.spells(kTitle);
  const Q3Letters& head = plate ? art.banner : art.words;
  pen.words(head, kTitle, kMiddle - head.width(kTitle) / 2, kBannerTop, 1, plate ? kWhite : kRed);

  // What is asked and shown: a row each, pressed to change it.
  struct Ask {
    std::string_view label;
    std::string value;
    int lamp;  // 1 lit, 0 dark, -1 none
    br::Press press;
  };
  const std::string source = !page.asks_masters() ? "Local"
                             : page.asks_lan()    ? "Local and Internet"
                                                  : "Internet";
  const Ask asks[] = {
      {"Servers:", source, -1, br::Press::refresh},
      {"Game Type:", page.mode_shown().empty() ? "All" : plain(page.mode_shown()), -1,
       br::Press::mode},
      {"Sort By:", page.sort_words(), -1, br::Press::sort},
      {"Show Full:", page.hide_full() ? "off" : "on", page.hide_full() ? 0 : 1, br::Press::full},
      {"Show Empty:", page.hide_empty() ? "off" : "on", page.hide_empty() ? 0 : 1,
       br::Press::empty},
  };
  float y = kAskTop;
  for (const Ask& a : asks) {
    pen.small(art.small, a.label, kAskLabelEnd - small_width(a.label), y, kOrange);
    float x = kAskValue;
    if (a.lamp >= 0)
      if (const ui::Image* lamp = art.find(a.lamp != 0 ? "switch_on" : "switch_off")) {
        pen.picture(lamp, {x, y + 2, kLamp, kLamp});
        x += kLamp;
      }
    pen.small(art.small, a.value, x, y, kOrange);
    buttons.push_back({a.press, pen.at(kAskLabelEnd - 12 * kSmallW, y, 30 * kSmallW, kSmallH), {}});
    y += kSmallH;
  }
  constexpr std::string_view kPing = "Max Ping:";
  const std::string bound = page.ping_bound() > 0 ? std::to_string(page.ping_bound()) : "Any";
  const float ping_y = kAskTop + 4 * kSmallH;
  pen.small(art.small, kPing, kPingLabelEnd - small_width(kPing), ping_y, kOrange);
  pen.small(art.small, bound, kPingValue, ping_y, kOrange);
  buttons.push_back({br::Press::ping,
                     pen.at(kPingLabelEnd - small_width(kPing), ping_y, 20 * kSmallW, kSmallH),
                     {}});

  // The servers: name, map, players over places, the game and the ping.
  const gn::ServerList& found = page.list();
  const std::vector<int>& shown = page.rows();
  const int n = static_cast<int>(shown.size());
  const int first = page.first_row(kServersFit);
  const bool blink = static_cast<int>(frame.t * 1000.0 / 200.0) % 2 == 0;
  const float bar = small_width("x") * static_cast<float>(kServerFit + 2);
  for (int r = first; r < n && r < first + kServersFit; ++r) {
    const gn::ServerEntry& e = found.entries[static_cast<size_t>(shown[static_cast<size_t>(r)])];
    const float row_y = kServersTop + kSmallH * static_cast<float>(r - first);
    const ui::Rect box = pen.at(kServersLeft - kSmallW, row_y, bar, kSmallH);
    rows.push_back(box);
    const bool selected = r == page.selected();
    if (selected) {
      list.rect(box, shade(kOrange, 1, 0.3f));
      if (blink) pen.sign(art.small, 13, kServersLeft - 2 * kSmallW, row_y, kYellow);
    }
    const std::string line =
        column(plain(e.info.name), kNameFit) + ' ' + column(plain(e.info.map), kMapFit) + ' ' +
        column(std::to_string(e.info.players) + "/" + std::to_string(e.info.max_players),
               kPlayersFit, true) +
        ' ' + column(plain(q3_server_game(e.info)), kModeFit) + ' ' +
        column(page.latency_text(shown[static_cast<size_t>(r)]), kPingFit, true);
    pen.small(art.small, line, kServersLeft, row_y,
              selected     ? kYellow
              : e.answered ? kOrange
                           : kGrey);
  }
  // The selected server's map, in the corner left of what is asked.
  if (page.selected() < n) {
    const gn::ServerEntry& e =
        found.entries[static_cast<size_t>(shown[static_cast<size_t>(page.selected())])];
    const ui::Image* shot = art.shot(ascii_lower(plain(e.info.map)));
    pen.picture(shot != nullptr ? shot : art.find("unknownmap"),
                {kServersLeft + 32, kAskTop, kMapW, kMapH});
  }
  if (const ui::Image* arrows = art.find("arrows_vert_0")) {
    pen.picture(arrows, kArrows);
    buttons.push_back({br::Press::up, pen.at(kArrows.x, kArrows.y, kArrows.w, kArrows.h / 2), {}});
    buttons.push_back({br::Press::down,
                       pen.at(kArrows.x, kArrows.y + kArrows.h / 2, kArrows.w, kArrows.h / 2),
                       {}});
  }

  // How the refresh stands, then what went wrong or the selected server's address and players.
  const bool going = page.refreshing();
  const int answered = gn::server_list_answered(found);
  std::string state = n > 0 || answered > 0
                          ? std::to_string(answered) + (answered == 1 ? " server" : " servers")
                      : going ? "Looking for servers..."
                              : "No servers found";
  if (page.hidden() > 0) state += ", " + std::to_string(page.hidden()) + " hidden";
  if (going && answered > 0) state += ", refreshing";
  const auto centred = [&](std::string text, float at, ui::Color ink) {
    if (text.size() > 76) text.resize(76);
    pen.small(art.small, text, kMiddle - small_width(text) / 2, at, ink);
  };
  centred(state, kStateTop, kWhite);
  if (!page.note().empty()) {
    centred(plain(page.note()), kFactsTop, kOrange);
  } else if (page.selected() < n) {
    const gn::ServerEntry& e =
        found.entries[static_cast<size_t>(shown[static_cast<size_t>(page.selected())])];
    std::string facts = gn::to_string(e.address);
    for (const gn::ServerPlayer& p : e.info.roster)
      if (!p.spectator) facts += "  " + plain(p.name) + " " + std::to_string(p.frags);
    centred(facts, kFactsTop, kOrange);
  }
  centred("ENTER joins  R refreshes  F E M P filter  LEFT RIGHT sort", kKeysTop, kGrey);

  // The round buttons: the way back, an address typed, the list asked again, a server hosted,
  // the selected server joined.
  const struct {
    std::string_view picture, words;
    ui::Rect at;
    br::Press press;
    std::string_view door = {};
  } round[] = {{"back_0", "BACK", kBack, br::Press::leave},
               {"specify_0", "SPECIFY", kSpecifyButton, br::Press::door, kSpecifyDoor},
               {"refresh_0", "REFRESH", kRefresh, br::Press::refresh},
               {"create_0", "CREATE", kCreate, br::Press::door, kCreateDoor},
               {"fight_0", "FIGHT", kFight, br::Press::join}};
  for (const auto& b : round) {
    if (const ui::Image* img = art.find(b.picture)) {
      pen.picture(img, b.at);
    } else {
      constexpr float kSize = 0.6f;
      pen.words(art.words, b.words, b.at.x + (b.at.w - art.words.width(b.words) * kSize) / 2,
                b.at.y + (b.at.h - art.words.height * kSize) / 2, kSize, kRed);
    }
    buttons.push_back({b.press, pen.at(b.at.x, b.at.y, b.at.w, b.at.h), std::string(b.door)});
  }
  page.take_layout(std::move(rows), std::move(buttons));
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
