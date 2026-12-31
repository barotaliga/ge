// LAB `se-browser`: THE SERVER BROWSER (MULTIPLAYER ▸ JOIN A GAME, menu/servers_page.hpp over the
// engine's server list, net/server_list.hpp) finding real servers. Seven of the game's own
// dedicated servers (games/q1/net/qw_game.hpp on the engine's server core) run on the simulated
// network, each on its own map, rules and link: two on the LAN, three a classic master lists, one
// that announces itself to our hub's master (`sv_master`, read through `sb_hubmasters`), one only
// the player names (`sb_servers`); the classic master also lists one that is not running. Classic
// clients join them first, so the status queries see players. Then the menu opens on the browser
// (`menu_servers`), the way a player opens it, and the same presses walk it:
//
//   refreshing  the first moments: the LAN's answers in, the internet's still coming
//   ping        every server in, sorted by ping; the selection's facts and players at the foot
//   players     RIGHT and D: sorted by players, the busiest first (sb_sortservers)
//   locked      DOWN to the server that wants a password: its `*`
//   hide-full-empty  F and E: the full and the empty servers hidden (sb_hidefull, sb_hideempty)
//   ping-bound  P: servers over 50 ms hidden too (sb_maxping)
//   team-only   M to TEAM: one mode (sb_mode)
//   columns     the address, game folder, frag and time limits shown, sorted by map (sb_show*)
//   info-filter the 8-slot servers hidden (sb_info_filter), the foot's lines off (sb_status)
//   routes      a forwarder listed, asked whom it reaches (sb_findroutes): a route's ping
//   empty       the LAN off and no master named: what the page says
//
// and ENTER on a server runs `connect <its address>` on the console (checked). Every layout is
// held to the page's problems check. With `--basedir` the servers play that install's maps (a
// classic pack's: the pictures stay private), else the game's built-in arena; `--backdrop` draws
// the page over a picture (a frame of the game, as the menu draws over the darkened world).
//
// ge:summary Lab: the server browser listing real servers: LAN, master, named, sorts, join
// ge:keywords lab se-browser server-browser servers status-query master-server lan ping sort
// ge:keywords join connect menu_servers players mode map viewports filter sb_hidefull sb_mode
// ge:keywords sb_findroutes forwarder route pingstatus
// ge:skill net ui labs
// ge:test tests/net_server_list_test.cpp tests/shooters_edge_qw_browse_test.cpp
#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/games/q1/net/qw_browse.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/labs/viewports.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace se = shooters_edge::net;
namespace sm = shooters_edge::menu;
namespace ui = ge::ui;

constexpr uint16_t kLanPort = 27500, kNetPort = 27510, kMasterPort = 27000;
constexpr uint32_t kBrowser = 1, kMaster = 60, kHub = 61;  // the classic master, our hub's

struct Plan {
  const char* name;
  const char* map;  // with --basedir
  int teamplay;
  int maxclients;
  int clients;  // classic clients that join it
  double latency_ms;
  uint32_t node;
  bool lan, listed, named;
  bool beats;  // announces itself to our hub's master (sv_master), not the classic one
  const char* password;
};

// The evening's servers. The maps are the first episode's, which the shareware pack holds.
constexpr Plan kPlans[] = {
    {"Friday night 4on4", "e1m2", 2, 8, 6, 2, 10, true, false, false, false, ""},
    {"Office LAN", "e1m1", 0, 8, 1, 1, 11, true, false, false, false, ""},
    {"Duel corner", "e1m5", 0, 2, 2, 22, 20, false, true, false, false, ""},
    {"Newcomers welcome", "e1m3", 0, 16, 3, 38, 21, false, true, false, false, ""},
    {"Late night slipgate", "e1m7", 0, 12, 0, 64, 22, false, false, false, true, ""},
    {"Clan practice", "e1m4", 2, 8, 2, 30, 23, false, true, false, false, "letmein"},
    {"Home of the brave", "e1m6", 1, 10, 1, 15, 30, false, false, true, false, ""},
};
constexpr uint32_t kSilent = 25;  // listed by the master, not running
// A forwarder the master lists once the routes shot asks for it: 3 ms from the player, it
// reaches the duel server in 10 ms and the clan's in 20 (its `pingstatus`).
constexpr uint32_t kForwarder = 40;
constexpr std::pair<uint32_t, int> kForwarderReach[] = {{20, 10}, {23, 20}};

