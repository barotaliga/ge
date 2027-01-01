// THE GAME'S HALF OF THE PANEL BESIDE THE PICTURE (docs/hub.md § The panel beside the picture): the
// match's lines for its Log tab and the board as it stands for its Scores tab, on every page that
// shows a game, whichever game it is.
//
//   PagePanel panel;
//   panel.watched(playback, t);      // Watch and Demo: once a frame, all the match wrote by now
//   panel.joined(s);                 // a server played on: once a step
//   panel.played(l);                 // the page's own match: once a frame
//
// A RECORDING OR A BROADCAST is read ahead of its picture (demo_scan.hpp, live_scan.hpp), so all
// its lines are handed over with their moments, and the page shows those up to the picture's: a
// visitor who comes late, or jumps about, has the whole match. The clock before a line is the play
// bar's, where it can be found again; in a match played it is the scoreboard's.
//
// ge:summary A page's Log and Scores tabs filled from the match watched, joined or played
// ge:keywords web viewer page-panel log scores tabs match-log page_scores show_log
// ge:skill net
#pragma once

#include <cstddef>
#include <cstdint>

#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/match_told.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "web/match_log.hpp"

namespace shooters_edge::web {

class PagePanel {
 public:
  void watched(const client::DemoPlayback& p, const client::Timedemo& t);
  void joined(const client::DemoState& s);
  void played(const client::Listen& l);

 private:
  void show(double now_s);
  void scores(const client::DemoBoard& b);
  bool scores_due();

  ge::web::MatchLog log_;
  client::ToldReader reader_;
  size_t read_ = 0;        // lines of the scan handed over; prints of the page's own match read
  int scans_ = -1;         // which recording they are of (DemoPlayback::scans) ...
  int64_t live_of_ = -1;   // ... or which broadcast
  double scores_at_ = -1;  // when the scores were last told, s
};

}  // namespace shooters_edge::web
