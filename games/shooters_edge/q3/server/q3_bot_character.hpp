// QUAKE III ARENA'S BOT CHARACTERS: a bot's traits (its name, aim, reaction time, chat file and
// rates, weapon weights ...) read from its character file at a skill, as the original bots read
// them.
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
// ge:summary Quake III Arena's bot characters: traits read from a file per skill, blended, kept
// ge:keywords q3 bot-character characteristics skill-blend default-character botfiles
// ge:keywords q3_bot_load_character q3_bot_trait traits interpolate-skill
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "shooters_edge/q3/server/q3_script_reader.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kQ3BotTraits = 80;
inline constexpr int32_t kQ3BotCharacterSlots = 64;
inline constexpr const char* kQ3BotDefaultCharacter = "bots/default_c.c";

struct Q3BotTrait {
  enum class Kind : uint8_t { none, whole, fraction, text };
  Kind kind = Kind::none;
  int32_t whole = 0;
  float fraction = 0;
  std::string text;
};

struct Q3BotCharacter {
  std::string file;
  float skill = 0;
  std::array<Q3BotTrait, kQ3BotTraits> traits;
};

struct Q3BotCharacters {
  Q3ScriptOpen open;                                    // reads a bot file
  bool read_again = false;                              // a fresh read each time, freeing allowed
  std::vector<std::optional<Q3BotCharacter>> slots;     // [0] unused
  std::vector<std::string> notes;                       // what reading said, in order
};

// The characters read through `open`, none yet.
Q3BotCharacters q3_bot_characters(Q3ScriptOpen open);
// The character of `file` at `skill`: its slot, 0 when none could be read.
int32_t q3_bot_load_character(Q3BotCharacters& c, const std::string& file, float skill);
// Frees slot `n` (only when characters are read again each time).
void q3_bot_free_character(Q3BotCharacters& c, int32_t n);
// The character in slot `n`, or null (saying why).
const Q3BotCharacter* q3_bot_character(Q3BotCharacters& c, int32_t n);

float q3_bot_trait_fraction(Q3BotCharacters& c, int32_t n, int32_t index);
float q3_bot_trait_fraction(Q3BotCharacters& c, int32_t n, int32_t index, float least, float most);
int32_t q3_bot_trait_whole(Q3BotCharacters& c, int32_t n, int32_t index);
int32_t q3_bot_trait_whole(Q3BotCharacters& c, int32_t n, int32_t index, int32_t least,
                           int32_t most);
std::string q3_bot_trait_text(Q3BotCharacters& c, int32_t n, int32_t index);

}  // namespace shooters_edge::server
