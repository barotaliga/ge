// THE FILE WORDS AT A SERVED MATCH of any game on the third generation's kit: `path` (where the
// game's files are looked for, the source searched first at the top), `dir`, `fdir` and `whereis`,
// in any case, answered from the server's own search path.
//
// ge:summary path, dir, fdir and whereis typed at a served match of any third-generation game
// ge:keywords gen3-file-words path dir fdir whereis search-path server-console
// ge:skill classic gen3 console
// ge:test tests/shooters_edge_gen3_file_words_test.cpp
#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/oob.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"

namespace shooters_edge::net {

// The line's answer added to `said`, a row a line; false when it is none of the words.
inline bool gen3_file_line(const ge::classic::content::SearchPath& files,
                           const std::vector<std::string>& words, std::vector<std::string>& said) {
  if (words.empty()) return false;
  const auto is = [&words](std::string_view word) { return ge::gen3::same_word(words[0], word); };
  std::string text;
  if (is("path")) {
    text = ge::classic::content::search_path_text(files);
  } else if (is("dir") || is("fdir") || is("whereis")) {
    std::vector<std::string> asked = words;
    for (char& c : asked[0]) c = char(c | 0x20);  // letters all: lower case
    ge::classic::content::fs_command(files, asked, text);
  } else {
    return false;
  }
  for (std::string_view rest = text; !rest.empty();) {
    const size_t stop = std::min(rest.find('\n'), rest.size());
    if (stop > 0) said.emplace_back(rest.substr(0, stop));
    rest.remove_prefix(std::min(stop + 1, rest.size()));
  }
  return true;
}

}  // namespace shooters_edge::net
