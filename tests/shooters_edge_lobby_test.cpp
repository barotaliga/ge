// Tests: the lobby before the match (server/lobby.hpp) and on the listen server (client/
// lobby_room.hpp, lobby_console.hpp): seats join the smaller team, ready and break, a countdown
// that runs only while everyone is ready and stops on a break, the leader's start, the words a
// console line or a client sends; then the listen server on the halls with three sebot clients:
// warmup with the limits held off, the sebots ready as they join, the player ready, the countdown,
// the map restarted for the match with every frag gone and every seat back on its team, and a map
// change returning to warmup. The player on the lobby's screen, off the map, until he joins the
// warmup (F4). The warmup's banner and the lobby's screen drawn at two viewports, in both looks.
//
// ge:summary Tests: the lobby: teams, ready and break, the countdown, warmup on the listen server
// ge:keywords test lobby warmup countdown ready break team leader addbot match-restart panel
// ge:keywords lobby-screen sitout togglewarmup frags-reset
// ge:skill shooter testing
#include <chrono>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/beside.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "progs/layout.hpp"
#include "progs/vm.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/lobby_console.hpp"
#include "shooters_edge/hud/lobby_page.hpp"
#include "shooters_edge/hud/lobby_panel.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/lobby_screen.hpp"
#include "shooters_edge/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q1/server/qc_server.hpp"
#include "shooters_edge/server/lobby.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace se = shooters_edge::net;
namespace gn = ge::net;

bool said(const sv::Lobby& l, const std::string& part) {
  for (const std::string& s : l.said)
    if (s.find(part) != std::string::npos) return true;
  return false;
}

TEST(seats_join_the_smaller_team_and_move_on_asking) {
  sv::Lobby l;
  sv::lobby_join(l, 0, "ann", false, 0);
  sv::lobby_join(l, 1, "bob", false, 0);
  sv::lobby_join(l, 2, "cy", false, 0);
  CHECK(l.seats[0].team == sv::Team::red);
  CHECK(l.seats[1].team == sv::Team::blue);
  CHECK(l.seats[2].team == sv::Team::red);
  CHECK(sv::lobby_command(l, 2, "team switch", 0));
  CHECK(l.seats[2].team == sv::Team::blue);
  CHECK(sv::lobby_command(l, 2, "team blue", 0));
  CHECK(said(l, "already so"));
  CHECK(sv::lobby_command(l, 2, "team green", 0));
  CHECK(said(l, "no such team"));
  CHECK(sv::lobby_team(l, 1, sv::Team::none, 0) == sv::LobbyWhy::ok);  // auto: to the smaller
  CHECK(l.seats[1].team == sv::Team::red);
  CHECK(!sv::lobby_command(l, 0, "say hello", 0));  // not the lobby's word
}

TEST(everyone_ready_starts_the_countdown_and_a_break_stops_it) {
  sv::Lobby l;
  l.settings.countdown_s = 5;
  sv::lobby_join(l, 0, "ann", false, 0);
  sv::lobby_join(l, 1, "bot1", true, 0);  // a bot is ready as it joins
  CHECK(l.seats[1].ready);
  CHECK(l.phase == sv::LobbyPhase::warmup);
  CHECK(sv::lobby_command(l, 0, "ready", 1));
  CHECK(l.phase == sv::LobbyPhase::countdown);
  CHECK(sv::lobby_seconds_left(l, 1) == 5);
  CHECK(sv::lobby_seconds_left(l, 3.2) == 3);
  CHECK(!sv::lobby_due(l, 4.9));
  CHECK(sv::lobby_command(l, 0, "break", 4.9));
  CHECK(l.phase == sv::LobbyPhase::warmup);
  CHECK(l.stopped == 1);
  CHECK(said(l, "took a break"));
  CHECK(sv::lobby_command(l, 0, "toggleready", 5));
  CHECK(l.phase == sv::LobbyPhase::countdown);
  // A player joining unready stops it; ready again starts it again.
  sv::lobby_join(l, 2, "cy", false, 6);
  CHECK(l.phase == sv::LobbyPhase::warmup);
  sv::lobby_ready(l, 2, true, 7);
  CHECK(l.phase == sv::LobbyPhase::countdown);
  CHECK(!sv::lobby_due(l, 11.9));
  CHECK(sv::lobby_due(l, 12));
  CHECK(!sv::lobby_due(l, 12.1));  // once
  CHECK(l.phase == sv::LobbyPhase::match);
  CHECK(l.matches == 1);
  CHECK(sv::lobby_ready(l, 0, false, 13) == sv::LobbyWhy::in_match);
  CHECK(sv::lobby_command(l, 0, "team blue", 13));
  CHECK(said(l, "the match is on"));
  sv::lobby_back(l);
  CHECK(l.phase == sv::LobbyPhase::warmup);
  CHECK(!l.seats[0].ready);
  CHECK(l.seats[1].ready);  // the bot
}