struct Box {
  std::unique_ptr<gn::Transport> port;
  gs::Server server;
  std::vector<std::unique_ptr<gn::Transport>> ct;
  std::vector<std::unique_ptr<se::QwClientEnd>> ends;
};

struct Evening {
  gn::SimNetwork net = gn::make_sim_network(7, gn::LinkConditions{});
  std::vector<std::unique_ptr<Box>> boxes;
  gn::Transport master;
  gn::Transport hub_port;
  gn::Master hub;  // our own master (net/master.hpp), the one `beats` servers announce to
  gn::Transport browser;
  gn::Transport routes;  // the browser's socket for the forwarders' asks
  gn::Transport fwd;
  bool forwarder = false;  // listed by the master
  std::string error;
  double frame_s = 1.0 / 77;
  int64_t now_us = 0;

  bool open(const std::string& basedir) {
    gn::open_sim_transport(master, net, gn::sim_address(kMaster, kMasterPort));
    gn::open_sim_transport(hub_port, net, gn::sim_address(kHub, gn::kMasterPort));
    gn::master_init(hub, gn::MasterConfig{}, hub_port);
    gn::open_sim_transport(browser, net, gn::sim_address(kBrowser, 27001));
    gn::open_sim_transport(routes, net, gn::sim_address(kBrowser, 27002));
    gn::open_sim_transport(fwd, net, gn::sim_address(kForwarder, kNetPort));
    {
      gn::LinkConditions near;
      near.latency_ms = 3;
      gn::sim_set_path(net, kBrowser, kForwarder, near);
    }
    for (const Plan& p : kPlans) {
      gn::LinkConditions lc;
      lc.latency_ms = p.latency_ms;
      gn::sim_set_path(net, kBrowser, p.node, lc);
      auto b = std::make_unique<Box>();
      b->port = std::make_unique<gn::Transport>();
      gn::open_sim_transport(*b->port, net, gn::sim_address(p.node, p.lan ? kLanPort : kNetPort));
      gs::ServerConfig c;
      c.hostname = p.name;
      c.map = basedir.empty() ? "arena" : p.map;
      if (!basedir.empty()) c.root = basedir;
      c.maxclients = p.maxclients;
      c.password = p.password;
      c.seed = p.node;
      if (p.teamplay != 0) c.rules["teamplay"] = std::to_string(p.teamplay);
      if (p.beats)
        c.masters = "sim:" + std::to_string(kHub) + ":" + std::to_string(gn::kMasterPort);
      if (!gs::server_open(b->server, se::qw_game(), c, b->port.get(), nullptr, error)) {
        error = std::string(p.name) + ": " + error;
        return false;
      }
      frame_s = b->server.frame_s;
      for (int i = 0; i < p.clients; i++) {
        const uint32_t node = p.node * 10 + static_cast<uint32_t>(i) + 100;
        b->ct.push_back(std::make_unique<gn::Transport>());
        gn::open_sim_transport(*b->ct.back(), net, gn::sim_address(node, 27001));
        b->ends.push_back(std::make_unique<se::QwClientEnd>());
        se::ClientConfig cc;
        static constexpr const char* kNames[] = {"Vex", "Moss", "Rook", "Tally", "Juno", "Brisk"};
        cc.name = kNames[static_cast<size_t>(i) % 6];
        cc.files = {"skins/base.pcx"};
        cc.seed = static_cast<int>(node);
        cc.qport = static_cast<uint16_t>(node);
        cc.password = p.password;
        if (p.teamplay != 0) cc.team = i % 2 ? "blue" : "red";
        if (!basedir.empty()) {
          auto files = std::make_shared<shooters_edge::client::SearchPath>();
          auto mounted = std::make_shared<std::string>();
          // A callback held in a std::function: what it throws (a string out of memory)
          // reaches its caller, as any call's does.
          // NOLINTNEXTLINE(bugprone-exception-escape)
          cc.read_file = [basedir, files, mounted](const std::string& gamedir,
                                                   const std::string& path) {
            std::vector<uint8_t> store;
            if (*mounted != gamedir) {
              std::string why;
              *files = {};
              if (!shooters_edge::client::open_game_dir(basedir, gamedir, *files, why))
                return store;
              *mounted = gamedir;
            }
            const std::span<const uint8_t> got =
                shooters_edge::client::find_file(*files, path, store);
            return std::vector<uint8_t>(got.begin(), got.end());
          };
        }
        se::client_start(*b->ends.back(), *b->ct.back(),
                         gn::sim_address(p.node, p.lan ? kLanPort : kNetPort), cc, 0);
      }
      boxes.push_back(std::move(b));
    }
    return true;
  }

