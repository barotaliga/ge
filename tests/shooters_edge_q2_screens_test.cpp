// Quake II's screens (games/q2/server/q2_screens.hpp): the scoreboard and the help computer as
// layout programs, the commands that show and hide them, their refresh, the wire's layout message
// and the window drawing them over the bar.
//
// ge:summary Tests: Quake II's scoreboard and help computer, their commands, wire and drawing
// ge:keywords q2 scoreboard help-computer layout screen test
// ge:skill testing shooter
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q2/client/q2_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_bar.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_screens.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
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

bool has(const std::string& text, const std::string& part) {
  return text.find(part) != std::string::npos;
}

}  // namespace

TEST(score_toggles_the_scoreboard_with_the_viewers_dog_tag) {
  auto g = game("1");
  run(*g, 20);
  g->p(1).frags = 4;
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  const std::string& lay = g->seen(0).layout;
  CHECK(g->p(0).screen == sv::kScreenScores && (g->seen(0).numbers.stats[13] & 1) == 1);
  // Ben leads in the first block, Ana under him with her tag behind her name.
  CHECK_MSG(has(lay, "client 0 32 1 4 ") && has(lay, "xv 32 yv 64 picn tag1 client 0 64 0 0 "),
            lay);
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  CHECK(g->p(0).screen == sv::kScreenNone && g->seen(0).numbers.stats[13] == 0);
  CHECK(g->seen(0).layout == lay);  // the client keeps the last one, undrawn
}

TEST(twelve_blocks_in_two_columns_and_the_rest_left_out) {
  auto g = game("1", 14);
  run(*g, 20);
  for (int i = 0; i < 14; i++) g->p(i).frags = static_cast<float>(14 - i);
  const std::string lay = sv::q2_scoreboard(g->s(), -1, -1);
  CHECK_MSG(has(lay, "client 0 32 0 14 ") && has(lay, "client 0 192 5 9 "), lay);
  CHECK_MSG(has(lay, "client 160 32 6 8 ") && has(lay, "client 160 192 11 3 "), lay);
  CHECK(!has(lay, " 12 2 ") && !has(lay, "client 160 224"));
  CHECK(lay.size() <= sv::kLayoutMost);
}

TEST(an_open_scoreboard_is_written_again_every_32_frames) {
  auto g = game("1");
  run(*g, 20);
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  g->p(1).frags = 7;
  const int64_t at = g->s().frame_number;
  while (g->s().frame_number < at + 33) run(*g, 1);
  CHECK_MSG(has(g->seen(0).layout, "client 0 32 1 7 "), g->seen(0).layout);
}

TEST(dying_in_deathmatch_shows_the_killer_and_respawning_closes_it) {
  auto g = game("1");
  run(*g, 20);
  sv::fight_kill(g->s(), 0, 1, -1);
  run(*g, 1);
  CHECK(g->p(0).screen == sv::kScreenScores);
  CHECK_MSG(has(g->seen(0).layout, "xv 32 yv 64 picn tag2 client 0 64 1 "), g->seen(0).layout);
  sv::fight_spawn(g->s(), 0);
  run(*g, 1);
  CHECK(g->p(0).screen == sv::kScreenNone);
}

TEST(help_in_single_player_shows_the_help_computer_and_score_closes_it) {
  auto g = game("0", 1);
  run(*g, 20);
  g->s().help[0] = "Find the \"data\" cd.";
  CHECK(g->r.client_command(0, "help") == sv::CommandResult::mod);
  const std::string& lay = g->seen(0).layout;
  CHECK(g->p(0).screen == sv::kScreenHelp && g->seen(0).numbers.stats[13] == 1);
  CHECK_MSG(has(lay, "xv 32 yv 8 picn help ") && has(lay, "yv 24 cstring2 \"hall\"") &&
                has(lay, "yv 54 cstring2 \"Find the data cd.\""),
            lay);
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);  // no scores alone
  CHECK(g->p(0).screen == sv::kScreenNone);
  CHECK(g->r.client_command(0, "help") == sv::CommandResult::mod);
  CHECK(g->r.client_command(0, "putaway") == sv::CommandResult::mod);
  CHECK(g->p(0).screen == sv::kScreenNone);
}

TEST(the_help_computer_is_written_again_while_open_and_help_always_closes_it) {
  auto g = game("0", 1);
  run(*g, 20);
  CHECK(g->r.client_command(0, "help") == sv::CommandResult::mod);
  g->s().monsters_total = 5;
  g->s().monsters_killed = 3;
  g->s().help[0] = "New orders.";  // news while it is open is read by the next rewrite
  g->s().help_changed++;
  const int64_t at = g->s().frame_number;
  while (g->s().frame_number < at + 33) run(*g, 1);
  CHECK_MSG(has(g->seen(0).layout, "  3/  5") && has(g->seen(0).layout, "New orders."),
            g->seen(0).layout);
  CHECK(g->p(0).help_unread == 0);
  g->s().help_changed++;  // more news: help still closes it
  CHECK(g->r.client_command(0, "help") == sv::CommandResult::mod);
  CHECK(g->p(0).screen == sv::kScreenNone);
}

