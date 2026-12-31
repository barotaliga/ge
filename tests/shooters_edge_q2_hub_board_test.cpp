// games/shooters_edge/games/q2/client/q2_hub_board.hpp: Quake II's score blocks and its
// capture-the-flag board for the hub, from a server's record, and the programs they are written in
// (games/q2/hud/q2_score_blocks.hpp): the letter limit a server's packet has.
//
// ge:summary Test: Quake II's scoreboards for the hub, and their layout programs
// ge:keywords test q2 hub scoreboard score-blocks ctf-board layout-program hub_board
// ge:skill net ui testing
#include "shooters_edge/games/q2/client/q2_hub_board.hpp"

#include "check.hpp"
#include "shooters_edge/games/q2/hud/q2_score_blocks.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace gn = ge::net;
using ge::hub::BoardItem;
using ge::hub::BoardSheet;

namespace {

gn::StatusPlayer player(const std::string& name, int score, const char* team = "",
                        int minutes = 0) {
  gn::StatusPlayer p;
  p.name = name, p.team = team;
  p.score = score;
  p.ping_ms = 41, p.minutes = static_cast<uint16_t>(minutes);
  return p;
}

cl::HubBoardArt art() {
  cl::HubBoardArt a;
  a.pictures["grunt"] = {32, 32};
  a.pictures["ctfsb1"] = a.pictures["ctfsb2"] = {128, 32};
  for (int i = 0; i < 10; i++) a.pictures["num_" + std::to_string(i)] = {16, 24};
  return a;
}

const BoardItem* find(const BoardSheet& s, std::string_view text) {
  for (const BoardItem& i : s.items)
    if (i.text.find(text) != std::string::npos) return &i;
  return nullptr;
}

}  // namespace

TEST(each_player_is_a_block_best_first_in_two_columns) {
  gn::Status s;
  for (int i = 0; i < 14; i++) s.players.push_back(player("n" + std::to_string(10 + i), i));
  s.players[0].flags = gn::kPlayerSpectator;
  BoardSheet out;
  CHECK(cl::kQ2HubBoard.layout(s, art(), out));
  const BoardItem *best = find(out, "n23"), *next = find(out, "n22"), *last = find(out, "n11");
  CHECK(best != nullptr && next != nullptr && last != nullptr);
  if (best == nullptr || next == nullptr || last == nullptr) return;
  CHECK(best->alt && next->y - best->y == 32 && next->x == best->x);
  CHECK(last->x - best->x == 160);       // thirteen: seven, then six
  CHECK(find(out, "n10") == nullptr);    // who watches has no block
  CHECK(find(out, "Time:") == nullptr);  // nobody's minutes told
  CHECK(find(out, "Ping:  41") != nullptr);
  const BoardItem* icon = find(out, "grunt");
  CHECK(icon != nullptr && icon->kind == BoardItem::Kind::picture && icon->w == 32);
  s.players[3].minutes = 5;
  CHECK(cl::kQ2HubBoard.layout(s, art(), out) && find(out, "Time:  5") != nullptr);
}

TEST(sides_stand_side_by_side_under_their_captures) {
  gn::Status s;
  s.players = {player("rose", 9, "red"), player("ruby", 4, "red"), player("sky", 7, "blue"),
               player("eyes", 0)};
  s.players[3].flags = gn::kPlayerSpectator;
  s.teams.resize(2);
  s.teams[0].name = "blue", s.teams[0].score = 3;
  s.teams[1].name = "red", s.teams[1].score = 1;
  BoardSheet out;
  CHECK(cl::kQ2HubBoard.layout(s, art(), out));
  const BoardItem *red = find(out, "ctfsb1"), *blue = find(out, "ctfsb2");
  const BoardItem *one = find(out, "num_1"), *three = find(out, "num_3");
  CHECK(red != nullptr && blue != nullptr && one != nullptr && three != nullptr);
  if (red == nullptr || blue == nullptr || one == nullptr || three == nullptr) return;
  CHECK(red->x < one->x && one->x < blue->x && blue->x < three->x);
  CHECK(find(out, "  13/2") != nullptr && find(out, "   7/1") != nullptr);
  CHECK(find(out, "rose") != nullptr && find(out, "rose")->x < find(out, "sky")->x);
  CHECK(find(out, "Spectators") != nullptr && find(out, "eyes") != nullptr);
}

TEST(a_program_stops_at_the_block_that_would_not_fit) {
  const hud::Q2ScoreBlock rows[] = {{.client = 1, .score = 5, .tag = "tag1"}, {.client = 2}};
  const std::string all = hud::q2_score_blocks(rows, 6, 1000);
  CHECK(all == "xv 32 yv 32 picn tag1 client 0 32 1 5 0 0 client 0 64 2 0 0 0 ");
  CHECK(hud::q2_score_blocks(rows, 6, all.size() - 1) ==
        "xv 32 yv 32 picn tag1 client 0 32 1 5 0 0 ");
}
