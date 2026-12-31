// games/shooters_edge/games/q3/client/q3_hub_board.hpp: Quake III Arena's scoreboard for the hub,
// from a server's record: the heads, the lines and who leads, each team's band from edge to edge,
// no line left out, and no minutes where nobody's are told.
//
// ge:summary Test: Quake III Arena's scoreboard for the hub laid out from a server's record
// ge:keywords test q3 hub scoreboard column-heads team-bands hub_board
// ge:skill net ui testing
#include "shooters_edge/games/q3/client/q3_hub_board.hpp"

#include <algorithm>

#include "check.hpp"

namespace cl = shooters_edge::client;
namespace gn = ge::net;
using ge::hub::BoardItem;
using ge::hub::BoardSheet;

namespace {

gn::StatusPlayer player(const std::string& name, int score, const char* team = "",
                        int minutes = 0) {
  gn::StatusPlayer p;
  p.name = name, p.team = team;
  p.score = score;
  p.ping_ms = 50, p.minutes = static_cast<uint16_t>(minutes);
  return p;
}

const BoardItem* find(const BoardSheet& s, std::string_view text) {
  for (const BoardItem& i : s.items)
    if (i.text.find(text) != std::string::npos) return &i;
  return nullptr;
}

}  // namespace

TEST(a_free_for_all_lists_everyone_best_first) {
  gn::Status s;
  for (int i = 0; i < 24; i++)
    s.players.push_back(player("^1n" + std::to_string(10 + i), i, "", 2));
  BoardSheet out;
  CHECK(cl::kQ3HubBoard.layout(s, {}, out));
  const BoardItem *best = find(out, "n33"), *last = find(out, "n10");
  CHECK(best != nullptr && last != nullptr);
  if (best == nullptr || last == nullptr) return;
  CHECK(best->text == "   23   50    2 ^1n33");
  CHECK(best->w == 16 && best->coloured && best->rgb == 0xffffff && best->shadow);
  CHECK(last->y - best->y == 23 * 16);
  CHECK(find(out, "tab_time") != nullptr && find(out, "place") == nullptr);
}

TEST(minutes_nobody_tells_leave_the_board_and_the_names_move_up) {
  gn::Status s;
  s.players = {player("alone", 3)};
  BoardSheet out;
  CHECK(cl::kQ3HubBoard.layout(s, {}, out));
  CHECK(find(out, "tab_time") == nullptr);
  const BoardItem *line = find(out, "alone"), *head = find(out, "tab_name");
  CHECK(line != nullptr && head != nullptr);
  if (line != nullptr && head != nullptr) {
    CHECK(line->text == "    3   50 alone");
    CHECK(head->x - line->x == 11 * 16);  // over the names
  }
}

TEST(a_team_game_says_who_leads_and_bands_each_side) {
  gn::Status s;
  s.players = {player("rose", 9, "red"), player("sky", 7, "blue"), player("eyes", 0)};
  s.players[2].flags = gn::kPlayerSpectator;
  s.teams.resize(2);
  s.teams[0].name = "blue", s.teams[0].score = 3;
  s.teams[1].name = "red", s.teams[1].score = 1;
  BoardSheet out;
  CHECK(cl::kQ3HubBoard.layout(s, {}, out));
  CHECK(find(out, "Blue leads 3 to 1") != nullptr && find(out, "SPECT") != nullptr);
  const BoardItem *rose = find(out, "rose"), *sky = find(out, "sky");
  CHECK(rose != nullptr && sky != nullptr && sky->y < rose->y);
  int bands = 0;
  for (const BoardItem& i : out.items) {
    if (i.kind != BoardItem::Kind::fill) continue;
    bands++;
    CHECK(i.x == 0 && i.w == static_cast<float>(out.width) && i.alpha < 0.5f);
  }
  CHECK(bands == 2);
}

TEST(only_watchers_is_no_board) {
  gn::Status s;
  s.players = {player("eyes", 0)};
  s.players[0].flags = gn::kPlayerSpectator;
  BoardSheet out;
  CHECK(!cl::kQ3HubBoard.layout(s, {}, out));
}
