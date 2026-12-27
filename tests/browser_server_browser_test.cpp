// engine/browser/server_browser.hpp: the settings on a console, a game with no protocol, servers
// found on a simulated LAN, the sort codes and the game's own sort, the filter keys and their
// words, a join and the route join's lines, the list kept on disk, a game's own filters, the text
// helpers and drawing.
//
// ge:summary Tests the server browser page: settings, LAN servers, sort, filters, join, cache, draw
// ge:keywords test server-browser sb_sortservers filter-keys connectbr list-cache printable-text
// ge:keywords game-filter filter-choice
// ge:skill net testing
#include "browser/server_browser.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "browser/browser_state.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "ui/font.hpp"

using namespace ge;
using browser::BrowserGame;
using browser::BrowserInput;
using browser::BrowserResult;
using browser::ServerBrowser;

namespace {

size_t ask(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = '?';
  return 1;
}

// "!name|map|mode|players|slots", and "|ff" when the server says so
bool hear(const uint8_t* data, size_t size, net::ServerInfo& out) {
  if (size < 1 || data[0] != '!') return false;
  std::vector<std::string> parts(1);
  for (size_t i = 1; i < size; ++i) {
    if (data[i] == '|')
      parts.emplace_back();
    else
      parts.back().push_back(static_cast<char>(data[i]));
  }
  if (parts.size() != 5 && parts.size() != 6) return false;
  out = {};
  out.name = parts[0];
  out.map = parts[1];
  out.mode = parts[2];
  out.players = std::atoi(parts[3].c_str());
  out.max_players = std::atoi(parts[4].c_str());
  out.keys = {{"map", out.map}, {"fraglimit", "20"}};
  if (parts.size() == 6) out.keys.emplace_back("ff", parts[5]);
  return true;
}

struct Lan {
  net::SimNetwork net = net::make_sim_network(3, net::LinkConditions{});
  struct Host {
    net::Transport t;
    std::string says;
  };
  std::vector<Host> hosts;
  net::Transport mine;

  Lan() { net::open_sim_transport(mine, net, net::sim_address(1, 27001)); }
  ~Lan() {
    for (Host& h : hosts) net::close_transport(h.t);
    net::close_transport(mine);
  }
  void host(uint32_t node, std::string says, double ms) {
    net::LinkConditions lc;
    lc.latency_ms = ms;
    net::sim_set_path(net, 1, node, lc);
    hosts.push_back({});
    net::open_sim_transport(hosts.back().t, net, net::sim_address(node, 27500));
    hosts.back().says = std::move(says);
  }
  BrowserGame game() {
    BrowserGame g;
    g.query.status = ask;
    g.query.read_status = hear;
    g.list_net = &mine;
    return g;
  }
  // The page and the hosts run for `seconds` in 5 ms steps.
  void run(ServerBrowser& page, double seconds) {
    uint8_t buf[512];
    net::Address from;
    const auto steps = static_cast<int>(std::lround(seconds * 200));
    for (int step = 0; step < steps; ++step) {
      page.frame(0.005);
      const int64_t now = page.clock_us();
      net::sim_advance(net, now);
      for (Host& h : hosts)
        while (net::transport_receive(h.t, buf, sizeof buf, from, now) >= 0) {
          const std::string r = "!" + h.says;
          net::transport_send(h.t, from, reinterpret_cast<const uint8_t*>(r.data()), r.size(), now);
        }
    }
  }
};

std::vector<std::string> names(const ServerBrowser& page) {
  std::vector<std::string> out(page.rows().size());
  std::transform(page.rows().begin(), page.rows().end(), out.begin(),
                 [&](int i) { return page.list().entries[static_cast<size_t>(i)].info.name; });
  return out;
}

BrowserInput pressed(bool BrowserInput::*key) {
  BrowserInput in;
  in.*key = true;
  return in;
}

}  // namespace

// A page wired to its own console, as a game's menu wires it.
struct Seated {
  console::Console con;
  ServerBrowser page;
  Seated() { page.attach(con); }
  std::string cvar(const char* name) { return con.cvars().find(name)->value; }
  void set(const char* name, const char* value) {
    con.cvars().set(name, value, console::Source::local);
  }
  const std::string& last_line() { return con.output().back(); }
  void tap(bool BrowserInput::*key) { page.input(pressed(key)); }
};

TEST(attaching_registers_the_sort_setting_at_busy_first) {
  Seated s;
  CHECK(s.cvar("sb_sortservers") == "32");
}

TEST(the_ping_limit_and_live_update_settings_start_at_their_defaults) {
  Seated s;
  CHECK(s.cvar("sb_liveupdate") == "2");
  CHECK(s.cvar("sb_pinglimit") == "80");
}

TEST(connectbr_with_no_address_shows_how_to_use_it) {
  Seated s;
  CHECK(s.con.has_command("observebr"));
  s.con.execute("connectbr");
  CHECK(s.last_line() == "connectbr: name a server (connectbr 192.168.1.20)");
}