TEST(the_dead_see_the_scoreboard_whatever_the_toggle) {
  auto g = game("1");
  run(*g, 20);
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  sv::fight_kill(g->s(), 0, 1, -1);  // open at death: the toggle flips it off
  run(*g, 1);
  CHECK(g->p(0).screen == sv::kScreenNone);
  CHECK((g->seen(0).numbers.stats[13] & 1) == 1);  // still shown while he is dead
}

TEST(the_wire_sends_the_layout_once_when_it_changes) {
  auto g = game("1");
  run(*g, 20);
  sv::Q2Wire w;
  sv::Q2Signon signon;
  sv::q2_signon_parts(w, *g->r, 0, {}, signon);
  std::vector<uint8_t> block, reliable;
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  sv::q2_frame(w, *g->r, int32_t(g->s().frame_number), nullptr, block, &reliable);
  const std::string lay = g->seen(0).layout;
  std::vector<uint8_t> want{4};
  want.insert(want.end(), lay.begin(), lay.end());
  want.push_back(0);
  CHECK(std::search(reliable.begin(), reliable.end(), want.begin(), want.end()) != reliable.end());
  reliable.clear();
  sv::q2_frame(w, *g->r, int32_t(g->s().frame_number), nullptr, block, &reliable);
  CHECK(std::search(reliable.begin(), reliable.end(), want.begin(), want.end()) == reliable.end());
}

TEST(the_window_draws_the_scoreboard_over_the_bar_only_while_it_is_up) {
  auto g = game("1");
  run(*g, 20);
  cl::Q2Bar bar;
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  const size_t bare = bar.ops.size();
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  const bool named =
      std::any_of(bar.ops.begin(), bar.ops.end(), [](const auto& op) { return op.text == "Ana"; });
  CHECK_MSG(bar.ops.size() > bare && named, std::to_string(bar.ops.size()));
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  CHECK(bar.ops.size() == bare);
}

// F1 in a recording played back shows the last layout sent, though its flag has it down; in a
// game it does not, and with scr_draw2d 3 it shows the layout that setting hides.
TEST(f1_shows_the_last_layout_in_a_recording_and_past_scr_draw2d_3) {
  auto g = game("1");
  run(*g, 20);
  cl::Q2Bar bar;
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  const size_t bare = bar.ops.size();
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);  // down again, kept
  bar.f1 = 1;
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  CHECK(bar.ops.size() == bare);
  bar.f1 = 2;
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  CHECK(bar.ops.size() > bare);
  cl::Screen2D screen;
  screen.draw2d = 3;
  bar.shared_2d = &screen;
  CHECK(g->r.client_command(0, "score") == sv::CommandResult::mod);  // up
  bar.f1 = 0;
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  const size_t hidden = bar.ops.size();
  bar.f1 = 1;
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  CHECK(bar.ops.size() > hidden);
}

TEST(inven_sends_the_counts_and_shows_while_alive) {
  auto g = game("0", 1);
  run(*g, 20);
  sv::SqBody& b = g->p(0).body;
  b.counts[sv::sq_item("weapon_shotgun")] = 1;
  b.ammo[static_cast<int>(sv::SqAmmo::shells)] = 25;
  CHECK(g->r.client_command(0, "inven") == sv::CommandResult::mod);
  const std::vector<int16_t>& inv = g->seen(0).inventory;
  CHECK(inv.size() == 256 && inv[7] == 1 && inv[8] == 1 && inv[18] == 25 && inv[9] == 0);
  CHECK(g->seen(0).numbers.stats[13] == 2);
  b.ammo[static_cast<int>(sv::SqAmmo::shells)] = 5;  // the counts sent every frame while open
  run(*g, 20);
  CHECK(g->seen(0).inventory[18] == 5);
  CHECK(g->r.client_command(0, "help") == sv::CommandResult::mod);  // help closes it
  CHECK(!g->p(0).inven_open && g->seen(0).numbers.stats[13] == 1);
}

TEST(the_selection_commands_step_through_what_is_held) {
  auto g = game("0", 1);
  run(*g, 20);
  sv::SqBody& b = g->p(0).body;
  b.counts[sv::sq_item("weapon_shotgun")] = 1;
  b.counts[sv::sq_item("item_quad")] = 1;
  b.selected = 7;
  CHECK(g->r.client_command(0, "invnext") == sv::CommandResult::mod);
  CHECK(b.selected == 8);
  CHECK(g->r.client_command(0, "invnext") == sv::CommandResult::mod);
  CHECK(b.selected == 23);
  CHECK(g->r.client_command(0, "invnext") == sv::CommandResult::mod);
  CHECK(b.selected == 7);  // wrapped
  CHECK(g->r.client_command(0, "invprevw") == sv::CommandResult::mod);
  CHECK(b.selected == 8);
  CHECK(g->r.client_command(0, "invnextp") == sv::CommandResult::mod);
  CHECK(b.selected == 23);
  b.counts[sv::sq_item("item_quad")] = 0;
  CHECK(g->r.client_command(0, "invnextp") == sv::CommandResult::mod);
  CHECK(b.selected == -1);  // none found: none selected, weapons or not
}