TEST(only_the_leader_starts_and_too_few_players_wait) {
  sv::Lobby l;
  l.settings.min_players = 2;
  sv::lobby_join(l, 0, "ann", false, 0);
  sv::lobby_ready(l, 0, true, 0);
  CHECK(l.phase == sv::LobbyPhase::warmup);  // one of two
  sv::lobby_join(l, 3, "dee", false, 0);
  CHECK(sv::lobby_leader(l) == 0);
  CHECK(sv::lobby_start(l, 3, 0) == sv::LobbyWhy::not_leader);
  CHECK(sv::lobby_start(l, 0, 0) == sv::LobbyWhy::ok);  // whoever is ready
  CHECK(l.phase == sv::LobbyPhase::countdown);
  sv::lobby_leave(l, 3, 1);  // under min_players
  CHECK(l.phase == sv::LobbyPhase::warmup);
  sv::lobby_leave(l, 0, 1);
  CHECK(sv::lobby_leader(l) == -1);
  CHECK(sv::lobby_ready(l, 0, true, 1) == sv::LobbyWhy::no_seat);
}

int frags_of(const cl::Listen& l, int slot) {
  return static_cast<int>(ge::progs::as_float(*ge::progs::entity_field(
      shooters_edge::server::qc_of(*l.rules)->q.vm, slot + 1, ge::progs::kFFrags)));
}

