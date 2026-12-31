// Tests: Quake III Arena's own screen (games/shooters_edge/games/q3/client/q3_game_screen.cpp): a
// frame of its own format laid out and drawn, another format left to the shared HUD, the 2D switch,
// the match's half read off the frame, and the memory starting over when the recording does.
//
// ge:summary Tests: Quake III Arena's own screen draws its frames' HUD and leaves the others
// ge:keywords test q3 game-screen draw_recorded q3_hud_match faces memory draw2d
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "camera/pose.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "gen3/lag_graph.hpp"
#include "hud/crosshair.hpp"
#include "hud/net_graph.hpp"
#include "shooter/controls.hpp"
#include "shooter/demo_transport.hpp"
#include "shooter/mouse_feel.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_net_cvars.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_view.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/view/hand.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {
extern const ClientModule q3_client_module;
}  // namespace shooters_edge::client

namespace {

namespace client = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace cl = ge::classic;
namespace net = shooters_edge::net;
namespace ui = ge::ui;

// A frame of the game's own format at `time` ms: a player in good health with a machinegun.
client::DemoState frame(int time, int client_number = 0) {
  auto view = std::make_shared<client::Q3DemoView>();
  view->server_time = time;
  view->player.client = client_number;
  view->player.stats[cl::kQ3StatHealth] = 100;
  view->player.stats[cl::kQ3StatWeapons] = 1 << cl::kQ3Machinegun;
  view->player.weapon = cl::kQ3Machinegun;
  view->player.ammo[cl::kQ3Machinegun] = 50;
  view->frag_limit = 20;
  view->leader = 7;
  view->runner_up = 3;
  view->level_start = 1000;
  client::DemoState ds;
  ds.format = client::DemoFormat::q3;
  ds.module = &client::q3_client_module;
  ds.module_view = std::move(view);
  return ds;
}

bool says(const std::vector<hud::Q3HudOp>& ops, std::string_view text) {
  return std::any_of(ops.begin(), ops.end(), [&](const hud::Q3HudOp& o) {
    return o.kind == hud::Q3HudOp::Kind::text && o.text == text;
  });
}

// A big digit of the bar is among the pictures.
bool bar_digits(const std::vector<hud::Q3HudOp>& ops) {
  return std::any_of(ops.begin(), ops.end(), [](const hud::Q3HudOp& o) {
    return o.kind == hud::Q3HudOp::Kind::picture && o.name.starts_with("gfx/2d/numbers/");
  });
}

TEST(a_frame_of_its_own_is_laid_out_and_another_formats_is_left_alone) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  CHECK(screen->draw_recorded(dl, frame(5000), nullptr, 0, 0, 640, 480, ""));
  CHECK(bar_digits(q3.ops) && says(q3.ops, " 7"));  // the bar's numbers, the leader's score
  CHECK(dl.size() > 0);                             // the fills behind the scores need no picture

  client::DemoState other;
  other.format = client::DemoFormat::q2;
  dl.begin(640, 480);
  CHECK(!screen->draw_recorded(dl, other, nullptr, 0, 0, 640, 480, ""));
  CHECK(dl.size() == 0);
  // The format alone is not enough: the frame carries the game's own view.
  client::DemoState bare = frame(5000);
  bare.module_view.reset();
  CHECK(!screen->draw_recorded(dl, bare, nullptr, 0, 0, 640, 480, ""));
}

TEST(following_and_watching_are_told_in_its_own_words_and_the_shared_lines_stay_empty) {
  const auto screen = client::make_q3_screen({});
  ui::DrawList dl;
  dl.begin(640, 480);
  hud::Hud words = hud::make_hud();
  const auto drawn = [&](const client::DemoState& ds) {
    words.watching = "watching anna, 3 frags", words.teamscores = "red 1  blue -1";
    CHECK(screen->draw_recorded(dl, ds, nullptr, 0, 0, 640, 480, ""));
    client::own_screen_says(words, screen.get());
    return !words.watching.empty() && !words.teamscores.empty();
  };
  CHECK(drawn(frame(5000)));  // a player's own recording: his screen names nobody
  const auto with = [](auto set) {
    client::DemoState ds = frame(5000);
    auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(ds));
    set(*view);
    ds.module_view = std::move(view);
    return ds;
  };
  CHECK(!drawn(with([](client::Q3DemoView& v) { v.player.move_flags |= cl::kQ3MfFollow; })));
  CHECK(words.watching.empty() && words.teamscores.empty());
  CHECK(!drawn(with(
      [](client::Q3DemoView& v) { v.player.persistant[cl::kQ3PersTeam] = cl::kQ3TeamSpectator; })));
  CHECK(words.watching.empty() && words.teamscores.empty());
  words.watching = "watching anna, 3 frags";
  client::own_screen_says(words, nullptr);  // no screen of a game's own drew: the line stays
  CHECK(!words.watching.empty());
}

TEST(the_2d_switch_hides_all_of_it_or_the_bar_alone) {
  client::Screen2D shared;
  client::ScreenSetup setup;
  setup.shared_2d = &shared;
  const auto screen = client::make_q3_screen(setup);
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  shared.draw2d = 0;
  CHECK(screen->draw_recorded(dl, frame(5000), nullptr, 0, 0, 640, 480, ""));  // still its own
  CHECK(q3.ops.empty() && dl.size() == 0);
  shared.draw2d = 1;
  CHECK(screen->draw_recorded(dl, frame(5000), nullptr, 0, 0, 640, 480, ""));
  CHECK(!bar_digits(q3.ops) && says(q3.ops, " 7"));  // no bar; the scores stay
}

TEST(the_matchs_half_names_every_player_with_a_head_and_a_picture) {
  client::DemoState ds = frame(5000);
  ds.names[0] = "Visor";
  ds.figures[0] = "visor";
  ds.skins[0] = "blue";
  ds.names[2] = "^1Anarki";
  ds.spectator[2] = true;
  hud::Q3HudInput in;
  client::q3_hud_match(ds, *client::q3_demo_view(ds), in);
  CHECK(in.faces.size() == 3);
  CHECK(in.faces[0].name == "Visor" && in.faces[0].playing);
  CHECK(in.faces[0].head_model == "models/players/visor/head.md3");
  CHECK(in.faces[0].head_icon == "models/players/visor/icon_blue");
  CHECK(in.faces[1].name.empty() && !in.faces[1].playing);
  CHECK(in.faces[2].head_icon == "models/players/sarge/icon_default" && !in.faces[2].playing);
  CHECK(in.frag_limit == 20 && in.leader == 7 && in.runner_up == 3 && in.level_start == 1000);
}

