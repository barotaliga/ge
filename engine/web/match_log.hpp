// THE MATCH'S LOG BESIDE THE PICTURE (docs/hub.md § The panel beside the picture): what the game
// writes on the screen as it is played (who fragged whom, what the server says, chat), kept whole
// for the page's Log tab. The viewer adds each line with its moment and says each frame which
// moment the picture shows; the page shows the lines up to that moment, so the log follows a jump
// either way.
//
//   MatchLog log;
//   log.add({at_s, clock_s, text});   as a line is read, however far ahead of the picture; a line
//                                     read again after a jump back is known and left out
//   log.now(at_s);                    each frame: the moment on the picture, on the same clock
//   show_log(log);                    after both (web/browser.hpp): the page told what changed
//
// A viewer that holds the recording should read all its lines at once: a visitor who joins late or
// jumps ahead then has everything before. `clear` for another recording or map.
//
// ge:summary The match's log for the page's Log tab: lines by their moment, following jumps
// ge:keywords match-log log-tab obituaries frag-messages chat match_log show_log seek late-join
// ge:keywords side-panel
// ge:skill net
// ge:test tests/web_match_log_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace ge::web {

struct LogLine {
  double at_s = 0;      // its moment, on the clock `now` is said on
  double clock_s = -1;  // the match's clock then, as the page writes it (12:34); -1: none
  std::string text;     // as the wire has it: the game's own letters and colours, no line end
};

class MatchLog {
 public:
  // The most lines kept; the oldest go first.
  static constexpr size_t kMost = 4000;

  // False for a line already here (the same moment and text) or one with nothing in it.
  bool add(LogLine line);
  void now(double at_s);
  void clear();
  size_t size() const { return lines_.size(); }

  // What the page has to change since the last call, false when nothing: `{"keep":n,"lines":[[
  // clock,"hex"],...]}`, the first n lines it shows kept, those after them taken away and the new
  // ones added. True once with no lines when the first moment is said: the game keeps a log.
  bool take(std::string& json);

 private:
  std::vector<LogLine> lines_;  // by moment, those of one moment as they came
  size_t shown_ = 0;            // how many the page has
  size_t same_ = 0;             // how many of those are still the first of `lines_`
  double now_s_ = 0;
  bool began_ = false, told_ = false;
};

}  // namespace ge::web
