// Quake III Arena's arena lists read from the packs (q3_arenas.hpp).
//
// ge:summary Reads Quake III Arena's arena lists: blocks of key and value, the games a map plays
// ge:keywords q3-menu arenas arena-list parse blocks quoted-values remarks made-for game-type
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_arenas_test.cpp
#include "shooters_edge/q3/menu/q3_arenas.hpp"

#include <algorithm>
#include <cstdlib>

namespace shooters_edge::menu {

namespace {

namespace vfs = ge::vfs;

// The words a list names each game by, by the game's number.
constexpr std::string_view kGameWords[] = {"ffa", "tourney", "single", "team", "ctf"};

std::string small(std::string_view said) {
  std::string out(said);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// The next word of `text` from `at` on: a quoted run without its quotes, a brace alone, or a
// run of letters; false at the end. Remarks and blanks are passed over.
bool next_word(std::string_view text, size_t& at, std::string& word) {
  for (;;) {
    while (at < text.size() && static_cast<unsigned char>(text[at]) <= ' ') ++at;
    if (at + 1 < text.size() && text[at] == '/' && text[at + 1] == '/') {
      at = std::min(text.find('\n', at), text.size());
      continue;
    }
    break;
  }
  if (at >= text.size()) return false;
  word.clear();
  if (text[at] == '"') {
    const size_t shut = std::min(text.find('"', at + 1), text.size());
    word = text.substr(at + 1, shut - at - 1);
    at = std::min(shut + 1, text.size());
    return true;
  }
  if (text[at] == '{' || text[at] == '}') {
    word = text[at++];
    return true;
  }
  const size_t from = at;
  while (at < text.size() && static_cast<unsigned char>(text[at]) > ' ' && text[at] != '{' &&
         text[at] != '}' && text[at] != '"')
    ++at;
  word = text.substr(from, at - from);
  return true;
}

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
  std::string word, value;
  for (size_t at = 0; next_word(text, at, word);) {
    if (word != "{") continue;  // nothing outside a block counts
    Q3Arena arena;
    while (next_word(text, at, word) && word != "}") {
      if (word == "{" || !next_word(text, at, value) || value == "}") break;
      const std::string key = small(word);
      if (key == "map") arena.map = small(value);
      if (key == "longname") arena.longname = value;
      if (key == "bots") arena.bots = small(value);
      if (key == "type") arena.made_for = small(value);
      if (key == "fraglimit") arena.fraglimit = std::atoi(value.c_str());
      if (key == "special") {
        arena.special = true;
        arena.kind = small(value);
      }
    }
    if (!arena.map.empty()) out.push_back(std::move(arena));
  }
  return out;
}

std::vector<Q3Arena> read_q3_arenas(const vfs::SearchPath& files) {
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
  if (const vfs::FileRef* main = vfs::find(files, "scripts/arenas.txt")) take(*main);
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
