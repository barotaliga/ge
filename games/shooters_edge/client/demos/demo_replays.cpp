// Action replays over what is watched (demo_replays.hpp).
//
// ge:summary Action replays carried out: a recording's and a broadcast's step, another eye's
// ge:summary recording, the camera
// ge:keywords action-replay replay demo_replays live aside other-eye follow watch_live_step
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_replays_test.cpp
#include "shooters_edge/client/demos/demo_replays.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "replay/stream.hpp"
#include "replay/viewer_step.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/client/demos/demo_follow.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"

namespace shooters_edge::client {

namespace {

namespace gr = ge::replay;

// The transport's state on the engine's face, and what the view made of it back.
void to_face(const DemoPlayback& p, gr::ViewerFace& face) {
  face.paused = p.paused;
  face.settings.speed = p.speed;
  face.settings.quiet_jumps = p.skip_messages != 0;
  face.asks.seek_s = p.seek_ask;
  face.asks.skip_s = p.skip_ask;
  face.asks.hops = p.jump_ask;
  face.asks.finish = p.end_ask;
  face.asks.share = {p.share_ask, p.share_skip_ask};
}

void from_face(DemoPlayback& p, const gr::ViewerFace& face) {
  p.paused = face.paused;
  p.speed = face.settings.speed;
}

void drop_asks(DemoPlayback& p) {
  p.seek_ask = p.share_ask = -1;
  p.skip_ask = p.share_skip_ask = 0;
  p.jump_ask = 0;
  p.end_ask = false;
}

// The camera on the replay's player (`follow`), or the watcher's own again (-1).
void aim(DemoReplays& r, Demo& d, int follow) {
  if (follow < 0) {
    if (r.away) d.track = r.own_track;
    r.away = false;
    return;
  }
  if (!r.away) {
    r.own_track = d.track >= 0 ? d.track : d.state.player;
    r.away = true;
  } else if (d.track != r.on_track) {  // picked while the replay is on: his after it
    r.own_track = d.track;
  }
  d.track = r.on_track = follow;
}

// Where each block received begins, with how far the match had come before it.
void note_blocks(DemoReplays& r, std::span<const uint8_t> stream) {
  std::string error;
  if (r.header_end == 0) {
    gr::StreamReader reader;
    if (!gr::read_stream_header(stream, reader, error)) return;
    r.header_end = r.blocks_end = reader.at;
  }
  gr::BlockPeek peek;
  while (gr::peek_block(stream, r.blocks_end, peek, error) == 1) {
    r.blocks.push_back({r.blocks_end, peek.keyframe, r.scan->edge_s()});
    r.blocks_end += peek.size;
  }
}

// The match from the keyframe before `from_s` through `subject`'s eye, as a demo whose timeline is
// the match's own; false when the broadcast cannot give it.
bool other_eye(const DemoReplays& r, const Timedemo& watched, const TvLive& live,
               std::span<const uint8_t> stream, int subject, double from_s, double to_s,
               Timedemo& out) {
  if (live.eye_module == nullptr || r.header_end == 0) return false;
  // From the last keyframe received before the window; the picture runs in that block's second.
  size_t first = r.blocks.size();
  for (size_t i = 0; i < r.blocks.size(); i++)
    if (r.blocks[i].keyframe && (first == r.blocks.size() || r.blocks[i].edge_s + 1 < from_s))
      first = i;
  if (first == r.blocks.size()) return false;
  std::vector<uint8_t> part(stream.begin(), stream.begin() + static_cast<ptrdiff_t>(r.header_end));
  const std::unique_ptr<LiveEye> eye = live.eye_module->live_eye(part);
  if (eye == nullptr) return false;
  std::vector<uint8_t> bytes, first_view;
  std::string error;
  for (size_t i = first; i < r.blocks.size(); i++) {
    if (r.blocks[i].edge_s > to_s + 1) break;
    const size_t end = i + 1 < r.blocks.size() ? r.blocks[i + 1].at : r.blocks_end;
    part.insert(part.end(), stream.begin() + static_cast<ptrdiff_t>(r.blocks[i].at),
                stream.begin() + static_cast<ptrdiff_t>(end));
    eye->follow(subject);
    if (!eye->more(part, bytes, error)) return false;
  }
  if (bytes.empty() || eye->following() != subject) return false;
  Timedemo next;
  if (!open_demo(std::move(bytes), next.demo, error, live.eye_module)) return false;
  next.demo.state.levels = watched.levels - 1;  // the level on is the one loaded already
  next.demo.track = subject;
  next.start = next.demo;
  next.name = watched.name;
  next.found = watched.found;
  next.active = true;
  next.paced = watched.paced;
  next.hear = watched.hear;
  next.smooth = watched.smooth;
  next.lerp.curve = watched.lerp.curve;
  next.lerp.even = watched.lerp.even;
  const TimedemoStep st = timedemo_step(next, error);  // its first frame says when it is
  if (st == TimedemoStep::error || st == TimedemoStep::end) return false;
  const double at = next.demo.state.time + r.scan->clock_offset_s();
  next.entry_timeline.t = at;
  next.timeline.t = at;
  next.clock = next.time;
  out = std::move(next);
  return true;
}

// The watcher's own demo back in `t`.
void take_back(DemoReplays& r, Timedemo& t) {
  if (r.aside == nullptr) return;
  if (t.demo.track != r.on_track) r.aside->demo.track = t.demo.track;  // picked while it was on
  std::swap(t, *r.aside);
  r.aside.reset();
}

// Another broadcast than the last frame's: its scan begun.
void begin_live(DemoPlayback& p, Timedemo& t, const TvLive& live) {
  DemoReplays& r = p.replays;
  take_back(r, t);
  replays_reset(r);
  r.live_of = live.opened;
  r.scan = std::make_unique<LiveScan>(t.start);
  p.paused = false;
  p.speed = 1;
  p.plan = {};
  p.watched = nullptr;
  p.highlights = {};
  p.markers.clear();
  p.marked_for = -2;
  drop_asks(p);
}

}  // namespace

void note_eyes(DemoReplays& r, int slot, double playhead_s) {
  constexpr size_t kMostSpans = 128;
  constexpr double kPlayedS = 1;  // a longer step is a jump
  if (!r.eyes.empty()) {
    DemoReplays::Eyes& last = r.eyes.back();
    const double step = playhead_s - last.to_s;
    if (step >= 0 && step <= kPlayedS) {
      last.to_s = playhead_s;
      if (last.slot == slot) return;
    }
  }
  if (r.eyes.size() >= kMostSpans) r.eyes.erase(r.eyes.begin());
  r.eyes.push_back({slot, playhead_s, playhead_s});
}

void drop_watched_streaks(const DemoReplays& r, std::vector<gr::Highlight>& list) {
  for (gr::Highlight& h : list) {
    if (!(h.replay_worth > 0) || h.kind != "streak") continue;
    const auto watched = std::count_if(h.beats.begin(), h.beats.end(), [&](double beat) {
      return std::any_of(r.eyes.begin(), r.eyes.end(), [&](const DemoReplays::Eyes& e) {
        return e.slot == h.subject && beat >= e.from_s && beat <= e.to_s;
      });
    });
    if (watched * 2 > static_cast<std::ptrdiff_t>(h.beats.size())) h.replay_worth = 0;
  }
}

void replays_reset(DemoReplays& r) {
  r.aside.reset();
  gr::LiveView view;
  view.settings = r.view.settings;
  // The console's settings are bound to the view where it stands.
  r.view = std::move(view);
  r.live = false;
  r.level = {};
  r.played = -1;
  r.moments.clear();
  r.found = false;
  r.live_of = 0;
  r.scan.reset();
  r.blocks.clear();
  r.header_end = r.blocks_end = 0;
  r.away = false;
  r.eyes.clear();
}

Timedemo& watched_demo(DemoPlayback& p, Timedemo& t) {
  return p.replays.aside != nullptr ? *p.replays.aside : t;
}

void take_skip_key(DemoPlayback& p, std::span<bool> pressed) {
  constexpr uint16_t kKeyS = 22;  // its USB HID scancode
  if (!replay_on(p.replays) || kKeyS >= pressed.size() || !pressed[kKeyS]) return;
  pressed[kKeyS] = false;
  p.overlays.asks.leave = true;
}

double last_fight_s(const DemoScan& scan, int slot, double until_s) {
  double last = -1;
  for (size_t i = scan.hurts.size(); i-- > 0;) {
    const ge::shooter::Hurt& hurt = scan.hurts[i];
    if (hurt.t > until_s || hurt.slot != slot) continue;
    last = hurt.t;
    break;
  }
  for (size_t i = scan.kills.size(); i-- > 0;) {
    const DemoKill& kill = scan.kills[i];
    if (kill.t > until_s || (kill.killer != slot && kill.victim != slot)) continue;
    return std::max(last, kill.t);
  }
  return last;
}

int replay_eye(const DemoScan& scan, const gr::Highlight& h) {
  // Dead this long, the picture is the floor; less is a blast that took them both.
  constexpr float kDeadS = 0.3f;
  for (size_t i = scan.kills.size(); i-- > 0;) {
    const DemoKill& k = scan.kills[i];
    if (k.t > h.to_s || k.killer != h.subject || k.victim == h.subject) continue;
    return k.t >= h.from_s && k.killer_dead_s > kDeadS ? k.victim : h.subject;
  }
  return h.subject;
}

std::optional<TimedemoStep> replay_recorded(DemoPlayback& p, Timedemo& t, double wall_dt_s,
                                            double now_s, double length_s, std::string& error) {
  DemoReplays& r = p.replays;
  r.played = -1;
  r.live = false;
  const DemoState& s = t.demo.state;
  if (!r.watched || s.format == DemoFormat::single || s.map.empty()) return std::nullopt;
  if (!std::exchange(r.found, true))
    r.moments = demo_highlights(p.scan, many_eyes(t.demo) ? -1 : p.scan.tracked).list;
  ge::shooter::keep_big_replays(r.moments);
  if (!replay_on(r)) note_eyes(r, s.player, t.timeline.t);
  drop_watched_streaks(r, r.moments);

  gr::ViewerFace& face = p.overlays;
  to_face(p, face);
  gr::LiveFacts facts;
  facts.now = now_s;
  facts.wall_s = wall_dt_s;
  facts.edge_s = length_s;
  facts.first_s = t.entry_timeline.t;
  facts.playhead_s = t.timeline.t;
  facts.last_action_s = last_fight_s(p.scan, s.player, t.timeline.t);
  facts.hold = r.hold;
  facts.highlights = r.moments;
  // At the broadcast's moment the match does not wait: only a quiet spell is taken for one.
  const double patience = r.view.settings.patience_s;
  if (r.on_air) r.view.settings.patience_s = std::numeric_limits<double>::infinity();
  gr::LivePlan plan = gr::recording_step(r.view, face, facts);
  if (plan.follow >= 0) plan.follow = replay_eye(p.scan, r.view.on);
  r.view.settings.patience_s = patience;
  from_face(p, face);
  if (many_eyes(t.demo)) aim(r, t.demo, plan.follow);
  if (plan.home) return std::nullopt;

  r.played = plan.play_s;
  TimedemoStep out = TimedemoStep::frame;
  if (plan.seek_s) {
    p.jumps++;
    out = demo_seek(t, *plan.seek_s, error);
    if (out == TimedemoStep::end) out = TimedemoStep::frame;
  }
  if (out == TimedemoStep::frame && plan.play_s > 0) out = playdemo_step(t, plan.play_s, 1, error);
  if (out == TimedemoStep::end) out = TimedemoStep::frame;  // the match goes on where it stopped
  t.heard.prints.clear();  // the match's own lines were read when it played
  t.heard.centre.clear();
  return out;
}

TimedemoStep keep_level(LevelSeen& seen, const DemoState& s, TimedemoStep step) {
  if (step != TimedemoStep::frame && step != TimedemoStep::new_level) return step;
  const int before = std::exchange(seen.player, s.player);
  if (step == TimedemoStep::frame) return step;
  const size_t both = std::min(seen.models.size(), s.models.size());
  const bool same =
      before != s.player && seen.map == s.map &&
      std::ranges::equal(std::span(seen.models).first(both), std::span(s.models).first(both));
  seen.map = s.map;
  seen.models = s.models;
  return same ? TimedemoStep::frame : step;
}

TimedemoStep watch_live_step(DemoPlayback& p, Timedemo& t, const TvLive& live,
                             const ge::tv::Watch& watch, const PlaybackInput& in, int w, int h,
                             double wall_dt_s, double now_s, std::vector<std::string>& say,
                             std::string& error) {
  DemoReplays& r = p.replays;
  r.played = -1;
  if (!live.open) return TimedemoStep::frame;
  if (r.scan == nullptr || r.live_of != live.opened) begin_live(p, t, live);
  r.live = true;
  LiveScan& scan = *r.scan;
  if (live.eye != nullptr) note_blocks(r, watch.stream);
  scan.read(watched_demo(p, t).demo.bytes, watch.ended);
  // A viewer who joined in the middle of a match was sent it from its start, and one whose picture
  // stood still (a page in the background) has fallen behind: both go to what is on now (below).
  // What happened before is no replay of theirs, unless they ask for one.
  const bool lost = r.view.mode == gr::LiveMode::home && !watch.ended &&
                    scan.edge_s() - t.timeline.t > kLostLiveS;
  std::vector<gr::Highlight> settled = scan.take_settled();
  ge::shooter::keep_big_replays(settled);
  if (!lost)
    gr::live_offer(r.view, settled);
  else if (!settled.empty())
    r.view.latest = settled.back();
  if (!replay_on(r)) note_eyes(r, t.demo.state.player, t.timeline.t);
  drop_watched_streaks(r, r.view.offered);
  p.plan = scan.plan();
  p.plan_state = 1;

  p.scan.length_s = scan.edge_s();
  playback_controls(p, in, w, h, scan.edge_s(), now_s, true);
  playback_follow(p, t, say);

  gr::ViewerFace& face = p.overlays;
  to_face(p, face);
  drop_asks(p);
  gr::LiveFacts facts;
  facts.now = now_s;
  facts.wall_s = wall_dt_s;
  facts.edge_s = scan.edge_s();
  facts.first_s = scan.level_s();
  facts.playhead_s = t.timeline.t;
  facts.last_action_s =
      last_fight_s(scan.scan(), t.demo.state.player, std::numeric_limits<double>::infinity());
  facts.hold = r.hold || !r.watched;
  facts.ended = watch.ended;
  facts.highlights = scan.moments();
  const bool was_on = replay_on(r);
  gr::LivePlan plan = gr::live_step(r.view, face, facts);
  if (plan.follow >= 0) plan.follow = replay_eye(scan.scan(), r.view.on);
  from_face(p, face);
  for (const gr::StepLine& line : plan.lines) {
    if (line.what == gr::StepNote::none_ahead) say.push_back("demo: no highlight after this");
    if (line.what == gr::StepNote::none_behind) say.push_back("demo: no highlight before this");
    if (line.what == gr::StepNote::reached) say.push_back("demo: " + line.text);
  }

  if (lost && plan.home && !plan.seek_s)
    plan.seek_s = std::max(facts.first_s, facts.edge_s - r.view.settings.lag_s);

  // The camera: another player's eye is another recording where the broadcast writes one eye.
  if (live.eye != nullptr) {
    const bool begins = plan.follow >= 0 && plan.seek_s && (!was_on || r.on_track != plan.follow);
    if ((plan.follow < 0 || begins) && r.aside != nullptr) take_back(r, t), p.jumps++;
    if (begins && t.demo.state.player != plan.follow) {
      Timedemo eye;
      if (other_eye(r, t, live, watch.stream, plan.follow, r.view.on.from_s, r.view.on.to_s, eye)) {
        r.aside = std::make_unique<Timedemo>(std::move(eye));
        std::swap(t, *r.aside);
      }
    }
    r.on_track = plan.follow;
  } else {
    aim(r, t.demo, plan.follow);
  }

  t.smooth = p.lerp != 0;
  t.lerp.curve = p.lerp >= 2;
  t.lerp.even = p.lerp_even;
  t.snap_every_s = p.snap_every_s;
  zoom_third_person(p, in.zoom, wall_dt_s);
  if (!plan.home) r.played = plan.play_s;
  TimedemoStep out = TimedemoStep::frame;
  if (plan.seek_s) {
    p.jumps++;
    p.watched = nullptr;
    p.shown_until = std::max(p.shown_until, r.view.mode == gr::LiveMode::behind ? now_s + 1 : 0);
    out = demo_seek(t, *plan.seek_s, error);
    if (out == TimedemoStep::end) out = TimedemoStep::frame;
  }
  if (out == TimedemoStep::frame) {
    if (plan.home)
      out = playdemo_step(t, wall_dt_s, p.rate, error);
    else if (plan.play_s > 0)
      out = playdemo_step(t, plan.play_s, 1, error);
  }
  if (replay_on(r)) {
    t.heard.prints.clear();
    t.heard.centre.clear();
  } else {
    playback_record(p, t.demo);
  }
  if (live.eye != nullptr && keep_level(r.level, t.demo.state, out) != out) {
    out = TimedemoStep::frame;
    p.jumps++;  // who stands where the new eyes look has been there: nobody warps in
  }
  return tv_live_hold(live, watch, out, t);
}

void draw_replay_words(ge::ui::DrawList& overlay, const DemoReplays& r,
                       const std::array<std::string, 32>& names, float x, float y, float scale) {
  if (!replay_on(r)) return;
  gr::draw_replay_tag(overlay, r.view,
                      player_name(names, r.view.on.subject) + "  " + r.view.on.text + "   S: skip",
                      x, y, scale);
}

}  // namespace shooters_edge::client
