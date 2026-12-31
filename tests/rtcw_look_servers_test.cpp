// Return to Castle Wolfenstein's server list (games/rtcw/net/rtcw_list.hpp's filters and settings,
// games/rtcw/menu/rtcw_look.hpp's page): servers on a simulated network that say yes, no and
// nothing of each of the game's four words, every choice of every filter stepped, the choice kept
// in the config, and the page laid out in the game's look with what each box says and does.
//
// ge:summary Tests Return to Castle Wolfenstein's four server filters, their settings, the page
// ge:keywords test rtcw server-browser filters friendly-fire maxlives tourney antilag own-look
// ge:keywords rtcw_list_filters rtcw_look_servers
// ge:skill ui net testing
#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/menu/servers_page.hpp"

namespace {

namespace gn = ge::net;
namespace menu = shooters_edge::menu;
namespace sn = shooters_edge::net;
using Names = std::set<std::string>;

// A LAN of one server a port, each answering the game's own ask with its words.
struct Lan {
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport browser;
  std::vector<std::pair<std::unique_ptr<gn::Transport>, std::string>> servers;
  ge::console::Console con;
  menu::ServersPage page;

  Lan() {
    gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
    page.attach(con);
    sn::add_rtcw_list_cvars(con.cvars());
    page.game.query = sn::rtcw_query();
    page.game.filters = sn::rtcw_list_filters();
    page.game.list_net = &browser;
    page.game.lan_first = 27960;
    page.game.lan_last = 27960;
  }

  void add(const std::string& name, const std::string& words) {
    auto t = std::make_unique<gn::Transport>();
    gn::open_sim_transport(*t, net, gn::sim_address(uint32_t(5 + servers.size()), 27960));
    servers.emplace_back(
        std::move(t), std::string(4, '\xff') + "statusResponse\n\\sv_hostname\\" + name +
                          "\\mapname\\mp_beach\\g_gametype\\5\\sv_maxclients\\20" + words + "\n");
  }

  void look() {
    CHECK(page.open());
    int64_t now = page.clock_us();
    uint8_t in[256];
    gn::Address from;
    for (int i = 0; i < 60; ++i) {
      now += 16000;
      gn::sim_advance(net, now);
      for (auto& [port, answer] : servers)
        while (gn::transport_receive(*port, in, sizeof in, from, now) >= 0)
          gn::transport_send(*port, from, reinterpret_cast<const uint8_t*>(answer.data()),
                             answer.size(), now);
      page.frame(0.016);
    }
  }

  Names shown() {
    page.frame(0.016);
    Names out;
    for (const int i : page.rows()) out.insert(page.list().entries[size_t(i)].info.name);
    return out;
  }

  void set(const char* name, const char* value) {
    con.cvars().set(name, value, ge::console::Source::local);
  }
};

ge::gen3::MenuFonts letters() {
  ge::gen3::MenuFonts f;
  for (ge::gen3::MenuFontSheet* sheet : {&f.normal, &f.small, &f.big}) {
    sheet->scale = 1;
    for (ge::gen3::MenuGlyph& g : sheet->glyphs) g.height = g.top = g.advance = g.w = g.h = 20;
  }
  return f;
}

// The page as it is drawn at a window's size: every run of words, and the map asked a picture of.
struct Drawn {
  std::vector<ge::gen3::MenuTextRun> said;
  std::string map;

  const ge::gen3::MenuTextRun* saying(std::string_view text) const {
    const auto at = std::ranges::find(said, text, &ge::gen3::MenuTextRun::text);
    return at == said.end() ? nullptr : &*at;
  }
  // The same with `words` anywhere in it.
  const ge::gen3::MenuTextRun* holding(std::string_view words) const {
    const auto at = std::ranges::find_if(
        said, [&](const auto& t) { return t.text.find(words) != std::string::npos; });
    return at == said.end() ? nullptr : &*at;
  }
  int count(std::string_view text) const {
    return int(std::ranges::count(said, text, &ge::gen3::MenuTextRun::text));
  }
};

Drawn drawn(menu::ServersPage& page, const ge::gen3::MenuFonts& fonts, int width, int height) {
  Drawn out;
  menu::OwnLookFrame frame;
  frame.width = width, frame.height = height;
  ge::ui::DrawList list;
  list.begin(width, height);
  menu::rtcw_look_servers(
      list, page, fonts, frame,
      [&](const ge::gen3::MenuPiece& p) {
        if (p.kind == ge::gen3::MenuPieceKind::text) out.said.push_back(p.text);
      },
      [&](const std::string& map, const ge::ui::Rect&) {
        out.map = map;
        return true;
      });
  return out;
}

ge::serverlist::BrowserResult click(menu::ServersPage& page, float x, float y) {
  ge::ui::MenuInput in;
  in.pointer_x = x, in.pointer_y = y;
  in.pointer_moved = in.click = true;
  return page.input(in);
}

}  // namespace