TEST(the_listen_server_warms_up_then_restarts_the_map_for_the_match) {
  ge::progs::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  // The halls, hosted on the simulated network for three sebot clients to join.
  std::vector<uint8_t> bsp;
  CHECK_MSG(se::team_halls_bsp(bsp, error), error);
  const auto halls = [&] { return cl::map_from_bytes(bsp, "halls", error); };
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 1", "fraglimit 20", "timelimit 10"};
  opt.lobby = true;
  opt.lobby_settings.countdown_s = 2;
  opt.transport = &port;
  std::unique_ptr<cl::LoadedMap> map = halls();
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  se::Beside bots;
  se::BesideConfig bc;
  bc.game = &se::squad_q1();
  bc.net = &net;
  bc.server = gn::sim_address(0, 27500);
  bc.sides = {{"", 4, 3}};
  bc.ready = true;
  bc.read_file = [&bsp](const std::string&, const std::string& path) {
    return path == "maps/halls.bsp" ? bsp : std::vector<uint8_t>{};
  };
  sh::MoveCmd idle;
  const auto frame = [&] {
    gn::sim_advance(net, ge::server::server_next_us(*l.match));
    cl::listen_frame(l, idle);
    se::beside_tick(bots, l.match->now_us);
  };
  CHECK(l.room != nullptr);
  CHECK(l.room->lobby.seats[0].used);
  // The player opens on the lobby's screen, off the map, until he joins the warmup.
  CHECK(cl::on_lobby_screen(l));
  CHECK(!l.server->clients[0].active);
  // The lobby's keys press no pack bind: F1, F2, F4, and on its screen F5, F6 and ENTER too.
  CHECK(cl::lobby_taken_keys(l).size() == 6);
  CHECK(sv::lobby_start(l.room->lobby, 0, l.server->sv.time) == sv::LobbyWhy::too_few);  // alone
  // Warmup holds the limits off.
  CHECK(l.server->cvars.find("fraglimit")->number == 0);
  CHECK(l.server->cvars.find("timelimit")->number == 0);
  CHECK_MSG(se::beside_start(bots, bc, error), error);
  const auto all_ready = [&] {
    if (se::beside_on_map(bots) < 3) return false;
    for (const auto& t : bots.sides)
      if (!t->seats[0]->said_ready) return false;
    return true;
  };
  for (int f = 0; f < 1500 && !all_ready(); f++) frame();
  for (int f = 0; f < 20; f++) frame();  // their `ready` reaches the server
  CHECK(sv::lobby_seated(l.room->lobby) == 4);
  CHECK(sv::lobby_ready_count(l.room->lobby) == 3);
  CHECK(l.server->clients[3].active);
  CHECK(sv::info_value(l.server->clients[1].userinfo, "team") == "blue");
  CHECK(sv::info_value(l.server->clients[1].userinfo, "topcolor") == "13");
  // The bots fight in the warmup while the player is on the lobby's screen; F4 puts him on the
  // map, F4 again takes him off it.
  for (int f = 0; f < 20; f++) frame();
  CHECK(!l.server->clients[0].active);
  CHECK(cl::listen_lobby(l, "warmup"));
  CHECK(l.server->clients[0].active);
  CHECK(!cl::on_lobby_screen(l));
  CHECK(sv::info_value(l.server->clients[0].userinfo, "team") == "red");
  CHECK(cl::listen_lobby(l, "togglewarmup"));
  CHECK(!l.server->clients[0].active);
  CHECK(cl::listen_lobby(l, "togglewarmup"));
  CHECK(l.server->clients[0].active);
  // Free roam: the bots run their commands with the player's; nobody leaves the warmup alone.
  const sh::Vec3f bot_at = l.server->sv.edicts[2].origin;
  for (int f = 0; f < 600; f++) frame();
  CHECK(l.room->lobby.phase == sv::LobbyPhase::warmup);
  const sh::Vec3f bot_now = l.server->sv.edicts[2].origin;
  CHECK(bot_now.x != bot_at.x || bot_now.y != bot_at.y);
  // A frag in the warmup does not count: give one by hand.
  *ge::progs::entity_field(shooters_edge::server::qc_of(*l.rules)->q.vm, 2, ge::progs::kFFrags) =
      ge::progs::as_word(3);
  CHECK(frags_of(l, 1) == 3);
  CHECK(cl::listen_lobby_view(l).rows[1].frags == 3);  // the warmup's frags, on the lobby's screen
  CHECK(cl::listen_lobby(l, "sitout"));  // the countdown and the match reach him off the map too
  CHECK(cl::listen_lobby(l, "team switch"));
  CHECK(l.room->lobby.seats[0].team == sv::Team::blue);
  CHECK(cl::listen_lobby(l, "ready"));
  CHECK(l.room->lobby.phase == sv::LobbyPhase::countdown);
  CHECK(cl::listen_lobby(l, "break"));
  CHECK(l.room->lobby.phase == sv::LobbyPhase::warmup);
  CHECK(cl::listen_lobby(l, "toggleready"));
  const double warm_time = l.server->sv.time;  // the old server's clock (its address may be reused)
  int ran = 0;
  while (!l.restarted && ran < 400) {
    frame();
    ran++;
  }
  CHECK(l.restarted);
  CHECK(l.server->sv.time < warm_time);  // a new server: its clock started over
  CHECK(l.room->lobby.phase == sv::LobbyPhase::match);
  CHECK(ran >= 150 && ran <= 160);         // 2 s of 13 ms frames
  CHECK(frags_of(l, 1) == 0);              // starting the match reset the warmup's frags
  CHECK(!cl::on_lobby_screen(l));          // and put the player on the map
  CHECK(cl::lobby_taken_keys(l).empty());  // the match's keys are the player's binds again
  // The sebots come back on the new server as any client does (the map restarted under them),
  // each on the map at full health.
  const auto back = [&] {
    for (int s = 1; s < 4; s++)
      if (!l.server->clients[s].active) return false;
    return true;
  };
  for (int f = 0; f < 400 && !back(); f++) frame();
  for (int s = 1; s <= 4; s++) CHECK(l.server->sv.edicts[static_cast<size_t>(s)].health == 100);
  for (int s = 0; s < 4; s++) CHECK(l.server->clients[s].active);
  CHECK(sv::info_value(l.server->clients[0].userinfo, "team") == "blue");
  CHECK(l.server->cvars.find("fraglimit")->number == 20);
  CHECK(cl::listen_lobby(l, "ready"));  // refused in the match, but a lobby word
  frame();                              // the server's answer goes out with its next frame
  bool refused = false;
  for (const std::string& p : l.prints)
    refused = refused || p.find("the match is on") != std::string::npos;
  CHECK(refused);
  // The next map: warmup again, the player unready, the sebots still seated.
  std::unique_ptr<cl::LoadedMap> again = halls();
  CHECK_MSG(cl::listen_change(l, std::move(again), error), error);
  CHECK(l.room->lobby.phase == sv::LobbyPhase::warmup);
  CHECK(!l.room->lobby.seats[0].ready);
  CHECK(cl::on_lobby_screen(l));  // back on the lobby's screen
  CHECK(!l.server->clients[0].active);
  for (int f = 0; f < 400 && !back(); f++) frame();
  CHECK(l.server->clients[3].active);
  // One sebot quits: its seat goes.
  std::string stopped;
  se::bot_team_stop(*bots.sides[2], stopped);
  for (int f = 0; f < 40; f++) frame();
  CHECK(sv::lobby_seated(l.room->lobby) == 3);
  se::beside_stop(bots);
  cl::listen_stop(l);
}