TEST(the_match_joined_is_kept_for_the_in_game_pages_and_their_lines) {
  client::DemoState ds = frame(5000);
  ds.names[0] = "Visor";
  ds.names[3] = "^1Anarki";
  client::Q3DemoView view = *client::q3_demo_view(ds);  // a copy the test can change
  view.game_type = 4;
  view.cards[0].team = 1;
  view.cards[3] = {.team = 1, .bot_skill = 3};
  hud::Q3Roster roster;
  roster.players.resize(9);  // what the last frame held goes
  client::q3_roster_of(ds, view, roster);
  CHECK(roster.players.size() == 2 && roster.own_slot == view.player.client);
  CHECK(roster.game_type == 4 && roster.players[1].slot == 3 && roster.players[1].bot_skill == 3);

  // The in-game pages' lines: a bot sent away by its slot on the server this machine started,
  // an order said in team chat.
  hud::q3_roster() = roster;
  hud::q3_roster().own_slot = 0;
  ge::console::Console con;
  std::vector<std::string> sent;
  for (const char* word : {"hostline", "say_team"})
    con.add_command(word, "", [&sent, word](ge::console::Console&, const ge::console::Args& a) {
      sent.push_back(std::string(word) + " " + a.rest(0));
    });
  client::add_q3_roster_commands(con);
  con.execute("kickbot Anarki");
  con.execute("kickbot Doom");
  con.execute("teamorder Anarki CampHere");
  con.execute("teamorder Everyone IAmTheLeader");
  const std::vector<std::string> want = {"hostline clientkick 3", "say_team \"Anarki camp here\"",
                                         "say_team \"i am the leader\""};
  CHECK(sent == want);
  hud::q3_roster() = {};
}

TEST(a_centre_message_is_remembered_once_and_the_memory_starts_over_with_the_recording) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  screen->draw_recorded(dl, frame(5000), nullptr, 0, 0, 640, 480, "You fragged Sarge");
  CHECK(q3.memory.centre == "You fragged Sarge" && q3.memory.centre_since == 5000);
  screen->draw_recorded(dl, frame(6000), nullptr, 0, 0, 640, 480, "You fragged Sarge");
  CHECK(q3.memory.centre_since == 5000);  // the same line is not said again
  CHECK(q3.memory.begun);
  // The clock runs back: nothing remembered from the later time is left.
  screen->draw_recorded(dl, frame(2000), nullptr, 0, 0, 640, 480, "");
  CHECK(q3.memory.centre.empty() && q3.memory.centre_since == 0);
  // Another player watched: the same.
  screen->draw_recorded(dl, frame(2500), nullptr, 0, 0, 640, 480, "Fight!");
  screen->draw_recorded(dl, frame(2600, 3), nullptr, 0, 0, 640, 480, "Fight!");
  CHECK(q3.memory.centre == "Fight!" && q3.memory.centre_since == 2600);
}

TEST(the_team_s_new_lines_go_into_the_box_by_its_settings) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ge::console::Cvars v;
  client::add_q3_hud_cvars(v, q3);
  CHECK(q3.on.team_chat_lines == 0 && q3.on.team_chat_ms == 3000);
  v.set("cg_teamChatHeight", "4", ge::console::Source::local);
  v.set("cg_teamChatTime", "5000", ge::console::Source::local);
  CHECK(q3.on.team_chat_lines == 4 && q3.on.team_chat_ms == 5000);
  const auto said = [](int time, int32_t count) {
    client::DemoState ds = frame(time);
    auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(ds));
    view->game_type = 3;
    view->team_said = count;
    for (int32_t n = 0; n < count; ++n)
      view->team_lines[size_t(n % client::kQ3TeamSaidKept)] = "line " + std::to_string(n);
    ds.module_view = std::move(view);
    return ds;
  };
  ui::DrawList dl;
  dl.begin(640, 480);
  screen->draw_recorded(dl, said(5000, 2), nullptr, 0, 0, 640, 480, "");
  CHECK(q3.memory.team_chat.empty());  // what was said before the screen came is not news
  screen->draw_recorded(dl, said(5100, 3), nullptr, 0, 0, 640, 480, "");
  CHECK(q3.memory.team_chat.size() == 1 && q3.memory.team_chat[0].text == "line 2");
  CHECK(q3.memory.team_chat[0].since == 5100 && says(q3.ops, "line 2"));
  screen->draw_recorded(dl, said(5200, 6), nullptr, 0, 0, 640, 480, "");
  CHECK(q3.memory.team_chat.size() == 4 && q3.memory.team_chat[3].text == "line 5");
  screen->draw_recorded(dl, said(11000, 6), nullptr, 0, 0, 640, 480, "");
  CHECK(!says(q3.ops, "line 5"));  // past its five seconds
}

TEST(the_board_comes_up_by_the_key_names_the_killer_after_a_death_and_fades_when_let_go) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  const auto with_scores = [](int time, int killed_at = 0) {
    client::DemoState ds = frame(time);
    ds.names[0] = "Visor", ds.names[1] = "Sarge";
    auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(ds));
    view->scores = {{1, 9, 30, 4, 0}, {0, 7, 25, 4, 0}};
    view->cards[1].bot_skill = 3;
    view->player.persistant[cl::kQ3PersRank] = 1;
    view->player.persistant[cl::kQ3PersScore] = 7;
    view->killer = killed_at != 0 ? 1 : -1;
    view->killed_at = killed_at;
    ds.module_view = std::move(view);
    return ds;
  };
  screen->draw_recorded(dl, with_scores(5000), nullptr, 0, 0, 640, 480, "");
  CHECK(!says(q3.ops, "    9   30    4 Sarge"));  // nothing holds it up
  q3.key_down = true;
  screen->draw_recorded(dl, with_scores(5100), nullptr, 0, 0, 640, 480, "");
  CHECK(says(q3.ops, "    9   30    4 Sarge") && says(q3.ops, "    7   25    4 Visor"));
  CHECK(says(q3.ops, "^12nd^7 place with 7"));
  CHECK(!bar_digits(q3.ops));  // the bar gives way to the board
  q3.key_down = false;
  screen->draw_recorded(dl, with_scores(5200), nullptr, 0, 0, 640, 480, "");
  CHECK(says(q3.ops, "    9   30    4 Sarge"));  // fading from this frame
  screen->draw_recorded(dl, with_scores(5300), nullptr, 0, 0, 640, 480, "");
  CHECK(says(q3.ops, "    9   30    4 Sarge") && bar_digits(q3.ops));
  screen->draw_recorded(dl, with_scores(5400), nullptr, 0, 0, 640, 480, "");
  CHECK(!says(q3.ops, "    9   30    4 Sarge"));

  // Dead at Sarge's hands: the board by itself, with who did it; gone on the next life.
  client::DemoState dead = with_scores(6000, 5990);
  auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(dead));
  view->player.move_type = cl::kQ3MoveDead;
  view->player.stats[cl::kQ3StatHealth] = -10;
  dead.module_view = std::move(view);
  screen->draw_recorded(dl, dead, nullptr, 0, 0, 640, 480, "");
  CHECK(says(q3.ops, "Fragged by Sarge") && says(q3.ops, "    9   30    4 Sarge"));
  screen->draw_recorded(dl, with_scores(7000, 5990), nullptr, 0, 0, 640, 480, "");
  CHECK(!says(q3.ops, "    9   30    4 Sarge"));
  q3.key_down = true;  // and the killer is forgotten
  screen->draw_recorded(dl, with_scores(7100, 5990), nullptr, 0, 0, 640, 480, "");
  CHECK(says(q3.ops, "    9   30    4 Sarge") && !says(q3.ops, "Fragged by Sarge"));
}