TEST(each_filter_shows_or_hides_a_server_by_what_it_says) {
  constexpr struct {
    const char* setting;
    const char* word;
    const char* all;
    const char* only_on;  // null: no such choice
    const char* only_off;
  } kFilters[] = {{"ui_browserShowFriendlyFire", "g_friendlyFire", "0", "1", "2"},
                  {"ui_browserShowMaxlives", "g_maxlives", "1", nullptr, "0"},
                  {"ui_browserShowTourney", "tourney", "1", nullptr, "0"},
                  {"ui_browserShowAntilag", "g_antilag", "0", "1", "2"}};
  for (const auto& f : kFilters) {
    Lan lan;
    lan.add("on", std::string("\\") + f.word + "\\1");
    lan.add("many", std::string("\\") + f.word + "\\3");
    lan.add("off", std::string("\\") + f.word + "\\0");
    lan.add("silent", "");
    lan.look();
    const ge::console::Cvar* kept = lan.con.cvars().find(f.setting);
    CHECK(kept != nullptr && kept->value == f.all);
    CHECK_MSG((lan.shown() == Names{"on", "many", "off", "silent"}), f.setting);
    if (f.only_on != nullptr) {
      lan.set(f.setting, f.only_on);
      CHECK_MSG((lan.shown() == Names{"on", "many"}), f.setting);
    }
    lan.set(f.setting, f.only_off);
    CHECK_MSG((lan.shown() == Names{"off", "silent"}), f.setting);
    CHECK(lan.page.hidden() == 2);
  }
}

TEST(a_filter_picked_is_kept_with_the_players_settings) {
  Lan lan;
  lan.set("ui_browserShowAntilag", "2");
  const std::string saved = lan.con.save_text();
  Lan next;
  next.con.execute(saved);
  CHECK(next.con.cvars().find("ui_browserShowAntilag")->value == "2");
  CHECK(next.page.open());
  CHECK(next.page.filter_words(3) == "no lag compensation");
  CHECK(next.page.filter_words(0).empty());
}

TEST(the_page_fills_the_window_and_a_press_on_a_filter_steps_it) {
  Lan lan;
  lan.add("The Beach", "\\g_friendlyFire\\1\\g_antilag\\1");
  lan.look();
  const ge::gen3::MenuFonts fonts = letters();
  for (const auto& [w, h] : {std::pair{1280, 720}, {640, 480}, {480, 800}}) {
    const Drawn p = drawn(lan.page, fonts, w, h);
    CHECK(p.saying("JOIN SERVER") != nullptr && p.saying("The Beach") != nullptr);
    CHECK(p.saying("0/20") != nullptr);
    for (const char* words : {"friendly fire:", "limited lives:", "tournament:",
                              "lag compensation:", "BACK", "SPECIFY", "CREATE SERVER", "ACCEPT"})
      CHECK_MSG(p.holding(words) != nullptr, words);
    // Nothing is written off the window.
    const float scale = menu::rtcw_sheet_scale({.width = w, .height = h});
    for (const ge::gen3::MenuTextRun& t : p.said)
      CHECK_MSG(t.x >= 0 &&
                    (t.x + float(fonts.width(t.text, t.scale, t.font))) * scale <= float(w + 1) &&
                    t.y * scale <= float(h),
                t.text);
  }
  // Friendly fire's own words are its button: pressed, only the servers with it are listed.
  const Drawn before = drawn(lan.page, fonts, 1280, 720);
  CHECK(before.map == "mp_beach");
  const ge::gen3::MenuTextRun* at = before.holding("friendly fire:");
  if (at == nullptr) return;
  const float scale = menu::rtcw_sheet_scale({.width = 1280, .height = 720});
  CHECK(click(lan.page, (at->x + 4) * scale, (at->y - 4) * scale) ==
        ge::serverlist::BrowserResult::none);
  CHECK(lan.page.filter_words(0) == "friendly fire only");
  CHECK(drawn(lan.page, fonts, 1280, 720).saying("friendly fire only") != nullptr);
}

TEST(space_shows_the_server_alone_with_its_keys_and_its_players) {
  Lan lan;
  lan.add("The Beach", "\\status\\Countdown\n7 40 \"Anna\"\n3 0 \"Bo\"");
  lan.look();
  CHECK(lan.shown() == Names{"The Beach"});
  const auto& info = lan.page.list().entries[size_t(lan.page.rows()[0])].info;
  CHECK(info.state == "Countdown" && info.roster.size() == 2 && info.roster[1].bot);
  const ge::gen3::MenuFonts fonts = letters();
  for (const auto& [w, h] : {std::pair{1280, 720}, {640, 480}}) {
    const menu::OwnLookFrame frame{.width = w, .height = h};
    std::string all;
    ge::ui::DrawList list;
    list.begin(w, h);
    menu::rtcw_look_server(list, lan.page, fonts, frame, [&](const ge::gen3::MenuPiece& p) {
      if (p.kind == ge::gen3::MenuPieceKind::text) all += p.text.text + "|";
    });
    for (const char* words : {"The Beach", "Countdown", "1/20 playing", "Anna", "enter", "space"})
      CHECK_MSG(all.find(words) != std::string::npos, all);
    CHECK(all.find("SPECIFY") == std::string::npos);
  }
}

TEST(the_words_at_the_foot_leave_and_ask_for_an_address) {
  Lan lan;
  lan.look();
  const ge::gen3::MenuFonts fonts = letters();
  const Drawn p = drawn(lan.page, fonts, 1280, 720);
  const float scale = menu::rtcw_sheet_scale({.width = 1280, .height = 720});
  const auto press = [&](std::string_view word) {
    const ge::gen3::MenuTextRun* at = p.saying(word);
    return click(lan.page, (at->x + 4) * scale, (at->y - 4) * scale);
  };
  CHECK(press("SPECIFY") == ge::serverlist::BrowserResult::door);
  CHECK(lan.page.door() == menu::kSpecifyDoor);
  CHECK(press("BACK") == ge::serverlist::BrowserResult::leave);
}
