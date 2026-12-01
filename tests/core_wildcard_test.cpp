// engine/core/wildcard.hpp: stars, question marks, escapes and case folding, against a plain
// recursive matcher over every short pattern and text of a small alphabet.
//
// ge:summary Test: the wildcard match, by cases and against a brute-force matcher
// ge:keywords test wildcard glob pattern star escape case-fold
// ge:skill testing
#include "core/wildcard.hpp"

#include <string>
#include <string_view>

#include "check.hpp"

using ge::core::wildcard_match;
using ge::core::WildcardRules;

namespace {

// The definition, tried every way: slow, and plainly right.
bool brute(std::string_view p, std::string_view t) {
  if (p.empty()) return t.empty();
  if (p[0] == '*') return brute(p.substr(1), t) || (!t.empty() && brute(p, t.substr(1)));
  if (t.empty()) return false;
  return (p[0] == '?' || p[0] == t[0]) && brute(p.substr(1), t.substr(1));
}

void every(std::string& s, size_t len, const char* alphabet, auto&& visit) {
  visit(s);
  if (s.size() == len) return;
  for (const char* c = alphabet; *c; ++c) {
    s.push_back(*c);
    every(s, len, alphabet, visit);
    s.pop_back();
  }
}

}  // namespace

TEST(wildcard_cases) {
  CHECK(wildcard_match("maps/*.bsp", "maps/dm2.bsp"));
  CHECK(!wildcard_match("maps/*.bsp", "maps/dm2.bsp.bak"));
  CHECK(wildcard_match("*torch*", "light_torch_small"));
  CHECK(wildcard_match("info_?ull", "info_null"));
  CHECK(!wildcard_match("light", "light_torch"));
  CHECK(wildcard_match("*", ""));
  CHECK(wildcard_match("", ""));
  CHECK(!wildcard_match("?", ""));
  CHECK(wildcard_match("a*a", "aa"));
  CHECK(!wildcard_match("a*a", "a"));  // head and tail may not overlap
  CHECK(wildcard_match("*ab*ab*", "xabyab"));
}

TEST(wildcard_escapes_and_case) {
  const WildcardRules esc{false, true};
  CHECK(wildcard_match("b?b: \\*", "bob: *", esc));
  CHECK(!wildcard_match("b?b: \\*", "bob: x", esc));
  CHECK(wildcard_match("\\?", "?", esc) && !wildcard_match("\\?", "x", esc));
  CHECK(wildcard_match("\\\\", "\\", esc));
  CHECK(!wildcard_match("ab\\", "ab", esc) && !wildcard_match("ab\\", "ab\\", esc));
  CHECK(wildcard_match("a\\b", "a\\b"));  // escapes off: the backslash is a character
  const WildcardRules fold{true, false};
  CHECK(wildcard_match("MAPS/*.BSP", "maps/e1m1.bsp", fold));
  CHECK(!wildcard_match("MAPS/*.BSP", "maps/e1m1.bsp"));
}

TEST(wildcard_agrees_with_brute_force) {
  int tried = 0;
  std::string p, t;
  every(p, 5, "ab*?", [&](const std::string& pat) {
    every(t, 5, "ab", [&](const std::string& text) {
      ++tried;
      if (wildcard_match(pat, text) != brute(pat, text))
        CHECK_MSG(false,
                  "pattern \"" + pat + "\" against \"" + text + "\" disagrees with the definition");
    });
  });
  CHECK(tried > 10000);
}