  // The master: `c` asked, the listed servers' addresses answered (the silent one too).
  void master_frame() {
    uint8_t buf[256];
    gn::Address from;
    while (gn::transport_receive(master, buf, sizeof buf, from, now_us) >= 0) {
      if (buf[0] != 'c') continue;
      std::vector<uint8_t> r = {0xff, 0xff, 0xff, 0xff, 'd', '\n'};
      auto add = [&](uint32_t node) {
        uint8_t ip[4];
        gn::sim_to_ipv4(gn::sim_address(node, kNetPort), ip);
        r.insert(r.end(), ip, ip + 4);
        r.push_back(static_cast<uint8_t>(kNetPort >> 8));
        r.push_back(static_cast<uint8_t>(kNetPort & 0xff));
      };
      for (const Plan& p : kPlans)
        if (p.listed) add(p.node);
      add(kSilent);
      if (forwarder) add(kForwarder);
      gn::transport_send(master, from, r.data(), r.size(), now_us);
    }
  }

  // The forwarder: its status (a `*version` of qwfwd) and its `pingstatus`.
  void forwarder_frame() {
    uint8_t buf[256];
    gn::Address from;
    int n;
    while ((n = gn::transport_receive(fwd, buf, sizeof buf, from, now_us)) >= 0) {
      const std::string ask(reinterpret_cast<const char*>(buf) + 4,
                            static_cast<size_t>(std::max(0, n - 4)));
      std::string r = "\xff\xff\xff\xffn";
      if (ask.rfind("pingstatus", 0) == 0) {
        for (const auto& [node, ping] : kForwarderReach) {
          uint8_t ip[4];
          gn::sim_to_ipv4(gn::sim_address(node, kNetPort), ip);
          r.append(reinterpret_cast<const char*>(ip), 4);
          r.push_back(static_cast<char>(kNetPort & 0xff));
          r.push_back(static_cast<char>(kNetPort >> 8));
          r.push_back(static_cast<char>(ping & 0xff));
          r.push_back(static_cast<char>(ping >> 8));
        }
      } else if (ask.rfind("status", 0) == 0) {
        r += "\\*version\\qwfwd 1.2\\hostname\\Forwarder in town\\maxclients\\128\n";
      } else {
        continue;
      }
      gn::transport_send(fwd, from, reinterpret_cast<const uint8_t*>(r.data()), r.size(), now_us);
    }
  }

  void frame() {
    gn::sim_advance(net, now_us);
    master_frame();
    forwarder_frame();
    gn::master_update(hub, now_us);
    for (auto& b : boxes) {
      for (auto& e : b->ends) se::client_tick(*e, now_us);
      gs::server_frame(b->server);
    }
    now_us = boxes.front()->server.now_us;
  }
};

