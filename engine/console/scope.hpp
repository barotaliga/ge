// SCOPES IN A CONFIG FILE: lines that are one game's only, said once for many lines instead of a
// game's name in each (docs/console.md § Scopes in a file).
//
//   scope qw {            // these lines are QuakeWorld's
//     sensitivity 4
//   }
//   scope q2 q3           // from here to the next `scope` or the end of the file
//   sensitivity 3
//   scope                 // and from here everybody's again
//
// A scope is a matter of the FILE'S TEXT, settled before a line of it runs: it ends with its file,
// a file run by `exec` inside it starts with none, and a typed line has none. The innermost scope
// is the one that counts; a `{` may stand on the line after.
//
// WHAT A LINE IN ONE MEANS. A setting is that game's own value, as `<game>:<name> <value>` says it
// (cvar.hpp § SCOPES), so the trace, a save and everything after know no second form. Any other
// command (a bind, an alias, exec, map) runs when the game is the one loaded, and is passed over
// quietly when it is not. So is a setting only that game registers.
//
// A LINE IS ONLY A SCOPE when names follow the word, or one is open and it stands alone: an alias
// called `scope` in an older config goes on working.
//
// ge:summary `scope <game> { ... }` in a config: which lines are which game's, and the text without
// ge:keywords scope scope_parts text_for per-game-lines braces block config-scope for-one-game
// ge:keywords game-section shared-config scope_at
// ge:skill console
// ge:test tests/console_scope_test.cpp
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ge::console {

// A command of a file, or the word and the brace that open or close a scope (`mark`), as bytes
// [from, to) of the text, blanks and a comment after it left out.
struct ScopePart {
  size_t from = 0, to = 0;
  int line = 1;                    // 1-based
  std::vector<std::string> names;  // whose it is, lower case; empty: everybody's
  bool mark = false;
  bool open = false;  // in (or opening) a scope with no braces, which lasts to the next
};

// `text` in order, every command with whose it is.
std::vector<ScopePart> scope_parts(std::string_view text);
// False when nothing in `text` can be a scope: nearly every file, told without reading it closely.
bool may_have_scopes(std::string_view text);
// Where a new line for everybody may be added at the end: before a scope with no braces, whose
// lines run to the end of the file.
size_t end_for_all(std::string_view text);

// `text` with each command as `change` gives it back ("": taken out) and the scopes' own words
// gone, every line on the line it was.
std::string with_scopes_settled(std::string_view text,
                                const std::function<std::string(const ScopePart&)>& change);
// `text` as one game reads it: the lines of scopes `mine` refuses left out, the others plain.
std::string text_for(std::string_view text, const std::function<bool(const std::string&)>& mine);

}  // namespace ge::console
