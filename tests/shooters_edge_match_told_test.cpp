// The lines a match writes, for a page's log, and its board as a record (match_told.hpp).
//
// ge:summary Tests: prints joined into timed lines, a whole recording's, and its scores' record
// ge:keywords test match-log prints lines match_record page-panel scan told
// ge:skill net testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/match_told.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace cl = shooters_edge::client;

TEST(match_told_joins_a_line_that_comes_in_pieces) {
  cl::ToldReader reader;
  std::vector<cl::ToldLine> lines;
  const std::vector<cl::DemoPrint> first = {
      {1, "Anna"}, {0, "You got the shells\n"}, {1, " was gibbed by "}};
  reader.read(first, 10, 70, lines);
  CHECK(lines.empty());
  const std::vector<cl::DemoPrint> then = {
      {1, "Bo\n"}, {3, "(Bo): \rBO \xe8i\n  \nlast\n", true}, {2, "not yet"}};
  reader.read(then, 11, 71, lines);
  CHECK_MSG(lines.size() == 3, std::to_string(lines.size()));
  if (lines.size() != 3) return;
  CHECK(lines[0].text == "Anna was gibbed by Bo");
  CHECK(lines[0].at == 10 && lines[0].clock == 70);  // when it began
  CHECK(lines[1].text == "BO \xe8i");                // the coloured letter as sent
  CHECK(lines[2].text == "last" && lines[2].at == 11);
}

// Every game's own recording: its lines in order within it, and its board as a record that names
// everyone on it.
TEST(match_told_reads_every_games_recording) {
  for (const cl::ClientModule* m : cl::client_modules()) {
    if (m->sample_recording == nullptr) continue;
    const std::string id(m->id);
    cl::Demo opened;
    std::string error;
    CHECK_MSG(cl::open_demo(m->sample_recording(), opened, error), error);
    cl::DemoScan scan;
    CHECK_MSG(cl::scan_demo(opened, scan, error), error);
    CHECK_MSG(std::ranges::is_sorted(scan.told, {}, &cl::ToldLine::at), id);
    for (const cl::ToldLine& l : scan.told)
      CHECK_MSG(l.at <= scan.length_s && l.text.find('\n') == std::string::npos, id);
    while (cl::next_frame(opened, error) == cl::DemoRead::frame) {
    }
    const cl::DemoBoard b = cl::board_now(opened.state);
    ge::net::Status st;
    CHECK_MSG(cl::match_record(b, st), id);
    CHECK_MSG(st.players.size() == b.board.rows.size() && st.map == b.map, id);
  }
}

TEST(match_record_puts_who_plays_first_and_leaves_a_level_played_alone) {
  cl::DemoBoard b;
  b.mode = "1on1";
  shooters_edge::menu::ScoreRow watcher, anna;
  watcher.name = "watcher";
  watcher.spectator = true;
  anna.name = "anna";
  anna.score = -2;
  b.board.add(watcher);
  b.board.add(anna, {4, 12});
  ge::net::Status st;
  CHECK(cl::match_record(b, st));
  CHECK(st.players.size() == 2 && st.players[0].name == "anna" && st.players[0].score == -2);
  CHECK(st.players[0].top == 4 && st.players[0].bottom == 12);
  CHECK(st.players[1].flags == ge::net::kPlayerSpectator);
  b.mode = "single";
  CHECK(!cl::match_record(b, st));
}
