// Shooter's Edge's JOIN A GAME (games/shooters_edge/menu/servers_page.hpp) over the simulated
// network: a server listed and joined; a match the rendezvous lists shown before it answers and
// joined; the colours of a locked and a near server; the filters kept as cvars; a route found
// through a forwarder and joined by it; a game with no protocol said so; web lists read; Quake
// II's browse rows opening the browser on their own sources.
//
// ge:summary Tests JOIN A GAME: servers listed, the rendezvous's matches, filters, routes, joins
// ge:keywords test server-browser join-a-game menu_servers servers connect sb_rendezvous filters
// ge:keywords rendezvous listed-games routes forwarder sb_findroutes colours game-filter
// ge:skill ui net testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "hops/forward/routes.hpp"
#include "net/hosting.hpp"
#include "net/node.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/servers_page.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

size_t toy_status(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = '?';
  return 1;
}

bool toy_reply(const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
  if (size < 2 || data[0] != '!') return false;
  out = {};
  out.name = std::string(reinterpret_cast<const char*>(data) + 1, size - 1);
  out.map = "keep";
  out.mode = out.name == "empty" || out.name == "far" ? "team" : "coop";
  out.players = out.name == "full" ? 8 : out.name == "empty" ? 0 : 1;
  out.max_players = 8;
  out.keys = {{"hostname", out.name}, {"*gamedir", out.name == "far" ? "fortress" : "qw"}};
  return true;
}

}  // namespace

TEST(join_a_game_lists_a_server_and_connects_to_it) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport server, browser;
  gn::open_sim_transport(server, net, gn::sim_address(5, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  ge::console::Console con;
  std::string joined;
  con.add_command("connect", "", [&](ge::console::Console&, const ge::console::Args& a) {
    joined = a.size() > 1 ? a[1] : "";
  });
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  menu.servers().game.query = {toy_status, toy_reply, nullptr, nullptr};
  menu.servers().game.list_net = &browser;
  menu.servers().game.lan_first = 27500;
  menu.servers().game.lan_last = 27500;
  menu.show(host, "multi");
  ge::ui::MenuInput accept;
  accept.accept = true;
  menu.update(accept, false, host, 0.016);  // JOIN A GAME is the page's first row
  CHECK(menu.in_servers());
  int64_t now = 0;
  uint8_t buf[64];
  gn::Address from;
  for (int i = 0; i < 60; i++) {
    now += 16000;
    gn::sim_advance(net, now);
    while (gn::transport_receive(server, buf, sizeof buf, from, now) >= 0) {
      const uint8_t reply[] = {'!', 'h', 'o', 'm', 'e'};
      gn::transport_send(server, from, reply, sizeof reply, now);
    }
    menu.update({}, false, host, 0.016);
  }
  CHECK(menu.servers().rows().size() == 1);
  CHECK(menu.servers().list().entries[0].info.name == "home");
  menu.update(accept, false, host, 0.016);
  con.run();
  CHECK(joined == "sim:5:27500");
  CHECK(!menu.open());
}

// A match listed at the rendezvous behind a home router that answers no status query (a node with
// no game behind it): JOIN A GAME shows it with what it listed, and ENTER joins its address.
TEST(join_a_game_lists_a_match_the_rendezvous_lists_before_it_answers) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  const gn::Address rv_at = gn::sim_address(9, gn::kRendezvousPort);
  constexpr uint32_t kListing = 0x5e5e0001u;
  gn::Transport rv_port, host_port, browser, listing;
  gn::open_sim_transport(rv_port, net, rv_at);
  gn::Rendezvous rv;
  gn::rendezvous_init(rv, {}, rv_port);
  gn::open_sim_transport(host_port, net, gn::sim_address(5, 27500));
  gn::NodeConfig nc;
  nc.protocol = 0x5e5e0002u;
  nc.accept = true;
  nc.seed = 5;
  gn::Node node;
  gn::node_init(node, nc, host_port);
  gn::HostingConfig hc;
  hc.protocol = kListing;
  hc.name = "Arena Night";
  hc.rendezvous = rv_at;
  hc.locked = true;
  hc.seed = 5;
  hc.max_players = 8;
  hc.seated = [](const void*) { return 3; };
  gn::Hosting hosting;
  gn::hosting_start(hosting, hc, node, nullptr, nullptr, 0);
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  gn::open_sim_transport(listing, net, gn::sim_address(1, 27002));
  ge::console::Console con;
  std::string joined;
  con.add_command("connect", "", [&](ge::console::Console&, const ge::console::Args& a) {
    joined = a.size() > 1 ? a[1] : "";
  });
  con.cvars().add({.name = "cl_reach", .kind = ge::console::CvarKind::text});  // the connect's
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  con.execute("sb_lan 0");
  con.execute("sb_rendezvous " + gn::to_string(rv_at));
  sm::Host host{.console = &con};
  gn::ServerQuery q{toy_status, toy_reply, nullptr, nullptr};
  q.listing = kListing;
  menu.servers().game.query = q;
  menu.servers().game.list_net = &browser;
  menu.servers().game.rendezvous_net = &listing;
  int64_t now = 0;
  const auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      now += 16000;
      gn::sim_advance(net, now);
      gn::rendezvous_update(rv, now);
      gn::node_update(node, now);
      gn::hosting_update(hosting, now);
      gn::node_flush(node, now);
      menu.update({}, false, host, 0.016);
    }
  };
  run(120);  // the host registered and listed before the player looks
  menu.show(host, "multi");
  ge::ui::MenuInput accept;
  accept.accept = true;
  menu.update(accept, false, host, 0.016);
  CHECK(menu.in_servers());
  run(200);
  CHECK_MSG(menu.servers().rows().size() == 1, std::to_string(menu.servers().rows().size()));
  if (menu.servers().rows().size() != 1) return;
  const gn::ServerEntry& e = menu.servers().list().entries[0];
  CHECK(!e.answered && e.session != 0 && (e.from & gn::kServerFromRendezvous));
  CHECK(e.info.name == "Arena Night" && e.info.players == 3 && e.info.max_players == 8);
  CHECK(e.info.locked);
  menu.update(accept, false, host, 0.016);
  con.run();
  CHECK(joined == "sim:5:27500");
  // The join goes through the rendezvous by the session (the connect reads cl_reach).
  CHECK_MSG(con.cvars().find("cl_reach")->value == std::to_string(e.session) + "@sim:5:27500",
            con.cvars().find("cl_reach")->value);
}

