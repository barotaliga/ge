// Tests: the generation's plain word reader (kits/gen3/words.hpp).
// Words, quoted runs, comments, the line's end with cross_lines off, the length cap, the line
// count and the text's end.
//
// ge:summary Test: the plain word reader's words, comments, line stops, cap and line count
// ge:keywords test word-reader words cross-lines comment quoted line-count
// ge:skill gen3 testing
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/words.hpp"

namespace {

using ge::gen3::WordReader;
using Words = std::vector<std::string>;

Words all_words(std::string_view text) {
  WordReader r(text);
  Words out;
  std::string w;
  while (r.next(w)) out.push_back(w);
  return out;
}

TEST(words_are_runs_between_white_space_and_quotes_hold_spaces) {
  CHECK(all_words("  ai_soldier {\n\tattributes\n}") ==
        (Words{"ai_soldier", "{", "attributes", "}"}));
  CHECK(all_words("say \"two words\nand a line\" end") ==
        (Words{"say", "two words\nand a line", "end"}));
  CHECK(all_words("\"\" x") == (Words{"", "x"}));
  // A quote the text never closes runs to its end.
  CHECK(all_words("a \"open to the end") == (Words{"a", "open to the end"}));
  // A word runs up to a quote with no space between them, the quote then opening the next word.
  CHECK(all_words("ab\"c d\"") == (Words{"ab\"c", "d\""}));
}

TEST(comments_are_white_space) {
  CHECK(all_words("a // b c\nd /* e\nf */ g/* h */i") == (Words{"a", "d", "g/*", "h", "*/i"}));
  CHECK(all_words("/* never closed a b") == Words{});
  CHECK(all_words("x // last") == Words{"x"});
}

TEST(bytes_past_127_are_white_space_outside_quotes) {
  const std::string text = std::string(
      "a\xe9"
      "b \xff"
      "c \"d\xe9"
      "e\"");
  CHECK(all_words(text) == (Words{"a", "b", "c",
                                  std::string("d\xe9"
                                              "e")}));
}

TEST(the_rest_of_a_line_stops_at_an_empty_word) {
  WordReader r("wait 200 // then\n  trigger alarm\n\n}\n");
  std::string w;
  CHECK(r.next(w, false) && w == "wait");
  CHECK(r.next(w, false) && w == "200");
  // The comment, then the newline after it: the line ends.
  CHECK(r.next(w, false) && w.empty());
  CHECK(r.next(w, false) && w == "trigger");
  CHECK(r.next(w, false) && w == "alarm");
  CHECK(r.next(w, false) && w.empty());
  CHECK(r.next(w, true) && w == "}");
  CHECK(!r.next(w, false) && w.empty());
  // A newline inside a block comment does not end the line.
  WordReader b("a /* one\ntwo */ b\nc");
  CHECK(b.next(w, false) && w == "a");
  CHECK(b.next(w, false) && w == "b");
  CHECK(b.next(w, false) && w.empty());
  CHECK(b.next(w, false) && w == "c");
}

TEST(a_word_is_capped_and_an_unquoted_one_too_long_comes_back_empty) {
  const std::string long_word(ge::gen3::kMostWordBytes, 'x');
  const std::string short_word(ge::gen3::kMostWordBytes - 1, 'y');
  CHECK(all_words(long_word + " z") == (Words{"", "z"}));
  CHECK(all_words(short_word + " z") == (Words{short_word, "z"}));
  const Words quoted = all_words("\"" + long_word + "tail\" z");
  CHECK(quoted.size() == 2 && quoted[0] == long_word && quoted[1] == "z");
}

TEST(lines_count_from_one_and_a_words_ending_newline_counts_twice) {
  WordReader r("a\n\"b\nc\" /* d\ne */ f");
  std::string w;
  CHECK(r.line() == 1);
  CHECK(r.next(w) && w == "a");
  CHECK(r.line() == 2);  // the newline that ended the word
  CHECK(r.next(w) && w == "b\nc");
  CHECK(r.line() == 3);  // skipped again as white space; none counted in the quotes
  CHECK(r.next(w) && w == "f");
  CHECK(r.line() == 3);  // none counted in the block comment
  CHECK(!r.next(w));
  CHECK(!r.next(w));
  WordReader z(std::string_view("a\0b", 3));
  CHECK(z.next(w) && w == "a");
  CHECK(!z.next(w));
}

}  // namespace
