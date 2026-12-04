// A DEATH READ OFF THE LINE THAT SAYS IT: every multiplayer shooter prints a line when a player
// dies ("A rides B's rocket"), and that line is all a client is told: no message names the killer,
// the victim or the weapon. An `ObituaryBook` holds a game's death lines as templates and reads a
// printed line back into who died, who killed, with what and how, so a HUD draws a short frag line
// (frag_feed.hpp) on any server of that game, in a recording, and through a relay.
//
// A ROW is a key and a template. The KEY says what the line means, in words joined by `_`:
//   - its first word the kind: `obit` (killed by another player), `tk` (by a teammate), `self` (by
//     oneself), `world` (by the level), `pent` (a telefrag turned on the killer);
//   - its second word the weapon or the cause (`rl`, `lg`, `fall`, `lava`), which the game maps to
//     a picture; a number there, or no second word, names none (`tk_2`);
//   - then, in any order, `gib` (the body burst), `quad` (the killer's damage was boosted), and a
//     number that tells apart variants of one meaning (`obit_ng_2`).
// The TEMPLATE is the line's text with `%1` where the victim's name stands, `%2` the killer's,
// `%3` and `%4` a pronoun of either (any word matches), `%n` the line's end; `^` (a colour switch)
// is skipped, and every other `%` mark is taken as its letter.
//
// READING tries the rows with the most fixed text first, so "%1 was gibbed by %2's rocket" wins
// over "%1 was gibbed by %2". Letters are compared with their high bit off (a classic server
// prints red text as letters plus 128); a name is kept as printed. Where the fixed text could
// split a line in more than one place (a name with " by " in it), the split whose names are all
// in `names` is taken, else the first.
//
// ge:summary A game's death lines as templates, and a printed line read back into a frag
// ge:keywords obituary obituaries death-message kill-feed frag-feed tracker obituary_book read
// ge:keywords killer victim weapon gib quad teamkill suicide template names
// ge:skill shooter ui
// ge:test tests/shooter_obituaries_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::shooter {

enum class FragKind : uint8_t { frag, teamkill, self, world };

// One death, as its line said it. `killer` is empty for a death by oneself or the level;
// `weapon` is the key's second word ("": none named).
struct Obituary {
  FragKind kind = FragKind::frag;
  std::string victim, killer, weapon;
  bool gib = false, quad = false;
};

class ObituaryBook {
 public:
  // Adds a row; false (and nothing added) when the key's first word is no kind or the template
  // has no `%1` and no `%2`.
  bool add(std::string_view key, std::string_view text);
  void clear() { rows_.clear(); }
  size_t size() const { return rows_.size(); }

  // The death `line` says (one printed line, its newline optional); nullopt when no row fits.
  // `names`: the players' names as the server prints them, to settle a line that splits two ways
  // (empty: the first split).
  std::optional<Obituary> read(std::string_view line,
                               std::span<const std::string> names = {}) const;

 private:
  // A template cut into its parts: fixed text, or a slot (1 victim, 2 killer, 3 any word).
  struct Part {
    std::string text;
    int slot = 0;
  };
  struct Row {
    FragKind kind = FragKind::frag;
    std::string weapon;
    bool gib = false, quad = false;
    std::vector<Part> parts;
    size_t fixed = 0;  // the fixed text's length: longer rows are tried first
  };
  std::vector<Row> rows_;  // sorted by `fixed`, longest first
};

}  // namespace ge::shooter