TEST(join_a_game_s_filters_hide_full_and_empty_servers_a_mode_and_a_ping_kept_as_cvars) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  // Three servers: "full" (8 of 8, coop), "empty" (0 of 8, team) and "far" (1 of 8, team, 120 ms
  // away).
  gn::Transport server[3], browser;
  for (uint32_t k = 0; k < 3; k++)
    gn::open_sim_transport(server[k], net, gn::sim_address(5 + k, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  gn::LinkConditions far;
  far.latency_ms = 60;
  gn::sim_set_path(net, 1, 7, far);
  ge::console::Console con;
  con.add_command("connect", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  menu.servers().game.query = {toy_status, toy_reply, nullptr, nullptr};
  menu.servers().game.list_net = &browser;
  menu.servers().game.lan_first = 27500;
  menu.servers().game.lan_last = 27500;
  con.execute("menu_servers");
  int64_t now = 0;
  uint8_t buf[64];
  gn::Address from;
  const auto run = [&](const ge::ui::MenuInput& in) {
    now += 16000;
    gn::sim_advance(net, now);
    for (int k = 0; k < 3; k++)
      while (gn::transport_receive(server[k], buf, sizeof buf, from, now) >= 0) {
        const char* names[] = {"!full", "!empty", "!far"};
        gn::transport_send(server[k], from, reinterpret_cast<const uint8_t*>(names[k]),
                           std::strlen(names[k]), now);
      }
    menu.update(in, false, host, 0.016);
  };
  for (int i = 0; i < 90; i++) run({});
  sm::ServersPage& page = menu.servers();
  CHECK(page.rows().size() == 3);
  CHECK(page.filter_label().empty() && page.hidden() == 0);
  const auto key = [&](char c) {
    ge::ui::MenuInput in;
    in.letter = c;
    run(in);
  };
  const auto shown = [&] {
    std::vector<std::string> out;
    for (int r : page.rows()) out.push_back(page.list().entries[static_cast<size_t>(r)].info.name);
    std::sort(out.begin(), out.end());
    return out;
  };
  key('u');
  CHECK(shown() == (std::vector<std::string>{"empty", "far"}));
  CHECK(con.cvars().find("sb_hidefull")->value == "1");
  CHECK(page.hidden() == 1 && page.filter_label() == "NOT FULL");
  key('e');
  CHECK(shown() == (std::vector<std::string>{"far"}));
  CHECK(page.filter_label() == "NOT FULL OR EMPTY");
  key('u');
  key('e');
  key('m');  // the modes A to Z: coop first
  CHECK(con.cvars().find("sb_mode")->value == "coop");
  CHECK(shown() == (std::vector<std::string>{"full"}));
  key('m');
  CHECK(shown() == (std::vector<std::string>{"empty", "far"}));
  key('m');  // past the last: every mode again
  CHECK(con.cvars().find("sb_mode")->value.empty() && page.rows().size() == 3);
  key('p');  // under 50 ms: the far one goes
  CHECK(con.cvars().find("sb_maxping")->value == "50");
  CHECK(shown() == (std::vector<std::string>{"empty", "full"}));
  for (int i = 0; i < 4; i++) key('p');  // 100, 150, 250, then any
  CHECK(con.cvars().find("sb_maxping")->value == "0" && page.rows().size() == 3);
  // The other filters, from the console: only the empty, the ping limit, the info filter.
  con.execute("sb_hidenotempty 1");
  run({});
  CHECK(shown() == (std::vector<std::string>{"empty"}) && page.filter_label() == "EMPTY ONLY");
  con.execute("sb_hidenotempty 0; sb_hidehighping 1; sb_pinglimit 80");
  run({});
  CHECK(shown() == (std::vector<std::string>{"empty", "full"}));
  CHECK(page.filter_label() == "PING UNDER 80");
  con.execute("sb_hidehighping 0; sb_info_filter \"-*gamedir=FORT\"");
  run({});
  CHECK(shown() == (std::vector<std::string>{"empty", "full"}));
  con.execute("sb_info_filter \"\"");
  // The sort: by codes; RIGHT puts the next column first, O turns it round.
  con.execute("sb_sortservers 6");
  run({});
  CHECK(page.sort_words() == "players");
  CHECK(page.list().entries[static_cast<size_t>(page.rows().front())].info.name == "empty");
  key('o');
  CHECK(con.cvars().find("sb_sortservers")->value == "-6" &&
        page.sort_words() == "players (high to low)");
  CHECK(page.list().entries[static_cast<size_t>(page.rows().front())].info.name == "full");
  {
    ge::ui::MenuInput right;
    right.right = true;
    run(right);
  }
  CHECK_MSG(con.cvars().find("sb_sortservers")->value == "16",
            con.cvars().find("sb_sortservers")->value);
  con.execute(
      "sb_sortservers 32; sb_showaddress 1; sb_showgamedir 1; sb_showfraglimit 1; "
      "sb_showtimelimit 1; sb_status 0");
  run({});
  CHECK(page.sort_words() == "ping, then address" && page.hide_on_join());
  // Quake II's ui_sortservers in its place: one column, the players most first; O and RIGHT
  // move its sort and leave both settings as they are.
  menu.servers().own().column = 4;
  run({});
  CHECK(page.sort_words() == "players (high to low), then name");
  CHECK(page.list().entries[static_cast<size_t>(page.rows().front())].info.name == "full");
  key('o');
  CHECK(page.own().column == -4 && con.cvars().find("sb_sortservers")->value == "32");
  CHECK(page.list().entries[static_cast<size_t>(page.rows().front())].info.name == "empty");
  {
    ge::ui::MenuInput right;
    right.right = true;
    run(right);
  }
  CHECK(page.own().column == 5 && page.sort_words() == "ping, then name");
  menu.servers().own().column = 0;
  run({});
  CHECK(page.sort_words() == "as found");
  menu.servers().own().column = 99;
  run({});
  CHECK(page.sort_words() == "ping, then address");
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
    ge::ui::DrawList dl;
    dl.begin(w, h);
    menu.draw(dl, w, h, 0);
    for (const std::string& p : menu.problems()) CHECK_MSG(false, p);
  }
  con.execute("sb_autohide 0");
  CHECK(!page.hide_on_join());
  // Set from the console, as a config does; every server hidden says so and draws in bounds.
  con.execute("sb_mode duel");
  run({});
  CHECK(page.rows().empty() && page.hidden() == 3);
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
    ge::ui::DrawList dl;
    dl.begin(w, h);
    menu.draw(dl, w, h, 0);
    for (const std::string& p : menu.problems()) CHECK_MSG(false, p);
  }
}