TEST(no_board_is_drawn_while_the_game_is_paused_under_the_menu) {
  ge::console::Console con;
  con.cvars().add({.name = "cl_paused", .fallback = "0"});
  client::ScreenSetup setup;
  setup.console = &con;
  const auto screen = client::make_q3_screen(setup);
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  const auto with_scores = [](int time) {
    client::DemoState ds = frame(time);
    ds.names[1] = "Sarge";
    auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(ds));
    view->scores = {{1, 9, 30, 4, 0}};
    ds.module_view = std::move(view);
    return ds;
  };
  q3.key_down = true;
  screen->draw_recorded(dl, with_scores(5000), nullptr, 0, 0, 640, 480, "");
  CHECK(says(q3.ops, "    9   30    4 Sarge"));
  con.cvars().set("cl_paused", "1", ge::console::Source::local);
  screen->draw_recorded(dl, with_scores(5100), nullptr, 0, 0, 640, 480, "");
  CHECK(!says(q3.ops, "    9   30    4 Sarge"));
}

TEST(a_server_joined_is_asked_for_its_scores_while_the_board_is_wanted_every_two_seconds) {
  ge::console::Console con;
  std::vector<std::string> words;
  con.set_unknown([&words](const ge::console::Args& a) {
    words.push_back(a.raw);
    return true;
  });
  client::ScreenSetup setup;
  setup.console = &con;
  const auto screen = client::make_q3_screen(setup);
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  const ge::hud::NetHistory joined{};
  const auto draw = [&](int time, const ge::hud::NetHistory* lag) {
    screen->draw_recorded(dl, frame(time), lag, 0, 0, 640, 480, "");
    con.run();
  };
  draw(5000, &joined);
  CHECK(words.empty());  // nobody wants the board
  q3.key_down = true;
  draw(5100, nullptr);
  CHECK(words.empty());  // a recording has its scores written in it
  draw(5200, &joined);
  CHECK(words.size() == 1 && words[0] == "cmd score");
  draw(6000, &joined);
  CHECK(words.size() == 1);  // asked 800 ms ago
  draw(7200, &joined);
  CHECK(words.size() == 2 && q3.scores_asked == 2);
  q3.key_down = false;
  draw(9500, &joined);
  CHECK(words.size() == 2);  // let go
}

TEST(the_games_mouse_sound_console_and_graph_names_set_ours) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  ge::shooter::Controls controls;
  ge::shooter::add_mouse_cvars(v, controls.mouse);
  int sound = 1;
  v.bind({.name = "s_enable", .fallback = "1", .kind = ge::console::CvarKind::integer, .max = 2},
         &sound);
  double notify = 4;
  v.bind({.name = "con_notify_time", .fallback = "4", .min = 0, .max = 60}, &notify);
  client::Screen2D shared;
  client::add_screen_2d_cvars(v, shared);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  client::GameCvarValues values;
  client::GameBindings b;
  b.controls = &controls;
  client::add_q3_cvars(c, values, b);
  // Its acceleration read its own way: the counts over the frame's whole milliseconds.
  CHECK(controls.mouse.rule == ge::shooter::AccelRule::per_whole_ms);
  // Its keys count the share of the frame they were held (a tap moves by its length).
  CHECK(controls.held_parts);
  CHECK(notify == 3);  // a line at the top stays its three seconds
  c.execute("seta cl_mouseAccel 0.25; seta s_initsound 0; seta con_notifytime 6\n");
  CHECK(controls.mouse.accel == 0.25 && sound == 0 && notify == 6);
  c.execute("timegraph 1; debuggraph 1\n");
  CHECK(shared.time_graph && shared.debug_graph);
}

TEST(the_games_demo_freeze_holds_the_demo_playing) {
  ge::console::Console c;
  ge::shooter::DemoTransport t;
  ge::shooter::add_demo_transport(c, t, {});
  c.cvars().set_layer("game:q3");
  client::GameCvarValues values;
  client::add_q3_cvars(c, values, client::GameBindings{});
  c.execute("cl_freezeDemo 1\n");
  CHECK(t.paused);
  c.execute("cl_freezeDemo 1; demo_pause 1\n");  // held already: still held
  CHECK(t.paused);
  c.execute("cl_freezeDemo 0\n");
  CHECK(!t.paused);
  c.execute("demo_pause\n");  // ours alone still turns it over
  CHECK(t.paused);
}

TEST(the_graph_along_the_bottom_is_drawn_over_the_games_screen) {
  client::Screen2D shared;
  const auto screen = client::make_q3_screen({.shared_2d = &shared});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  const auto drawn = [&screen](double t) {
    ui::DrawList dl;
    dl.begin(640, 480);
    screen->draw_recorded(dl, frame(5000), nullptr, 0, t, 640, 480, "");
    return dl.size();
  };
  const size_t plain = drawn(1.0);
  shared.time_graph = true;
  drawn(1.0);
  CHECK(drawn(1.02) > plain);  // a column a frame, the last 20 ms tall
  CHECK(q3.graph.graph->count == 1 && q3.graph.at == 1.02);
  shared.draw2d = 0;  // nothing over the view
  CHECK(drawn(1.04) <= plain);
}

TEST(a_game_joined_being_recorded_is_named_at_the_top_with_its_size) {
  std::vector<hud::Q3HudOp> ops;
  client::JoinedRecord r;
  client::q3_recording_line(&r, ops);  // nothing to ask
  std::string path;
  r.path = [&path] { return path; };
  r.bytes = [] { return int64_t{5000}; };
  client::q3_recording_line(&r, ops);  // not recording
  CHECK(ops.empty());
  path = "/games/q3/baseq3/demos/demo0003.dm_68";
  client::q3_recording_line(&r, ops);
  CHECK(ops.size() == 1 && ops[0].text == "RECORDING demo0003: 4k");
  CHECK(ops[0].kind == hud::Q3HudOp::Kind::text && ops[0].w == 8 && ops[0].h == 8);
  CHECK(ops[0].x == 320 - 22 * 4 && ops[0].y == 20 && ops[0].shadow && ops[0].one_colour);
}

TEST(a_game_joined_draws_its_lag_graph_from_the_joins_packets_and_a_recording_none) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  ge::hud::NetHistory joined{};
  const auto fills = [&q3] {
    int n = 0;
    for (const auto& op : q3.ops) n += op.kind == hud::Q3HudOp::Kind::fill ? 1 : 0;
    return n;
  };
  screen->draw_recorded(dl, frame(5000), nullptr, 0, 0.0, 640, 480, "");
  const int plain = fills();
  CHECK(q3.lag_feed.memory.frame_count == 0 &&
        q3.lag_feed.memory.snapshot_count == 0);  // a recording

  screen->draw_recorded(dl, frame(5000), &joined, 0, 1.0, 640, 480, "");
  ge::hud::net_arrived(joined, 48.0);
  ge::hud::net_lost(joined, 1);
  ge::hud::net_arrived(joined, 52.4);
  screen->draw_recorded(dl, frame(5050), &joined, 0, 1.05, 640, 480, "");
  const ge::gen3::LagMemory& m = q3.lag_feed.memory;
  CHECK(m.snapshot_count == 3);
  CHECK(m.snapshots[0] == 48 && m.snapshots[1] == ge::gen3::kLagLost && m.snapshots[2] == 52);
  // The frame the snapshot came on is drawn one snapshot's time behind it; a frame 30 ms on has
  // caught up by as much, and one after the next snapshot was due is ahead.
  CHECK(m.frame_count == 2 && m.frames[1] == -50);
  screen->draw_recorded(dl, frame(5050), &joined, 0, 1.08, 640, 480, "");
  CHECK(m.frame_count == 3 && m.frames[2] == -20 && m.snapshot_count == 3);
  screen->draw_recorded(dl, frame(5050), &joined, 0, 1.17, 640, 480, "");
  CHECK(m.frames[3] == 70);
  CHECK(fills() > plain);  // the graph's bars are on the list

  q3.show_lag = false;
  const auto words = [&q3](std::string_view text) {
    for (const auto& op : q3.ops)
      if (op.text == text) return true;
    return false;
  };
  screen->draw_recorded(dl, frame(5050), &joined, 10, 1.2, 640, 480, "");
  CHECK(fills() == plain && !words("Connection Interrupted"));
  screen->draw_recorded(dl, frame(5050), &joined, 63, 1.21, 640, 480, "");
  CHECK(words("Connection Interrupted"));  // said with the graph or without it
}

