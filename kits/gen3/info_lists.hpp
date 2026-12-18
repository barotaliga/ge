// QUAKE III ARENA'S INFO LISTS: the text the packs describe their arenas and their bots in
// (`scripts/arenas.txt` and every `*.arena`, `scripts/bots.txt` and every `*.bot`). A list is
// blocks in braces, each a run of `key value` pairs; a value is one word, or a quoted run when it
// holds spaces; `//` starts a remark that runs to the line's end. Words outside a block are passed
// over, and a key with no value before the block shuts is dropped.
//
// ge:summary A gen3 game's info lists: the brace blocks of key and value its arenas and bots
// ge:summary files are written in
// ge:keywords q3 info-list arenas bots scripts brace-blocks key-value read_info_lists info_value
// ge:skill gen3 classic shooter
// ge:test tests/gen3_info_lists_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::gen3 {

struct InfoBlock {
  std::vector<std::pair<std::string, std::string>> pairs;  // in the list's order, keys small
};

// The blocks of one list's text, in order.
std::vector<InfoBlock> read_info_lists(std::string_view text);
// The value of `key` (small letters) in `block`: the last one given, or "" with none.
std::string_view info_value(const InfoBlock& block, std::string_view key);
// `text` in small letters.
std::string small_text(std::string_view text);

}  // namespace ge::gen3
