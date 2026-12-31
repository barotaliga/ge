// The game module table: a build with every game holds Quake II's row, found by its id and by a
// map that carries brushes, and its rules made from the server's numbers; a map of family 46 goes
// to Quake III Arena's row first; Quake's row makes a program's rules from a program.
//
// ge:summary Tests for the game module table: the rows, the lookups, a module's rules
// ge:keywords game-module module-table game_module module_for_map make_rules test
// ge:skill shooter testing
#include <memory>
#include <span>
#include <string>
#include <tuple>

#include "bsp/map.hpp"
#include "check.hpp"
#include "net/address.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/effects/shells.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/client/q2_game_screen.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/net/game_browse.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sv = shooters_edge::server;

TEST(a_build_of_every_game_holds_quake_ii_and_no_unknown_game) {
  CHECK(sv::game_module("q2") != nullptr);
  CHECK(sv::game_module("q9") == nullptr);
  CHECK(sv::game_module("") == nullptr);
  for (const sv::GameModule* m : sv::game_modules()) CHECK(sv::game_module(m->id) == m);
}

TEST(a_map_with_brushes_runs_on_quake_iis_rules_and_one_without_on_a_programs) {
  sv::MapSpec hulls;
  CHECK(sv::module_for_map(hulls) == nullptr);
  sv::MapSpec brushes;
  brushes.brushes = std::make_shared<const ge::bsp::Map>();
  CHECK(sv::module_for_map(brushes) == sv::game_module("q2"));
}

TEST(a_map_of_family_46_runs_on_quake_iii_arenas_rules) {
  auto own = std::make_shared<ge::bsp::Map>();
  own->family = ge::bsp::Family::v46;
  sv::MapSpec map;
  map.brushes = own;
  const sv::GameModule* q3 = sv::game_module("q3");
  CHECK(q3 != nullptr && sv::module_for_map(map) == q3);
  if (q3 == nullptr) return;
  sv::ModuleRules opt;
  opt.max_clients = 12;
  const sv::RulesRunner r = q3->make_rules(opt);
  CHECK(static_cast<bool>(r) && r->sv.set.maxclients == 12);
  CHECK(sv::rules_module(r) == q3);
  CHECK(r->cvars.find("sv_maxclients")->integer() == 12);
}

// A game whose rules keep their own match says its phase to the window (a match hosted here then
// records itself, client/demos/match_auto.hpp): Quake III's warm-up first, before the rules start
// it.
TEST(quake_iii_arenas_rules_say_their_match_s_phase) {
  const sv::GameModule* q3 = sv::game_module("q3");
  if (q3 == nullptr) return;
  CHECK(q3->match_phase != nullptr);
  if (q3->match_phase == nullptr) return;
  const sv::RulesRunner r = q3->make_rules({});
  ge::server::LobbyPhase phase = ge::server::LobbyPhase::intermission;
  CHECK(q3->match_phase(r, phase));
  CHECK(phase != ge::server::LobbyPhase::intermission);
  const sv::RulesRunner other = sv::game_module("q2")->make_rules({});
  CHECK(!q3->match_phase(other, phase));  // not its rules
}

// Quake's rules are a program's: its row takes no map (the program server plays what no other row
// takes), makes nothing without a program, and makes the program server from one, whose rules
// are its own.
TEST(quakes_row_makes_a_programs_rules) {
  const sv::GameModule* q1 = sv::game_module("q1");
  CHECK(q1 != nullptr);
  if (q1 == nullptr) return;
  sv::MapSpec hulls;
  CHECK(!q1->takes_map(hulls));
  CHECK(!q1->make_rules({}));
  ge::quakec::Progs progs;
  std::string error;
  CHECK_MSG(shooters_edge::client::baseline_progs(progs, error), error);
  sv::ModuleRules opt;
  opt.program = &progs;
  opt.max_clients = 12;
  opt.max_entities = 900;
  const sv::RulesRunner r = q1->make_rules(opt);
  CHECK(static_cast<bool>(r) && sv::qc_of(r) != nullptr);
  CHECK(sv::qc_of(r)->opt.loop.maxclients == 12 && sv::qc_of(r)->opt.loop.max_edicts == 900);
  CHECK(sv::rules_module(r) == q1);
  CHECK(sv::rules_module(sv::game_module("q2")->make_rules({})) != q1);
}

TEST(a_modules_rules_take_the_servers_numbers) {
  sv::ModuleRules opt;
  opt.max_clients = 12;
  const sv::RulesRunner r = sv::game_module("q2")->make_rules(opt);
  CHECK(static_cast<bool>(r));
  CHECK(r->sv.set.maxclients == 12);
}

TEST(a_build_of_every_game_serves_quake_ii_on_its_own_protocol) {
  const shooters_edge::net::NetModule* m = shooters_edge::net::net_module("q2");
  CHECK(m != nullptr && &m->server_game() == &shooters_edge::net::q2_game());
  const shooters_edge::net::NetModule* q1 = shooters_edge::net::net_module("q1");  // Quake's row
  CHECK(q1 != nullptr && &q1->server_game() == &shooters_edge::net::qw_game());
}

