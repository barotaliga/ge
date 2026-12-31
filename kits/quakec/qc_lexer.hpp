// THE QC LEXER: one source file's text as tokens (names, numbers, strings, vector literals,
// punctuation), with its model-description lines (`$frame a b c`) read as it goes, so `$a` in an
// expression arrives as the frame's number. Comments and whitespace are skipped; every token
// carries its line and its file for the compiler's diagnostics.
//
// THE DIRECTIVES (a line whose first non-blank character is `#` followed by a word; `#12` after
// `=` stays a builtin number): `#include "name"` reads the file named relative to the folder of
// the file that holds the directive and lexes it in place; `#define NAME` (a value after the
// name is read and ignored: names are only ever tested, never expanded), `#undef NAME`,
// `#ifdef NAME`, `#ifndef NAME`, `#else`, `#endif` keep or drop the lines between them, nested,
// balanced within each file; `#pragma` is read and ignored; `#error text` stops the build where
// its lines are kept. A dropped region is skipped as lines of text, its directives still counted.
// Text after a directive's argument is a comment. `#if` and `#elif` with an expression are
// refused with the form to write instead.
//
// STRING ESCAPES: `\n` 10, `\t` 9, `\r` 13, `\a` 7, `\v` 11, `\f` 12, `\"`, `\'`, `\\`;
// `\s` and `\b` toggle the high bit for the plain characters after them in the literal (a
// letter typed gets 128 added; two toggles cancel); `\0`..`\9` the console's gold digits
// (18..27); `\[` 16, `\]` 17, `\.` 28, `\<` 29, `\-` 30, `\>` 31, `\(` 128, `\=` 129,
// `\)` 130; `\{N}` the byte N (decimal, or hexadecimal after a lower-case x: `\{x87}`);
// `\xHH` up to two hexadecimal digits. Any other escape is an error. Bytes 128..255 typed in
// the source pass through unchanged.
//
// The language is the `progs` skill's (§ The QC language). Numbers are read as 32-bit floats in one
// correctly rounded step (`std::strtof`, the C locale), so a literal is the same float on every
// platform.
//
// ge:summary The QC lexer: tokens, frame macros, literals, each with its line
// ge:keywords qc lexer tokenizer token frame-macro dollar-frame string-literal vector-literal
// ge:keywords number-literal comment lex_file preprocessor include ifdef ifndef define
// ge:keywords string-escape high-bit gold-digits
// ge:skill quakec
// ge:test tests/quakec_qc_compile_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ge::quakec {

enum class Tok : uint8_t {
  end,     // the end of the file
  name,    // an identifier or a keyword
  number,  // a float literal or a frame macro's value
  string,  // a string literal, escapes resolved, adjacent literals joined
  vector,  // 'x y z'
  punct,   // an operator or punctuation, in `text`
};

struct Token {
  Tok kind = Tok::end;
  std::string text;            // the name, the punctuation, or the string's contents
  float number = 0;            // Tok::number
  std::array<float, 3> vec{};  // Tok::vector
  int line = 0;
  int file = 0;  // its file's index in `Lexed::files` (0: the source itself)
};

struct LexError {
  int line = 0;
  std::string message;
  int file = 0;
};

// What the directives share across every source of one build: the names defined (the build's
// own, and every `#define` met so far), and the reader of an `#include`d file by its name (the
// name as resolved against the including file's folder; false: it cannot be read).
struct Preprocessor {
  std::set<std::string, std::less<>> defined;
  std::function<bool(const std::string& name, std::string& text)> read;
};

// Every token of `text` (the last one Tok::end), or the errors that stopped it. `files` names
// each file the tokens came from: the source (`name`), then every file it included.
struct Lexed {
  std::vector<Token> tokens;
  std::vector<LexError> errors;
  std::vector<std::string> files;
};
// `pre` null: a build of its own, with no names defined and no file to include.
Lexed lex_file(std::string_view text, std::string_view name = {}, Preprocessor* pre = nullptr);

// `name` resolved against the folder of `from` (both with `/`; `..` and `.` steps folded).
std::string include_path(std::string_view from, std::string_view name);

}  // namespace ge::quakec
