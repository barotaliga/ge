// A live match scanned as it comes (live_scan.hpp).
//
// ge:summary The live scan: the newest bytes read, kills fed to the rules, autotrack sampled
// ge:keywords live scan moments autotrack live_scan
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_replays_test.cpp
#include "shooters_edge/client/tv/live_scan.hpp"

#include <utility>

#include "shooters_edge/client/demos/demo_highlights.hpp"

namespace shooters_edge::client {

namespace {

AutotrackSettings live_track() {
  AutotrackSettings set;
  set.lookahead_s = kLiveTrackLookS;
  return set;
}

}  // namespace

LiveScan::LiveScan(const Demo& opened)
    : feed_(demo_kinds(), ge::shooter::match_rules(
                              [this](int slot) { return player_name(scanner_.out.names, slot); })),
      planner_(live_track(), {}) {
  run_.demo = opened;
  run_.demo.bytes.clear();
  scanner_.begin(run_.demo);
}

void LiveScan::read(std::vector<uint8_t>& bytes, bool ended) {
  if (stopped_) return;
  run_.demo.bytes.swap(bytes);
  std::string error;
  for (;;) {
    const TimedemoStep st = timedemo_step(run_, error);
    if (st == TimedemoStep::error) stopped_ = true;
    if (st == TimedemoStep::error || st == TimedemoStep::end) break;
    const double now = run_.timeline.t;
    const bool new_level = st == TimedemoStep::new_level;
    if (new_level) level_s_ = now;
    offset_s_ = now - run_.demo.state.time;
    scanner_.frame(run_.demo, now, new_level);
    if (now < next_sample_s_) continue;
    next_sample_s_ = now + live_track().every_s;
    samples_.push_back({now, {}});
    autotrack_players(run_.demo, samples_.back().players, items_);
  }
  run_.demo.bytes.swap(bytes);

  ended = ended || stopped_;
  if (ended && !std::exchange(finished_, true)) scanner_.finish();
  const std::vector<DemoKill>& kills = scanner_.out.kills;
  for (; kills_taken_ < kills.size(); kills_taken_++) feed_.add(kills[kills_taken_]);
  feed_.step(edge_s(), ended);
  while (!samples_.empty() && (ended || samples_.front().at + kLiveTrackLookS <= edge_s())) {
    planner_.known(feed_.events(), feed_.list());
    planner_.sample(samples_.front().at, samples_.front().players);
    samples_.pop_front();
  }
}

}  // namespace shooters_edge::client