TEST(a_game_without_a_protocol_cannot_open) {
  ServerBrowser page;
  CHECK(!page.open(BrowserGame{}));
  CHECK(page.note() == "this game names no server protocol");
}

// Two answering hosts, far and full, near and nearly empty, already polled.
struct TwoHosts {
  Lan lan;
  ServerBrowser page;
  TwoHosts() {
    lan.host(6, "near|dm4|duel|0|2", 10);
    lan.host(5, "far|dm2|ffa|8|8", 60);
    page.open(lan.game());
    lan.run(page, 3);
  }
  void tap(bool BrowserInput::*key) { page.input(pressed(key)); }
};

TEST(lan_servers_come_back_nearest_first) {
  TwoHosts t;
  CHECK(!t.page.refreshing());
  CHECK(t.page.sort_words() == "ping, then address");
  CHECK((names(t.page) == std::vector<std::string>{"near", "far"}));
}

TEST(a_full_server_is_left_out_once_full_ones_are_hidden) {
  TwoHosts t;
  t.tap(&BrowserInput::full);
  CHECK(t.page.rows().size() == 1);
  CHECK(t.page.hidden() == 1);
}

TEST(hiding_full_servers_is_named_in_the_filter_label) {
  TwoHosts t;
  t.tap(&BrowserInput::full);
  CHECK(t.page.filter_label() == "NOT FULL");
}

TEST(full_and_empty_filters_add_up) {
  TwoHosts t;
  t.tap(&BrowserInput::empty);
  t.tap(&BrowserInput::full);
  CHECK(t.page.filter_label() == "NOT FULL OR EMPTY");
  CHECK(t.page.rows().empty());
}

TEST(the_mode_key_walks_the_modes_seen_then_shows_all) {
  TwoHosts t;
  std::vector<std::string> seen;
  for (int i = 0; i < 3; ++i) {
    t.tap(&BrowserInput::mode);
    seen.push_back(t.page.mode_shown());
  }
  CHECK((seen == std::vector<std::string>{"duel", "ffa", ""}));
}

TEST(the_ping_key_drops_servers_past_its_bound) {
  TwoHosts t;
  t.tap(&BrowserInput::ping);
  CHECK(t.page.ping_bound() == 50);
  CHECK((names(t.page) == std::vector<std::string>{"near"}));
}

// Seated with an empty LAN open, so the sort keys have a page to act on.
struct SortDesk : Seated {
  Lan lan;
  SortDesk() { page.open(lan.game()); }
};

TEST(stepping_right_puts_players_first_in_the_sort_code) {
  SortDesk d;
  d.tap(&BrowserInput::right);
  CHECK(d.page.sort_words() == "players, then ping");
  CHECK(d.cvar("sb_sortservers") == "632");
}

TEST(flipping_turns_every_sort_key_around) {
  SortDesk d;
  d.tap(&BrowserInput::right);
  d.tap(&BrowserInput::flip);
  CHECK(d.cvar("sb_sortservers") == "-632");
  CHECK(d.page.sort_words() == "players (high to low), then ping (high to low)");
}

TEST(stepping_left_from_a_turned_code_starts_from_the_column_before) {
  SortDesk d;
  d.tap(&BrowserInput::right);
  d.tap(&BrowserInput::flip);
  d.tap(&BrowserInput::left);
  CHECK(d.cvar("sb_sortservers") == "362");
}

TEST(an_empty_sort_code_falls_back_to_busy_first) {
  SortDesk d;
  d.set("sb_sortservers", "");
  d.page.frame(0.01);
  CHECK(d.page.sort_words() == "busy first");
}

TEST(column_zero_keeps_servers_in_the_order_found) {
  SortDesk d;
  d.page.own().column = 0;
  CHECK(d.page.sort_words() == "as found");
}

TEST(from_column_one_the_left_key_wraps_to_the_last_column) {
  SortDesk d;
  d.page.own().column = 1;
  d.tap(&BrowserInput::left);
  CHECK(d.page.own().column == 5);
}

// Seated with one server on the LAN and a game that has connect and a proxy setting.
struct JoinDesk : Seated {
  Lan lan;
  JoinDesk() {
    con.cvars().add(console::CvarSpec{.name = "cl_proxyaddr", .kind = console::CvarKind::text});
    con.add_command("connect", "", [](auto&&...) {});
    lan.host(9, "only|dm2|ffa|1|8", 20);
    page.open(lan.game());
    lan.run(page, 3);
  }
};

TEST(enter_on_a_server_asks_to_join_its_address) {
  JoinDesk d;
  CHECK(d.page.input(pressed(&BrowserInput::join)) == BrowserResult::join);
  CHECK(d.page.address() == "sim:9:27500");
  CHECK(d.page.reach().empty());
}

TEST(a_join_with_no_route_goes_direct_and_says_so) {
  JoinDesk d;
  d.page.route_join("sim:9:27500", true);
  CHECK(d.cvar("cl_proxyaddr").empty());
  CHECK(d.last_line() == "No route found, trying to connect directly...");
}

