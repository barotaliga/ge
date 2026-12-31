// games/shooters_edge/games/q1/client/q1_hub_board.hpp: Quake's board of the scores key for the
// hub, from a server's record. The columns stand where the key's board has them; what a record does
// not tell is left out with its heading and what follows moves up; a team game has the teams' board
// over the players'; more players than the screen's rows are all listed.
//
// ge:summary Test: Quake's scoreboard for the hub laid out from a server's record
// ge:keywords test q1 qw hub scoreboard hub_board ranking team-board
// ge:skill net ui testing
#include "shooters_edge/games/q1/client/q1_hub_board.hpp"

#include <algorithm>

#include "check.hpp"

namespace cl = shooters_edge::client;
namespace gn = ge::net;
using ge::hub::BoardItem;
using ge::hub::BoardSheet;

namespace {

gn::StatusPlayer player(const char* name, int score, int ping, int minutes, const char* team = "") {
  gn::StatusPlayer p;
  p.name = name, p.team = team;
  p.score = score;
  p.ping_ms = static_cast<uint16_t>(ping), p.minutes = static_cast<uint16_t>(minutes);
  p.top = 4, p.bottom = 13;
  return p;
}

cl::HubBoardArt art() {
  cl::HubBoardArt a;
  a.pictures["ranking"] = {144, 24};
  for (size_t i = 0; i < a.palette.size(); i++) a.palette[i] = static_cast<uint8_t>(i / 3);
  return a;
}

const BoardItem* line(const BoardSheet& s, std::string_view text) {
  for (const BoardItem& i : s.items)
    if (i.kind == BoardItem::Kind::letters && i.text.find(text) != std::string::npos) return &i;
  return nullptr;
}

BoardSheet board(const gn::Status& s) {
  BoardSheet out;
  CHECK(cl::kQ1HubBoard.layout(s, art(), out));
  return out;
}

}  // namespace

TEST(a_free_for_all_has_the_key_s_columns_without_the_loss) {
  gn::Status s;
  s.players = {player("second", 5, 80, 3), player("first", 12, 13, 7)};
  const BoardSheet out = board(s);
  CHECK(line(out, "ping time frags name") != nullptr);
  CHECK(line(out, " pl ") == nullptr);
  const BoardItem *one = line(out, "first"), *two = line(out, "second");
  CHECK(one != nullptr && two != nullptr);
  if (one == nullptr || two == nullptr) return;
  CHECK(one->y < two->y && one->x == two->x);
  const auto is = [](const BoardItem& i, BoardItem::Kind k) { return i.kind == k; };
  CHECK(std::count_if(out.items.begin(), out.items.end(),
                      [&](auto& i) { return is(i, BoardItem::Kind::fill); }) == 4);
  CHECK(std::any_of(out.items.begin(), out.items.end(), [&](auto& i) {
    return is(i, BoardItem::Kind::picture) && i.text == "ranking" && i.w == 144;
  }));
}

TEST(minutes_nobody_tells_are_left_out_and_the_names_move_up) {
  gn::Status s;
  s.players = {player("first", 12, 13, 7)};
  const BoardSheet told = board(s);
  s.players[0].minutes = 0;
  const BoardSheet untold = board(s);
  CHECK(line(untold, "time") == nullptr && line(untold, "ping frags name") != nullptr);
  const BoardItem *a = line(told, "first"), *b = line(untold, "first");
  const BoardItem *head_a = line(told, "ping"), *head_b = line(untold, "ping");
  CHECK(a != nullptr && b != nullptr && head_a != nullptr && head_b != nullptr);
  if (a != nullptr && b != nullptr && head_a != nullptr && head_b != nullptr)
    CHECK((a->x - head_a->x) - (b->x - head_b->x) == 40);
}

TEST(a_team_game_has_the_teams_over_the_players_and_every_row_shows) {
  gn::Status s;
  for (int i = 0; i < 30; i++)
    s.players.push_back(
        player(("p" + std::to_string(100 + i)).c_str(), i, 20, 1, i % 2 == 0 ? "red" : "blue"));
  s.teams.resize(2);
  s.teams[0].name = "blue", s.teams[1].name = "red";
  const BoardSheet out = board(s);
  const BoardItem* teams = line(out, "low/avg/high team total players");
  const BoardItem* heads = line(out, "ping time frags team name");
  CHECK(teams != nullptr && heads != nullptr);
  if (teams != nullptr && heads != nullptr) CHECK(teams->y < heads->y);
  CHECK(line(out, "p100") != nullptr && line(out, "p129") != nullptr);
}

TEST(a_record_with_nobody_has_no_board) {
  BoardSheet out;
  CHECK(!cl::kQ1HubBoard.layout({}, art(), out));
}
