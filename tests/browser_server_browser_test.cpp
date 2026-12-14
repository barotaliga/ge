// engine/browser/server_browser.hpp: the settings on a console, a game with no protocol, servers
// found on a simulated LAN, the sort codes and the game's own sort, the filter keys and their
// words, a join and the route join's lines, the list kept on disk, the text helpers and drawing.
//
// ge:summary Tests the server browser page: settings, LAN servers, sort, filters, join, cache, draw
// ge:keywords test server-browser sb_sortservers filter-keys connectbr list-cache printable-text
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

// "!name|map|mode|players|slots"
bool hear(const uint8_t* data, size_t size, net::ServerInfo& out) {
  if (size < 1 || data[0] != '!') return false;
  std::vector<std::string> parts(1);
  for (size_t i = 1; i < size; ++i) {
    if (data[i] == '|')
      parts.emplace_back();
    else
      parts.back().push_back(static_cast<char>(data[i]));
  }
  if (parts.size() != 5) return false;
  out = {};
  out.name = parts[0];
  out.map = parts[1];
  out.mode = parts[2];
  out.players = std::atoi(parts[3].c_str());
  out.max_players = std::atoi(parts[4].c_str());
  out.keys = {{"map", out.map}, {"fraglimit", "20"}};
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

TEST(the_settings_and_commands_land_on_a_console) {
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  CHECK(con.cvars().find("sb_sortservers")->value == "32");
  CHECK(con.cvars().find("sb_pinglimit")->value == "80");
  CHECK(con.cvars().find("sb_liveupdate")->value == "2");
  CHECK(con.has_command("connectbr") && con.has_command("observebr"));
  con.execute("connectbr");
  CHECK(con.output().back() == "connectbr: name a server (connectbr 192.168.1.20)");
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
    lan.host(5, "far|dm2|ffa|8|8", 60);
    lan.host(6, "near|dm4|duel|0|2", 10);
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

TEST(the_full_key_hides_full_servers_and_counts_them) {
  TwoHosts t;
  t.tap(&BrowserInput::full);
  CHECK(t.page.filter_words() == "NOT FULL");
  CHECK(t.page.hidden() == 1);
  CHECK((names(t.page) == std::vector<std::string>{"near"}));
}

TEST(full_and_empty_filters_add_up) {
  TwoHosts t;
  t.tap(&BrowserInput::empty);
  t.tap(&BrowserInput::full);
  CHECK(t.page.filter_words() == "NOT FULL OR EMPTY");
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

TEST(the_sort_codes_step_and_turn) {
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  Lan lan;
  CHECK(page.open(lan.game()));
  page.input(pressed(&BrowserInput::right));
  CHECK(con.cvars().find("sb_sortservers")->value == "632");
  CHECK(page.sort_words() == "players, then ping");
  page.input(pressed(&BrowserInput::flip));
  CHECK(con.cvars().find("sb_sortservers")->value == "-632");
  CHECK(page.sort_words() == "players (high to low), then ping (high to low)");
  page.input(pressed(&BrowserInput::left));
  CHECK(con.cvars().find("sb_sortservers")->value == "362");
  con.cvars().set("sb_sortservers", "", console::Source::local);
  page.frame(0.01);
  CHECK(page.sort_words() == "busy first");
  page.own().column = 0;
  CHECK(page.sort_words() == "as found");
  page.input(pressed(&BrowserInput::right));
  CHECK(page.own().column == 1);
  page.input(pressed(&BrowserInput::left));
  CHECK(page.own().column == 5);
}

TEST(a_join_names_the_server_and_the_route_join_says_why) {
  console::Console con;
  con.add_command("connect", "", [](auto&&...) {});
  console::CvarSpec proxy{.name = "cl_proxyaddr", .kind = console::CvarKind::text};
  con.cvars().add(proxy);
  ServerBrowser page;
  page.attach(con);
  Lan lan;
  lan.host(5, "only|dm2|ffa|1|8", 20);
  CHECK(page.open(lan.game()));
  lan.run(page, 3);
  CHECK(page.input(pressed(&BrowserInput::join)) == BrowserResult::join);
  CHECK(page.address() == "sim:5:27500");
  CHECK(page.reach().empty());
  CHECK(page.hide_on_join());
  page.route_join("sim:5:27500", true);
  CHECK(con.output().back() == "No route found, trying to connect directly...");
  CHECK(con.cvars().find("cl_proxyaddr")->value.empty());
  CHECK(page.input(pressed(&BrowserInput::back)) == BrowserResult::leave);
}

TEST(the_list_is_kept_on_disk_once_a_refresh_is_over) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_browser_cache";
  std::filesystem::remove_all(dir);
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  con.cvars().set("sb_listcache", "1", console::Source::local);
  Lan lan;
  lan.host(5, "kept|dm2|ffa|1|8", 20);
  BrowserGame g = lan.game();
  g.folder = dir.string();
  CHECK(page.open(g));
  lan.run(page, 3);
  CHECK(std::filesystem::exists(dir / "sb" / "servers.txt"));
  CHECK(std::find(con.output().begin(), con.output().end(), "Wrote server list contents to disk") !=
        con.output().end());
  ServerBrowser again;
  console::Console con2;
  again.attach(con2);
  con2.cvars().set("sb_listcache", "1", console::Source::local);
  con2.cvars().set("sb_autoupdate", "0", console::Source::local);
  Lan quiet;
  BrowserGame g2 = quiet.game();
  g2.folder = dir.string();
  CHECK(again.open(g2));
  CHECK(con2.output().back() == "Successfully read 1 servers");
  CHECK((names(again) == std::vector<std::string>{"kept"}));
  std::filesystem::remove_all(dir);
}

TEST(server_words_are_made_printable_split_and_cut) {
  CHECK(browser::printable("\x92\x93"
                           "ab\x01\x7f"
                           "c") == "01abc");
  CHECK(browser::capitals("dm2 ffa") == "DM2 FFA");
  CHECK((browser::split_words(" a,b;;c ") == std::vector<std::string>{"a", "b", "c"}));
  const ui::Font& f = ui::ui_font(ui::Weight::medium);
  const std::string cut = browser::cut_to(f, 20, "a long server name here", 60);
  CHECK(cut.ends_with("...") && f.advance(cut, 20) <= 60);
  CHECK(browser::cut_to(f, 20, "ok", 600) == "ok");
}

TEST(the_page_draws_and_says_when_the_keys_do_not_fit) {
  Lan lan;
  lan.host(5, "drawn|dm2|ffa|8|8", 20);
  ServerBrowser page;
  CHECK(page.open(lan.game()));
  lan.run(page, 3);
  ui::DrawList out;
  out.begin(1280, 720);
  page.draw(out, ui::MenuStyle{});
  CHECK(page.problems().empty());
  out.begin(300, 500);
  page.draw(out, ui::MenuStyle{});
  CHECK(page.problems().size() == 1);
  CHECK(page.problems().front() == "the keys are wider than the screen at 300x500");
}