// A game's own filters (`BrowserGame::filters`): on a word the servers answer with and on one none
// sends; pressed by the keys 1 to 9 and by a look's button, kept in the game's setting when it has
// one, said and counted with the page's own; a game that hands none in takes them away.
TEST(a_game_s_own_filters_are_stepped_said_and_counted_and_go_with_the_game) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport server[2], browser;
  for (uint32_t k = 0; k < 2; k++)
    gn::open_sim_transport(server[k], net, gn::sim_address(5 + k, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  ge::console::Console con;
  con.cvars().add({.name = "toy_list_mod", .fallback = "0"});
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  menu.servers().game.query = {toy_status, toy_reply, nullptr, nullptr};
  menu.servers().game.list_net = &browser;
  menu.servers().game.lan_first = 27500;
  menu.servers().game.lan_last = 27500;
  con.execute("menu_servers");
  int64_t now = 0;
  const auto run = [&](const ge::ui::MenuInput& in) {
    now += 16000;
    gn::sim_advance(net, now);
    uint8_t buf[64];
    gn::Address from;
    for (int k = 0; k < 2; k++)
      while (gn::transport_receive(server[k], buf, sizeof buf, from, now) >= 0) {
        const std::string name = k == 0 ? "!full" : "!far";
        gn::transport_send(server[k], from, reinterpret_cast<const uint8_t*>(name.data()),
                           name.size(), now);
      }
    menu.update(in, false, host, 0.016);
  };
  const auto key = [&](char c) {
    ge::ui::MenuInput in;
    in.letter = c;
    run(in);
  };
  const auto draws = [&] {
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
      ge::ui::DrawList dl;
      dl.begin(w, h);
      menu.draw(dl, w, h, 0);
      for (const std::string& p : menu.problems()) CHECK_MSG(false, p);
    }
  };
  for (int i = 0; i < 90; i++) run({});
  sm::ServersPage& page = menu.servers();
  CHECK(page.rows().size() == 2 && page.filters().empty());
  // A look's button names the filter.
  const auto press = [&](int filter) {
    page.take_layout({}, {{ge::serverlist::Press::filter, {0, 0, 10, 10}, {}, filter}});
    ge::ui::MenuInput in;
    in.click = true;
    in.pointer_x = in.pointer_y = 5;
    run(in);
  };
  press(0);  // none handed in: nothing to step
  CHECK(page.rows().size() == 2 && page.filter_label().empty() && page.filter_words(0).empty());

  using ge::serverlist::FilterChoice;
  page.game.filters = {{"MOD",
                        "toy_list_mod",
                        "*gamedir",
                        {{1, "NO FORTRESS", "FORTRESS"}, {2, "FORTRESS ONLY", "fortress", true}}},
                       {"FRIENDLY FIRE", "", "ff", {FilterChoice{1, "FRIENDLY FIRE ONLY", "0"}}}};
  CHECK(page.open());  // the filters are read at an open
  for (int i = 0; i < 90; i++) run({});
  CHECK(page.filters().size() == 2 && page.rows().size() == 2 && page.hidden() == 0);
  press(0);
  CHECK(con.cvars().find("toy_list_mod")->number == 1);
  CHECK(page.rows().size() == 1 && page.hidden() == 1 && page.filter_words(0) == "NO FORTRESS");
  CHECK(page.list().entries[static_cast<size_t>(page.rows()[0])].info.name == "full");
  key('u');  // with the page's own: the full one goes too
  CHECK(page.rows().empty() && page.hidden() == 2);
  CHECK_MSG(page.filter_label().find("NOT FULL") != std::string::npos &&
                page.filter_label().find("NO FORTRESS") != std::string::npos,
            page.filter_label());
  draws();
  key('u');
  con.execute("toy_list_mod 2");  // set from the console, as a config does
  run({});
  CHECK(page.rows().size() == 1 && page.filter_words(0) == "FORTRESS ONLY");
  press(0);  // past the last choice: every server again
  CHECK(con.cvars().find("toy_list_mod")->number == 0 && page.rows().size() == 2);

  // A word no server sends reads as the filter's `unsaid`.
  press(1);
  CHECK(page.rows().empty() && page.hidden() == 2 && page.filter_words(1) == "FRIENDLY FIRE ONLY");
  press(7);   // no such filter
  press(-1);  // nor a button that names none
  CHECK(page.hidden() == 2);

  page.game.filters = {};
  CHECK(page.open());
  for (int i = 0; i < 90; i++) run({});
  CHECK(page.filters().empty() && page.rows().size() == 2 && page.filter_label().empty());
}