// Each game serves on its own port, the one its players' clients and server lists expect: Quake's
// window speaks QuakeWorld's protocol on 27500, Quake II 27910, Quake III Arena 27960. The window's
// host page reads these (client/window/main_setup.cpp's `game_port`), so a game switched to never
// takes the last one's port.
TEST(each_game_serves_on_its_own_port) {
  const auto port = [](std::string_view id) {
    const shooters_edge::net::NetModule* m = shooters_edge::net::net_module(id);
    return m != nullptr ? static_cast<int>(m->port) : -1;
  };
  CHECK_MSG(port("q1") == 27500, std::to_string(port("q1")));
  CHECK_MSG(port("q2") == 27910, std::to_string(port("q2")));
  CHECK_MSG(port("q3") == 27960, std::to_string(port("q3")));
}

TEST(every_network_row_says_what_a_program_asks_its_servers) {
  // The home game is the first the build names, and each row has its servers' query, its LAN
  // ports and its master's port, so a program serving any one of them names no game's protocol.
  const std::span<const shooters_edge::net::NetModule* const> all =
      shooters_edge::net::net_modules();
  CHECK(!all.empty() && shooters_edge::net::home_net_module() == all.front());
  for (const shooters_edge::net::NetModule* m : all) {
    CHECK(m->asks.query != nullptr);
    CHECK(m->asks.lan_first != 0 && m->asks.lan_first <= m->asks.lan_last);
    CHECK(m->asks.master_port != 0);
    CHECK(m->asks.rcon != nullptr && m->asks.read_rcon != nullptr);
  }
  // Quake's row alone lists forwarders and has an install's masters.
  const shooters_edge::net::NetModule* q1 = shooters_edge::net::net_module("q1");
  CHECK(q1 != nullptr && q1->asks.routes != nullptr && q1->asks.install_masters != nullptr);
}

TEST(join_a_game_drops_the_last_games_own_filters_with_its_servers) {
  shooters_edge::menu::ServersPage page;
  page.game.filters = {
      {.name = "MOD", .setting = "", .key = "mod", .choices = {{1, "NO MODS", "1"}}}};
  CHECK(page.game.filters.size() == 1);
  shooters_edge::net::browse_for(page, "q2");  // its row hands none in
  CHECK(page.game.filters.empty());
}

TEST(a_remote_console_line_is_packed_and_its_print_answer_read) {
  namespace net = shooters_edge::net;
  uint8_t packet[64];
  size_t n = net::pack_rcon("my word", "status", packet, sizeof packet);
  CHECK(std::string(reinterpret_cast<const char*>(packet), n) ==
        std::string("\xff\xff\xff\xffrcon \"my word\" status\0", 26));
  CHECK(net::pack_rcon("p", std::string(80, 'x'), packet, sizeof packet) == 0);
  const std::string answer = "\xff\xff\xff\xffprint\nmap: q2dm1\n";
  std::string text;
  CHECK(
      net::read_print_packet(reinterpret_cast<const uint8_t*>(answer.data()), answer.size(), text));
  CHECK(text == "map: q2dm1\n");
  CHECK(!net::read_print_packet(reinterpret_cast<const uint8_t*>(answer.data()), 8, text));
}

TEST(the_home_games_listen_server_runs_quakes_matches_and_campaigns_with_text_saves) {
  shooters_edge::client::ListenOptions o;
  shooters_edge::net::home_listen(o);
  CHECK(o.game == &shooters_edge::net::qw_game());
  CHECK(o.door != nullptr);
  const shooters_edge::client::CampaignRow* c = shooters_edge::client::home_campaign();
  CHECK(c != nullptr && c->text_saves);
}

TEST(a_modules_tv_with_neither_server_nor_recording_says_what_to_give) {
  const shooters_edge::net::NetModule* m = shooters_edge::net::net_module("q2");
  CHECK(m != nullptr);
  if (m == nullptr) return;
  shooters_edge::net::ModuleTv tv;
  std::string said, error, next;
  CHECK(!m->tv_open(shooters_edge::net::TvOpen{}, tv, said, error, next));
  CHECK(tv.node == nullptr);
  CHECK(next.find("--server=") != std::string::npos);
  CHECK(m->tv_port == 27911);
}

