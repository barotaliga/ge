// QUAKE III ARENA'S SCRIPT FILES READ AS TOKENS: the bot files (characters, weapons, items, fuzzy
// weights, chats, match templates) and a mod's own menu scripts are written in one C-like text,
// passed through a preprocessor before a reader sees a token.
//
// - **Tokens**: names, numbers (decimal, a leading 0 octal, 0x hexadecimal, 0b binary, with a
//   point a fraction; `l` and `u` endings taken), double-quoted texts (backslash escapes, a number
//   after the backslash a decimal code), single-quoted letters and marks (`>>=` down to `$`, the
//   longest that fits). `//` and `/* */` are comments; every byte at or below a space, and every
//   byte past 127 outside a text, is white space. Texts that follow one another are one text.
// - **Directives**: `#define` (with parameters, `#` to quote one and `##` to join two),
//   `#undef`, `#include "file"` (or `<file>`), `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`,
//   `#endif`, `#error`, `#pragma` (ignored); a directive's line goes on past a `\` at its end.
//   `__LINE__` and `__FILE__` are defined. Directives and `$` sums are worked out even inside a
//   branch that is not taken; defines are not.
// - **Sums**: `$evalint( ... )` and `$evalfloat( ... )` work out a sum of numbers and defines
//   (`* / % + - << >> < <= > >= == != & ^ | && || ! ~ ?:` and `defined NAME`) into one number; a
//   negative one comes as a minus mark and the number. `$evalfloat`'s text is written with two
//   decimals, its value is the whole sum.
//
// ge:summary Quake III Arena's script files read as tokens through their preprocessor
// ge:keywords q3 script-reader bot-files preprocessor define include ifdef evalint evalfloat
// ge:keywords botfiles tokens q3_script_reader menu-scripts precompiler
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::server {

enum class Q3ScriptKind : uint8_t { name, number, text, letter, mark };

struct Q3ScriptToken {
  Q3ScriptKind kind = Q3ScriptKind::mark;
  std::string text;          // a text or letter without its quotes; else the token as written
  double value = 0;          // a number's value
  int64_t whole = 0;         // a number's whole value (a fraction cut toward zero)
  bool fraction = false;     // a number written with a point
  int32_t line = 0;          // the line it is on
  int32_t lines_before = 0;  // the lines ended between the token before it and this one
  bool spaced = false;       // white space or a comment just before it
};

// Opens a file by the path a reader names: true with its text.
using Q3ScriptOpen = std::function<bool(const std::string& path, std::string& text)>;

class Q3ScriptReader {
 public:
  explicit Q3ScriptReader(Q3ScriptOpen open);

  // Starts reading `path`: false when it cannot be opened.
  bool start(const std::string& path);
  // Starts reading `text` as if it were the file `name`.
  void start_text(const std::string& name, std::string text);
  // Defines a name as the rest of a `#define` line would (`NAME 1`, `F(a) a*2`): false on a fault.
  bool define(std::string_view line);

  // The next token, every directive, define and sum worked out: false at the end or on a fault.
  bool next(Q3ScriptToken& out);
  // Hands `t` back: the next `next` gives it again.
  void put_back(const Q3ScriptToken& t);
  // Reads a token and faults unless it is `spelling`.
  bool expect(std::string_view spelling);
  // Takes the next token when it is `spelling`.
  bool take(std::string_view spelling);
  // Reads a number, a minus mark before it making it negative.
  bool signed_number(Q3ScriptToken& out);

  // Why reading stopped short (empty when it did not), with the file and line.
  const std::string& fault() const { return fault_; }
  // What reading let pass with a warning.
  const std::vector<std::string>& warnings() const { return warnings_; }
  // The file and line read last.
  std::string where() const;
  // The file being read and its line, apart ("" and 0 when nothing is open).
  std::string file() const { return files_.empty() ? std::string() : files_.back().name; }
  int32_t line() const { return files_.empty() ? 0 : files_.back().line; }
  // Faults with `why` at the place read last; always false.
  bool fail(const std::string& why);

 private:
  struct File {
    std::string name, text;
    size_t at = 0;
    int32_t line = 1;
  };
  struct Define {
    std::vector<std::string> params;
    std::vector<Q3ScriptToken> body;
    uint8_t own = 0;  // 1: __LINE__, 2: __FILE__
  };
  struct Branch {
    size_t file = 0;
    bool skips = false, taken = false, last = false;
  };
  using Directive = bool (Q3ScriptReader::*)();

  bool scan(File& f, Q3ScriptToken& t);
  bool scan_text(File& f, Q3ScriptToken& t, char quote);
  void scan_number(File& f, Q3ScriptToken& t);
  bool raw(Q3ScriptToken& t);
  bool on_line(Q3ScriptToken& t);
  bool processed(Q3ScriptToken& t);
  bool hash();
  bool dollar();
  bool expand(const Q3ScriptToken& at, const Define& d);
  bool arguments(const Define& d, std::vector<std::vector<Q3ScriptToken>>& args);
  bool collect_sum(bool to_line_end, std::vector<Q3ScriptToken>& sum);
  bool sum_value(const std::vector<Q3ScriptToken>& sum, bool whole, int64_t& i, double& f);
  void hand_number(bool whole, int64_t i, double f);
  void open_branch(bool holds, bool last);
  bool close_branch(bool& was_last);

  bool do_define();
  bool do_undef();
  bool do_include();
  bool do_if();
  bool do_ifdef();
  bool do_ifndef();
  bool do_elif();
  bool do_else();
  bool do_endif();
  bool do_error();
  bool do_pragma();

  Q3ScriptOpen open_;
  std::vector<File> files_;
  std::vector<Q3ScriptToken> waiting_;  // the next token last
  std::map<std::string, Define, std::less<>> defines_;
  std::vector<Branch> branches_;
  int32_t skipping_ = 0;
  std::string fault_;
  std::vector<std::string> warnings_;
};

}  // namespace shooters_edge::server
