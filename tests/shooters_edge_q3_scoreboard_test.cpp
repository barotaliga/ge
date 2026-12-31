// Tests: Quake III Arena's scoreboard laid out
// (games/shooters_edge/games/q3/hud/q3_scoreboard.cpp): when it is up and how it fades, the place
// in words, tall lines for few players and short for many, the player's own line lit and added when
// the list has no room, teams over their bands with the leader first, and a line's marker.
//
// ge:summary Tests: Quake III Arena's scoreboard: up and fading, place words, lines, bands, markers
// ge:keywords test q3 scoreboard q3_scoreboard_layout q3_place_words fade team-bands own-line
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_scoreboard_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/hud/q3_scoreboard.hpp"

namespace {

namespace hud = shooters_edge::hud;
using Kind = hud::Q3HudOp::Kind;
using Ops = std::vector<hud::Q3HudOp>;

hud::Q3BoardRow row(int client, int score, int team = 0) {
  hud::Q3BoardRow r;
  r.client = client, r.score = score, r.ping = 40 + client, r.minutes = 3, r.team = team;
  r.name = "player" + std::to_string(client);
  r.head_model = "models/players/sarge/head.md3";
  r.head_icon = "models/players/sarge/icon_default";
  return r;
}

hud::Q3BoardInput board(int players) {
  hud::Q3BoardInput in;
  in.key = true;
  in.time = 10000;
  for (int i = 0; i < players; ++i) in.rows.push_back(row(i, 20 - i));
  return in;
}

const hud::Q3HudOp blank{};
// The first op that `pred` takes, or a blank one (`found` says which).
template <class Pred>
const hud::Q3HudOp& first(const Ops& ops, Pred pred) {
  const auto it = std::find_if(ops.begin(), ops.end(), pred);
  return it != ops.end() ? *it : blank;
}
const hud::Q3HudOp& line_with(const Ops& ops, std::string_view part) {
  return first(ops, [&](const hud::Q3HudOp& o) {
    return o.kind == Kind::text && o.text.find(part) != std::string::npos;
  });
}
int count(const Ops& ops, Kind kind) {
  return static_cast<int>(
      std::count_if(ops.begin(), ops.end(), [&](const hud::Q3HudOp& o) { return o.kind == kind; }));
}

TEST(a_place_is_said_in_words_the_first_three_in_their_colours) {
  CHECK(hud::q3_place_words(1, false) == "^41st^7");
  CHECK(hud::q3_place_words(2, true) == "Tied for ^12nd^7");
  CHECK(hud::q3_place_words(3, false) == "^33rd^7");
  CHECK(hud::q3_place_words(4, false) == "4th" && hud::q3_place_words(11, false) == "11th");
  CHECK(hud::q3_place_words(12, false) == "12th" && hud::q3_place_words(13, false) == "13th");
  CHECK(hud::q3_place_words(21, false) == "21st" && hud::q3_place_words(22, false) == "22nd");
  CHECK(hud::q3_place_words(23, false) == "23rd" && hud::q3_place_words(30, false) == "30th");
}

TEST(the_board_is_up_while_held_fades_for_a_fifth_of_a_second_and_is_gone) {
  hud::Q3BoardInput in = board(2);
  Ops ops;
  CHECK(hud::q3_scoreboard_layout(in, ops) && !ops.empty());
  CHECK(line_with(ops, "player0").tint.a == 1);
  in.key = false, in.let_go = 9900;  // let go a tenth of a second ago: half way out
  ops.clear();
  CHECK(hud::q3_scoreboard_layout(in, ops));
  CHECK(line_with(ops, "player0").tint.a == 0.5F);
  in.let_go = 9800;
  ops.clear();
  CHECK(!hud::q3_scoreboard_layout(in, ops) && ops.empty());
  in.let_go = 0;  // never up
  CHECK(!hud::q3_scoreboard_layout(in, ops));
  // Dead: up with no key; but not in a warm-up, where only the key brings it.
  in.forced = true;
  CHECK(hud::q3_scoreboard_layout(in, ops));
  in.warm_up = true;
  ops.clear();
  CHECK(!hud::q3_scoreboard_layout(in, ops));
  in.key = true;
  CHECK(hud::q3_scoreboard_layout(in, ops));
}

TEST(a_free_for_all_says_the_place_heads_the_columns_and_lights_the_players_own_line) {
  hud::Q3BoardInput in = board(3);
  in.client = 1, in.rank = 1, in.own_score = 19;
  in.fragged_by = "Sarge";
  Ops ops;
  hud::q3_scoreboard_layout(in, ops);
  const hud::Q3HudOp& killer = line_with(ops, "Fragged by Sarge");
  CHECK(killer.y == 40 && killer.x == 192);
  const hud::Q3HudOp& place = line_with(ops, "place with 19");
  CHECK(place.text == "^12nd^7 place with 19" && place.y == 60);
  CHECK(place.x == 184);  // the marks take no room
  const hud::Q3HudOp& head = first(ops, [](const auto& o) { return o.name == "menu/tab/ping"; });
  CHECK(head.x == 264 && head.y == 86 && head.w == 64 && head.h == 32);
  // Tall lines 40 apart, the head 48 a side lifted over the words.
  const hud::Q3HudOp& l0 = line_with(ops, "player0");
  const hud::Q3HudOp& l1 = line_with(ops, "player1");
  CHECK(l0.text == "   20   40    3 player0" && l0.x == 160 && l0.y == 118 && l1.y == 158);
  const hud::Q3HudOp& face = first(ops, [](const auto& o) { return o.kind == Kind::figure; });
  CHECK(face.x == 112 && face.y == 102 && face.w == 48 && face.yaw == 180);
  // The own line: a red bar (second place) under the words.
  const hud::Q3HudOp& lit = first(ops, [](const auto& o) { return o.kind == Kind::fill; });
  CHECK(lit.x == 176 && lit.y == 158 && lit.w == 512 && lit.h == 17);
  CHECK(lit.tint.r == 0.7F && lit.tint.g == 0 && lit.tint.b == 0 && lit.tint.a == 0.7F);
  CHECK(count(ops, Kind::fill) == 1);
}

TEST(many_players_get_short_lines_and_the_own_line_is_added_when_there_was_no_room) {
  hud::Q3BoardInput in = board(20);
  in.client = 19, in.rank = 19;
  in.icons_3d = false;
  Ops ops;
  hud::q3_scoreboard_layout(in, ops);
  CHECK(line_with(ops, "player1").y == 118 + 16 && line_with(ops, "player16").y == 118 + 16 * 16);
  CHECK(!line_with(ops, "player17").text.size());  // seventeen lines, no more
  const hud::Q3HudOp& face =
      first(ops, [](const auto& o) { return o.name == "models/players/sarge/icon_default"; });
  CHECK(face.kind == Kind::picture && face.w == 16 && face.y == 118);
  // The own line under the list and the watchers' (empty) part.
  const hud::Q3HudOp& own = line_with(ops, "player19");
  CHECK(own.y == 118 + 16 * 17 + 16 + 16);
  CHECK(first(ops, [](const auto& o) { return o.kind == Kind::fill; }).y == own.y);
  // A watcher and one still connecting read differently.
  in = board(2);
  in.rows[1].team = 3;
  in.rows.push_back(row(5, 0));
  in.rows[2].ping = -1;
  ops.clear();
  hud::q3_scoreboard_layout(in, ops);
  CHECK(line_with(ops, "player1").text == " SPECT  41    3 player1");
  CHECK(line_with(ops, "player5").text == " connecting    player5");
  CHECK(line_with(ops, "player5").y == 158 && line_with(ops, "player1").y == 158 + 40 + 16);
}

TEST(a_team_game_says_who_leads_and_lists_the_leader_first_each_over_its_band) {
  hud::Q3BoardInput in = board(0);
  in.game_type = 4;
  in.red = 1, in.blue = 3;
  in.rows = {row(0, 9, 1), row(1, 8, 2), row(2, 7, 2), row(3, 0, 3)};
  in.client = 2, in.rank = 0;
  Ops ops;
  hud::q3_scoreboard_layout(in, ops);
  CHECK(line_with(ops, "leads").text == "Blue leads 3 to 1");
  // Blue first, half a line down; its band laid over its two lines.
  CHECK(line_with(ops, "player1").y == 138 && line_with(ops, "player2").y == 178);
  std::vector<const hud::Q3HudOp*> bands;
  for (const auto& o : ops)
    if (o.name == "gfx/2d/colorbar") bands.push_back(&o);
  CHECK(bands.size() == 2);
  if (bands.size() == 2) {
    CHECK(bands[0]->tint.b == 1 && bands[0]->tint.r == 0 && bands[0]->tint.a == 0.33F);
    CHECK(bands[0]->x == 0 && bands[0]->y == 122 && bands[0]->w == 640 && bands[0]->h == 96);
    CHECK(bands[1]->tint.r == 1 && bands[1]->y == 138 + 80 + 16 - 16 && bands[1]->h == 56);
  }
  CHECK(line_with(ops, "player0").y == 234 && line_with(ops, "player3").y == 290);
  // On a team the own line is lit grey whatever the place.
  const hud::Q3HudOp& lit = first(ops, [](const auto& o) { return o.kind == Kind::fill; });
  CHECK(lit.y == 178 && lit.tint.r == 0.7F && lit.tint.b == 0.7F);
  in.red = 3;
  ops.clear();
  hud::q3_scoreboard_layout(in, ops);
  CHECK(line_with(ops, "tied").text == "Teams are tied at 3" && line_with(ops, "player0").y == 138);
}

TEST(a_lines_marker_is_a_flag_a_bots_skill_a_handicap_or_a_tournaments_record) {
  hud::Q3BoardInput in = board(4);
  in.flag_model[1] = "models/flags/r_flag.md3";
  in.flag_icon[1] = "icons/iconf_red1";
  in.rows[0].flag = 1;
  in.rows[0].bot_skill = 4;  // the flag wins
  in.rows[1].bot_skill = 4;
  in.rows[2].handicap = 70;
  in.rows[3].ready = true;
  Ops ops;
  hud::q3_scoreboard_layout(in, ops);
  const hud::Q3HudOp& flag =
      first(ops, [](const auto& o) { return o.name == "models/flags/r_flag.md3"; });
  CHECK(flag.kind == Kind::figure && flag.x == 80 && flag.y == 110 && flag.w == 32);
  const hud::Q3HudOp& skill = first(ops, [](const auto& o) { return o.name == "menu/art/skill4"; });
  CHECK(skill.y == 150 && skill.w == 32);
  CHECK(count(ops, Kind::picture) == 4 + 1);  // the heads of the columns, one skill
  const hud::Q3HudOp& held_back = line_with(ops, "70");
  CHECK(held_back.text == "70" && held_back.w == 8 && held_back.y == 198 && !held_back.shadow);
  const hud::Q3HudOp& ready = line_with(ops, "READY");
  CHECK(ready.x == 80 && ready.y == 238 && ready.one_colour && ready.shadow);
  // A tournament: wins and losses, under the handicap when a person has one.
  in.game_type = 1;
  in.rows[2].wins = 3, in.rows[2].losses = 1;
  ops.clear();
  hud::q3_scoreboard_layout(in, ops);
  CHECK(line_with(ops, "70").y == 190 && line_with(ops, "3/1").y == 206);
  CHECK(line_with(ops, "0/0").y == 158);  // the flag's line has none; the bot's at its height
}

TEST(the_watchers_board_is_black_with_giant_lines_the_players_in_slot_order) {
  hud::Q3BoardInput in = board(3);
  in.rows[0].client = 5;  // the leader joined last
  in.rows[2].team = 3;    // a watcher is not listed
  Ops ops;
  hud::q3_watcher_board_layout(in, "", 125'400, ops);
  CHECK(ops.front().kind == Kind::fill && ops.front().w == 640 && ops.front().h == 480);
  CHECK(ops.front().tint.r == 0 && ops.front().tint.a == 1);
  const hud::Q3HudOp& title = line_with(ops, "Scoreboard");
  CHECK(title.y == 8 && title.x == 160.0F && title.w == 32 && title.h == 48);
  CHECK(title.shadow && title.one_colour);
  CHECK(line_with(ops, "2:05").y == 64);
  // Slot 1 (score 19) first at 160, slot 5 (score 20) under it; the scores end at 632.
  const std::string first_name = in.rows[1].name, second_name = in.rows[0].name;
  CHECK(line_with(ops, first_name).y == 160 && line_with(ops, first_name).x == 8);
  CHECK(line_with(ops, second_name).y == 224);
  CHECK(line_with(ops, "19").x == 632 - 2 * 32 && line_with(ops, "19").y == 160);
  CHECK(count(ops, Kind::text) == 2 + 2 * 2);
  // A team game: the two teams; the server's message of the day as the title.
  in.game_type = 4, in.red = 3, in.blue = 12;
  ops.clear();
  hud::q3_watcher_board_layout(in, "Welcome", 0, ops);
  CHECK(line_with(ops, "Welcome").y == 8 && line_with(ops, "0:00").y == 64);
  CHECK(line_with(ops, "Red Team").y == 160 && line_with(ops, "Blue Team").y == 224);
  CHECK(line_with(ops, "12").y == 224 && line_with(ops, "12").x == 632 - 64);
}

}  // namespace