TEST(the_huds_switches_are_settings_under_the_games_own_names) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ge::console::Cvars v;
  client::add_q3_hud_cvars(v, q3);
  CHECK(q3.on.status && !q3.on.timer && q3.on.crosshair == 4 && q3.on.crosshair_size == 24);
  CHECK(q3.on.centre_seconds == 3 && !q3.show_fps && q3.show_lag);
  const auto set = [&](const char* name, const char* value) {
    v.set(name, value, ge::console::Source::local);
  };
  set("cg_drawTimer", "1");  // any letter case
  set("cg_drawstatus", "0");
  set("cg_drawcrosshair", "0");
  set("cg_drawfps", "1");
  CHECK(q3.on.timer && !q3.on.status && q3.on.crosshair == 0 && q3.show_fps);
  ui::DrawList dl;
  dl.begin(640, 480);
  screen->draw_recorded(dl, frame(5000), nullptr, 0, 10.0, 640, 480, "");
  CHECK(!bar_digits(q3.ops) && says(q3.ops, "0:04"));  // the clock from the level's start
  // The frame rate: thirty frames over half a second of the window's clock.
  for (int i = 1; i <= 30; ++i)
    screen->draw_recorded(dl, frame(5000 + i), nullptr, 0, 10.0 + i / 60.0, 640, 480, "");
  CHECK(says(q3.ops, "60fps"));
}

TEST(the_views_share_of_the_screen_is_the_games_own_setting) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ge::console::Cvars v;
  client::add_q3_hud_cvars(v, q3);
  CHECK(screen->view_size() == 100);
  v.set("cg_viewsize", "80", ge::console::Source::local);
  CHECK(screen->view_size() == 80);
  v.set("cg_viewsize", "10", ge::console::Source::local);  // held to the game's least
  CHECK(screen->view_size() == 30);
}

// `ui_teamOrders` opens TEAM ORDERS only in a team game the player plays in.
TEST(the_team_orders_key_opens_the_page_only_in_a_team_game) {
  ge::console::Console c;
  std::vector<std::string> pushed;
  c.add_command(
      "pushmenu", "pushmenu <page>: a stand-in.",
      [&pushed](ge::console::Console&, const ge::console::Args& a) { pushed.push_back(a[1]); });
  client::GameCvarValues values;
  client::add_q3_cvars(c, values, client::GameBindings{});
  hud::Q3Roster& roster = hud::q3_roster();
  roster = {};
  roster.game_type = 0;  // a free for all
  c.execute("ui_teamOrders");
  CHECK(pushed.empty());
  roster.game_type = 4;  // capture the flag, the player watching
  roster.own_slot = 0;
  roster.players = {{.name = "Me", .slot = 0, .team = 3, .bot_skill = 0}};
  c.execute("ui_teamOrders");
  CHECK(pushed.empty());
  roster.players[0].team = 1;  // on red
  c.execute("ui_teamOrders");
  CHECK(pushed == std::vector<std::string>({"orders"}));
  roster = {};
}

TEST(the_games_own_spellings_of_the_recording_commands_run_ours) {
  ge::console::Console c;
  const auto nothing = [](ge::console::Console&, const ge::console::Args&) {};
  for (const char* ours : {"soundlist", "stopsound", "resetall", "screenshotjpg", "+attack"})
    c.add_command(ours, std::string(ours) + ": a stand-in.", nothing);
  c.add_command("stop", "stop: Stops the recording.", nothing);
  c.add_command("playdemo", "playdemo <file>: Plays a recording.", nothing);
  client::GameCvarValues values;
  client::add_q3_cvars(c, values, client::GameBindings{});
  const auto names = c.command_synonyms();
  const auto has = [&](const char* theirs, const char* ours) {
    return std::find(names.begin(), names.end(),
                     std::pair<std::string, std::string>(theirs, ours)) != names.end();
  };
  CHECK(has("stoprecord", "stop") && has("demo", "playdemo"));
  // Its names for the sound's, the settings' and the screenshot's commands.
  CHECK(has("s_list", "soundlist") && has("s_stop", "stopsound") &&
        has("cvar_restart", "resetall"));
  CHECK(has("screenshotjpeg", "screenshotjpg") && has("+button0", "+attack"));
  CHECK(has("s_info", "soundinfo") && has("-button0", "-attack") && has("+scores", "+showscores"));
  // A window that starts on this game binds its settings before its record commands exist: the
  // spellings stand all the same, and find their commands when typed.
  ge::console::Console early;
  client::add_q3_cvars(early, values, client::GameBindings{});
  int stopped = 0;
  early.add_command("stop", "stop: Stops the recording.",
                    [&stopped](ge::console::Console&, const ge::console::Args&) { ++stopped; });
  early.execute("stoprecord");
  CHECK(stopped == 1);
  // A bare line typed in the console is said unless its first word is a command or a setting.
  // (Never every line to the team: con_chat 2, not the view's game_chat.)
  ge::console::Console typed;
  ge::console::ConsoleView view(typed);
  CHECK(view.chat_mode() == 0);
  {
    ge::console::CvarLayer game(typed.cvars(), "q3");
    client::add_q3_cvars(typed, values, client::GameBindings{.console_view = &view});
  }
  CHECK(view.game_chat == -1);
  CHECK_MSG(view.chat_mode() == 2, std::to_string(view.chat_mode()));
}