namespace {

// The routes test's world: "far" (60 ms each way) and "hop", a forwarder that reaches far in 15.
bool route_reply(const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
  if (!toy_reply(data, size, out)) return false;
  if (out.name == "hop") out.mode = "forward";
  return true;
}
bool route_is_forwarder(const ge::net::ServerInfo& info) { return info.mode == "forward"; }
size_t route_ask(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = 'A';
  return 1;
}
bool route_read(const uint8_t* data, size_t size, ge::forward::Reach& out) {
  if (size != 1 || data[0] != 'R') return false;
  out.emplace_back(ge::net::sim_address(7, 27500), 15);
  return true;
}

}  // namespace

TEST(join_a_game_finds_a_route_through_a_forwarder_and_joins_by_it) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport far, hop, browser, routes;
  gn::open_sim_transport(far, net, gn::sim_address(7, 27500));
  gn::open_sim_transport(hop, net, gn::sim_address(6, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  gn::open_sim_transport(routes, net, gn::sim_address(1, 27002));
  gn::LinkConditions slow;
  slow.latency_ms = 60;
  gn::sim_set_path(net, 1, 7, slow);
  ge::console::Console con;
  std::string joined, chain;
  con.add_command("connect", "", [&](ge::console::Console&, const ge::console::Args& a) {
    joined = a.size() > 1 ? a[1] : "";
  });
  con.cvars().bind({.name = "cl_proxyaddr", .fallback = "", .kind = ge::console::CvarKind::text},
                   &chain);
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  con.execute("sb_findroutes 1");
  sm::Host host{.console = &con};
  menu.servers().game.query = {toy_status, route_reply, nullptr, nullptr};
  menu.servers().game.routes = {route_is_forwarder, route_ask, route_read};
  menu.servers().game.list_net = &browser;
  menu.servers().game.forwarder_net = &routes;
  menu.servers().game.lan_first = 27500;
  menu.servers().game.lan_last = 27500;
  con.execute("menu_servers");
  int64_t now = 0;
  uint8_t buf[64];
  gn::Address from;
  const auto run = [&](const ge::ui::MenuInput& in) {
    now += 16000;
    gn::sim_advance(net, now);
    while (gn::transport_receive(far, buf, sizeof buf, from, now) >= 0)
      gn::transport_send(far, from, reinterpret_cast<const uint8_t*>("!far"), 4, now);
    while (gn::transport_receive(hop, buf, sizeof buf, from, now) >= 0) {
      if (buf[0] == '?')
        gn::transport_send(hop, from, reinterpret_cast<const uint8_t*>("!hop"), 4, now);
      else if (buf[0] == 'A')
        gn::transport_send(hop, from, reinterpret_cast<const uint8_t*>("R"), 1, now);
    }
    menu.update(in, false, host, 0.016);
  };
  const sm::ServersPage& page = menu.servers();
  const auto routed = [&] {
    return std::ranges::any_of(page.rows(), [&](int r) { return page.route_to(r).has_value(); });
  };
  for (int i = 0; i < 400 && !routed(); i++) run({});
  CHECK(routed());
  int far_index = -1, far_row = -1;
  for (size_t i = 0; i < page.list().entries.size(); i++)
    if (page.list().entries[i].info.name == "far") far_index = static_cast<int>(i);
  for (size_t r = 0; r < page.rows().size(); r++)
    if (page.rows()[r] == far_index) far_row = static_cast<int>(r);
  CHECK(far_index >= 0 && far_row >= 0 && page.rows().size() == 2);
  const ge::forward::Route r = page.route_to(far_index).value_or(ge::forward::Route{});
  CHECK(r.found && r.forwarders.size() == 1 && r.forwarders[0] == gn::sim_address(6, 27500));
  CHECK(r.ping_ms < r.direct_ms);
  // A join from the page goes through the forwarder: cl_proxyaddr names it, connect the server.
  ge::ui::MenuInput down;
  down.down = true;
  while (page.selected() != far_row) run(down);
  ge::ui::MenuInput accept;
  accept.accept = true;
  run(accept);
  con.run();
  CHECK(joined == "sim:7:27500");
  CHECK(chain == "sim:6:27500");
}

// C arranges the columns: ENTER hides one, RIGHT moves it, and the setting keeps what was chosen.
// LEFT and RIGHT sort the list again once ESC has closed the arranging, not the page.
TEST(join_a_game_s_columns_are_arranged_and_kept_in_a_setting) {
  ge::console::Console con;
  sm::ServersPage page;
  page.attach(con);
  const auto shown = [&page] {
    std::vector<int> out;
    for (const sm::ListColumnRow& c : page.columns().rows())
      if (c.shown) out.push_back(c.column);
    return out;
  };
  using C = sm::ServerColumn;
  CHECK((shown() == std::vector<int>{C::name, C::map, C::mode, C::players, C::ping}));
  const std::string sort = con.cvars().value_of("sb_sortservers").value_or("");
  MenuInput c, right, accept, back;
  c.letter = 'c', right.right = true, accept.accept = true, back.back = true;
  page.input(c);
  CHECK(page.columns().up());
  page.input(right);   // the name after the map
  page.input(accept);  // and hidden
  CHECK((shown() == std::vector<int>{C::map, C::mode, C::players, C::ping}));
  CHECK(con.cvars().value_of("sb_sortservers") == sort);
  CHECK(page.input(back) == ge::serverlist::BrowserResult::none && !page.columns().up());
  CHECK(con.cvars().value_of("sb_columns") == "map mode players ping");
  con.execute("sb_columns \"ping name\"");
  CHECK((shown() == std::vector<int>{C::ping, C::name}));
}

// The keys around the list: the search row, a search kept under a number, a favourite, the filters'
// panel and a server looked at. The list itself is the engine's (browser_server_browser_test).
TEST(join_a_game_searches_keeps_a_search_and_looks_at_a_server) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport server[3], browser;
  for (uint32_t k = 0; k < 3; k++)
    gn::open_sim_transport(server[k], net, gn::sim_address(5 + k, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  ge::console::Console con;
  std::string connected;
  con.add_command("connect", "",
                  [&](ge::console::Console&, const ge::console::Args& a) { connected = a[1]; });
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  sm::ServersPage& page = menu.servers();
  page.game.query = {toy_status, toy_reply, nullptr, nullptr};
  page.game.list_net = &browser;
  page.game.lan_first = page.game.lan_last = 27500;
  con.execute("menu_servers");
  int64_t now = 0;
  uint8_t buf[64];
  gn::Address from;
  const auto run = [&](const ge::ui::MenuInput& in) {
    now += 16000;
    gn::sim_advance(net, now);
    for (int k = 0; k < 3; k++)
      while (gn::transport_receive(server[k], buf, sizeof buf, from, now) >= 0) {
        const char* names[] = {"!full", "!empty", "!far"};
        gn::transport_send(server[k], from, reinterpret_cast<const uint8_t*>(names[k]),
                           std::strlen(names[k]), now);
      }
    menu.update(in, false, host, 0.016);
  };
  for (int i = 0; i < 90; i++) run({});
  CHECK(page.rows().size() == 3);
  const auto key = [&](char c) {
    ge::ui::MenuInput in;
    in.letter = c;
    run(in);
  };
  const auto type = [&](const char* text) {
    ge::ui::MenuInput in;
    in.typed = text;
    run(in);
  };
  ge::ui::MenuInput accept, down, back;
  accept.accept = true;
  down.down = true;
  back.back = true;
  const auto name_at = [&](size_t row) {
    return page.list().entries[static_cast<size_t>(page.rows()[row])].info.name;
  };
  // F: the letters are words now, the menu's own keys among them.
  key('f');
  CHECK(page.wants_text() && menu.wants_text());
  type("empty");
  CHECK(page.search() == "empty" && page.rows().size() == 1 && name_at(0) == "empty");
  run(down);
  CHECK(!page.wants_text() && page.search() == "empty");
  // K keeps the words under the first free number, 3 beside the two the game starts with; V shows
  // them among the filters; the number turns them on and off.
  key('k');
  CHECK(page.saved_filters()[2].words == "empty" && !page.saved_filters()[2].on);
  key('v');
  CHECK(page.filtering() && !page.filter_rows().empty());
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
    ge::ui::DrawList dl;
    dl.begin(w, h);
    menu.draw(dl, w, h, 0);
    for (const std::string& p : menu.problems()) CHECK_MSG(false, p);
  }
  key('v');
  CHECK(!page.filtering());
  key('f');
  run(back);
  CHECK(!page.wants_text() && page.search().empty() && page.rows().size() == 3);
  key('3');
  CHECK(page.rows().size() == 1 && page.saved_filters()[2].on);
  key('3');
  CHECK(page.rows().size() == 3 && !page.saved_filters()[2].on);
  // L: a favourite stands first, whatever the sort.
  while (page.picked() >= 0 && name_at(static_cast<size_t>(page.selected())) != "far") run(down);
  key('l');
  run({});
  CHECK(name_at(0) == "far" && page.is_favourite(page.rows()[0]));
  // SPACE: a server over the window, in bounds at a desk's size and a phone's; ENTER joins it.
  key(' ');
  CHECK(page.previewing());
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
    ge::ui::DrawList dl;
    dl.begin(w, h);
    menu.draw(dl, w, h, 0);
    for (const std::string& p : menu.problems()) CHECK_MSG(false, p);
  }
  // LEFT and RIGHT look at the server before or after, UP and DOWN stay on this one's players, and
  // SPACE goes back to the list as ESC does.
  const auto looked_at = [&] { return std::string(name_at(static_cast<size_t>(page.selected()))); };
  const std::string first = looked_at();
  ge::ui::MenuInput left, right;
  left.left = right.right = true;
  run(down);
  CHECK(page.previewing() && looked_at() == first);
  run(right);
  CHECK(page.previewing() && looked_at() != first);
  run(left);
  CHECK(page.previewing() && looked_at() == first);
  key(' ');
  CHECK(!page.previewing() && menu.in_servers());
  key(' ');
  run(back);
  CHECK(!page.previewing() && menu.in_servers());
  key(' ');
  run(accept);
  con.run();
  CHECK_MSG(!connected.empty() && !menu.open(), connected + (menu.open() ? ", still open" : ""));
  // T: to watch. A server that takes no spectators says so and stays on the page; one that does is
  // joined to watch.
  connected.clear();
  std::string watched;
  con.add_command("observe_it", "",
                  [&](ge::console::Console&, const ge::console::Args& a) { watched = a[1]; });
  page.game.watch = [](const gn::ServerInfo& info, const gn::Address& at) {
    return info.name == "far" ? "observe_it " + gn::to_string(at) : std::string();
  };
  con.execute("menu_servers");
  for (int i = 0; i < 90; i++) run({});
  while (page.picked() >= 0 && name_at(static_cast<size_t>(page.selected())) == "far") run(down);
  key('t');
  con.run();
  CHECK(menu.in_servers() && watched.empty() && page.said() == "It takes no spectators.");
  run(down);
  CHECK(page.said().empty());
  ge::ui::MenuInput up;
  up.up = true;
  for (int i = 0; i < 4 && name_at(static_cast<size_t>(page.selected())) != "far"; i++) run(up);
  key('t');
  con.run();
  CHECK_MSG(!watched.empty() && !menu.open(), page.said());
  // J: the best server the list leaves, joined at once.
  connected.clear();
  con.execute("menu_servers");
  for (int i = 0; i < 90; i++) run({});
  key('j');
  for (int i = 0; i < 90 && connected.empty(); i++) {
    run({});
    con.run();
  }
  CHECK_MSG(!connected.empty() && !menu.open(), page.note());
}

