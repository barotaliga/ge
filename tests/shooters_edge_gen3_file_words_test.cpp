// The file words at a served match (net/gen3_file_words.hpp): each answered from the server's own
// search path in rows, in any case, and any other line left to the game.
//
// ge:summary Test: path, dir and whereis typed at a served match of a third-generation game
// ge:keywords test gen3-file-words path dir whereis search-path
// ge:skill classic gen3 testing
#include "shooters_edge/net/gen3_file_words.hpp"

#include <string>
#include <vector>

#include "check.hpp"

TEST(the_file_words_answer_in_rows_and_any_other_line_is_the_game_s) {
  const ge::classic::content::SearchPath files;
  std::vector<std::string> said;
  CHECK(shooters_edge::net::gen3_file_line(files, {"PATH"}, said));
  CHECK(!said.empty() && said[0] == "Current search path:");
  said.clear();
  CHECK(shooters_edge::net::gen3_file_line(files, {"Whereis", "maps/none.bsp"}, said));
  CHECK(!said.empty());
  for (const std::string& row : said) CHECK(row.find('\n') == std::string::npos);
  said.clear();
  CHECK(!shooters_edge::net::gen3_file_line(files, {"status"}, said) && said.empty());
  CHECK(!shooters_edge::net::gen3_file_line(files, {}, said) && said.empty());
}