// A deathmatch with sv_lobby 0 and no seated bots has no room at its start: its first `addbot`
// opens one and seats the bot, the next ones seat more, and the match plays on.
TEST(addbot_seats_bots_in_a_deathmatch_with_no_lobby) {
  ge::progs::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 1"};
  opt.lobby = false;
  cl::SearchPath none;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  CHECK(l.room == nullptr);
  l.prints.clear();
  for (int i = 0; i < 2; i++) CHECK(cl::listen_lobby(l, "addbot"));
  for (const std::string& line : l.prints)
    CHECK_MSG(line.find("lobby") == std::string::npos &&
                  line.find("match has started") == std::string::npos,
              line);
  CHECK(l.room != nullptr);
  CHECK(sv::lobby_seated(l.room->lobby) == 3);
  sh::MoveCmd idle;
  for (int f = 0; f < 5; f++) cl::listen_frame(l, idle);
  CHECK(l.server->clients[1].active);
  CHECK(l.server->clients[2].active);
}

// The window's bots build their nav on a thread of their own: `addbot` seats the bot at once and
// returns without waiting for the nav; it stands still, an idle command a frame, until a frame
// lands the nav, and from then on it plays.
TEST(addbot_in_the_window_seats_the_bot_while_its_nav_builds_on_another_thread) {
  ge::progs::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 1"};
  opt.lobby = false;
  opt.bots_background = true;
  cl::SearchPath none;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  CHECK(cl::listen_lobby(l, "addbot"));
  CHECK(l.room != nullptr);
  CHECK(l.room->seats.background);
  CHECK(l.room->seats.bots[1] != nullptr);
  CHECK(!l.room->seats.bots[1]->made);  // seated, its nav still asked for
  CHECK(!shooters_edge::bots::bot_seats_nav_ready(l.room->seats));
  sh::MoveCmd idle;
  cl::listen_frame(l, idle);
  CHECK(l.server->clients[1].active);
  // Frames run until the nav lands (the arena's takes well under a second).
  const auto start = std::chrono::steady_clock::now();
  while (!shooters_edge::bots::bot_seats_nav_ready(l.room->seats) &&
         std::chrono::steady_clock::now() - start < std::chrono::seconds(120)) {
    cl::listen_frame(l, idle);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(shooters_edge::bots::bot_seats_nav_ready(l.room->seats));
  CHECK(l.room->seats.bots[1]->made);
  CHECK(l.room->seats.gone.empty());
  // It moves once it is made. How far the match has run when the nav lands depends on how fast the
  // machine built it (a sanitizer's build is several times slower), so the bot may first stand a
  // while (a spawn's wait, a fight's pause): frames run until it moves, up to a minute of play.
  const sh::Vec3f bot_at = l.server->sv.edicts[2].origin;
  sh::Vec3f bot_now = bot_at;
  for (int f = 0; f < 7200 && bot_now.x == bot_at.x && bot_now.y == bot_at.y; f++) {
    cl::listen_frame(l, idle);
    bot_now = l.server->sv.edicts[2].origin;
  }
  CHECK(bot_now.x != bot_at.x || bot_now.y != bot_at.y);
}

// A match running in its lobby, then `sv deathmatch 0` and a map: single player starts afresh on
// the map, with no warmup; `deathmatch 1` and a map bring the lobby back.
TEST(a_map_after_deathmatch_0_starts_without_the_lobby) {
  ge::progs::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.lobby = true;
  cl::SearchPath none;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  CHECK(l.room != nullptr && l.host->lobby);
  l.opt.console.push_back("deathmatch 0");
  std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(none, "arena", error);
  CHECK_MSG(cl::listen_change(l, std::move(next), error), error);
  CHECK(l.room == nullptr && !l.host->lobby);
  l.opt.console.push_back("deathmatch 1");
  std::unique_ptr<cl::LoadedMap> back = cl::load_named_map(none, "arena", error);
  CHECK_MSG(cl::listen_change(l, std::move(back), error), error);
  CHECK(l.room != nullptr && l.host->lobby);
}

// The remix changed mid-match (`cr_items`: its lines in `ListenOptions::arsenal`): the next map
// starts the match afresh on them, so its items switch with the HUD and the weapons in the hand.
TEST(a_map_after_a_remix_change_starts_the_match_on_the_new_items) {
  ge::progs::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 1"};
  cl::SearchPath none;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  CHECK(l.host->worn.empty());
  CHECK(l.server->cvars.find("fraglimit")->number != 30);
  l.opt.arsenal = {"fraglimit 30"};  // a line the remix's would stand for
  std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(none, "arena", error);
  CHECK_MSG(cl::listen_change(l, std::move(next), error), error);
  CHECK(l.host->worn == l.opt.arsenal);
  CHECK(l.server->cvars.find("fraglimit")->number == 30);
}

TEST(the_lobby_words_are_console_commands) {
  ge::console::Console con;
  cl::Listen l;
  cl::add_lobby_commands(con, l);
  CHECK(!l.opt.lobby);  // sv_lobby's fallback: the match starts with the map
  con.run_now("sv_countdown 7");
  CHECK(l.opt.lobby_settings.countdown_s == 7);
  con.run_now("ready");  // no lobby yet: said so, not an unknown command
  CHECK(!l.prints.empty() && l.prints.back().find("there is no lobby") != std::string::npos);
}

TEST(a_server_joined_takes_the_lobby_words_and_keys) {
  ge::console::Console con;
  cl::Listen l;
  std::vector<std::string> sent;
  bool joined = true;
  const cl::LobbyElsewhere server = [&](const std::string& line) {
    if (joined) sent.push_back(line);
    return joined;
  };
  cl::add_lobby_commands(con, l, server);
  con.run_now("ready");
  con.run_now("team blue");
  cl::lobby_keys(l, {.f1 = true, .f2 = true, .f4 = true, .f5 = true, .enter = true}, server);
  // The match's words go to the server; the lobby screen's keys (F5, ENTER) stay the window's.
  CHECK(sent == std::vector<std::string>(
                    {"ready", "team blue", "toggleready", "team switch", "togglewarmup"}));
  CHECK(l.prints.empty());
  joined = false;  // no server: the window's own lobby answers again
  con.run_now("ready");
  CHECK(sent.size() == 5 && !l.prints.empty());
}

TEST(the_banner_and_the_lobbys_screen_draw_at_both_viewports_and_not_in_the_match) {
  shooters_edge::hud::LobbyView v;
  v.map = "arena";
  v.min_players = 2;
  v.rows = {{"player", 1, false, false, true, true},
            {"bot1 (average)", 2, true, true, false, false, true, 4}};
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
    ge::ui::DrawList banner, page;
    banner.begin(w, h);
    shooters_edge::hud::draw_lobby(banner, v, w, h);
    CHECK(banner.size() >= 5);  // the box, the ready bar, the title, the count, the keys
    page.begin(w, h);
    shooters_edge::hud::draw_lobby_page(page, v, w, h);
    CHECK(page.size() > banner.size());  // the teams, the notes and the keys
  }
  // Too few: the page says how many more the match needs.
  shooters_edge::hud::LobbyView alone = v;
  alone.rows.resize(1);
  ge::ui::DrawList dl;
  dl.begin(1280, 720);
  shooters_edge::hud::draw_lobby_page(dl, alone, 1280, 720);
  bool needs = false;
  for (const ge::ui::Cmd& c : dl.cmds())
    needs = needs || (c.kind == ge::ui::CmdKind::text &&
                      c.text.text.find("needs 2 players") != std::string::npos);
  CHECK(needs);
  v.phase = shooters_edge::hud::LobbyShown::match;
  for (const bool page : {false, true}) {
    ge::ui::DrawList m;
    m.begin(1280, 720);
    if (page)
      shooters_edge::hud::draw_lobby_page(m, v, 1280, 720);
    else
      shooters_edge::hud::draw_lobby(m, v, 1280, 720);
    CHECK(m.size() == 0);
  }
}

