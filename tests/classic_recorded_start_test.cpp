// The date inside the games' own recordings (games/shooters_edge/classic/recorded_start.hpp).
//
// ge:summary Tests the recording's date line and its place after a game state's message
// ge:keywords recorded_start_line read_recorded_start mark_game_state_start recording-date
// ge:skill classic replay
#include "shooters_edge/classic/recorded_start.hpp"

#include <string>
#include <vector>

#include "check.hpp"

namespace gc = ge::classic;

TEST(the_line_is_a_comment_with_the_date) {
  CHECK(gc::recorded_start_line(1767134253) == "//start 2025-12-30T22:37:33Z\n");
  CHECK(gc::recorded_start_line(951782400) == "//start 2000-02-29T00:00:00Z\n");
  std::string date;
  CHECK(gc::read_recorded_start("//start 2025-12-30T22:37:33Z\n", date));
  CHECK(date == "2025-12-30T22:37:33Z");
  CHECK(gc::read_recorded_start(gc::recorded_start_now(), date));
  for (const char* other :
       {"//start soon\n", "//loc 1 2 3 ra\n", "start 2025-12-30T22:37:33Z\n",
        "//start 2025-12-30 22:37:33Z\n", "//start 2025-12-30T22:37:33Z;quit\n"})
    CHECK(!gc::read_recorded_start(other, date));
}

TEST(a_game_states_block_takes_it_after_its_message) {
  // One word before the block, the block (sequence 7, three bytes), and one byte after it.
  std::vector<uint8_t> file = {9, 9, 9, 9, 7, 0, 0, 0, 3, 0, 0, 0, 'a', 'b', 'c', 'z'};
  const std::string line = gc::recorded_start_line(0);
  gc::mark_game_state_start(file, 4, line);
  const auto grown = static_cast<uint8_t>(3 + line.size());
  CHECK(file[8] == grown && file.back() == 'z' && file.size() == 16 + line.size());
  const std::string message(file.begin() + 12, file.begin() + 12 + grown);
  std::string date;
  CHECK(message.starts_with("abc") && gc::read_game_state_start(message, date));
  CHECK(date == "1970-01-01T00:00:00Z");
  CHECK(!gc::read_game_state_start("abc", date));

  std::vector<uint8_t> cut = {7, 0, 0, 0, 200, 0, 0, 0, 1};
  const std::vector<uint8_t> was = cut;
  gc::mark_game_state_start(cut, 0, line);
  gc::mark_game_state_start(cut, 50, line);
  CHECK(cut == was);  // a block that is not whole, or not there, stays as it is
}

TEST(the_date_is_found_in_a_whole_recording) {
  const std::string file = "xx//start soon\n..//start 2025-12-30T22:37:33Z\nzz";
  const size_t at = gc::find_recorded_start(file);
  CHECK(at < file.size() && file.substr(at, gc::kRecordedDate) == "2025-12-30T22:37:33Z");
  CHECK(gc::find_recorded_start("//start 2025-12-3") == 17);
}
