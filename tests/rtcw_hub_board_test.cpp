// games/shooters_edge/games/rtcw/client/rtcw_hub_board.hpp: Return to Castle Wolfenstein's
// scoreboard for the hub, from a server's record: each side's players in its own panel, the sides'
// scores only when they are told, the watchers shared under them, one list for a server that tells
// no sides, and no row left out.
//
// ge:summary Test: Return to Castle Wolfenstein's scoreboard for the hub, from a server's record
// ge:keywords test rtcw hub scoreboard side-panel axis allies watchers hub_board
// ge:skill net ui testing
#include "shooters_edge/games/rtcw/client/rtcw_hub_board.hpp"

#include <string>

#include "check.hpp"

namespace cl = shooters_edge::client;
namespace gn = ge::net;
using ge::hub::BoardItem;
using ge::hub::BoardSheet;

namespace {

gn::StatusPlayer player(const std::string& name, int score, const char* team, uint8_t flags = 0) {
  gn::StatusPlayer p;
  p.name = name, p.team = team;
  p.score = score, p.ping_ms = 50, p.flags = flags;
  return p;
}

const BoardItem* find(const BoardSheet& s, std::string_view text) {
  for (const BoardItem& i : s.items)
    if (i.text.find(text) != std::string::npos) return &i;
  return nullptr;
}

int count(const BoardSheet& s, std::string_view text) {
  int n = 0;
  for (const BoardItem& i : s.items) n += i.text == text ? 1 : 0;
  return n;
}

// Everything stands on the sheet, and the panels behind it.
void check_inside(const BoardSheet& s) {
  float foot = 0;
  for (const BoardItem& i : s.items) {
    CHECK(i.x >= 0 && i.y >= 0 && i.y + i.h <= float(s.height));
    if (i.kind == BoardItem::Kind::picture) foot = i.y + i.h;
  }
  for (const BoardItem& i : s.items) CHECK(i.y + i.h <= foot);
}

}  // namespace

TEST(each_side_has_its_panel_with_its_score_and_the_watchers_below) {
  gn::Status s;
  s.players = {player("low", 2, "axis"), player("^1best", 11, "axis"), player("ally", 5, "allies"),
               player("eyes", 0, "", gn::kPlayerSpectator)};
  s.teams = {{.name = "axis", .score = 1}, {.name = "allies", .score = 3}};
  BoardSheet out;
  CHECK(cl::kRtcwHubBoard.layout(s, {}, out));
  CHECK(find(out, "Axis [1] (2 players)") != nullptr);
  const BoardItem *axis = find(out, "Axis"), *allies = find(out, "Allies [3] (1 players)");
  const BoardItem *best = find(out, "^1best"), *low = find(out, "low"), *ally = find(out, "ally");
  const BoardItem *eyes = find(out, "eyes"), *score = find(out, "  11");
  CHECK(axis != nullptr && allies != nullptr && best != nullptr && low != nullptr);
  CHECK(ally != nullptr && eyes != nullptr && score != nullptr);
  if (!axis || !allies || !best || !low || !ally || !eyes || !score) return;
  CHECK(best->x == axis->x && best->y == axis->y + 36 && low->y == best->y + 16);
  CHECK(ally->x == allies->x && allies->x - axis->x == 315 && ally->y == best->y);
  CHECK(score->y == best->y && score->x == best->x + 190);
  CHECK(eyes->x == allies->x && eyes->y == ally->y + 32);  // the fourth row: the second panel's
  CHECK(find(out, "SPECTATOR") != nullptr && find(out, "Class") == nullptr);
  CHECK(best->w == 8 && best->h == 16 && best->coloured && best->rgb == 0xffffff);
  CHECK(count(out, "panel") == 2 && cl::kRtcwHubBoard.letters == "letters");
  check_inside(out);
}

TEST(a_side_whose_score_is_not_told_is_named_without_it) {
  gn::Status s;
  s.players = {player("alone", 2, "allies")};
  BoardSheet out;
  CHECK(cl::kRtcwHubBoard.layout(s, {}, out));
  CHECK(find(out, "Axis (0 players)") != nullptr && find(out, "Allies (1 players)") != nullptr);
}

TEST(a_server_that_tells_no_sides_has_one_list_and_leaves_nobody_out) {
  gn::Status s;
  for (int i = 0; i < 63; ++i) s.players.push_back(player("n" + std::to_string(100 + i), i, ""));
  s.players.push_back(player("eyes", 0, "", gn::kPlayerSpectator));
  s.players.push_back(player("ears", 0, "", gn::kPlayerSpectator));
  BoardSheet out;
  CHECK(cl::kRtcwHubBoard.layout(s, {}, out));
  CHECK(find(out, "Axis") == nullptr && count(out, "Name") == 1 && count(out, "panel") == 1);
  for (const gn::StatusPlayer& p : s.players) CHECK(count(out, p.name) == 1);
  const BoardItem *best = find(out, "n162"), *last = find(out, "n100"), *eyes = find(out, "eyes");
  const BoardItem *ears = find(out, "ears"), *panel = find(out, "panel");
  CHECK(best != nullptr && last != nullptr && eyes != nullptr && ears != nullptr);
  CHECK(panel != nullptr);
  if (!best || !last || !eyes || !ears || !panel) return;
  CHECK(last->x == best->x && last->y == best->y + 62 * 16);
  CHECK(eyes->x == best->x && eyes->y == last->y + 32 && ears->y == eyes->y + 16);
  CHECK(panel->x + panel->w / 2 == float(out.width) / 2);  // in the middle, as nobody's side
  check_inside(out);
}

TEST(only_watchers_is_no_board) {
  gn::Status s;
  s.players = {player("eyes", 0, "", gn::kPlayerSpectator)};
  BoardSheet out;
  CHECK(!cl::kRtcwHubBoard.layout(s, {}, out));
}