TEST(a_config_written_for_the_game_sets_ours_and_vstr_runs_a_settings_value) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  double volume = 0.5, speed = 3;
  bool vsync = true;
  v.bind({.name = "volume", .fallback = "0.5", .min = 0, .max = 1}, &volume);
  v.bind({.name = "vid_vsync", .fallback = "1", .kind = ge::console::CvarKind::boolean}, &vsync);
  v.bind({.name = "sensitivity", .fallback = "3", .min = 0.001, .max = 100}, &speed);
  int picmip = 0;
  v.bind({.name = "r_picmip",
          .fallback = "0",
          .kind = ge::console::CvarKind::integer,
          .min = 0,
          .max = 4},
         &picmip);
  double pitch_speed = 150;
  v.bind({.name = "cl_pitchspeed", .fallback = "150", .min = 0, .max = 1000}, &pitch_speed);
  // A config read before the game was loaded left one of the game's names as a loose setting:
  // its value is carried to ours, and a setting of the game's own takes the value it finds.
  c.execute("seta com_maxfps 85; seta snaps 20\n");
  double cap = 0;
  v.bind({.name = "cl_maxfps", .fallback = "0", .min = 0, .max = 1000}, &cap);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  client::add_q3_net_cvars(c);
  CHECK(cap == 85 && v.find("snaps")->value == "20");
  c.execute("snaps 40\n");
  // The mouse, the look keys and the walls' detail at the game's defaults; the game's names write
  // ours, whatever their case.
  CHECK(speed == 5 && pitch_speed == 140 && picmip == 1);
  c.execute("seta s_volume 0.8; seta r_swapInterval 0\n");
  CHECK(volume == 0.8 && !vsync);
  // A name whose setting the program lacks is no synonym, and a config's line for it fails alone.
  CHECK(v.find("s_musicvolume") == nullptr);
  // What a join tells the server, at the defaults and held to their ranges.
  CHECK(v.find("snaps")->value == "40" && v.find("handicap")->value == "100");
  CHECK(v.find("color1")->value == "4" && v.find("color2")->value == "5");
  c.execute("handicap 2\n");
  CHECK(v.find("handicap")->value == "5");
  // vstr: a setting's value run as commands, before the rest of the line; a config's toggle.
  c.execute("set louder \"s_volume 1; set act vstr quieter\"\n");
  c.execute("set quieter \"s_volume 0.2; set act vstr louder\"\n");
  c.execute("set act vstr louder\n");
  c.execute("vstr act\n");
  CHECK(volume == 1);
  c.execute("vstr act; s_volume 0.6\n");
  CHECK(volume == 0.6);  // the value ran first (0.2), then the line's own word
  c.execute("vstr act\n");
  CHECK(volume == 1);
  c.execute("vstr nothing_by_this_name\n");
  CHECK(volume == 1);
  // The numbered button is the held item's use, where the window has one.
  // The third button is the gesture, held while its key is.
  // The rest by number: the talk balloon, the walk, the team's orders and a mod's own.
  const auto taken = [] { return ge::classic::take_gen3_buttons(); };
  taken();
  for (const int n : {1, 3, 4, 5, 10, 14}) {
    c.execute("+button" + std::to_string(n) + "\n");
    CHECK_MSG(taken() == 1 << n && taken() == 1 << n, std::to_string(n));
    c.execute("-button" + std::to_string(n) + "\n");
    CHECK(taken() == 0);
  }
}

TEST(the_lens_is_held_at_90_where_the_server_fixes_it_and_at_the_end) {
  const auto screen = client::make_q3_screen({});
  client::DemoState ds = frame(5000);
  net::Q3ServerStream stream;
  stream.game.strings.resize(size_t(net::kQ3CsServerInfo) + 1);
  auto& view = const_cast<client::Q3DemoView&>(*client::q3_demo_view(ds));
  view.stream = &stream;
  double out = 0;
  // The player's own lens where the server leaves it alone.
  stream.game.strings[size_t(net::kQ3CsServerInfo)] = "\\dmflags\\8";
  CHECK(!screen->demo_fov_y(ds, 110, true, 1280, 720, out));
  // A server whose rules fix it: 90 across at 4:3, whatever the player asked for.
  stream.game.strings[size_t(net::kQ3CsServerInfo)] = "\\dmflags\\24";
  CHECK(screen->demo_fov_y(ds, 110, true, 1280, 720, out));
  CHECK(out > 1.28 && out < 1.29);  // 2 atan(0.75)
  // The match's end holds it too.
  stream.game.strings[size_t(net::kQ3CsServerInfo)] = "\\dmflags\\0";
  ds.intermission = true;
  CHECK(screen->demo_fov_y(ds, 110, true, 1280, 720, out));
}

TEST(an_eye_under_water_breathes_the_lens_and_one_in_the_air_does_not) {
  // A map that is one pool of water round the origin, in the game's packs.
  namespace br = ge::bsp;
  const float lo[3] = {-64, -64, -64}, hi[3] = {64, 64, 64};
  br::BrushWorld world;
  world.models.push_back({br::box_brush(lo, hi, ge::classic::kQ3Water)});
  std::vector<uint8_t> bsp, pak;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error, br::Family::v46), error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/pool.bsp", bsp}}, &pak, &error), error);
  ge::classic::content::SearchPath files;
  CHECK_MSG(ge::vfs::add_archive(&files.vfs, "pak0.pak", pak, "baseq3", &error), error);
  client::ScreenSetup setup;
  setup.files = &files;
  const auto screen = client::make_q3_screen(setup);
  client::DemoState ds = frame(5000);
  net::Q3ServerStream stream;
  stream.game.strings.resize(size_t(net::kQ3CsServerInfo) + 1);
  stream.game.strings[size_t(net::kQ3CsServerInfo)] = "\\mapname\\pool";
  auto& view = const_cast<client::Q3DemoView&>(*client::q3_demo_view(ds));
  view.stream = &stream;
  constexpr double kHeight = 1.2, kDeg = 3.14159265358979323846 / 180;
  // In the air the player's lens stands.
  ds.eye = {0, 0, 200};
  ds.time = 0.625;
  double out = kHeight;
  CHECK(!screen->demo_fov_y(ds, 110, true, 1280, 720, out) && out == kHeight);
  // Under the water: a quarter breath narrows the height a degree, three quarters widen it.
  ds.eye = {0, 0, 0};
  CHECK(screen->demo_fov_y(ds, 110, true, 1280, 720, out));
  CHECK(std::abs(out - (kHeight - kDeg)) < 1e-6);
  out = kHeight;
  ds.time = 1.875;
  CHECK(screen->demo_fov_y(ds, 110, true, 1280, 720, out));
  CHECK(std::abs(out - (kHeight + kDeg)) < 1e-6);
}

TEST(the_zoom_eases_the_lens_over_150_ms_each_way) {
  const auto screen = client::make_q3_screen({});
  client::DemoState ds = frame(5000);
  net::Q3ServerStream stream;
  stream.game.strings.resize(size_t(net::kQ3CsServerInfo) + 1);
  auto& view = const_cast<client::Q3DemoView&>(*client::q3_demo_view(ds));
  view.stream = &stream;
  constexpr double kDeg = 3.14159265358979323846 / 180;
  const auto height = [](double across) { return ge::camera::fov_y_of(across * kDeg, 4.0 / 3.0); };
  double out = height(90);
  ds.time = 2;
  CHECK(!screen->demo_fov_y(ds, 90, true, 640, 480, out));  // first seen: as it is
  ds.time = 2.5;
  out = height(30);  // the zoom key down: the window's lens is the zoomed one at once...
  CHECK(screen->demo_fov_y(ds, 30, true, 640, 480, out));
  CHECK(std::fabs(out - height(90)) < 1e-9);  // ...and the view starts from the wide one
  ds.time = 2.575;
  out = height(30);
  CHECK(screen->demo_fov_y(ds, 30, true, 640, 480, out));
  CHECK(std::fabs(out - height(60)) < 1e-9);  // half way
  ds.time = 2.7;
  out = height(30);
  CHECK(!screen->demo_fov_y(ds, 30, true, 640, 480, out));  // there
  ds.time = 3;
  out = height(90);  // let go: back out the same way
  CHECK(screen->demo_fov_y(ds, 90, true, 640, 480, out) && std::fabs(out - height(30)) < 1e-9);
  CHECK(std::fabs(ge::classic::q3_zoom_lens(30, 90, 0.03) - 42) < 1e-12);
  CHECK(ge::classic::q3_zoom_lens(30, 90, -1) == 90 && ge::classic::q3_zoom_lens(30, 90, 1) == 90);
}

