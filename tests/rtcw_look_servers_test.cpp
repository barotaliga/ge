// Return to Castle Wolfenstein's server list (rtcw/net/rtcw_list.hpp's filters and settings,
// rtcw/menu/rtcw_look.hpp's page): servers on a simulated network that say yes, no and nothing of
// each of the game's four words, every choice of every filter stepped, the choice kept in the
// config, and the page laid out in the game's look with what each box says and does.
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
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/rtcw/net/rtcw_list.hpp"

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

const ge::gen3::MenuPiece* saying(const menu::RtcwServersLook& p, std::string_view text) {
  const auto at = std::ranges::find_if(
      p.pieces, [&](const ge::gen3::MenuPiece& m) { return m.text.text == text; });
  return at == p.pieces.end() ? nullptr : &*at;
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
  CHECK(next.page.filter_words(3) == "NO LAG COMPENSATION");
  CHECK(next.page.filter_words(0).empty());
}

TEST(the_page_says_each_filter_in_the_games_words_and_a_press_steps_it) {
  Lan lan;
  lan.add("The Beach", "\\g_friendlyFire\\1\\g_antilag\\1");
  lan.look();
  const ge::gen3::MenuFonts fonts = letters();
  const auto laid = [&] { return menu::rtcw_look_servers(lan.page, fonts, {}); };
  menu::RtcwServersLook p = laid();
  CHECK(p.rows.size() == 1 && p.map == "mp_beach");
  CHECK(saying(p, "The Beach") != nullptr && saying(p, "0 (20)") != nullptr);
  for (const char* words : {"View Empty: Yes", "View Full: Yes", "Friendly Fire: Both",
                            "Show Maxlives: Yes", "Show Tourney: Yes", "Show Antilag: Both"})
    CHECK_MSG(saying(p, words) != nullptr, words);

  const char* const kStepped[] = {"Friendly Fire: On", "Show Maxlives: No", "Show Tourney: No",
                                  "Show Antilag: Yes"};
  for (int i = 0; i < 4; ++i) {
    const auto box = std::ranges::find_if(p.buttons, [i](const ge::browser::LookButton& b) {
      return b.press == ge::browser::Press::filter && b.filter == i;
    });
    CHECK(box != p.buttons.end());
    lan.page.take_layout(p.rows, p.buttons);
    ge::ui::MenuInput in;
    in.pointer_x = box->box.x + box->box.w / 2;
    in.pointer_y = box->box.y + box->box.h / 2;
    in.pointer_moved = in.click = true;
    CHECK(lan.page.input(in) == ge::browser::BrowserResult::none);
    p = laid();
    CHECK_MSG(saying(p, kStepped[i]) != nullptr, kStepped[i]);
  }
  // No two boxes meet, so a press is one thing's.
  for (size_t a = 0; a < p.buttons.size(); ++a)
    for (size_t b = a + 1; b < p.buttons.size(); ++b) {
      const ge::ui::Rect &l = p.buttons[a].box, &r = p.buttons[b].box;
      CHECK(l.x + l.w <= r.x || r.x + r.w <= l.x || l.y + l.h <= r.y || r.y + r.h <= l.y);
    }
}

TEST(a_ping_the_server_does_not_make_up_for_is_yellow) {
  Lan lan;
  lan.add("fair", "\\g_antilag\\1");
  lan.add("raw", "\\g_antilag\\0");
  lan.look();
  const menu::RtcwServersLook p = menu::rtcw_look_servers(lan.page, letters(), {});
  const auto ping_of = [&](std::string_view name) {
    const auto at = std::ranges::find_if(
        p.pieces, [&](const ge::gen3::MenuPiece& m) { return m.text.text == name; });
    return at->text.colour == (at + 4)->text.colour;
  };
  CHECK(ping_of("fair"));
  CHECK(!ping_of("raw"));
}