TEST(join_a_game_s_preview_opens_with_a_known_server_s_last_scores) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport server, browser;
  gn::open_sim_transport(server, net, gn::sim_address(5, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  ge::console::Console con;
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  sm::ServersPage& page = menu.servers();
  page.game.query = {toy_status, toy_reply, nullptr, nullptr};
  page.game.list_net = &browser;
  page.game.lan_first = page.game.lan_last = 27500;
  int64_t clock_s = 1'000'000;
  page.game.unix_now = [&clock_s] { return clock_s; };
  std::string asked_map, on_board;
  page.preview.picture = [&](const std::string& map) -> const ge::ui::Image* {
    asked_map = map;
    return nullptr;
  };
  page.preview.board = [&](ge::ui::DrawList&, const gn::Status& s, const ge::ui::Rect&) {
    on_board = s.name;
    return true;
  };
  bool up = true;
  int64_t now = 0;
  uint8_t buf[64];
  gn::Address from;
  const auto run = [&](const ge::ui::MenuInput& in) {
    now += 16000;
    gn::sim_advance(net, now);
    while (gn::transport_receive(server, buf, sizeof buf, from, now) >= 0)
      if (up) gn::transport_send(server, from, reinterpret_cast<const uint8_t*>("!home"), 5, now);
    menu.update(in, false, host, 0.016);
  };
  const auto draw = [&] {
    ge::ui::DrawList dl;
    dl.begin(1280, 720);
    menu.draw(dl, 1280, 720, 0);
  };
  con.execute("menu_servers");
  for (int i = 0; i < 60; i++) run({});
  CHECK(page.rows().size() == 1);
  draw();  // the list asks for the picture ahead of SPACE
  CHECK(asked_map == "keep" && on_board.empty());
  // An hour later the server has not answered yet: its last scores stand, said to be old.
  ge::ui::MenuInput back, space;
  back.back = true;
  space.letter = ' ', space.accept = true;  // as `menu_press space` gives it: a look, no join
  run(back);
  CHECK(!menu.in_servers());
  clock_s += 3600;
  up = false;
  con.execute("menu_servers");
  run({});
  CHECK(page.rows().size() == 1 && page.stale(page.rows()[0]));
  run(space);
  draw();
  CHECK(page.previewing() && on_board == "home");
}

TEST(join_a_game_without_a_protocol_says_so) {
  ge::console::Console con;
  con.add_command("connect", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  con.execute("menu_servers");
  menu.update({}, false, host, 0.016);
  CHECK(menu.in_servers());
  CHECK(!menu.servers().note().empty());
  ge::ui::DrawList dl;
  dl.begin(1280, 720);
  menu.draw(dl, 1280, 720, 0);
  CHECK(menu.problems().empty());
  ge::ui::MenuInput back;
  back.back = true;
  menu.update(back, false, host, 0.016);
  CHECK(!menu.in_servers());
  CHECK(menu.open());
}

TEST(servers_page_reads_web_lists) {
  namespace gn = ge::net;
  gn::TcpListener web;
  std::string err;
  if (!gn::tcp_listen(web, gn::loopback_v4(0), &err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  const std::string base = "http://127.0.0.1:" + std::to_string(web.local.port);
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport browser;
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  ge::console::Console con;
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &con};
  menu.servers().game.query = {toy_status, toy_reply, nullptr, nullptr};
  menu.servers().game.list_net = &browser;
  menu.servers().game.lan_first = 27500;
  menu.servers().game.lan_last = 27500;
  con.execute("sb_lan 0");
  con.execute("sb_masters \"+" + base + "/bin " + base + "/text " + base + "/gone +3" + base +
              "/bad\"");
  con.execute("menu_servers");
  const auto printed = [&con](const std::string& line) {
    return std::find(con.output().begin(), con.output().end(), line) != con.output().end();
  };
  std::vector<gn::TcpStream> streams;
  std::vector<std::string> asked;
  const std::string bin("\x0a\x00\x00\x01\x6d\x46\x0a\x00\x00\x02\x6d\x47\x0a", 13);
  int64_t now = 0;
  for (int i = 0; i < 2000; i++) {
    for (gn::TcpStream in; gn::tcp_accept(web, in); in = {}) streams.push_back(in);
    for (gn::TcpStream& t : streams) {
      if (t.handle == -1) continue;
      gn::tcp_pump(t);
      std::vector<uint8_t> got;
      gn::tcp_take_bytes(t, got);
      const std::string req(got.begin(), got.end());
      if (req.find("\r\n\r\n") == std::string::npos) continue;
      const std::string path = req.substr(4, req.find(' ', 4) - 4);
      asked.push_back(path);
      const std::string body = path == "/bin" ? bin : path == "/text" ? "10.0.0.3:27910\n\n" : "";
      const std::string reply = (path == "/gone" ? std::string("HTTP/1.1 404 Not Found\r\n")
                                                 : std::string("HTTP/1.1 200 OK\r\n")) +
                                "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" +
                                body;
      gn::tcp_send_bytes(t, reinterpret_cast<const uint8_t*>(reply.data()), reply.size());
      for (int k = 0; k < 100000 && !t.out.empty(); ++k) gn::tcp_pump(t);
      gn::tcp_close(t);
    }
    now += 16000;
    gn::sim_advance(net, now);
    menu.update({}, false, host, 0.016);
  }
  CHECK(asked.size() == 3);
  std::vector<std::string> listed;
  for (const gn::ServerEntry& e : menu.servers().list().entries)
    listed.push_back(gn::to_string(e.address));
  std::sort(listed.begin(), listed.end());
  CHECK(listed == (std::vector<std::string>{"10.0.0.1:27974", "10.0.0.2:27975", "10.0.0.3:27910"}));
  CHECK(printed("[HTTP] Failed to fetch '" + base + "/gone': 404 Not Found"));
  CHECK(printed("Ignoring invalid master URL: +3" + base + "/bad"));
  for (gn::TcpStream& t : streams) gn::tcp_close(t);
  gn::tcp_close_listener(web);
}

TEST(q2_browse_rows_open_the_browser_on_their_own_sources) {
  namespace gn = ge::net;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  // Three servers: one in the address book, one in the game's servers.lst, one only in sb_servers.
  gn::Transport server[3], browser;
  for (uint32_t k = 0; k < 3; k++)
    gn::open_sim_transport(server[k], net, gn::sim_address(5 + k, 27500));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  const std::string listed = gn::to_string(gn::sim_address(6, 27500)) + "\n";
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"servers.lst", std::vector<uint8_t>(listed.begin(), listed.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq2", &error), error);

  ge::console::Console con;
  con.add_command("connect", "", [](ge::console::Console&, const ge::console::Args&) {});
  con.cvars().add({.name = "adr0",
                   .fallback = gn::to_string(gn::sim_address(5, 27500)),
                   .kind = ge::console::CvarKind::text});
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  const sm::MenuTable& table = menu.set_table(sm::q2_menu(), &sp);
  sm::Host host{.console = &con, .table = &table};
  menu.servers().game.query = {toy_status, toy_reply, nullptr, nullptr};
  menu.servers().game.list_net = &browser;
  menu.servers().game.lan_first = 27500;
  menu.servers().game.lan_last = 27500;
  con.execute("sb_servers " + gn::to_string(gn::sim_address(7, 27500)));
  con.run();
  int64_t now = 0;
  uint8_t buf[64];
  gn::Address from;
  const auto run = [&] {
    now += 16000;
    gn::sim_advance(net, now);
    for (int k = 0; k < 3; k++)
      while (gn::transport_receive(server[k], buf, sizeof buf, from, now) >= 0) {
        const char* names[] = {"!book", "!listed", "!mine"};
        gn::transport_send(server[k], from, reinterpret_cast<const uint8_t*>(names[k]),
                           std::strlen(names[k]), now);
      }
    menu.update({}, false, host, 0.016);
  };
  const auto shown = [&] {
    std::vector<std::string> out;
    for (int r : menu.servers().rows())
      out.push_back(menu.servers().list().entries[static_cast<size_t>(r)].info.name);
    std::sort(out.begin(), out.end());
    return out;
  };
  // MULTIPLAYER's more... page's rows: the web list, and the address book, servers.lst and the LAN.
  const sm::Entry* book = sm::find_entry("multimore", "book", table);
  CHECK(book != nullptr && sm::find_entry("multimore", "q2servers", table) != nullptr &&
        sm::find_entry("game", "q2servers", table) != nullptr);
  if (book == nullptr) return;
  CHECK(book->line == R"(pushmenu servers "favorites://" "file:///servers.lst" "broadcast://")");
  // Those sources without the LAN (every server here would answer it), and a word it cannot use.
  con.execute("sb_lan 0");
  con.execute(R"(pushmenu servers "favorites://" "file:///servers.lst" nowhere)");
  con.run();
  for (int i = 0; i < 90; i++) run();
  CHECK(shown() == (std::vector<std::string>{"book", "listed"}));
  CHECK(std::find(con.output().begin(), con.output().end(),
                  "Ignoring invalid master URL: nowhere") != con.output().end());
  // The menu's own row afterwards: the configured places again, and nothing of that one visit.
  menu.hide();
  con.execute("menu_servers");
  con.run();
  for (int i = 0; i < 90; i++) run();
  CHECK(shown() == (std::vector<std::string>{"book", "mine"}));
}

// The RULESET row on OPTIONS offers exactly the loaded game's book, in its order.
