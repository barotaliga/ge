// THE CONSOLE LANGUAGE'S TEXT: how a cfg file or a typed line becomes commands and words.
//
//   - A COMMAND ends at a newline or at a `;` outside double quotes. `//` outside quotes starts a
//     comment to the end of the line. A command is at most kMaxCommand characters.
//   - A BLOCK is a `{` written as a word of its own (a blank or the line's start before it, a
//     blank, a `;` or the line's end after it) up to its matching `}` written the same way: the
//     lines and `;`s inside it stay in the one command, which is then at most kMaxBlock characters
//     (`func f() {`, `if %x then {`, `} else {`). A `{` inside a word (`say {red}`) or inside
//     quotes is text. A block never closed runs to the end of the text, and the command that
//     holds it says so.
//   - WORDS are split on blanks; a double-quoted run is one word with its quotes removed (no
//     escapes: a word cannot hold a `"`). An unclosed quote runs to the end of the command.
//   - EXPANSION, done when a command runs (never when an alias or a bind is defined, whose bodies
//     are quoted and kept as written): `$name` or `${name}` is replaced by a macro's or a cvar's
//     value (a name of a-z 0-9 _ . + -, letters first); `$$` is a literal `$`; an unknown name is
//     left as written. Inside an alias's body `$0` is its name, `$1` … `$9` its arguments, `$*`
//     all of them (each quoted as needed), `$@` all of them joined by blanks and `${N-M}` or
//     `${N-}` a run of them; a body with a `%` in it also takes `%1` … `%9`, `%0` (all of them)
//     and `%%` (a `%`); any other `%x` stays. Substituted when the alias is called.
//
// ge:summary The console language's text: commands split on ; and lines, words, $ expansion
// ge:keywords console lexer tokenize split_commands words quotes comment semicolon expand
// ge:keywords dollar cvar-expansion macro alias-arguments substitute_args
// ge:keywords fit_width tp_length tp_align fixed-width block braces multi-line
// ge:skill console
// ge:test tests/console_lex_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ge::console {

inline constexpr size_t kMaxCommand = 4096;
inline constexpr size_t kMaxBlock = 65536;  // a command holding a block

struct Line {
  std::string text;  // the command, trimmed, comments removed
  int line = 0;      // 1-based line of the text it starts on
};

// `text` split into commands (empty commands dropped).
std::vector<Line> split_commands(std::string_view text);

// One command split into words.
std::vector<std::string> tokenize(std::string_view command);

// The text after the first `skip` words, as written (quotes kept), trimmed.
std::string rest_after(std::string_view command, size_t skip);

// `$name` and `${name}` replaced by `lookup(name, value)` where it returns true; `$$` → `$`.
std::string expand(std::string_view text,
                   const std::function<bool(std::string_view, std::string&)>& lookup);

// `text` padded with blanks or cut to `width` letters (a `{` or `}`, and a colour code `&cRGB` or
// `&r`, take no room), set left, `'r'` right or `'c'` centred (the extra blank on the right).
std::string fit_width(std::string_view text, int width, char align);

// An alias body with its arguments put in (above; args[0] is the alias's name).
std::string substitute_args(std::string_view body, const std::vector<std::string>& args);

// Whether the brace at `i` is a word of its own (above).
bool brace_word(std::string_view text, size_t i);
// The first `{` at or after `from` that opens a block (above), outside quotes; npos when none.
size_t find_block_open(std::string_view text, size_t from = 0);
// The `}` that closes the block opened at `open`; npos when it is never closed.
size_t find_block_close(std::string_view text, size_t open);
// The text between a block's braces, trimmed of blanks and newlines.
std::string block_body(std::string_view text, size_t open, size_t close);

// `word` quoted for writing back into a command: as is when it needs no quotes.
std::string quote(std::string_view word);

}  // namespace ge::console
