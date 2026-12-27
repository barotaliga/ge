// engine/core/search_words.hpp: a search line's words, their places, quotes and minuses.
//
// ge:summary Test: a search line split into words with places, quotes and minuses
// ge:keywords test search words quotes place minus plain-letters
// ge:skill testing replay net
#include "core/search_words.hpp"

#include <string>

#include "check.hpp"

namespace {

using ge::core::read_search_words;

// `-map<keep>` a word left out with its place, `"red alert"` quoted, a space between words.
std::string read(std::string_view typed) {
  std::string out;
  for (const auto& w : read_search_words(typed)) {
    if (!out.empty()) out += ' ';
    if (w.leave_out) out += '-';
    if (w.quoted) out += '"';
    out += w.place.empty() ? w.text : w.place + '<' + w.text + '>';
    if (w.quoted) out += '"';
  }
  return out;
}

TEST(words_and_their_places) {
  CHECK(read("  Keep  -Åsa map:DM3 ") == "keep -asa map<dm3>");
  CHECK(read("-map:keep map:") == "-map<keep> map<>");
  CHECK(read("a:b:c") == "a<b:c>");
  CHECK(read("- \"\" ").empty());
}

TEST(quotes_keep_spaces_and_colons) {
  CHECK(read("\"red alert\"") == "\"red alert\"");
  CHECK(read("team:\"red al\"") == "\"team<red al>\"");
  CHECK(read("\"map:keep\"") == "\"map:keep\"");
  CHECK(read("\"never closed") == "\"never closed\"");
  CHECK(read_search_words("map:\"a b\"")[0].whole == "map:a b");
}

}  // namespace