using shooters_edge::labs::parse_viewports;
using shooters_edge::labs::Viewport;

// The picture under the page: the backdrop scaled to cover the screen, or a dark wall.
ui::Image under(const std::optional<gl::Picture>& backdrop, int w, int h) {
  ui::Image img = ui::make_image(w, h, ui::hex(0x1a1714));
  if (!backdrop || backdrop->width <= 0) return img;
  const double sx = static_cast<double>(backdrop->width) / w;
  const double sy = static_cast<double>(backdrop->height) / h;
  const double s = std::min(sx, sy);
  const double ox = (backdrop->width - w * s) * 0.5, oy = (backdrop->height - h * s) * 0.5;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const int bx = std::clamp(static_cast<int>(ox + (x + 0.5) * s), 0, backdrop->width - 1);
      const int by = std::clamp(static_cast<int>(oy + (y + 0.5) * s), 0, backdrop->height - 1);
      const size_t src = (static_cast<size_t>(by) * static_cast<size_t>(backdrop->width) +
                          static_cast<size_t>(bx)) *
                         4;
      const size_t dst =
          (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
      for (int k = 0; k < 4; k++)
        img.rgba[dst + static_cast<size_t>(k)] = backdrop->rgba[src + static_cast<size_t>(k)];
    }
  return img;
}

gl::Picture picture_of(ui::Image img) {
  gl::Picture p;
  p.width = img.width, p.height = img.height, p.rgba = std::move(img.rgba);
  return p;
}

struct Game {
  ge::console::Console con;
  sm::GameMenu menu;
  sm::Host host;
  std::string connected;
  Game() {
    con.add_command("connect", "", [this](ge::console::Console&, const ge::console::Args& a) {
      connected = a.size() > 1 ? a[1] : "";
    });
    menu.add_cvars(con);
    con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
    host = {.console = &con};
  }
};

// The first game's menu pictures: the install's, or the fixture's where none is given.
std::optional<sm::ClassicArt> classic_art(const std::string& basedir, std::string& error) {
  shooters_edge::client::SearchPath files;
  if (!basedir.empty() && !shooters_edge::client::open_game_dir(basedir, "id1", files, error))
    return std::nullopt;
  const auto fixture = sm::q1_menu_fixture_files();
  const sm::FindFile find = [&](std::string_view p,
                                std::vector<uint8_t>& store) -> std::span<const uint8_t> {
    if (!basedir.empty()) return shooters_edge::client::find_file(files, p, store);
    const auto it = fixture.find(p);
    return it == fixture.end() ? std::span<const uint8_t>{} : std::span<const uint8_t>(it->second);
  };
  sm::ClassicArt art;
  if (!sm::load_q1_menu_art(find, &art, &error)) return std::nullopt;
  return art;
}

// One screen size, in the engine's own look or in the first game's letters.
struct Walk {
  Viewport v;
  bool classic = false;
  std::string name() const { return v.name() + (classic ? "-classic" : ""); }
};

