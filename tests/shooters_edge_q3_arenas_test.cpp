// Quake III Arena's arena lists (games/shooters_edge/q3/menu/q3_arenas.hpp): blocks read into
// arenas, remarks and loose words passed over, and the games a map was made for.
//
// ge:summary Tests Quake III Arena's arena lists: blocks, quoted values, remarks, games made for
// ge:keywords test q3-menu arenas arena-list parse made-for game-type special
// ge:skill ui testing
#include <string_view>

#include "check.hpp"
#include "shooters_edge/q3/menu/q3_arenas.hpp"

namespace sm = shooters_edge::menu;

namespace {

constexpr std::string_view kList = R"(// a remark
loose words
{
map       "Q3DM1"
bots      "Ranger"
longname  "Arena Gate"
fraglimit 10
type      "single ffa tourney"
}
{ map q3ctf1 longname "Dueling Keeps" type "ctf" }
{ longname "no map here" }
{
map     "q3dm0"
special "Training"
type    "single"
}
{ map "bare" }
)";

}  // namespace

TEST(blocks_are_arenas_in_their_order) {
  const std::vector<sm::Q3Arena> arenas = sm::parse_q3_arenas(kList);
  CHECK(arenas.size() == 4);
  if (arenas.size() != 4) return;
  CHECK(arenas[0].map == "q3dm1" && arenas[0].longname == "Arena Gate");
  CHECK(arenas[0].bots == "ranger" && arenas[0].fraglimit == 10 && !arenas[0].special);
  CHECK(arenas[1].map == "q3ctf1" && arenas[1].longname == "Dueling Keeps");
  CHECK(arenas[2].special && arenas[2].kind == "training");
  CHECK(arenas[3].map == "bare" && arenas[3].made_for.empty());
}

TEST(a_map_plays_the_games_it_was_made_for) {
  const std::vector<sm::Q3Arena> arenas = sm::parse_q3_arenas(kList);
  if (arenas.size() != 4) return;
  CHECK(sm::q3_arena_plays(arenas[0], 0) && sm::q3_arena_plays(arenas[0], 1));
  CHECK(sm::q3_arena_plays(arenas[0], 2) && !sm::q3_arena_plays(arenas[0], 3));
  CHECK(sm::q3_arena_plays(arenas[1], 4) && !sm::q3_arena_plays(arenas[1], 0));
  // An arena that names no game is a free for all, and nothing else.
  CHECK(sm::q3_arena_plays(arenas[3], 0) && !sm::q3_arena_plays(arenas[3], 1));
  CHECK(!sm::q3_arena_plays(arenas[0], 9) && !sm::q3_arena_plays(arenas[0], -1));
}

TEST(a_list_cut_short_gives_what_it_held) {
  CHECK(sm::parse_q3_arenas("{ map \"q3dm2\" longname \"House").size() == 1);
  CHECK(sm::parse_q3_arenas("{ map").empty());
  CHECK(sm::parse_q3_arenas("").empty());
}
