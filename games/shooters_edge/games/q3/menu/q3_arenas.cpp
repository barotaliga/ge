// Quake III Arena's arena lists read from the packs (q3_arenas.hpp).
//
// ge:summary Reads Quake III Arena's arena lists: blocks of key and value, the games a map plays
// ge:keywords q3-menu arenas arena-list parse blocks quoted-values remarks made-for game-type
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_arenas_test.cpp
#include "shooters_edge/games/q3/menu/q3_arenas.hpp"

#include <algorithm>
#include <cstdlib>

#include "gen3/info_lists.hpp"

namespace shooters_edge::menu {

namespace {

namespace vfs = ge::vfs;

// The words a list names each game by, by the game's number.
constexpr std::string_view kGameWords[] = {"ffa", "tourney", "single", "team", "ctf"};

bool has_word(std::string_view words, std::string_view word) {
  for (size_t at = 0; at < words.size();) {
    const size_t end = std::min(words.find(' ', at), words.size());
    if (words.substr(at, end - at) == word) return true;
    at = end + 1;
  }
  return false;
}

}  // namespace

std::vector<Q3Arena> parse_q3_arenas(std::string_view text) {
  std::vector<Q3Arena> out;
  for (const ge::gen3::InfoBlock& block : ge::gen3::read_info_lists(text)) {
    Q3Arena arena;
    for (const auto& [key, value] : block.pairs) {
      if (key == "map") arena.map = ge::gen3::small_text(value);
      if (key == "longname") arena.longname = value;
      if (key == "bots") arena.bots = ge::gen3::small_text(value);
      if (key == "type") arena.made_for = ge::gen3::small_text(value);
      if (key == "fraglimit") arena.fraglimit = std::atoi(value.c_str());
      if (key == "special") {
        arena.special = true;
        arena.kind = ge::gen3::small_text(value);
      }
    }
    if (!arena.map.empty()) out.push_back(std::move(arena));
  }
  return out;
}

std::vector<Q3Arena> read_q3_arenas(const vfs::SearchPath& files, std::string_view main_list) {
  std::vector<Q3Arena> out;
  const auto take = [&](const vfs::FileRef& file) {
    std::vector<uint8_t> bytes;
    std::string why;
    if (!vfs::read(files, file, &bytes, &why)) return;
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    for (Q3Arena& arena : parse_q3_arenas(text)) {
      const bool listed =
          std::ranges::any_of(out, [&](const Q3Arena& have) { return have.map == arena.map; });
      if (!listed) out.push_back(std::move(arena));
    }
  };
  if (const vfs::FileRef* main =
          vfs::find(files, main_list.empty() ? "scripts/arenas.txt" : main_list))
    take(*main);
  constexpr std::string_view kFolder = "scripts/", kEnding = ".arena";
  for (const vfs::Listed& file : vfs::list(files))
    if (file.name.starts_with(kFolder) && file.name.ends_with(kEnding)) take(file.ref);
  return out;
}

bool q3_arena_plays(const Q3Arena& arena, int game_type) {
  if (game_type < 0 || game_type >= static_cast<int>(std::size(kGameWords))) return false;
  if (arena.made_for.empty()) return game_type == 0;
  return has_word(arena.made_for, kGameWords[static_cast<size_t>(game_type)]);
}

}  // namespace shooters_edge::menu