TEST(the_games_third_person_names_set_our_chase_camera) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  bool chase = false;
  double dist = 100, angle = 0;
  v.add({.name = "sv_cheats", .fallback = "0", .kind = ge::console::CvarKind::boolean});
  v.bind({.name = "cam_chase",
          .fallback = "0",
          .flags = ge::console::kCheat,
          .kind = ge::console::CvarKind::boolean},
         &chase);
  v.bind({.name = "cam_dist", .fallback = "100", .flags = ge::console::kArchive, .max = 1000},
         &dist);
  v.bind({.name = "cam_chase_angle", .fallback = "0", .min = -360, .max = 360}, &angle);
  v.set_layer("game:q3");
  client::GameCvarValues values;
  client::add_q3_cvars(c, values, client::GameBindings{});
  CHECK(dist == 40);  // the game's own distance
  // Seen from behind with no cheats on: this game allows it.
  c.execute("cg_thirdPerson 1\n");
  CHECK(chase);
  // Its range and angle are cheats; with cheats on they set ours, the angle turned round.
  c.execute("cg_thirdPersonRange 80\n");
  CHECK(dist == 40);
  v.set("sv_cheats", "1", ge::console::Source::local);
  c.execute("cg_thirdPersonRange 80; cg_thirdPersonAngle 90\n");
  CHECK(dist == 80 && angle == -90);
}

TEST(start_orbit_sets_the_camera_circling_for_a_developer_and_stops_it) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  bool chase = false;
  double dist = 100, angle = 0;
  v.add({.name = "developer", .fallback = "0", .kind = ge::console::CvarKind::boolean});
  v.bind({.name = "cam_chase", .fallback = "0", .kind = ge::console::CvarKind::boolean}, &chase);
  v.bind({.name = "cam_dist", .fallback = "100", .max = 1000}, &dist);
  v.bind({.name = "cam_chase_angle", .fallback = "0", .min = -360, .max = 360}, &angle);
  v.set_layer("game:q3");
  client::GameCvarValues values;
  client::add_q3_cvars(c, values, client::GameBindings{});
  c.execute("startOrbit\n");  // not a developer: nothing
  CHECK(!chase && !v.find("cg_cameraOrbit")->on());
  c.execute("developer 1; cam_dist 30; startOrbit\n");
  CHECK(chase && dist == 100 && v.find("cg_cameraOrbit")->number == 5);
  // A step every 50 ms of game time, the camera turning the game's way round.
  int next = 0;
  client::q3_orbit_step(v, 1000, next);
  CHECK(angle == -5 && next == 1050);
  client::q3_orbit_step(v, 1040, next);
  CHECK(angle == -5);
  client::q3_orbit_step(v, 1060, next);
  CHECK(angle == -10);
  for (int t = 1200; t < 8000; t += 60) client::q3_orbit_step(v, t, next);
  CHECK(angle > -360 && angle <= 0);  // kept within a turn
  c.execute("startOrbit\n");
  CHECK(!chase && !v.find("cg_cameraOrbit")->on());
}

TEST(the_games_lens_and_its_zoom_set_ours) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  double fov = 90;
  ge::shooter::Controls controls;
  const double& zoom = controls.zoom_lens;
  v.bind({.name = "fov", .fallback = "90", .min = 1, .max = 170}, &fov);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  client::GameCvarValues values;
  client::GameBindings b;
  b.controls = &controls;
  client::add_q3_cvars(c, values, b);
  // A config line in the game's own name sets our lens; the zoom narrows to the game's 22.5.
  c.execute("seta cg_fov 105\n");
  CHECK(fov == 105);
  CHECK(zoom == 22.5);
  c.execute("cg_zoomfov 40\n");
  CHECK(zoom == 40);
  c.execute("cg_zoomfov 500\n");  // held to the game's widest
  CHECK(zoom == 160);
}

// The game's own weapon switch and the cheats that move it set ours, in the same units: its
// forward, left and up are our forward, the right turned round, and up.
TEST(the_games_own_weapon_settings_are_ours) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  shooters_edge::view::ViewSettings held;
  shooters_edge::view::add_view_cvars(v, held);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  c.execute("seta cg_drawGun 0\n");
  CHECK(!held.draw);
  c.execute("cg_drawGun 1\n");
  CHECK(held.draw);
  c.execute("cg_gunX 3; cg_gunY 4; cg_gunZ 5\n");  // cheats: refused while they are off
  CHECK(held.gun_units[0] == 0 && held.gun_units[1] == 0 && held.gun_units[2] == 0);
  c.execute("sv_cheats 1; cg_gunX 3; cg_gunY 4; cg_gunZ 5\n");
  CHECK(held.gun_units[0] == -4 && held.gun_units[1] == 5 && held.gun_units[2] == 3);
}

// Its switch for everything over the view is ours: its 1 is our everything, 2.
TEST(the_games_2d_switch_is_ours) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  client::Screen2D shared;
  client::add_screen_2d_cvars(v, shared);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  c.execute("seta cg_draw2D 0\n");
  CHECK(shared.draw2d == 0);
  c.execute("cg_draw2D 1\n");
  CHECK(shared.draw2d == 2);
}

// Its crosshair's size and place are ours: its side of 24 is our 1, its place the same units.
TEST(the_games_crosshair_size_and_place_are_ours) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  ge::hud::CrosshairSettings shared;
  ge::hud::add_crosshair_cvars(v, shared);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  c.execute("seta cg_crosshairSize 48; seta cg_crosshairX 10; seta cg_crosshairY -5\n");
  CHECK(shared.size == 2 && shared.offset[0] == 10 && shared.offset[1] == -5);
}

TEST(the_games_weapon_command_takes_one_number_into_the_next_move) {
  ge::console::Console c;
  int shared_runs = 0;
  c.add_command("weapon", "ours",
                [&](ge::console::Console&, const ge::console::Args&) { ++shared_runs; });
  ge::shooter::Controls controls;
  c.cvars().set_layer("game:q3");
  client::GameCvarValues values;
  client::GameBindings b;
  b.controls = &controls;
  client::add_q3_cvars(c, values, b);
  c.execute("weapon 9\n");  // the BFG: past the other games' eight
  CHECK(controls.buttons.impulse == 9 && shared_runs == 0);
  controls.buttons.impulse = 0;
  c.execute("weapon 12\n");  // a mod's weapon: let be
  c.execute("weapon\n");
  CHECK(controls.buttons.impulse == 0 && shared_runs == 0);
  c.drop_layer("game:q3");  // another game: ours again
  c.execute("weapon 3\n");
  CHECK(shared_runs == 1);
}

// The game's view size is its own viewsize, held to 30..100, which sizeup and sizedown step;
// cg_viewsize is its spelling, and another game's viewsize is its own again once it is gone.
TEST(sizeup_and_sizedown_step_the_games_own_view_size) {
  ge::console::Console c;
  int bars = 100;
  c.cvars().bind({.name = "viewsize", .fallback = "100", .min = 100, .max = 120}, &bars);
  for (const auto& [word, step] : {std::pair<const char*, int>{"sizeup", 10}, {"sizedown", -10}})
    c.add_command(word, "the shell's", [step](ge::console::Console& k, const ge::console::Args&) {
      const ge::console::Cvar* v = k.cvars().find("viewsize");
      k.cvars().set("viewsize", std::to_string(static_cast<int>(v->number) + step),
                    ge::console::Source::local);
    });
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  c.cvars().set_layer("game:q3");
  client::add_q3_hud_cvars(c.cvars(), q3);
  c.execute("sizedown\nsizedown\n");
  CHECK(q3.view_share == 80 && c.cvars().find("viewsize")->value == "80");
  c.execute("sizeup\nsizeup\nsizeup\n");
  CHECK(q3.view_share == 100);
  c.execute("seta cg_viewsize 50\n");
  CHECK(q3.view_share == 50 && bars == 100);
  c.drop_layer("game:q3");
  c.execute("sizeup\n");
  CHECK(bars == 110);
}

