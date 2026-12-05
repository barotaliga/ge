// Quake III Arena's info lists (q3/defs/q3_info_lists.hpp): blocks in order, keys in small letters,
// quoted values, remarks, words outside a block, a key left with no value.
//
// ge:summary Tests Quake III Arena's info lists: blocks, quotes, remarks, the last value kept
// ge:keywords q3 info-list q3_info_lists q3_info_value test
// ge:skill classic
#include <string>

#include "check.hpp"
#include "shooters_edge/q3/defs/q3_info_lists.hpp"

namespace gc = ge::classic;

TEST(an_info_list_reads_its_blocks_in_order) {
  const auto blocks = gc::q3_info_lists(R"(// the bots
stray words
{
Name		Sarge
model	sarge // a remark
funname "^1Sar ^7ge"
}
{ name Visor model visor/gorre name Visor2 }
{ name Lone model })");
  CHECK(blocks.size() == 3);
  CHECK(gc::q3_info_value(blocks[0], "name") == "Sarge");
  CHECK(gc::q3_info_value(blocks[0], "funname") == "^1Sar ^7ge");
  CHECK(gc::q3_info_value(blocks[1], "model") == "visor/gorre");
  CHECK(gc::q3_info_value(blocks[1], "name") == "Visor2");  // the last one given
  CHECK(gc::q3_info_value(blocks[2], "name") == "Lone");
  CHECK(gc::q3_info_value(blocks[2], "model").empty());  // no value before the block shut
  CHECK(gc::q3_small("Visor/GORRE") == "visor/gorre");
}
