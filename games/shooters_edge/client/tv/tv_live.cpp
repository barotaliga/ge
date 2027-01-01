// A live TV broadcast played as a growing demo (tv_live.hpp).
//
// ge:summary A live broadcast's stream unpacked onto a growing demo; the window's TV client
// ge:keywords tv live broadcast growing-demo tv_watch hold
// ge:skill net replay
// ge:test tests/shooters_edge_tv_live_test.cpp
#include "shooters_edge/client/tv/tv_live.hpp"

#include <chrono>
#include <utility>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "tv/starts.hpp"

namespace shooters_edge::client {

TvLiveTake tv_live_take(TvLive& live, const ge::tv::Watch& watch, Timedemo& t, std::string& line,
                        std::string& error) {
  if (!watch.refused.empty()) {
    line = "The broadcast turned this viewer away: " + watch.refused;
    return TvLiveTake::failed;
  }
  if (!watch.error.empty()) {
    line = watch.error.starts_with("the TV link closed")
               ? "The connection to the broadcast was lost."
               : "The broadcast sent something this viewer cannot read.";
    error = watch.error;
    return TvLiveTake::failed;
  }
  if (!watch.have_header) return TvLiveTake::waiting;
  if (!live.probed) {  // a match of every player: the module that knows it reads one eye
    live.probed = true;
    for (const ClientModule* m : client_modules())
      if (m->live_eye != nullptr) {
        live.eye = m->live_eye(watch.stream);
        if (live.eye == nullptr) continue;
        live.eye_module = m;
        break;
      }
  }
  // The viewer asked for another player's eye: from the blocks still to come.
  if (live.eye != nullptr && live.open && t.demo.track >= 0 &&
      t.demo.track != live.eye->following())
    live.eye->follow(t.demo.track);
  std::vector<uint8_t>& into = live.open ? t.demo.bytes : live.opening;
  std::string cut;
  const bool read = live.eye != nullptr ? live.eye->more(watch.stream, into, cut)
                                        : unpack_more(live.unpacker, watch.stream, into, cut);
  if (!read) {
    line = "This broadcast cannot be shown here.";
    error = cut;
    return TvLiveTake::failed;
  }
  live.commands.more(watch.stream, live.eye.get(), live.unpacker.clock);
  if (live.open) return TvLiveTake::playing;
  const int64_t blocks = live.eye != nullptr ? live.eye->blocks() : live.unpacker.blocks;
  if (blocks < kLiveLead || live.opening.empty()) return TvLiveTake::waiting;
  if (!open_demo(std::move(live.opening), t.demo, error, live.eye_module)) {
    line = "This broadcast cannot be shown here.";
    return TvLiveTake::failed;
  }
  t.demo.growing = true;
  t.start = t.demo;
  t.active = true;
  static int64_t opened = 0;  // told apart by whoever watches it (demo_replays.hpp)
  live.opened = ++opened;
  live.open = true;
  return TvLiveTake::opened;
}

TimedemoStep tv_live_hold(const TvLive& live, const ge::tv::Watch& watch, TimedemoStep step,
                          Timedemo& t) {
  if (step != TimedemoStep::end || !live.open || watch.ended) return step;
  t.clock = t.time;  // ran out before the next block: hold the last frame
  return TimedemoStep::frame;
}

std::string tv_notice(const ge::tv::Watch& watch) {
  for (auto line = watch.chat.rbegin(); line != watch.chat.rend(); ++line)
    if (line->who.empty()) return line->text;
  return "";
}

std::string tv_waiting_line(const TvLive& live, ge::tv::Watch& watch, int64_t now_ms) {
  if (live.open || !watch.refused.empty() || !watch.error.empty()) return "";
  if (watch.ended) return "The broadcast is over";
  if (watch.blocks == 0 && ge::tv::watch_starts(watch, now_ms).left_ms < 0)
    if (std::string notice = tv_notice(watch); !notice.empty()) return notice;
  if (std::string said = ge::tv::starts_text(watch, now_ms); !said.empty()) return said;
  if (watch.blocks > 0) return "Starting";
  return watch.have_header ? "Waiting for the match..." : "Joining the broadcast...";
}

bool tv_watch_start(TvWatch& w, const std::string& node, int64_t now_us, std::string& error) {
  ge::net::Address at;
  const std::string text = node.find(':') == std::string::npos ? node + ":27900" : node;
  if (!ge::net::parse_address(text, at)) {
    error = "'" + node + "' is no address; a broadcast is host:port";
    return false;
  }
  ge::net::Address any = ge::net::ipv4(0, 0, 0, 0, 0);
  if (!ge::net::open_udp_transport(w.socket, any, &error)) return false;
  const uint64_t seed =
      static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
  ge::tv::tv_client_init(w.client, w.socket, at, "player", false, seed, now_us);
  w.live = TvLive{};
  w.node = node;
  w.on = true;
  return true;
}

TvLiveTake tv_watch_frame(TvWatch& w, Timedemo& t, int64_t now_us, std::string& line,
                          std::string& error) {
  if (!w.on) return TvLiveTake::waiting;
  ge::tv::tv_client_update(w.client, now_us);
  return tv_live_take(w.live, w.client.watch, t, line, error);
}

bool tv_watch_feed(TvWatch& w, Timedemo& t, int64_t now_us, std::string& why) {
  std::string error;
  if (!w.on && !w.node.empty()) {
    const std::string node = std::exchange(w.node, std::string());
    if (!tv_watch_start(w, node, now_us, error)) {
      why = "The broadcast could not be joined: " + error;
      return false;
    }
  }
  if (!w.on) return true;
  t.paced = t.hear = t.smooth = true;  // watched as a played demo is, its failure said as one's
  if (t.name.empty()) t.name = t.found = "the broadcast on " + w.node;
  std::string line;
  const TvLiveTake got = tv_watch_frame(w, t, now_us, line, error);
  if (got == TvLiveTake::failed) {
    why = error.empty() ? line : line + " (" + error + ")";
    tv_watch_stop(w);
    return false;
  }
  return true;
}

void tv_watch_stop(TvWatch& w) {
  if (!w.on) return;
  ge::net::close_transport(w.socket);
  w.on = false;
  w.node.clear();
}

}  // namespace shooters_edge::client