void run(gl::Lab& lab) {
  const std::vector<Viewport> viewports = parse_viewports(lab.arg("viewports"));
  if (viewports.empty()) {
    lab.fail("--viewports=" + lab.arg("viewports") + " named no WxH size",
             "run make lab LAB=se-browser ARGS=--viewports=1280x720,390x844");
    return;
  }
  std::optional<gl::Picture> backdrop;
  if (!lab.arg("backdrop").empty()) {
    backdrop = gl::read_png(lab.arg("backdrop"));
    if (!backdrop)
      lab.fail("--backdrop=" + lab.arg("backdrop") + " did not read as a PNG",
               "next: give a PNG file (a frame of the game, from the se-client lab)");
  }
  const double warm = lab.arg_num("warm");
  int problems = 0;
  bool table_done = false;
  std::vector<Walk> walks;
  walks.reserve(viewports.size() * 2);
  for (const Viewport& v : viewports) walks.push_back({v});
  for (const Viewport& v : viewports) walks.push_back({v, true});
  for (const Walk& walk : walks) {
    const Viewport& v = walk.v;
    Evening ev;
    if (!ev.open(lab.arg("basedir"))) {
      lab.fail("a server did not open: " + ev.error,
               "check --basedir names a folder holding id1/pak0.pak with the plan's maps, or "
               "drop it for the built-in arena; skill: net.");
      return;
    }
    while (static_cast<double>(ev.now_us) * 1e-6 < warm) ev.frame();
    Game g;
    if (walk.classic) {
      std::string error;
      std::optional<sm::ClassicArt> art = classic_art(lab.arg("basedir"), error);
      if (!art) {
        lab.fail(
            "the menu's classic pictures did not load: " + error,
            "see q1_menu_fixture_files in games/shooters_edge/games/q1/menu/q1_menu_art.cpp, or "
            "give --basedir a folder holding id1/pak0.pak. Skill: ui.");
        return;
      }
      g.host.table = &g.menu.set_table(sm::q1_menu());
      g.menu.set_art(std::move(*art));
    }
    g.menu.servers().game.query = se::qw_query();
    g.menu.servers().game.list_net = &ev.browser;
    g.menu.servers().game.routes = se::qw_route_query();
    g.menu.servers().game.forwarder_net = &ev.routes;
    g.menu.servers().game.lan_first = kLanPort;
    g.menu.servers().game.lan_last = kLanPort;
    g.con.execute("sb_masters sim:" + std::to_string(kMaster) + ":" + std::to_string(kMasterPort));
    g.con.execute("sb_hubmasters sim:" + std::to_string(kHub) + ":" +
                  std::to_string(gn::kMasterPort));
    g.con.execute("sb_servers sim:30:" + std::to_string(kNetPort));
    g.con.execute("menu_servers");
    const auto step = [&](const ui::MenuInput& in) {
      ev.frame();
      g.menu.update(in, false, g.host, ev.frame_s);
    };
    const auto settle = [&](double seconds) {
      const int64_t until = ev.now_us + static_cast<int64_t>(seconds * 1e6);
      while (ev.now_us < until) step({});
    };
    step({});
    if (!g.menu.in_servers()) {
      lab.fail("menu_servers did not open the server browser",
               "check GameMenu::show in games/shooters_edge/menu/game_menu.cpp. Skill: ui.");
      return;
    }
    const sm::ServersPage& page = g.menu.servers();
    const auto snap = [&](const std::string& id, const std::string& title,
                          const std::string& caption, const std::string& look_for) {
      ui::DrawList dl;
      dl.begin(v.w, v.h);
      g.menu.draw(dl, v.w, v.h, 0);
      for (const std::string& p : g.menu.problems()) {
        problems++;
        std::string what = walk.name();
        what += ", ";
        what += id;
        what += ": ";
        what += p;
        lab.fail(what,
                 "shorten the words in games/shooters_edge/menu/servers_page.cpp or fix its "
                 "layout; rerun `make lab LAB=se-browser`. Skill: ui.");
      }
      ui::Image img = under(backdrop, v.w, v.h);
      ui::render(dl, img);
      lab.shot({id + "-" + walk.name(),
                title + " AT " + v.name(),
                caption,
                look_for,
                {{"viewport", v.name()},
                 {"look", walk.classic ? "classic" : "modern"},
                 {"answered", std::to_string(gn::server_list_answered(page.list()))},
                 {"asked", std::to_string(page.list().entries.size())},
                 {"sort", page.sort_words()}}},
               picture_of(std::move(img)));
    };
    settle(0.05);
    snap("refreshing", "THE FIRST MOMENTS",
         "MULTIPLAYER > JOIN A GAME just opened: the LAN's two servers answered the broadcast "
         "at once; the master's list and the internet's servers are still on their way.",
         "two rows, REFRESHING in the title row");
    settle(4.0);
    const gn::ServerList& sl = page.list();
    snap("ping", "EVERY SERVER, SORTED BY PING",
         "Four seconds on: the LAN's two, the three the classic master listed, the one that "
         "announced itself to our hub's master (sb_hubmasters) and the one the player named, "
         "each queried and timed; the classic master's fourth address never answers. The "
         "selection's address, game and players by name at the foot.",
         "seven rows, the LAN's first; the mode, map, players over slots and ping in columns");
    ui::MenuInput right, down, accept;
    right.right = true;
    down.down = true;
    accept.accept = true;
    step(right);
    {
      ui::MenuInput turn;
      turn.letter = 'o';
      step(turn);
    }
    snap("players", "SORTED BY PLAYERS",
         "RIGHT puts players first in the sort (sb_sortservers 632), O turns it round (-632): "
         "the busiest first; the column's head lit.",
         "the 4on4 with six on top, the empty server last");
    // DOWN to the locked one.
    for (int i = 0; i < static_cast<int>(page.rows().size()); i++) {
      const gn::ServerEntry& e =
          sl.entries[static_cast<size_t>(page.rows()[static_cast<size_t>(page.selected())])];
      if (e.info.locked) break;
      step(down);
    }
    snap("locked", "A SERVER WITH A PASSWORD",
         "DOWN to the clan's practice server: its name marked with a * (it wants a password), "
         "its two players on their teams at the foot.",
         "the selected row starts with *");
    // The filters, each a key: U hides the full duel, E the empty server, M one mode, P a ping.
    const auto press = [&](char c) {
      ui::MenuInput in;
      in.letter = c;
      step(in);
    };
    const auto hidden_metric = [&](const std::string& key) {
      lab.metric(walk.name() + ".hidden." + key, page.hidden(), "servers");
    };
    press('u');
    press('e');
    hidden_metric("full-empty");
    snap("hide-full-empty", "FULL AND EMPTY SERVERS HIDDEN",
         "U, then E: the duel server with both slots taken and the late-night one nobody plays "
         "on leave the list; the title row says the filters are on and how many they hide.",
         "five rows, no 2 / 2 and no 0 / 12; NOT FULL OR EMPTY (2 HIDDEN) in the title row");
    press('p');
    hidden_metric("ping");
    snap("ping-bound", "A PING BOUND",
         "P: servers slower than 50 ms leave too, on top of the slots: the newcomers' server, "
         "the clan's practice and the home of the brave.",
         "every ping under 50; PING UNDER 50 in the title row");
    press('m');
    while (!page.mode_shown().empty() && page.mode_shown() != "team") press('m');
    hidden_metric("ping-team");
    snap("team-only", "ONE MODE",
         "M steps through the modes the servers answered with; at TEAM only the team games "
         "under 50 ms are left.",
         "the team servers alone, TEAM ONLY in the title row");
    // Every filter off again, from the console as a config would, for the join below.
    g.con.execute("sb_hidefull 0; sb_hideempty 0; sb_mode \"\"; sb_maxping 0");
    step({});
    // The columns a config turns on, a sort by map then players, and the info filter.
    g.con.execute(
        "sb_showaddress 1; sb_showgamedir 1; sb_showfraglimit 1; sb_showtimelimit 1; "
        "sb_sortservers 5-6");
    step({});
    snap("columns", "EVERY COLUMN, SORTED BY MAP",
         "sb_showaddress, sb_showgamedir, sb_showfraglimit and sb_showtimelimit add their "
         "columns; sb_sortservers 5-6 sorts by map, then the busiest first on each map. On a "
         "narrow screen the optional columns step aside for the name.",
         "ADDRESS, GAME, FL and TL columns; the maps A to Z");
    g.con.execute("sb_info_filter -maxclients=^8$; sb_status 0");
    step({});
    hidden_metric("info-filter");
    snap("info-filter", "THE INFO FILTER",
         "sb_info_filter -maxclients=^8$: the servers whose own settings say 8 slots leave, "
         "every other one stays; sb_status 0 drops the selected server's two lines at the foot.",
         "no n / 8 row, INFO FILTER in the title row, no facts at the foot");
    g.con.execute(
        "sb_info_filter \"\"; sb_status 1; sb_sortservers 32; sb_showaddress 0; "
        "sb_showgamedir 0; sb_showfraglimit 0; sb_showtimelimit 0");
    step({});
    // The table of what the browser read, and the metrics.
    if (!table_done) {
      table_done = true;
      gl::LabTable t{"the servers the browser read, by ping",
                     {"name", "mode", "map", "players", "ping", "found"},
                     {}};
      std::vector<int> rows;
      gn::server_list_view(sl, gn::ServerFilter{}, gn::ServerSort::ping, rows);
      for (int i : rows) {
        const gn::ServerEntry& e = sl.entries[static_cast<size_t>(i)];
        const std::string found = e.from & gn::kServerFromLan      ? "lan"
                                  : e.from & gn::kServerFromMaster ? "master"
                                                                   : "named";
        t.rows.push_back({e.info.name, e.info.mode, e.info.map,
                          std::to_string(e.info.players) + "/" + std::to_string(e.info.max_players),
                          std::to_string(e.ping_ms), found});
      }
      lab.table(std::move(t));
      lab.metric("servers.asked", static_cast<double>(sl.entries.size()), "servers");
      lab.metric("servers.answered", gn::server_list_answered(sl), "servers");
      lab.metric("master.addresses", static_cast<double>(sl.stats.master_addresses), "servers");
      lab.metric("hub.addresses", static_cast<double>(sl.stats.own_addresses), "servers");
      lab.metric("queries", static_cast<double>(sl.stats.queries), "datagrams");
      int players = 0;
      for (const gn::ServerEntry& e : sl.entries) players += e.info.players;
      lab.metric("players.listed", players, "players");
    }
    // The routes: the master lists a forwarder, sb_findroutes asks it whom it reaches and how
    // fast, and the clan's server is faster through it.
    ev.forwarder = true;
    g.con.execute("sb_findroutes 1");
    {
      ui::MenuInput again;
      again.refresh = true;  // R: the list again, the forwarder in it
      step(again);
    }
    settle(6.0);
    const auto routed = [&] {
      return std::ranges::any_of(page.rows(), [&](int r) { return page.route_to(r).has_value(); });
    };
    for (int i = 0; i < 40 && !routed(); i++) settle(0.25);
    for (int i = 0; i < static_cast<int>(page.rows().size()); i++) {
      const gn::ServerEntry& e =
          sl.entries[static_cast<size_t>(page.rows()[static_cast<size_t>(page.selected())])];
      if (e.info.locked) break;
      step(down);
    }
    {
      const ge::forward::Route r = page.route_to(page.rows()[static_cast<size_t>(page.selected())])
                                       .value_or(ge::forward::Route{});
      lab.metric(walk.name() + ".route.ping", r.ping_ms, "ms");
      lab.metric(walk.name() + ".route.direct", r.direct_ms, "ms");
    }
    snap("routes", "A ROUTE THROUGH A FORWARDER",
         "sb_findroutes 1: the forwarder the master listed is asked whom it reaches. The duel and "
         "the clan's servers are faster through it than straight: the PING column shows the "
         "route's ping with a star and the foot the route; joining from here goes through the "
         "forwarder (cl_proxyaddr).",
         "the forwarder's row; a starred ping on the duel's and the clan's rows; ROUTE 1 HOP at "
         "the foot");
    g.con.execute("sb_findroutes 0");
    ev.forwarder = false;
    // The search, a saved filter, the panels and the server looked at before it is joined.
    press('f');
    {
      ui::MenuInput typed;
      typed.typed = "team ping:<40";
      step(typed);
    }
    hidden_metric("search");
    snap("search", "SERVERS BY WORDS",
         "F puts the keyboard on the search row: a word is found in a server's name, map, mode, "
         "mod and players, and ping:<40 is a bound on the ping.",
         "the words in the search row and only the team servers near by listed");
    ui::MenuInput done;
    done.down = true;
    step(done);
    press('k');  // the words under the first free number
    press('f');
    {
      ui::MenuInput clear;
      clear.back = true;
      step(clear);
    }
    press('3');
    hidden_metric("saved");
    snap("saved", "A SEARCH KEPT UNDER A KEY",
         "K keeps the words on the search row under the first free number; the search row is empty "
         "again and the key 3 has turned them on.",
         "filter 3 marked on in the filter line, the same servers listed as for the search");
    press('3');
    press('v');
    snap("filters", "THE FILTERS BESIDE THE LIST",
         "Every filter as a row: the saved ones, then what hides servers, each stepped with LEFT "
         "and RIGHT.",
         "filter 3 off, every server listed again, the filters' values in one column");
    press('v');
    step(done);  // off the server that sb_servers names, a favourite already
    press('l');
    press(' ');
    press('n');
    press(' ');
    snap("friends", "A FAVOURITE AND A FRIEND",
         "L keeps the selected server as a favourite, which stands first from now on; N, with the "
         "server looked at, makes the player LEFT and RIGHT stand on a friend, whose servers come "
         "next.",
         "the favourite on top, the friend's name lit");
    press(' ');
    if (!page.previewing())
      lab.fail("SPACE on " + page.list().entries[static_cast<size_t>(page.picked())].info.name +
                   " did not show the server",
               "check ServersPage::input in games/shooters_edge/menu/servers_page.cpp; skill: ui.");
    snap("preview", "A SERVER LOOKED AT",
         "SPACE: the selected server over the whole window, its map behind and its players with "
         "their scores and pings; here with no game's pictures loaded, so the players in rows.",
         "the server's name, its map and mode, its players");
    press(' ');
    const std::string want = gn::to_string(
        sl.entries[static_cast<size_t>(page.rows()[static_cast<size_t>(page.selected())])].address);
    step(accept);
    g.con.run();
    const bool joined = g.connected == want && !g.menu.open();
    if (!joined)
      lab.fail("ENTER on " + want + " ran connect '" + g.connected + "'",
               "check ServersPage::input and GameMenu::update_servers; skill: ui.");
    lab.metric(walk.name() + ".join", joined ? 1 : 0, "bool");
    // Nothing to look at: the LAN off and no master.
    g.con.execute("sb_lan 0");
    g.con.execute("sb_hubmasters \"\"");
    g.con.execute("sb_masters \"\"");
    g.con.execute("sb_servers \"\"");
    g.con.execute("menu_servers");
    step({});
    settle(3.0);
    snap("empty", "NO SERVERS FOUND",
         "The LAN switched off (sb_lan 0) and no master or server named: the page says how to "
         "name some.",
         "the words centred and inside the screen");
  }
  lab.metric("problems", problems, "count");
}

const gl::LabSpec kSpec{
    "se-browser",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/menu/servers_page (the server browser) over engine/net/server_list",
    "net",
    "Does JOIN A GAME list every server on the LAN, at the master and named, with its mode, map, "
    "players and ping, sort them, and join the one chosen?",
    {
        {"viewports", "1280x720,390x844", "the screen sizes, comma-separated WxH"},
        {"basedir", "", "an install (a folder holding id1/pak0.pak): the servers play its maps"},
        {"backdrop", "", "a PNG drawn under the page (a frame of the game)"},
        {"warm", "2", "seconds the servers run, and the clients join, before the browser opens"},
    },
    "--viewports=1280x720",
    run,
};
GE_LAB(kSpec);

}  // namespace