TEST(the_classic_look_draws_in_the_packs_pictures_and_the_screen_fits_the_classic_frame) {
  namespace sm = shooters_edge::menu;
  const auto files = sm::q1_menu_fixture_files();
  sm::ClassicArt art;
  std::string error;
  const sm::FindFile find = [&files](std::string_view p,
                                     std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(p);
    return it == files.end() ? std::span<const uint8_t>{} : std::span<const uint8_t>(it->second);
  };
  CHECK(sm::load_q1_menu_art(find, &art, &error));
  shooters_edge::hud::LobbyView v;
  v.rows = {{"player", 1, false, false, true, true},
            {"bot1 (average)", 2, true, true, false, false, true, 2}};
  const auto drawn = [&](const shooters_edge::hud::LobbyView& view, int w, int h, bool page) {
    ge::ui::DrawList dl;
    dl.begin(w, h);
    if (page)
      sm::draw_lobby_page_classic(dl, art, view, w, h);
    else
      sm::draw_lobby_classic(dl, art, view, w, h);
    return dl.size();
  };
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
    CHECK(drawn(v, w, h, false) > 20);
    CHECK(drawn(v, w, h, true) > drawn(v, w, h, false));
  }
  // The countdown adds the big figures to the banner.
  shooters_edge::hud::LobbyView c = v;
  c.phase = shooters_edge::hud::LobbyShown::countdown;
  c.seconds_left = 3;
  CHECK(drawn(c, 1280, 720, false) > drawn(v, 1280, 720, false));
  // A full team shows as many rows as fit, and no more.
  CHECK(sm::lobby_classic_rows() == 5);
  shooters_edge::hud::LobbyView full, more;
  for (int i = 0; i < 5; i++) full.rows.push_back({"bot" + std::to_string(i), 1, true, true});
  more = full;
  for (int i = 5; i < 9; i++) more.rows.push_back({"bot" + std::to_string(i), 1, true, true});
  // Only the tallies differ (5/5 and 5 OF 5 against 9/9 and 9 OF 9): no glyph more.
  CHECK(drawn(more, 1280, 720, true) == drawn(full, 1280, 720, true));
  shooters_edge::hud::LobbyView m = v;
  m.phase = shooters_edge::hud::LobbyShown::match;
  CHECK(drawn(m, 1280, 720, false) == 0);
  CHECK(drawn(m, 1280, 720, true) == 0);
}

}  // namespace