TEST(back_leaves_the_page) {
  JoinDesk d;
  CHECK(d.page.hide_on_join());
  CHECK(d.page.input(pressed(&BrowserInput::back)) == BrowserResult::leave);
}

TEST(server_text_drops_controls_and_folds_high_digits) {
  const std::string raw = std::string("\x92\x93") + "ab\x01\x7f" + "c";
  CHECK(browser::printable(raw) == "01abc");
  CHECK(browser::capitals("dm2 ffa") == "DM2 FFA");
}

TEST(lists_split_on_commas_semicolons_and_spaces) {
  CHECK((browser::tokens_of(" a,b;;c ") == std::vector<std::string>{"a", "b", "c"}));
}

TEST(a_name_too_wide_is_cut_with_dots_and_a_short_one_kept) {
  const ui::Font& f = ui::ui_font(ui::Weight::medium);
  CHECK(browser::cut_to(f, 20, "ok", 600) == "ok");
  const std::string cut = browser::cut_to(f, 20, "a long server name here", 60);
  CHECK(f.advance(cut, 20) <= 60);
  CHECK(cut.ends_with("..."));
}

// One answering server on the LAN, drawn at `w` by `h`; the page's complaints after.
std::vector<std::string> drawn_at(int w, int h) {
  Lan lan;
  lan.host(4, "drawn|dm2|ffa|8|8", 20);
  ServerBrowser page;
  page.open(lan.game());
  lan.run(page, 3);
  ui::DrawList out;
  out.begin(w, h);
  page.draw(out, ui::MenuStyle{});
  return page.problems();
}

TEST(a_wide_screen_draws_with_no_complaint) { CHECK(drawn_at(1280, 720).empty()); }

TEST(a_narrow_screen_leaves_out_keys_until_they_fit) {
  CHECK(drawn_at(390, 844).empty());
  CHECK(drawn_at(300, 500).empty());
}

// Three hosts: friendly fire on, off, and one that does not say; the game filters on it.
struct Marked : Seated {
  Lan lan;
  explicit Marked(const char* setting, int32_t start = 0) {
    if (setting[0] != 0)
      con.cvars().add(console::CvarSpec{
          .name = setting, .fallback = start == 0 ? "0" : "1", .kind = console::CvarKind::integer});
    lan.host(5, "on|dm2|ffa|1|8|2", 10);
    lan.host(6, "off|dm2|ffa|1|8|0", 30);
    lan.host(7, "mute|dm2|ffa|1|8", 50);
    BrowserGame g = lan.game();
    g.filters = {{"FRIENDLY FIRE",
                  setting,
                  "ff",
                  {{1, "No friendly fire", "0", true}, {2, "FRIENDLY FIRE ONLY", "0"}}}};
    page.open(g);
    lan.run(page, 3);
  }
  void press(int filter) {
    BrowserInput in;
    in.filter = filter;
    page.input(in);
  }
};

TEST(a_games_filter_steps_through_its_choices_and_back_to_every_server) {
  Marked m("");
  CHECK((names(m.page) == std::vector<std::string>{"on", "off", "mute"}));
  CHECK(m.page.filter_label().empty() && m.page.filter_words(0).empty());
  m.press(0);
  CHECK((names(m.page) == std::vector<std::string>{"off", "mute"}));  // not said: off
  CHECK(m.page.hidden() == 1);
  CHECK(m.page.filter_label() == "NO FRIENDLY FIRE");
  m.press(0);
  CHECK((names(m.page) == std::vector<std::string>{"on"}));
  CHECK(m.page.filter_words(0) == "FRIENDLY FIRE ONLY");
  m.press(0);
  CHECK(m.page.rows().size() == 3);
  m.press(4);  // no such filter
  CHECK(m.page.rows().size() == 3);
}

TEST(a_games_filter_is_the_games_own_setting) {
  Marked m("cl_list_ff", 1);
  CHECK((names(m.page) == std::vector<std::string>{"off", "mute"}));  // as the config left it
  m.press(0);
  CHECK(m.cvar("cl_list_ff") == "2");
  m.set("cl_list_ff", "7");  // no choice has it: every server
  m.page.frame(0.01);
  CHECK(m.page.rows().size() == 3);
}

TEST(a_click_on_a_filters_box_presses_it) {
  Marked m("");
  m.page.save_filter(0, "", "");  // the game's filter stands first in the row
  m.page.save_filter(1, "", "");
  ui::DrawList out;
  out.begin(1280, 720);
  m.page.draw(out, ui::MenuStyle{});
  CHECK(m.page.problems().empty());
  BrowserInput in;
  in.click = true;
  // The box stands at the left edge, under the title.
  for (float y = 60; y < 200 && m.page.filter_words(0).empty(); y += 8) {
    in.pointer = {56, y};
    if (m.page.input(in) == BrowserResult::join) break;
  }
  CHECK(m.page.filter_words(0) == "No friendly fire");
}
