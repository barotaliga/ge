// engine/web/match_log.hpp: the page is told only what changed; a jump back takes lines away and a
// jump ahead brings all between; a line read again is known; one read late goes to its place.
//
// ge:summary Test: the match's log on a viewer's page, through jumps, repeats and late lines
// ge:keywords test web match-log log-tab seek late-join side-panel
// ge:skill net testing
#include "web/match_log.hpp"

#include <string>

#include "check.hpp"

using ge::web::MatchLog;

namespace {

// What the page would show after `log`'s change: its lines, one letter each.
struct Page {
  std::string shown;
  int told = 0;
  void take(MatchLog& log) {
    std::string j;
    if (!log.take(j)) return;
    told++;
    shown.resize(static_cast<size_t>(std::stoi(j.substr(j.find(':') + 1))));
    for (size_t at = j.find(",\"", j.find("lines") + 6); at != std::string::npos;
         at = j.find(",\"", at + 1))
      shown += static_cast<char>(std::stoi(j.substr(at + 2, 2), nullptr, 16));
  }
};

}  // namespace

TEST(the_page_shows_the_lines_up_to_the_picture) {
  MatchLog log;
  Page page;
  page.take(log);
  CHECK(page.told == 0);  // no moment yet: the page has no log
  log.now(0);
  page.take(log);
  CHECK(page.told == 1);  // a log with nothing in it
  CHECK(log.add({1, 1, "a\n"}));
  CHECK(log.add({2, 2, "b"}));
  CHECK(log.add({2, 2, "c"}));
  CHECK(log.add({9, 9, "d"}));
  CHECK(!log.add({3, 3, "\n"}));
  page.take(log);
  CHECK(page.told == 1);  // all of it ahead of the picture
  log.now(2);
  page.take(log);
  CHECK(page.shown == "abc");
  log.now(2.5);
  page.take(log);
  CHECK(page.told == 2);  // nothing new, nothing said
  log.now(20);            // ahead
  page.take(log);
  CHECK(page.shown == "abcd");
  log.now(1.5);  // back
  page.take(log);
  CHECK(page.shown == "a");
  CHECK(!log.add({2, 2, "b"}));    // read again on the way
  CHECK(log.add({0.5, -1, "e"}));  // read late: before what is shown
  log.now(9);
  page.take(log);
  CHECK(page.shown == "eabcd");

  // The bytes and the clock as they are.
  log.clear();
  log.add({1, 754.9, "\xc1^1<"});
  std::string j;
  CHECK(log.take(j));
  CHECK(j == "{\"keep\":0,\"lines\":[[754,\"c15e313c\"]]}");
  log.clear();
  CHECK(log.take(j));
  CHECK(j == "{\"keep\":0,\"lines\":[]}");

  // The oldest go when there are too many.
  for (size_t i = 0; i <= MatchLog::kMost; i++)
    log.add({static_cast<double>(i), -1, std::string(1, static_cast<char>('a' + i % 26))});
  CHECK(log.size() == MatchLog::kMost + 1 - MatchLog::kMost / 4);
}
