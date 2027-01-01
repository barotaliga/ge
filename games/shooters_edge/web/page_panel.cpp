// A page's Log and Scores tabs filled from the game (page_panel.hpp).
//
// ge:summary The match's lines and scores handed to the page beside the picture
// ge:keywords web viewer page-panel log scores match-log
// ge:skill net
#include "shooters_edge/web/page_panel.hpp"

#include <chrono>
#include <span>
#include <utility>
#include <vector>

#include "net/status.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "web/browser.hpp"

namespace shooters_edge::web {

namespace cl = client;

namespace {

constexpr double kScoresEveryS = 1;

double wall_s() {
  using Clock = std::chrono::steady_clock;
  return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

}  // namespace

void PagePanel::show(double now_s) {
  log_.now(now_s);
  ge::web::show_log(log_);
}

bool PagePanel::scores_due() {
  const double now = wall_s();
  if (scores_at_ >= 0 && now - scores_at_ < kScoresEveryS) return false;
  scores_at_ = now;
  return true;
}

void PagePanel::scores(const cl::DemoBoard& b) {
  ge::net::Status st;
  if (cl::match_record(b, st)) ge::web::page_scores(st);
}

void PagePanel::watched(const cl::DemoPlayback& p, const cl::Timedemo& t) {
  const bool live = p.replays.scan != nullptr;
  const int64_t live_of = live ? p.replays.live_of : -1;
  if (p.scans != scans_ || live_of != live_of_) {
    scans_ = p.scans;
    live_of_ = live_of;
    read_ = 0;
    log_.clear();
  }
  const std::vector<cl::ToldLine>& told = live ? p.replays.scan->scan().told : p.scan.told;
  for (; read_ < told.size(); read_++)
    log_.add({told[read_].at, told[read_].clock, told[read_].text});
  show(t.timeline.t);
  if (scores_due()) scores(cl::board_now(t.demo.state));
}

void PagePanel::joined(const cl::DemoState& s) {
  const double now = wall_s();
  const menu::Scoreboard clock = cl::scores_of(s);
  std::vector<cl::ToldLine> lines;
  reader_.read(s.prints, now, clock.minutes * 60 + clock.seconds, lines);
  for (cl::ToldLine& l : lines) log_.add({l.at, l.clock, std::move(l.text)});
  show(now);
  if (scores_due()) scores(cl::board_now(s));
}

void PagePanel::played(const cl::Listen& l) {
  const double now = wall_s();
  const menu::Scoreboard board = cl::scores_of(l);
  std::vector<cl::ToldLine> lines;
  if (read_ > l.prints.size()) read_ = 0;
  for (; read_ < l.prints.size(); read_++) {
    const int level = read_ < l.print_levels.size() ? l.print_levels[read_] : 2;
    const cl::DemoPrint print{level, l.prints[read_]};
    reader_.read(std::span(&print, 1), now, board.minutes * 60 + board.seconds, lines);
  }
  for (cl::ToldLine& t : lines) log_.add({t.at, t.clock, std::move(t.text)});
  show(now);
  if (scores_due()) scores(cl::board_of(board, l.map ? l.map->name : std::string()));
}

}  // namespace shooters_edge::web