TEST(the_games_brightness_mode_and_key_names_set_ours) {
  ge::console::Console c;
  ge::console::Cvars& v = c.cvars();
  double gamma = 1, light = 2;
  bool hwgamma = true;
  v.bind({.name = "gamma", .fallback = "1", .min = 0.3, .max = 3}, &gamma);
  v.bind({.name = "vid_hwgamma", .fallback = "1", .kind = ge::console::CvarKind::boolean},
         &hwgamma);
  v.add({.name = "vid_fullscreen", .fallback = "0"});
  v.add({.name = "vid_geometry", .fallback = "1280x720", .kind = ge::console::CvarKind::text});
  bool hide_full = false, hide_empty = false;
  v.bind({.name = "sb_hidefull", .fallback = "0", .kind = ge::console::CvarKind::boolean},
         &hide_full);
  v.bind({.name = "sb_hideempty", .fallback = "0", .kind = ge::console::CvarKind::boolean},
         &hide_empty);
  v.set_layer("game:q3");
  client::add_q3_config_names(c);
  // Its brightness runs the other way to ours; its switch away from the gamma ramp is ours at 0.
  c.execute("seta r_gamma 2; seta r_ignorehwgamma 1\n");
  CHECK(gamma == 0.5 && !hwgamma);
  // Its server list shows what ours hides.
  c.execute("seta ui_browserShowFull 0; seta ui_browserShowEmpty 1\n");
  CHECK(hide_full && !hide_empty);
  client::GameCvarValues values;
  client::GameBindings b;
  b.light_intensity = &light;
  client::add_q3_cvars(c, values, b);
  // The textures' brightness: the game's 1 is the light as the maps were lit.
  c.execute("r_intensity 1.5\n");
  CHECK(light == 3);
  // The window by the game's mode numbers: mode 3 is 640 by 480, mode 11 the wide one.
  c.execute("r_mode 11\n");
  CHECK(v.find("vid_geometry")->value == "856x480");
  // A config's keys by the game's names: the pad by its joystick and hat numbers, a key in hex.
  std::string key;
  CHECK(ge::console::normalize_key("JOY1", key) && key == "pad_a");
  CHECK(ge::console::normalize_key("joy12", key) && key == "pad_rt");
  CHECK(ge::console::normalize_key("AUX2", key) && key == "pad_right");
  CHECK(ge::console::normalize_key("0x41", key) && key == "a");
  CHECK(ge::console::normalize_key("0x84", key) && key == "up");
  CHECK(ge::console::normalize_key("ctrl+0xb9", key) && key == "ctrl+pad_a");
  CHECK(!ge::console::normalize_key("joy13", key) && !ge::console::normalize_key("aux5", key));
  CHECK(!ge::console::normalize_key("0x01", key));
  c.execute("bind JOY8 +attack\n");
  CHECK(c.binds().get(ge::console::BindMode::game, "pad_start") == "+attack");
  // A press no bind takes: the game speaks only of its hat's buttons, in its own names.
  std::vector<std::string> said;
  c.set_sink([&said](std::string_view line) { said.emplace_back(line); });
  c.key("pad_left", true);
  c.key("pad_left", false);
  c.key("f5", true);
  c.key("pad_a", true);
  CHECK(said.size() == 1 && said[0] == "AUX4 is unbound, use controls menu to set.");
  CHECK(client::q3_unbound_line("ctrl+pad_up") == "AUX1 is unbound, use controls menu to set.");
  ge::console::set_game_key_names(nullptr);  // the next game's names are its own
  CHECK(!ge::console::normalize_key("joy1", key));
}

}  // namespace

TEST(a_snapshot_held_back_for_the_rate_is_marked_on_the_lag_graph_once) {
  const auto screen = client::make_q3_screen({});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  ui::DrawList dl;
  dl.begin(640, 480);
  ge::hud::NetHistory joined{};
  const auto held = [](int time) {
    client::DemoState ds = frame(time);
    auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(ds));
    view->held_back = true;
    ds.module_view = std::move(view);
    return ds;
  };
  screen->draw_recorded(dl, frame(5000), &joined, 0, 1.0, 640, 480, "");
  ge::hud::net_arrived(joined, 40.0);
  screen->draw_recorded(dl, frame(5050), &joined, 0, 1.05, 640, 480, "");
  ge::hud::net_arrived(joined, 41.0);
  ge::hud::net_arrived(joined, 42.0);
  screen->draw_recorded(dl, held(5150), &joined, 0, 1.15, 640, 480, "");
  const ge::gen3::LagMemory& m = q3.lag_feed.memory;
  CHECK(m.snapshot_count == 3);
  CHECK(!m.held_back[0] && !m.held_back[1] && m.held_back[2]);  // the newest alone
  // The same snapshot shown again marks nothing more.
  ge::hud::net_arrived(joined, 43.0);
  screen->draw_recorded(dl, held(5150), &joined, 0, 1.17, 640, 480, "");
  CHECK(m.snapshot_count == 4 && !m.held_back[3]);
}

// The reader's switches: the rail's line, the steps heard, only the team's chat printed.
TEST(the_readers_switches_follow_their_settings) {
  ge::console::Cvars v;
  client::add_q3_view_cvars(v);
  const client::Q3PlaySwitches& on = client::q3_play_switches();
  CHECK(on.rail_ms == 400 && on.footsteps && !on.team_chats_only);
  v.set("cg_railTrailTime", "1500", ge::console::Source::local);
  v.set("cg_teamChatsOnly", "1", ge::console::Source::local);
  CHECK(on.rail_ms == 1500 && on.team_chats_only);
  CHECK(v.find("cg_footsteps") != nullptr);
  v.set("cg_railTrailTime", "400", ge::console::Source::local);
  v.set("cg_teamChatsOnly", "0", ge::console::Source::local);
}

// `tell_target` writes to the player the crosshair named within the last second, `tell_attacker`
// to whoever last hurt the player, `tcmd` orders the one aimed at; with nobody, nothing is sent.
TEST(a_line_goes_to_the_player_aimed_at_or_the_last_attacker) {
  ge::console::Console con;
  std::vector<std::string> sent;
  for (const char* word : {"tell", "gc"})
    con.add_command(word, "", [&sent, word](ge::console::Console&, const ge::console::Args& a) {
      sent.push_back(std::string(word) + " " + a.rest(0));
    });
  shooters_edge::hud::Q3HudMemory memory;
  shooters_edge::client::add_q3_target_commands(con, memory);
  con.execute("tell_target hello there");
  con.execute("tell_attacker nice shot");
  con.execute("tcmd 2");
  CHECK(sent.empty());
  ge::classic::Q3PlayerState ps{};
  ps.persistant[ge::classic::kQ3PersAttacker] = 5;
  shooters_edge::hud::q3_hud_see(memory, ps, 1000);  // the first state: no blow yet
  shooters_edge::hud::q3_hud_aim(memory, 3, 1000);
  ps.damage_event = 1, ps.damage_count = 10;
  shooters_edge::hud::q3_hud_see(memory, ps, 1500);
  con.execute("tell_target hello there");
  con.execute("tell_attacker nice shot");
  con.execute("tcmd 2");
  const std::vector<std::string> want = {"tell 3 hello there", "tell 5 nice shot", "gc 3 2"};
  CHECK(sent == want);
  // The name under the crosshair is gone a second later: the line has nobody to go to.
  shooters_edge::hud::q3_hud_see(memory, ps, 2600);
  sent.clear();
  con.execute("tell_target still there?");
  CHECK(sent.empty());
}

