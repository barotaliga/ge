// A cfg's TEXT as the list of what it sets, each with the line it stands on, and one of them
// changed where it stands: for a tool that edits any file by name, with no game behind it.
//
// WHAT A NAME IS (`cfg_name`): a setting as the file writes it ("timelimit", "q2:timelimit"), or a
// key or an alias with its word before it ("bind mouse2", "bind -menu x", "alias zoom"). Names are
// matched as they are written, in any case: another name for the same setting is another name
// here (cfg_edit.hpp is the edit that knows a game's spellings).
//
// ONE GAME'S (console/scope.hpp): "q2:timelimit" is the line `q2:timelimit 10` and the line
// `timelimit 10` inside `scope q2 { }`, which is changed there; "timelimit" is neither. A line in a
// scope for several games is never touched: this game's own goes below it. A key or an alias of
// one game is "q2:bind x", and a new one is written in a scope of its own.
//
// THE CHANGE (`cfg_with_line`): the last command that says it has its value replaced, its word
// before the name, its spacing and its comment kept; the others that say it are taken out, since
// they would do nothing. One that is not there goes below the last `unbindall` or `unaliasall`
// that would clear it, else at the end, with the file's own line ends, and the last line is left
// without one when it had none. No value takes every command that says it out, a line left empty
// with it. What stands in another command's block or quotes is that command's and is left alone.
//
// ge:summary A cfg's settings, binds and aliases by line, and one changed with the rest kept
// ge:keywords cfg-lines cfg_lines cfg_name cfg_with_line line-number config-get config-set
// ge:keywords config-remove edit-any-file crlf keep-comments
// ge:skill console
// ge:test tests/console_cfg_lines_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "console/binds.hpp"

namespace ge::console {

enum class CfgKind : uint8_t {
  setting,  // `name value`, `set name value` and the other words that set one
  bind,     // `bind`, `unbind`
  alias,
  command,  // a word alone
};
const char* cfg_kind_name(CfgKind kind);

struct CfgName {
  CfgKind kind = CfgKind::setting;
  std::string name;  // lower case; a key as normalize_key writes it
  BindMode mode = BindMode::game;
  std::string game = {};  // the one game's whose it is: "q2" of "q2:timelimit"; "" everybody's
  bool operator==(const CfgName&) const = default;
};
// `words` ("bind -menu x", "timelimit") as a name; false when it is none.
bool cfg_name(std::string_view words, CfgName& out);
// The name as `cfg_name` reads it: "bind mouse2".
std::string cfg_name_text(const CfgName& name);

struct CfgLine {
  CfgName name;
  std::string verb;   // "set", "seta", "bind", ... as written, lower case; "" for a name alone
  std::string value;  // as written, its quotes off; "" for an `unbind`
  int line = 1;       // 1-based
  std::vector<std::string> shared;  // the games of a scope for several
  size_t from = 0, to = 0;          // the command's bytes, blanks and a comment round it left out
};
// Every command of `text`, in order. `name value` reads as a setting: whether `name` is a command
// of some game is for the caller to know.
std::vector<CfgLine> cfg_lines(std::string_view text);

// Whether two names are one game's ("q2" and "baseq2"), for a caller that knows; empty: as written.
using SameGame = std::function<bool(const std::string&, const std::string&)>;
// Whether `line` says `name`, and nobody else's; and whether it says it for this game and others.
bool cfg_same(const CfgLine& line, const CfgName& name, const SameGame& same = {});
bool cfg_said_for(const CfgLine& line, const CfgName& name, const SameGame& same = {});

// `text` with `name` at `value` (written as it is: no double quote, no line break), or with nothing
// saying it. `verb`: the word a new setting's line begins with ("" none). A bind's empty value
// writes `unbind`, which also takes a game's default key away.
std::string cfg_with_line(std::string_view text, const CfgName& name,
                          const std::optional<std::string>& value, std::string_view verb = {},
                          const SameGame& same = {});

}  // namespace ge::console
