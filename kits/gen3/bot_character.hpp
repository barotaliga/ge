// THE BOT LIBRARY'S BOT CHARACTERS: a bot's traits (its name, aim, reaction time, chat file and
// rates, weapon weights ...) read from its character file at a skill, as this generation's bots
// read them.
//
// - **The file**: blocks of `skill N { index value ... }`, a value a whole number, a fraction or a
//   text; the block of the skill asked is read, the others skipped. A trait the character's own
//   file leaves out comes from the default character's block of the same skill.
// - **Skills**: a skill is held to 1..5. Skills 1, 4 and 5 are read straight from their blocks
//   (rounded to the nearest block; failing that the default character's, then the file's first
//   block, then the default's first). A skill between is the blend of the blocks either side (1
//   and 4 below 4, 4 and 5 above): fractions blended, whole numbers and texts from the lower.
// - **Kept**: every character read stays in a slot (1 up to the number of clients) and is handed
//   out again for the same file and skill, unless the setting to read characters again is on.
//   Freeing one does nothing unless that setting is on.
// - **Asked**: a trait as a fraction, a whole number or a text, or held between two bounds; a trait
//   asked of a kind it is not answers 0 (or no text) and says so.
//
// ge:summary The bot library's bot characters: traits read from a file per skill, blended, kept
// ge:keywords bot-character characteristics skill-blend default-character botfiles
// ge:keywords bot_load_character bot_trait traits interpolate-skill
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "gen3/script_reader.hpp"

namespace ge::gen3 {

inline constexpr int32_t kBotTraits = 80;
inline constexpr int32_t kBotCharacterSlots = 64;
inline constexpr const char* kBotDefaultCharacter = "bots/default_c.c";

struct BotTrait {
  enum class Kind : uint8_t { none, whole, fraction, text };
  Kind kind = Kind::none;
  int32_t whole = 0;
  float fraction = 0;
  std::string text;
};

struct BotCharacter {
  std::string file;
  float skill = 0;
  std::array<BotTrait, kBotTraits> traits;
};

struct BotCharacters {
  ScriptOpen open;                                 // reads a bot file
  bool read_again = false;                         // a fresh read each time, freeing allowed
  std::vector<std::optional<BotCharacter>> slots;  // [0] unused
  std::vector<std::string> notes;                  // what reading said, in order
};

// The characters read through `open`, none yet.
BotCharacters bot_characters(ScriptOpen open);
// The character of `file` at `skill`: its slot, 0 when none could be read.
int32_t bot_load_character(BotCharacters& c, const std::string& file, float skill);
// Frees slot `n` (only when characters are read again each time).
void bot_free_character(BotCharacters& c, int32_t n);
// The character in slot `n`, or null (saying why).
const BotCharacter* bot_character(BotCharacters& c, int32_t n);

float bot_trait_fraction(BotCharacters& c, int32_t n, int32_t index);
float bot_trait_fraction(BotCharacters& c, int32_t n, int32_t index, float least, float most);
int32_t bot_trait_whole(BotCharacters& c, int32_t n, int32_t index);
int32_t bot_trait_whole(BotCharacters& c, int32_t n, int32_t index, int32_t least, int32_t most);
std::string bot_trait_text(BotCharacters& c, int32_t n, int32_t index);

}  // namespace ge::gen3