TEST(invuse_uses_the_selected_item_and_says_when_there_is_none) {
  auto g = game("0", 1);
  run(*g, 20);
  sv::SqBody& b = g->p(0).body;
  b.counts[sv::sq_item("item_quad")] = 1;
  b.selected = 23;
  CHECK(g->r.client_command(0, "invuse") == sv::CommandResult::mod);
  CHECK(g->p(0).quad_until > g->s().level_time && b.counts[sv::sq_item("item_quad")] == 0);
  CHECK(b.selected == sv::kSqBlasterNumber);  // his last one used: stepped on to what he holds
  b.selected = -1;
  const int64_t before = g->s().out.events_total;
  CHECK(g->r.client_command(0, "invuse") == sv::CommandResult::mod);
  bool told = false;
  for (const sv::NetEvent& e : g->s().out.events)
    told |= e.kind == sv::EventKind::print && e.text == "No item to use.\n";
  CHECK(told && g->s().out.events_total > before);
}

TEST(the_window_draws_the_inventory_with_its_hotkeys) {
  auto g = game("0", 1);
  run(*g, 20);
  sv::SqBody& b = g->p(0).body;
  b.counts[sv::sq_item("weapon_shotgun")] = 1;
  b.selected = 8;
  CHECK(g->r.client_command(0, "inven") == sv::CommandResult::mod);
  sv::bar_rows(g->s());
  const std::map<std::string, std::string> binds = {{"2", "use Shotgun"}, {"q", "+attack"}};
  cl::Q2Bar bar;
  bar.binds = &binds;
  bar.now = 0.15;  // the cursor's on half
  cl::run_q2_bar(bar, g->r->world, 0, g->s().frame_number, 640, 480);
  const auto find = [&](const std::string& text) {
    return std::find_if(bar.ops.begin(), bar.ops.end(),
                        [&](const auto& op) { return op.text == text; });
  };
  const auto blaster = find("         1 Blaster");
  const auto shotgun = find("     2   1 Shotgun");
  CHECK(blaster != bar.ops.end() && blaster->alt);
  CHECK(shotgun != bar.ops.end() && !shotgun->alt && shotgun->x == 192 + 24 &&
        shotgun->y == 120 + 48);
  CHECK(find(std::string(1, '\x0f')) != bar.ops.end());
  CHECK(std::any_of(bar.ops.begin(), bar.ops.end(),
                    [](const auto& op) { return op.name == "inventory"; }));
}

TEST(invnextw_and_invprevp_step_through_the_weapons_and_the_powerups_alone) {
  auto g = game("0", 1);
  run(*g, 20);
  sv::SqBody& b = g->p(0).body;
  const int shotgun = sv::sq_item("weapon_shotgun"), quad = sv::sq_item("item_quad");
  const int breather = sv::sq_item("item_breather");
  b.counts[shotgun] = 1;
  b.counts[quad] = 1;
  b.counts[breather] = 1;
  // The selection is an item number (the inventory message's), not a row of the item table.
  const int n_shotgun = sv::sq_item_number(shotgun), n_quad = sv::sq_item_number(quad);
  const int n_breather = sv::sq_item_number(breather);
  b.selected = n_quad;
  CHECK(g->r.client_command(0, "invnextw") == sv::CommandResult::mod);
  CHECK(b.selected == n_shotgun || b.selected == sv::kSqBlasterNumber);  // a weapon, wrapping
  b.selected = n_shotgun;
  CHECK(g->r.client_command(0, "invprevp") == sv::CommandResult::mod);
  CHECK(b.selected == n_quad || b.selected == n_breather);
  const int first = b.selected;
  CHECK(g->r.client_command(0, "invprevp") == sv::CommandResult::mod);
  CHECK(b.selected != first && (b.selected == n_quad || b.selected == n_breather));
}

TEST(invdrop_drops_the_selected_item_and_says_when_it_cannot) {
  auto g = game("0", 1);
  run(*g, 20);
  sv::SqBody& b = g->p(0).body;
  const auto told = [&](const char* line) {
    for (const sv::NetEvent& e : g->s().out.events)
      if (e.kind == sv::EventKind::print && e.text == line) return true;
    return false;
  };
  b.selected = -1;
  for (int& c : b.counts) c = 0;
  CHECK(g->r.client_command(0, "invdrop") == sv::CommandResult::mod);
  CHECK(told("No item to drop.\n"));
  b.armour = static_cast<decltype(b.armour)>(3);  // body armour worn: never thrown
  b.armour_count = 100;
  b.selected = 1;  // body armour's number
  CHECK(g->r.client_command(0, "invdrop") == sv::CommandResult::mod);
  CHECK(told("Item is not dropable.\n"));
  const int quad = sv::sq_item("item_quad");
  b.counts[quad] = 1;
  b.selected = sv::sq_item_number(quad);
  CHECK(g->r.client_command(0, "invdrop") == sv::CommandResult::mod);
  CHECK(b.counts[quad] == 0);  // thrown out ahead of him
}