// Quake's row opens its own TV node (a server's stream port relayed) and routes a forward's
// clients by their connect, so the TV program and the forward name no game.
TEST(quakes_row_opens_its_tv_relay_and_routes_the_forward) {
  const shooters_edge::net::NetModule* m = shooters_edge::net::net_module("q1");
  CHECK(m != nullptr);
  if (m == nullptr) return;
  shooters_edge::net::ModuleTv tv;
  std::string said, error, next;
  CHECK(!m->tv_open(shooters_edge::net::TvOpen{}, tv, said, error, next));
  CHECK(next.find("--server=") != std::string::npos);
  shooters_edge::net::TvOpen o;
  o.bind = ge::net::ipv4(127, 0, 0, 1, 0);
  o.has_server = true;
  o.server = ge::net::ipv4(127, 0, 0, 1, 1);
  CHECK(m->tv_open(o, tv, said, error, next));
  CHECK(tv.node != nullptr && said.find("relaying 127.0.0.1:1") != std::string::npos);
  if (tv.node != nullptr) {
    CHECK(tv.status(tv.node).find("tv: viewers 0") != std::string::npos);
    tv.close(tv.node);
  }
  // 45 s behind a live server in all: a relay's stream is held back already, a delay asked for
  // adds.
  CHECK_MSG(said.find(", 45 s behind") != std::string::npos, said);
  for (const auto& [stream, delay, want] :
       {std::tuple{"3", -1.0, ", 0 s behind"}, std::tuple{"3", 10.0, ", 10 s behind"},
        std::tuple{"", 0.0, ", 0 s behind"}}) {
    o.stream = stream;
    o.delay_s = delay;
    tv = {};
    said.clear();
    CHECK(m->tv_open(o, tv, said, error, next));
    CHECK_MSG(said.find(want) != std::string::npos, said);
    if (tv.node != nullptr) tv.close(tv.node);
  }
  const shooters_edge::net::ModuleForward& f = m->forward;
  CHECK(f.port == 30000 && f.face_new != nullptr && f.attach != nullptr);
  void* face = f.face_new();
  CHECK(f.counts(face) == "accepted 0, refused 0");
  f.face_free(face);
}

// Quake has a client row of its own, whose adapter is the home game's in a build of every game:
// the web viewer, the demo video and a row with no adapter read Quake's content through it.
TEST(quakes_client_row_gives_the_home_games_adapter) {
  namespace cl = shooters_edge::client;
  const cl::ClientModule* q1 = cl::client_module("q1");
  CHECK(q1 != nullptr && q1->adapter != nullptr);
  if (q1 == nullptr || q1->adapter == nullptr) return;
  CHECK(&q1->adapter() == &cl::qw_adapter());
  CHECK(&cl::home_adapter() == &cl::qw_adapter());
  CHECK(&cl::adapter_of("q9") == &cl::qw_adapter());
  CHECK(q1->listen_named == nullptr && q1->demo_unwrap == nullptr);  // the shared client's own
}

// Quake's own archive of recordings is its row's: found by its ending and its first bytes through
// the table, and no other row claims a zip's bytes.
TEST(quakes_row_offers_its_archive_of_recordings) {
  namespace cl = shooters_edge::client;
  const cl::ClientModule* q1 = cl::client_module("q1");
  CHECK(q1 != nullptr && q1->archive != nullptr);
  if (q1 == nullptr || q1->archive == nullptr) return;
  CHECK(cl::demo_archive_by_ending("dz") == q1->archive);
  CHECK(cl::demo_archive_by_ending("zip") == nullptr);
  const uint8_t head[12] = {'D', 'Z', 3, 0, 12, 0, 0, 0, 0, 0, 0, 0};
  CHECK(cl::demo_archive_of(head) == q1->archive);
  const uint8_t zip[4] = {'P', 'K', 3, 4};
  CHECK(cl::demo_archive_of(zip) == nullptr);
}

// The client's table: a build of every game has Quake II's row, which answers a gun's flash.
TEST(the_clients_table_answers_a_flash_by_the_module_that_has_flashes) {
  namespace cl = shooters_edge::client;
  const cl::ClientModule* q2 = cl::client_module("q2");
  CHECK(q2 != nullptr && q2->flash_ejection != nullptr);
  CHECK(cl::client_module("q9") == nullptr);
  CHECK(cl::flash_ejection(2, false) == &cl::kQ2Pump);  // Quake II's shotgun
  CHECK(cl::flash_ejection(7, false) == nullptr);       // its rocket launcher throws none
}

// A game's own screen: a build of every game makes Quake II's, which keeps its own settings, and
// the window's asks reach it (its help key, its view size).
TEST(a_build_of_every_game_makes_quake_iis_own_screen) {
  namespace cl = shooters_edge::client;
  cl::Screen2D shared;
  cl::RulesView view;
  cl::GameScreens screens = cl::make_game_screens({.shared_2d = &shared, .rules_view = &view});
  cl::Q2GameScreen* q2 = cl::q2_screen_of(screens);
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  CHECK(q2->module == cl::client_module("q2"));
  CHECK(q2->bar.shared_2d == &shared);
  bool layout_up = true;
  int view_size = 0;
  cl::screens_frame(screens, 2, layout_up, view_size);
  CHECK(q2->bar.f1 == 2);
  CHECK(!layout_up);
  CHECK(view_size == q2->screen.viewsize);
}
