// engine/menupages/replays_page: rows from the replay index newest first, each with its length and
// marks, a problem a line, an empty folder one line; a press picks the replay's path.
//
// ge:summary Tests the replays page: rows from the index, order, problems, picking
// ge:keywords test replays-page replay-browser replay_row
// ge:skill ui replay testing
#include "check.hpp"
#include "menupages/replays_page.hpp"

namespace mp = ge::menupages;
namespace gr = ge::replay;
using namespace ge::ui;

namespace {

gr::IndexEntry entry(std::string path, std::string recorded, double seconds, size_t marks) {
  gr::IndexEntry e;
  e.path = std::move(path);
  e.recorded = std::move(recorded);
  e.seconds = seconds;
  e.marks = marks;
  e.game = "fall_line";
  e.seed = 38;
  if (marks > 0) e.kinds = {"crash"};
  return e;
}

}  // namespace

TEST(rows_are_newest_first_with_length_and_marks) {
  CHECK(mp::replay_row(entry("runs/a.ge-replay", "", 65.4, 0)) == "a  1:05");
  CHECK(mp::replay_row(entry("x", "2026-11-29 10:00", 9, 1)) == "2026-11-29 10:00  0:09  1 mark");
  Menu m;
  m.add_page("root");
  mp::ReplaysPage page;
  page.fill(m, "replays", "REPLAYS",
            {entry("runs/old.ge-replay", "2026-11-28 09:00", 61, 0),
             entry("runs/new.ge-replay", "2026-11-29 10:00", 125, 3)},
            {"runs/bad.ge-replay: not a replay file"});
  const Page& p = *m.page("replays");
  CHECK_MSG(p.items[0].text == "2026-11-29 10:00  2:05  3 marks", p.items[0].text);
  CHECK(p.items[0].hint == "fall_line, seed 38, marked: crash");
  CHECK(p.items[1].text == "2026-11-28 09:00  1:01");
  CHECK(p.items[2].kind == ItemKind::label && p.items[2].text.find("bad") != std::string::npos);
  CHECK(p.items.back().kind == ItemKind::back);
  m.open("replays");
  CHECK(m.focus("replay:0"));
  for (const MenuEvent& e : m.input(MenuInput{.accept = true})) page.event(e);
  CHECK(page.take_picked() == "runs/new.ge-replay");
  CHECK(page.take_picked().empty());
}

TEST(an_empty_or_missing_folder_says_so) {
  Menu m;
  m.add_page("root");
  mp::ReplaysPage page;
  page.fill(m, "replays", "REPLAYS", {}, {});
  CHECK(m.page("replays")->items[0].text == "No replays yet");
  page.fill(m, "replays", "REPLAYS", std::string(GE_SOURCE_DIR) + "/no-such-folder");
  CHECK(m.page("replays")->items[0].kind == ItemKind::label);
  CHECK(m.page("replays")->items[0].text != "No replays yet");  // the problem named instead
}
