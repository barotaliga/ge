// The se-q3-list lab: JOIN A GAME listing Quake III Arena's servers. Three dedicated servers
// of the game stand on a simulated network (one with a player in, one with a password, one a
// team game), a master lists them in the game's own words with one address nobody is at, and
// the window's server browser, set up by the game's module row, asks the master and each
// server and draws what they said.
//
// With `--basedir` the servers serve `--maps` out of that install's packs; without, the
// fixture's halls under three names.
//
// ge:summary The se-q3-list lab: the server browser listing Quake III Arena's servers
// ge:keywords lab se-q3-list q3 server-browser servers-page getstatus getservers master list
// ge:skill net labs
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "console/console.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/net/q3_browse.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/labs/viewports.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/net/game_browse.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace cn = shooters_edge::net;
namespace sm = shooters_edge::menu;
namespace ui = ge::ui;
namespace fs = std::filesystem;
using shooters_edge::labs::parse_viewports;
using shooters_edge::labs::Viewport;

constexpr uint32_t kMasterNode = 20, kBrowserNode = 21, kNobodyNode = 30;

bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture halls = br::sample_fixture();
  br::Entity e;
  e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(e);
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(halls, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  for (const char* name : {"hall.bsp", "yard.bsp", "vault.bsp"})
    std::ofstream(root / "baseq3" / "maps" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

struct Box {
  gn::Transport port;
  gs::Server server;
};

struct Game {
  ge::console::Console con;
  sm::GameMenu menu;
  sm::Host host;
  Game() {
    con.add_command("connect", "", [](ge::console::Console&, const ge::console::Args&) {});
    menu.add_cvars(con);
    host = {.console = &con};
  }
};

void run(gl::Lab& lab) {
  const std::vector<Viewport> viewports = parse_viewports(lab.arg("viewports"));
  if (viewports.empty()) {
    lab.fail("se-q3-list: --viewports=" + lab.arg("viewports") + " named no WxH size",
             "next: give one as --viewports=1280x720; skill: labs");
    return;
  }
  std::string error, root = lab.arg("basedir");
  std::vector<std::string> maps;
  for (std::string rest = lab.arg("maps"); !rest.empty();) {
    const size_t comma = rest.find(',');
    maps.push_back(rest.substr(0, comma));
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
  }
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_list";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-list: the fixture's maps were not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    maps = {"hall", "yard", "vault"};
  }
  if (maps.size() != 3) {
    lab.fail("se-q3-list: --maps names " + std::to_string(maps.size()) + " maps",
             "next: give three, as --maps=q3dm17,q3dm6,q3tourney2; skill: labs");
    return;
  }

  gn::LinkConditions conditions;
  gn::conditions_preset("lan", conditions);
  gn::SimNetwork net = gn::make_sim_network(uint32_t(lab.arg_num("seed")), conditions);
  struct Plan {
    const char* name;
    const char* game_type;
    const char* password;
    int seats;
  };
  const Plan plans[3] = {{"Arena Night FFA", "0", "", 8},
                         {"Clan practice", "3", "letmein", 8},
                         {"One on one", "1", "", 2}};
  std::vector<std::unique_ptr<Box>> boxes;
  for (size_t i = 0; i < 3; i++) {
    auto box = std::make_unique<Box>();
    gn::open_sim_transport(box->port, net, gn::sim_address(uint32_t(i), cn::kPortQ3));
    gs::ServerConfig c;
    c.root = root;
    c.map = maps[i];
    c.hostname = plans[i].name;
    c.maxclients = plans[i].seats;
    c.password = plans[i].password;
    c.seed = uint32_t(lab.arg_num("seed")) + uint32_t(i);
    c.created["g_gametype"] = plans[i].game_type;
    c.rules["sv_protocol"] = "hybrid";
    if (!gs::server_open(box->server, cn::q3_dedicated_game(), c, &box->port, nullptr, error) ||
        box->server.state == nullptr) {
      lab.fail("se-q3-list: a server did not open: " + error,
               "next: point --basedir at the folder that holds the game's base folder and name "
               "its maps in --maps; skill: classic");
      return;
    }
    boxes.push_back(std::move(box));
  }
  gn::Transport master, browser, mine;
  gn::open_sim_transport(master, net, gn::sim_address(kMasterNode, cn::kQ3MasterPort));
  gn::open_sim_transport(browser, net, gn::sim_address(kBrowserNode, 27999));
  gn::open_sim_transport(mine, net, gn::sim_address(kBrowserNode + 1, cn::kPortQ3));
  // One player in the first server, out of the same install.
  auto join = std::make_unique<cn::Q3Join>();
  cn::Q3ClientConfig cc;
  cc.info = "\\name\\Visitor\\rate\\25000\\snaps\\20";
  cc.packs = cn::q3_dedicated_serve(boxes[0]->server.state).host.end.packs;
  cn::q3_join_start(*join, mine, cc, gn::sim_address(0, cn::kPortQ3), true, 7,
                    boxes[0]->server.now_us);

  int64_t now_us = 0;
  int32_t next_move = 0, master_asks = 0;
  const auto frame = [&] {
    gn::sim_advance(net, now_us);
    const int32_t now = int32_t(now_us / 1000);
    cn::q3_join_frame(*join, now_us);
    join->end.events.clear();
    if (join->end.stage >= cn::Q3ClientStage::primed && now >= next_move) {
      next_move = now + 10;
      cn::q3_client_move(join->end, cn::q3_scripted_move(join->end, 0, now, now, true), now);
    }
    cn::q3_join_flush(*join, now_us);
    // The master: the three servers and an address nobody is at, in the game's words.
    uint8_t buffer[512];
    gn::Address from;
    for (int n; (n = gn::transport_receive(master, buffer, sizeof buffer, from, now_us)) > 0;) {
      if (std::string_view(reinterpret_cast<const char*>(buffer) + 4, size_t(n) - 4)
              .substr(0, 10) != "getservers")
        continue;
      master_asks++;
      std::string reply("\xff\xff\xff\xffgetserversResponse", 22);
      for (const uint32_t node : {0u, 1u, 2u, kNobodyNode}) {
        uint8_t ip[4];
        gn::sim_to_ipv4(gn::sim_address(node, cn::kPortQ3), ip);
        reply += '\\';
        reply.append(reinterpret_cast<const char*>(ip), 4);
        reply += char(cn::kPortQ3 >> 8);
        reply += char(cn::kPortQ3 & 0xFF);
      }
      reply += "\\EOT";
      gn::transport_send(master, from, reinterpret_cast<const uint8_t*>(reply.data()), reply.size(),
                         now_us);
    }
    for (auto& b : boxes) gs::server_frame(b->server);
    now_us = boxes.front()->server.now_us;
  };
  while (double(now_us) / 1e6 < lab.arg_num("warm")) frame();

  bool table_done = false;
  int faults = 0;
  for (const Viewport& v : viewports) {
    Game g;
    cn::browse_for(g.menu.servers(), "q3", nullptr);
    g.menu.servers().game.list_net = &browser;
    g.con.execute("sb_masters sim:" + std::to_string(kMasterNode) + ":" +
                  std::to_string(cn::kQ3MasterPort));
    g.con.execute("menu_servers");
    const double frame_s = 1.0 / 120;
    const auto settle = [&](double seconds) {
      const int64_t until = now_us + int64_t(seconds * 1e6);
      while (now_us < until) {
        frame();
        g.menu.update({}, false, g.host, frame_s);
      }
    };
    settle(0.02);
    if (!g.menu.in_servers()) {
      lab.fail("se-q3-list: menu_servers did not open the server browser",
               "next: read GameMenu::show in games/shooters_edge/menu/game_menu.cpp; skill: ui");
      return;
    }
    settle(5.0);
    const gn::ServerList& list = g.menu.servers().list();
    ui::DrawList dl;
    dl.begin(v.w, v.h);
    g.menu.draw(dl, v.w, v.h, 0);
    for (const std::string& p : g.menu.problems()) {
      faults++;
      lab.fail("se-q3-list: " + v.name() + ": " + p,
               "next: shorten the words or fix the layout in "
               "games/shooters_edge/menu/servers_page.cpp; skill: ui");
    }
    ui::Image img = ui::make_image(v.w, v.h, ui::hex(0x1a1714));
    ui::render(dl, img);
    gl::Picture picture;
    picture.width = img.width, picture.height = img.height, picture.rgba = std::move(img.rgba);
    lab.shot({"servers-" + v.name(),
              "JOIN A GAME, QUAKE III ARENA'S SERVERS, AT " + v.name(),
              "Five seconds after the page opened: the master's list asked in the game's own "
              "words, each of its four addresses asked for its status, three answered.",
              "three rows with a name, mode, map, players over seats and a ping; the practice "
              "server marked as wanting a password; the first server's one player at the foot",
              {{"viewport", v.name()},
               {"answered", std::to_string(gn::server_list_answered(list))},
               {"asked", std::to_string(list.entries.size())}}},
             picture);
    if (table_done) continue;
    table_done = true;
    gl::LabTable table{
        "what the browser holds of each address the master listed",
        {"address", "answered", "name", "mode", "map", "players", "seats", "password", "who is in"},
        {}};
    int answered = 0, locked = 0, players = 0;
    for (const gn::ServerEntry& e : list.entries) {
      std::string who;
      for (const gn::ServerPlayer& p : e.info.roster) who += (who.empty() ? "" : ", ") + p.name;
      table.rows.push_back({gn::to_string(e.address), e.answered ? "yes" : "no", e.info.name,
                            e.info.mode, e.info.map, std::to_string(e.info.players),
                            std::to_string(e.info.max_players), e.info.locked ? "yes" : "no", who});
      answered += e.answered ? 1 : 0;
      locked += e.info.locked ? 1 : 0;
      players += e.info.players;
    }
    lab.table(table);
    faults += list.entries.size() != 4 || answered != 3 || locked != 1 || players != 1;
    lab.metric("master-asks", master_asks, "count");
    lab.metric("addresses", double(list.entries.size()), "count");
    lab.metric("answered", answered, "count");
    lab.metric("locked", locked, "count");
    lab.metric("players-listed", players, "count");
  }
  lab.metric("faults", faults, "count");
  if (faults != 0)
    lab.fail("se-q3-list: the browser does not hold what the servers said",
             "next: read the table's rows against the three servers' plans, then "
             "games/shooters_edge/games/q3/net/q3_list.cpp's readers; skill: net");
  for (auto& b : boxes) gs::server_close(b->server);
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-list",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_list (Quake III Arena's asks for the server list) under "
    "games/shooters_edge/menu/servers_page",
    "net",
    "Does JOIN A GAME list Quake III Arena's servers from a master of the game, each with its "
    "name, mode, map, players, seats and password?",
    {
        {"viewports", "1280x720", "the screen sizes, comma-separated WxH"},
        {"seed", "1", "the servers' and the network's seed"},
        {"basedir", "", "an install whose packs hold --maps (empty: the fixture's halls)"},
        {"maps", "", "with --basedir: three maps, one a server"},
        {"warm", "3", "seconds the servers run, and the player joins, before the browser opens"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
