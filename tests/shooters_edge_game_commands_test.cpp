// The game's own commands from the window's console (net/game_commands.hpp): `cmd` and the
// Quake II's screen words reach Quake II's rules, do nothing in another game, and the classic
// scores board stays off in Quake II, whose rules draw its own screens; Quake II's game saves
// from the window and its autosave is taken once.
//
// ge:summary Tests: cmd and Quake II's words from the window's console, TAB left to Quake II
// ge:keywords cmd game-commands q2 score inven console-words test weapnext weapprev
// ge:keywords window-words title gamemap unknown-words listen_rules_word
// ge:keywords listen_save listen_take_autosave
// ge:skill testing shooter console
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q2/client/q2_listen.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q2/server/q2_save.hpp"
#include "shooters_edge/games/q2/server/q2_screens.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/net/game_commands.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/server/messages.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace sn = shooters_edge::net;
namespace sv = shooters_edge::server;

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  w.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "0 0 24"}, {"angle", "0"}}));
  w.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "-300 0 24"}, {"angle", "0"}}));
  w.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "300 0 24"}, {"angle", "0"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

struct Game {
  sv::RulesRunner r;
  int players = 0;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
  const sv::WorldClient& seen(int i) const { return r->world.clients[i]; }
};

std::unique_ptr<Game> game(const char* deathmatch, int players = 2) {
  auto g = std::make_unique<Game>();
  g->r = sv::q2_runner(sv::make_q2_server({}));
  g->r.console(std::string("deathmatch ") + deathmatch);
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall();
  std::string error;
  CHECK_MSG(g->r.start(map, error), error);
  static const char* kNames[] = {"Ana", "Ben", "Cy", "Di",  "Ed", "Flo", "Gus",
                                 "Hal", "Ivy", "Jo", "Kai", "Lu", "Max", "Ned"};
  for (int i = 0; i < players; i++) g->r.connect(i, kNames[i], false, false);
  g->players = players;
  return g;
}

// Host ticks of 13 ms, every player standing still.
void run(Game& g, int ticks) {
  for (int t = 0; t < ticks; t++) {
    std::vector<sh::Packet> packets(static_cast<size_t>(g.players));
    for (int c = 0; c < g.players; c++) {
      sh::Packet& p = packets[static_cast<size_t>(c)];
      p.client = c;
      p.sequence = ++g.sequence;
      sh::MoveCmd cmd;
      cmd.msec = 13;
      p.cmds[0] = p.cmds[1] = p.cmds[2] = cmd;
    }
    g.r.frame(packets.data(), g.players);
  }
}

// The window's console over Quake II's game (or none): the listen points at its rules.
struct Window {
  std::unique_ptr<Game> g;
  cl::Listen l;
  sn::Remote r;
  ge::console::Console con{false};
  explicit Window(bool q2, const char* deathmatch = "1") {
    if (q2) {
      g = game(deathmatch, deathmatch[0] == '0' ? 1 : 2);
      run(*g, 20);
      l.rules = &g->r;
      l.server = g->r.common;
    }
    sn::add_server_commands(con, l, r);
  }
};

bool printed(const ge::console::Console& c, const std::string& part) {
  for (const std::string& line : c.output())
    if (line.find(part) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(q2_words_open_its_screens_from_the_console) {
  Window w(true);
  CHECK(cl::listen_is_q2(w.l));
  w.con.run_now("score");
  CHECK(w.g->p(0).screen == sv::kScreenScores);
  w.con.run_now("score");
  CHECK(w.g->p(0).screen == sv::kScreenNone);
  w.con.run_now("inven");
  CHECK(w.g->p(0).inven_open);
  w.con.run_now("putaway");
  CHECK(!w.g->p(0).inven_open);
}

// On a Quake II server joined, its words go there as the player's commands, not to the window's
// own game.
TEST(q2_words_go_to_the_quake_ii_server_joined) {
  Window w(false);
  w.r.active = true;
  sn::q2_remote(w.r).end = std::make_unique<sn::Q2ClientEnd>();
  w.r.joined = sn::net_module("q2");
  w.con.run_now("inven");
  w.con.run_now("weapnext");
  const auto& ch = sn::q2_remote(w.r).end->ch;
  std::string sent;
  for (int i = 0; i < ch.pending_count; i++)
    sent.append(reinterpret_cast<const char*>(ch.pending[i].data), ch.pending[i].size);
  CHECK_MSG(sent.find("inven") != std::string::npos, sent);
  CHECK_MSG(sent.find("weapnext") != std::string::npos, sent);
}

TEST(cmd_sends_the_line_to_the_rules_as_it_is) {
  Window w(true);
  w.con.run_now("cmd score");
  CHECK(w.g->p(0).screen == sv::kScreenScores);
  w.con.clear_output();
  w.con.run_now("cmd");
  CHECK(printed(w.con, "type the command to send after it"));
}

TEST(outside_q2_its_words_do_nothing_and_cmd_says_so) {
  Window w(false);
  CHECK(!cl::listen_is_q2(w.l));
  std::vector<std::string> impulses;
  w.con.add_command("impulse", "", [&impulses](ge::console::Console&, const ge::console::Args& a) {
    impulses.push_back(a.size() > 1 ? a[1] : "");
  });
  for (const char* word : sn::kQ2Words) w.con.run_now(word), w.con.run();
  CHECK(w.con.output().empty());  // quiet: Quake II's config may bind a key to one
  // The weapon steps are every game's: Quake's next and previous weapon impulses.
  CHECK(impulses == (std::vector<std::string>{"10", "12"}));
  w.con.run_now("cmd help");
  CHECK(printed(w.con, "You need to be in a game for that."));
}

TEST(the_classic_board_stays_off_in_the_q2) {
  Window w(true);
  CHECK(cl::scores_screen(w.l, true) == cl::ScoresScreen::none);
}

// `timelimit 7` typed while hosting sets the match's own setting, as in the original games, and is
// no line of chat; typed alone it is described; before a match it waits for the next map.
TEST(a_setting_of_the_match_hosted_is_set_by_its_name) {
  Window w(true);
  const size_t events = w.g->s().out.events.size();
  CHECK(sn::hosted_setting_word(w.con, w.l, w.r, "q2", "timelimit 7"));
  CHECK(w.l.server->cvars.find("timelimit")->value == "7");
  CHECK(w.g->s().out.events.size() == events);
  CHECK(!w.l.opt.console.empty() && w.l.opt.console.back() == "timelimit 7");
  CHECK(sn::hosted_setting_word(w.con, w.l, w.r, "q2", "timelimit"));
  CHECK(printed(w.con, "\"timelimit\" is \"7\""));
  CHECK(!sn::hosted_setting_word(w.con, w.l, w.r, "q2", "players"));
  // On someone else's server the line is that server's.
  w.r.active = true;
  CHECK(!sn::hosted_setting_word(w.con, w.l, w.r, "q2", "timelimit 9"));
  CHECK(w.l.server->cvars.find("timelimit")->value == "7");

  Window before(false);
  CHECK(sn::hosted_setting_word(before.con, before.l, before.r, "q2", "fraglimit 9"));
  CHECK(before.l.opt.console.back() == "fraglimit 9");
  CHECK(sn::hosted_setting_word(before.con, before.l, before.r, "q2", "fraglimit"));
  CHECK(printed(before.con, "\"fraglimit\" is \"9\""));
}

// `set timelimit 7` reaches the match hosted, or the next one, in every game, and leaves no loose
// setting that would catch a later `timelimit 8`; a server's own line and other names stay the
// console's.
TEST(a_setting_of_the_match_hosted_is_set_with_set_too) {
  std::string game = "q2";
  Window w(true);
  sn::take_set_words(w.con, w.l, w.r, &game);
  w.con.run_now("set timelimit \"7\"");
  CHECK(w.l.server->cvars.find("timelimit")->value == "7");
  CHECK(w.con.cvars().find("timelimit") == nullptr);
  w.con.run_now("set my_own_name 3");
  CHECK(w.con.cvars().find("my_own_name") != nullptr);
  w.con.run_now("seta fraglimit 12");  // kept in the config, and the match's too
  CHECK(w.l.server->cvars.find("fraglimit")->value == "12");
  CHECK(w.con.cvars().find("fraglimit") != nullptr);

  Window quake(false);
  game = "q1";
  sn::take_set_words(quake.con, quake.l, quake.r, &game);
  quake.con.run_now("set timelimit 5");
  CHECK(!quake.l.opt.console.empty() && quake.l.opt.console.back() == "timelimit 5");
  quake.con.add_command("deathmatch", "", [&](ge::console::Console&, const ge::console::Args& a) {
    quake.l.opt.console.push_back("deathmatch " + a[1]);
  });
  quake.con.run_now("set deathmatch 1");
  CHECK(quake.l.opt.console.back() == "deathmatch 1");
#if SE_BUILT_Q3
  game = "q3";
  quake.con.run_now("set timelimit 15");
  CHECK(cl::take_asked(quake.l.opt) == " timelimit \"15\"");
  CHECK(quake.l.opt.asked.empty());
#endif
}

TEST(a_line_the_window_does_not_know_goes_to_q2_rules) {
  // As the window wires it (client/window/main.cpp): `players`, which no console command takes,
  // reaches the rules; a word the rules do not know either is said to everyone, as Quake II's rules
  // take any line (games/q2/server/q2_commands.hpp).
  Window w(true);
  w.con.set_unknown([&w](const ge::console::Args& a) { return cl::listen_rules_word(w.l, a.raw); });
  w.con.run_now("players");
  CHECK(!printed(w.con, "unknown command"));
  w.con.run_now("a_word_nobody_knows");
  CHECK(!printed(w.con, "unknown command"));
  bool said = false;
  for (const sv::NetEvent& e : w.g->s().out.events)
    said = said || (e.kind == sv::EventKind::print && e.text == "Ana: a_word_nobody_knows\n");
  CHECK(said);
  // Outside Quake II nothing is passed on.
  Window other(false);
  CHECK(!cl::listen_rules_word(other.l, "players"));
}

TEST(q2_game_saves_from_the_window_and_its_autosave_is_taken_once) {
  Window alone(true, "0");
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(cl::listen_save(alone.l, file, error), error);
  CHECK(sv::q2_save_map(file, "s0", error) == "hall");
  CHECK(!cl::listen_take_autosave(alone.l).empty());  // made as the map was entered
  CHECK(cl::listen_take_autosave(alone.l).empty());
  Window match(true);
  CHECK(!cl::listen_save(match.l, file, error));
  CHECK_MSG(error.find("deathmatch") != std::string::npos, error);
  CHECK(cl::listen_take_autosave(match.l).empty());  // none in deathmatch
}

TEST(help_alone_is_q2_help_computer_and_help_a_name_stays_the_consoles) {
  Window w(false, "0");
  w.g = game("0", 1);
  run(*w.g, 20);
  w.l.rules = &w.g->r;
  w.l.server = w.g->r.common;
  w.con.run_now("help");
  CHECK(w.g->p(0).screen == sv::kScreenHelp);
  w.con.clear_output();
  w.con.run_now("help cmd");
  CHECK(printed(w.con, "cmd <line>"));
  Window quake(false);
  quake.con.run_now("help");  // no Quake II game: the console's own help
  CHECK(!quake.con.output().empty());
}

// `disconnect` while hosting ends the window's own game (its server stopped, the title back); with
// nothing hosted or joined it says so, and joined it stays the server's leave.
TEST(disconnect_while_hosting_ends_the_window_s_own_game) {
  cl::Listen l;
  sn::Remote r;
  ge::console::Console con{false};
  sn::add_remote_commands(con, r);
  sn::add_server_commands(con, l, r);
  con.run_now("disconnect");
  CHECK(printed(con, "not connected"));
  std::unique_ptr<Game> g = game("1");
  run(*g, 20);
  l.rules = &g->r;
  l.server = g->r.common;
  con.clear_output();
  con.run_now("disconnect");
  CHECK(l.server == nullptr && l.rules == nullptr);
  CHECK(printed(con, "You left the game."));
  CHECK(!printed(con, "not connected"));
}

// `skins` in a game the window hosts reads the level's figures again, as `r_reload` does; with no
// level up it says one is needed.
TEST(skins_in_one_s_own_game_reads_the_figures_again) {
  sn::Remote r;
  ge::console::Console con{false};
  sn::add_remote_commands(con, r);
  int reloads = 0;
  con.add_command("r_reload", "r_reload: Reads the level's textures and models again.",
                  [&](ge::console::Console&, const ge::console::Args&) { reloads++; });
  bool hosting = false;
  r.own_level = [&] { return hosting; };
  con.run_now("skins");
  CHECK(reloads == 0 && printed(con, "Must be in a level"));
  hosting = true;
  con.clear_output();
  con.run_now("skins");
  CHECK(reloads == 1 && !printed(con, "Must be in a level"));
}

TEST(a_favourite_is_the_server_joined_kept_once_and_never_the_windows_own) {
  Window w(false);
  w.con.cvars().add({.name = "sb_servers",
                     .fallback = "",
                     .help = "The favourites.",
                     .kind = ge::console::CvarKind::text});
  CHECK(sn::keep_favourite(w.con, w.r).find("no server") != std::string::npos);
  w.r.active = true;
  CHECK(ge::net::parse_address("10.0.0.5:27960", w.r.server));
  CHECK(sn::keep_favourite(w.con, w.r) == "Kept 10.0.0.5:27960 among your favourites.");
  CHECK(w.con.cvars().find("sb_servers")->value == "10.0.0.5:27960");
  CHECK(sn::keep_favourite(w.con, w.r).find("already") != std::string::npos);
  w.r.own_server = true;
  CHECK(sn::keep_favourite(w.con, w.r).find("you host") != std::string::npos);
  w.r.own_server = false;
  CHECK(ge::net::parse_address("10.0.0.6:27960", w.r.server));
  w.con.run_now("sb_favourite");
  CHECK(w.con.cvars().find("sb_servers")->value == "10.0.0.5:27960 10.0.0.6:27960");
}

TEST(a_word_of_play_typed_with_no_game_on_says_to_start_a_map) {
  std::vector<std::string> said;
  ge::console::Console con;
  ge::console::ConsoleView view(con);
  con.set_tap([&](std::string_view line) { said.emplace_back(line); });
  cl::Listen listen;
  sn::Remote remote;
  std::string next_map;
  sn::add_window_words(con, view, listen, remote, next_map, nullptr);
  con.execute("god");
  CHECK_MSG(
      said.size() == 1 && said[0] == "god works while you play. Start a map first: map <name>.",
      said.empty() ? "nothing" : said[0]);
  con.execute("gamemap base2");  // Quake II's word starts a unit, as `map` does
  CHECK(next_map == "base2");
  said.clear();
  con.execute("nosuchword");  // still an unknown word
  CHECK(said.size() == 1 && said[0].find("unknown command") != std::string::npos);
}

// The command line's `+set` is read before the window's options are made: each setting of the
// game's is the next match's all the same.
TEST(a_match_setting_given_on_the_command_line_is_the_next_match_s) {
  const auto given = [](const std::string& game, cl::Listen& listen) {
    ge::console::Console con;
    sn::Remote remote;
    sn::take_set_words(con, listen, remote, &game);
    con.append_command_line(
        {"+set", "deathmatch", "1", "+set", "fraglimit", "7", "+set", "mine", "3"});
    con.run();
    cl::ListenOptions made;
    made.player = "Walker";
    cl::take_options(listen, made);
    CHECK(listen.opt.player == "Walker" && listen.opt.console.front() == cl::kDefaultRules);
    CHECK(con.cvars().find("fraglimit") == nullptr && con.cvars().find("mine") != nullptr);
  };
  for (const char* game : {"q1", "q2"}) {
    cl::Listen listen;
    given(game, listen);
    CHECK_MSG(cl::listen_setting(listen.opt, "fraglimit", "0") == "7", game);
    CHECK(cl::listen_rules_set(listen.opt));
  }
#if SE_BUILT_Q3
  cl::Listen q3;
  given("q3", q3);
  CHECK(q3.opt.asked["fraglimit"] == "7");
#endif
}
