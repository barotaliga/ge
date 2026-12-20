// A MAP'S ENTITY TEXT READ, as every game on this technology reads it: blocks of `"key" "value"`
// pairs in braces, the first the world's. The kit reads the tokens and the blocks, answers a key
// by name, applies a game's field table, says whether a game type's drop keys keep an entity out,
// and finds a class in a game's class table. The game hands in its tables, its limits and its
// rules (which key helper keeps the case, which drop key each game type reads) and spawns.
//
// - **Tokens**: a quoted text, or a run of bytes above a space; bytes up to a space (and those
//   with the high bit, read as negative) separate; `//` to the line's end and `/* */` are skipped.
//   A token is cut at `token_chars`; a bare one that long is dropped.
// - **Blocks**: `{`, pairs, `}`; a block with more keys or more text than the limits is damaged.
// - **Keys by name** (`spawn_text`, `spawn_int`, `spawn_float`): the FIRST pair whose key matches,
//   with case ignored or kept as the game reads them; the fallback's value when none does.
// - **Fields** (`apply_spawn_fields`): every pair in order through the game's table, keys matched
//   ignoring case, so a key given twice keeps its LAST value.
// - **A kept text value**: `\n` a line break, any other escaped byte dropped for a backslash.
// - **Drop keys** (`spawn_dropped`): in the single-player type `notsingle`, in a team type
//   `notteam`, in any other `notfree` (and in the single-player type too, for a game that says
//   so), then each key the game always reads; any not 0 keeps the entity out.
//
// ge:summary A map's entity text read: tokens, blocks, keys by name, field and class tables
// ge:keywords gen3 spawn spawn-vars entity-text worldspawn field-table class-table notsingle
// ge:keywords notteam notfree drop-keys spawn_text spawn_int spawn_float entity-token
// ge:skill gen3
// ge:test tests/gen3_spawn_text_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::gen3 {

struct SpawnLimits {
  size_t token_chars = 1024;  // a longer token is cut here
  size_t keys = 64;           // pairs in one block
  size_t chars = 4096;        // a block's keys and values, two more bytes each pair
};

// Where the reader stands in the text.
struct SpawnCursor {
  std::string_view text;
  size_t pos = 0;
  bool ended = false;  // the text ran out while looking for a token
};

// The next token into `token`: false when the text ran out before one.
bool spawn_token(SpawnCursor& c, std::string& token, size_t token_chars = 1024);

// One block's pairs.
using SpawnVars = std::vector<std::pair<std::string, std::string>>;

enum class SpawnBlock : uint8_t {
  read,     // a block's pairs are in `vars`
  ended,    // the text holds no more blocks
  damaged,  // `fault` says how (a missing brace, a key with no value, too long)
};
SpawnBlock read_spawn_block(SpawnCursor& c, SpawnVars& vars, std::string& fault,
                            const SpawnLimits& limits = {});

// How a game's key helpers match a name.
enum class KeyCase : uint8_t { ignored, kept };

// The first pair named `key`, or `fallback`: true when one was there.
bool spawn_text(const SpawnVars& vars, std::string_view key, std::string_view fallback,
                std::string_view& out, KeyCase match = KeyCase::ignored);
bool spawn_int(const SpawnVars& vars, std::string_view key, std::string_view fallback, int32_t& out,
               KeyCase match = KeyCase::ignored);
bool spawn_float(const SpawnVars& vars, std::string_view key, std::string_view fallback, float& out,
                 KeyCase match = KeyCase::ignored);

// A text value as kept for the match: `\n` a line break, any other escaped byte a backslash.
std::string spawn_value(std::string_view value);

// A game's field: a key and what it writes into the entity (`ctx` the game's own, for keeping
// text).
template <class Ent, class Ctx>
struct SpawnField {
  std::string_view key;
  void (*set)(Ctx& ctx, Ent& e, std::string_view value);
};

bool same_key(std::string_view a, std::string_view b);  // case ignored

// Every pair through `table` in order; a key no field names is left for the class to read.
template <class Ent, class Ctx>
void apply_spawn_fields(std::span<const SpawnField<Ent, Ctx>> table, const SpawnVars& vars,
                        Ctx& ctx, Ent& e) {
  for (const auto& [key, value] : vars)
    for (const SpawnField<Ent, Ctx>& f : table)
      if (same_key(key, f.key)) {
        f.set(ctx, e, value);
        break;
      }
}

// Which drop key each game type reads.
struct SpawnDrops {
  int32_t single_type = 2;                   // the single-player type: `notsingle`
  int32_t team_from = 3;                     // this type and above: `notteam`; below: `notfree`
  bool single_reads_free = false;            // the single-player type reads `notfree` too
  std::span<const std::string_view> always;  // read in every type (a game's own key)
};
bool spawn_dropped(const SpawnVars& vars, int32_t game_type, const SpawnDrops& drops,
                   KeyCase match = KeyCase::ignored);

// A game's class: its name (case kept) and its spawn.
template <class Game, class Ent>
struct SpawnClass {
  std::string_view name;
  void (*spawn)(Game& g, Ent& e);
};
template <class Game, class Ent>
const SpawnClass<Game, Ent>* find_spawn_class(std::span<const SpawnClass<Game, Ent>> table,
                                              std::string_view name) {
  for (const SpawnClass<Game, Ent>& c : table)
    if (c.name == name) return &c;
  return nullptr;
}

}  // namespace ge::gen3
