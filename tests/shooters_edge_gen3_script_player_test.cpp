// The script player's shared parts (games/shooters_edge/labs): a play script read in the order it
// is played, its mistakes told by line, and a bad line that loses, delays, swaps and doubles what
// it was asked to and nothing else. The player itself is held on Quake III Arena's own server:
// tests/shooters_edge_q3_script_player_test.cpp.
//
// ge:summary The play script's words and mistakes, and the bad line's fates
// ge:keywords test play-script bad-line script-player loss duplicate swap order
// ge:skill net labs
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "shooters_edge/labs/bad_line.hpp"
#include "shooters_edge/labs/gen3_play_script.hpp"

using namespace shooters_edge::labs;  // NOLINT(google-build-using-namespace)

namespace {

std::string refused(std::string_view script) {
  std::vector<PlayLine> lines;
  std::string error;
  CHECK(!read_play_script(script, lines, error));
  return error;
}

// 1000 numbered packets, one a millisecond, over the line `words` name: what came, in order.
std::vector<int> crossed(std::string_view words) {
  BadLine line;
  std::string error;
  CHECK_MSG(bad_line_words(words, line.conditions, error), error);
  std::vector<int> came;
  const auto take = [&came](const ge::net::Address&, std::span<const uint8_t> bytes) {
    came.push_back(bytes[0] | bytes[1] << 8);
  };
  for (int64_t i = 0; i < 1000; i++) {
    const uint8_t bytes[2] = {uint8_t(i & 255), uint8_t(i >> 8)};
    bad_line_put(line, line.out, {}, bytes, i * 1000);
    bad_line_take(line.out, i * 1000, take);
  }
  bad_line_take(line.out, INT64_MAX, take);
  return came;
}

int out_of_order(const std::vector<int>& came) {
  int count = 0;
  for (size_t i = 1; i < came.size(); i++) count += came[i] < came[i - 1] ? 1 : 0;
  return count;
}

}  // namespace

TEST(a_script_is_played_by_time_whatever_order_it_is_written_in) {
  std::vector<PlayLine> lines;
  std::string error;
  CHECK_MSG(read_play_script("# two players\n"
                             "2.5 1 server say hello there   # a note\n"
                             "\n"
                             "0 1 join\r\n"
                             "0 2 join\n"
                             "1 2 to 100 -200 16\n",
                             lines, error),
            error);
  CHECK(lines.size() == 4);
  CHECK(lines[0].player == 1 && lines[1].player == 2 && lines[1].word == "join");
  CHECK(lines[2].word == "to" && lines[2].rest == "100 -200 16");
  CHECK(lines[3].at_s == 2.5 && lines[3].rest == "say hello there");
}

TEST(a_scripts_mistake_is_told_by_its_line) {
  CHECK(refused("").find("no line") != std::string::npos);
  CHECK(refused("0 1 join\nsoon 1 leave").find("line 2") != std::string::npos);
  CHECK(refused("0 65 join").find("1 to 64") != std::string::npos);
  CHECK(refused("0 1 dance").find("'dance' is not a word") != std::string::npos);
  CHECK(refused("0 1 to 100").find("<x> <y> [near]") != std::string::npos);
  CHECK(refused("0 1 server").find("<line>") != std::string::npos);
}

TEST(a_bad_line_does_what_it_was_asked_and_no_more) {
  CHECK(crossed("").size() == 1000 && out_of_order(crossed("")) == 0);
  CHECK(crossed("late=80").size() == 1000 && out_of_order(crossed("late=80")) == 0);
  const std::vector<int> lossy = crossed("loss=0.2");
  CHECK(lossy.size() > 740 && lossy.size() < 860 && out_of_order(lossy) == 0);
  CHECK(crossed("twice=0.1").size() > 1060);
  const std::vector<int> swapped = crossed("swap=0.1,late=10");
  CHECK(swapped.size() == 1000 && out_of_order(swapped) > 50);
}

TEST(a_bad_lines_words_are_checked) {
  ge::net::LinkConditions c;
  std::string error;
  CHECK(bad_line_words("wifi", c, error));
  CHECK(!bad_line_words("loss=2", c, error) && !bad_line_words("lossy", c, error));
  CHECK(!bad_line_words("luck=1", c, error) && error.find("swap") != std::string::npos);
}