// messagemode3 opens a chat line to the player aimed at, messagemode4 to whoever last hurt the
// player, their number handed to the chat as the one player; with nobody, no line opens.
TEST(the_chat_line_opens_to_the_player_aimed_at_or_the_last_attacker) {
  ge::console::Console con;
  ge::console::ConsoleView view(con);
  con.add_command("messagemode3", "", [](ge::console::Console&, const ge::console::Args&) {});
  shooters_edge::hud::Q3HudMemory memory;
  shooters_edge::client::add_q3_target_commands(con, memory, &view);
  con.execute("messagemode3");
  con.execute("messagemode4");
  CHECK(!view.chatting());
  ge::classic::Q3PlayerState ps{};
  ps.persistant[ge::classic::kQ3PersAttacker] = 5;
  shooters_edge::hud::q3_hud_see(memory, ps, 1000);
  shooters_edge::hud::q3_hud_aim(memory, 3, 1000);
  ps.damage_event = 1, ps.damage_count = 10;
  shooters_edge::hud::q3_hud_see(memory, ps, 1500);
  con.execute("messagemode3");
  CHECK(view.chatting() && view.chat_to() == ge::console::ChatTo::one && view.chat_who() == "3");
  view.close_chat();
  con.execute("messagemode4");
  CHECK(view.chatting() && view.chat_who() == "5");
}

// timescale and fixedtime are cheats told to the server this window runs; s_doppler sets the
// shift every Quake III sound is heard with; a typed levelshot asks the server, and the screen
// takes the picture only when the server it runs asks.
TEST(the_games_speed_doppler_and_levelshot_reach_the_window_and_its_server) {
  ge::console::Console c;
  std::vector<std::string> lines;
  for (const char* word : {"hostline", "cmd", "levelshot"})
    c.add_command(word, "", [&lines, word](ge::console::Console&, const ge::console::Args& a) {
      lines.push_back(std::string(word) + " " + a.rest(0));
    });
  c.cvars().add({.name = "sv_cheats", .fallback = "0"});
  c.cvars().add({.name = "sv_running", .fallback = "0"});
  c.cvars().set_layer("game:q3");
  client::GameCvarValues values;
  client::add_q3_cvars(c, values, client::GameBindings{});
  c.execute("timescale 2\n");  // no cheats: refused here, nothing told
  CHECK(lines.empty());
  c.execute("sv_cheats 1; timescale 2; fixedtime 10\n");
  const std::vector<std::string> told = {"hostline timescale 2", "hostline fixedtime 10"};
  CHECK(lines == told);
  c.execute("s_doppler 0.5\n");
  CHECK(client::q3_doppler_strength() == 0.5f);
  c.execute("s_doppler 1\n");
  lines.clear();
  c.execute("levelshot\n");
  CHECK(lines.size() == 1 && lines[0] == "cmd levelshot");
  // The server's clientLevelShot: the picture is the window's, only of its own server.
  client::ScreenSetup setup;
  setup.console = &c;
  const auto screen = client::make_q3_screen(setup);
  ui::DrawList dl;
  dl.begin(640, 480);
  const auto asked = [](int time) {
    client::DemoState ds = frame(time);
    ds.map = "q3dm1";
    auto view = std::make_shared<client::Q3DemoView>(*client::q3_demo_view(ds));
    view->level_shot = true;
    ds.module_view = std::move(view);
    return ds;
  };
  lines.clear();
  screen->draw_recorded(dl, asked(5000), nullptr, 0, 0, 640, 480, "");
  CHECK(lines.empty());  // a server elsewhere
  screen->draw_recorded(dl, frame(5100), nullptr, 0, 0, 640, 480, "");
  c.cvars().set("sv_running", "1", ge::console::Source::code);
  screen->draw_recorded(dl, asked(5200), nullptr, 0, 0, 640, 480, "");
  screen->draw_recorded(dl, asked(5300), nullptr, 0, 0, 640, 480, "");  // once
  CHECK(lines.size() == 1 && lines[0] == "levelshot q3dm1");
}

TEST(the_maps_picture_settings_reach_the_switches_the_picture_reads) {
  ge::console::Console c;
  c.cvars().set_layer("game:q3");
  client::GameCvarValues values;
  ge::classic::Q3FxSwitches on;
  client::GameBindings b;
  b.q3fx = &on;
  client::add_q3_cvars(c, values, b);
  c.execute("r_drawworld 0; r_novis 1; r_znear 1\n");  // cheats: refused without them
  CHECK(on.draw_world && !on.no_vis && on.near_units == 4.0f);
  c.execute("sv_cheats 1; r_drawworld 0; r_novis 1; r_nocull 1; r_lockpvs 1; r_nocurves 1\n");
  c.execute("r_showcluster 1; r_znear 1; r_lodCurveError 500\n");
  CHECK(!on.draw_world && on.no_vis && on.no_cull && on.lock_vis && on.no_curves);
  CHECK(on.show_cluster && on.near_units == 1.0f && on.curve_error == 500.0f);
  CHECK(on.subdivisions == 4.0f);  // the curves' cut, archived, read with the next map
  c.execute("r_subdivisions 2\n");
  CHECK(on.subdivisions == 2.0f);
  CHECK(!on.vertex_light && on.detail_stages);
  c.execute("r_vertexLight 1; r_detailtextures 0\n");
  CHECK(on.vertex_light && !on.detail_stages);
  c.execute("r_ambientScale 0.3; r_directedScale 2; r_lodscale 10; r_lodbias 1\n");
  CHECK(on.ambient_scale == 0.3f && on.directed_scale == 2.0f);
  CHECK(on.lod_scale == 10.0f && on.lod_bias == 1);
  c.execute("r_inGameVideo 0; r_overBrightBits 0; r_mapOverBrightBits 3\n");
  CHECK(!on.wall_films && on.bright_bits == 0 && on.map_bright_bits == 3);
}

TEST(the_games_mouse_moves_are_in_its_commands_unit) {
  // m_forward and m_side are the game's own: a 127th of a held key a step, written to the move's
  // settings in its unit (a held key 320); the shooter's own come back when the game leaves.
  ge::console::Console c;
  ge::shooter::Controls controls;
  ge::shooter::add_control_cvars(c, controls);
  CHECK(controls.m_forward == 1 && controls.m_side == 0.8);
  c.cvars().set_layer("game:q3");
  client::add_q3_config_names(c);
  const double scale = 320.0 / 127.0;
  CHECK(c.cvars().find("m_forward")->value == "0.25");
  CHECK(controls.m_forward == 0.25 * scale && controls.m_side == 0.25 * scale);
  c.execute("m_side -0.5\n");
  CHECK(controls.m_side == -0.5 * scale);
  c.drop_layer("game:q3");
  CHECK(controls.m_forward == 1 && controls.m_side == 0.8);
}
