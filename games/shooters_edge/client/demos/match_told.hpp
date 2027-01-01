// WHAT A MATCH WRITES ON THE SCREEN, LINE BY LINE, AND ITS SCORES AS A RECORD: what a web page
// shows beside the picture (web/page_panel.hpp, docs/hub.md § The panel beside the picture), the
// same for every game.
//
//   ToldReader told;
//   told.read(s.prints, now, clock, lines);          // once a frame read
//   match_told(playback)                             // a recording's or a broadcast's, all so far
//   net::Status st;
//   if (match_record(board_now(s), st)) ...          // false: a level played alone keeps no scores
//
// A LINE MAY COME IN SEVERAL PRINTS (a death: the victim, the words, the killer, the newline), and
// one print may hold several lines, so a line is told when its end comes, at the moment it began.
// Its text stays as the wire has it, with the game's own letters and colours: whoever shows it
// draws them. A line kept off the picture because the game's screen says it already
// (`DemoPrint::quiet`) is told as any other. What the player picks up (level 0) is his own HUD's
// and is left out.
//
// ge:summary The lines a match writes, joined and timed, and its board as a status record
// ge:keywords match-log frags chat prints told obituary page-panel match_told match_record
// ge:skill net shooter
// ge:test tests/shooters_edge_match_told_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/status.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_board.hpp"

namespace shooters_edge::client {

struct ToldLine {
  double at = 0;      // its moment on the reader's timeline, s
  double clock = -1;  // the clock written before it, s; -1 none
  std::string text;   // as the wire has it, no line end
};

class ToldReader {
 public:
  void read(std::span<const DemoPrint> prints, double at, double clock, std::vector<ToldLine>& out);
  void read(std::string_view text, double at, double clock, std::vector<ToldLine>& out);
  void clear() { part_ = {}; }

 private:
  ToldLine part_;  // the line whose end has not come
};

// `b` as a record of the players, their teams, scores and colours. False for a level played alone,
// or one nobody is named in.
bool match_record(const DemoBoard& b, ge::net::Status& out);

}  // namespace shooters_edge::client
