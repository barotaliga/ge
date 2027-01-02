// Our TV's definitions (gen3_tv_relay.hpp): included in the one file a game instantiates them in.
//
// ge:summary Our TV: the source's blocks into timed steps, shown to the face, over any game
// ge:keywords gen3 tv relay blocks steps delay redial round-and-round definitions
// ge:skill gen3 net replay
#pragma once

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/tv_face_impl.hpp"
#include "replay/stream.hpp"
#include "server/record.hpp"
#include "shooters_edge/net/gen3_tv_relay.hpp"

namespace shooters_edge::net {

namespace gen3_tv_detail {

namespace g3 = ge::gen3;
namespace gn = ge::net;
namespace rp = ge::replay;
inline constexpr size_t kLargestDatagram = 2048;

inline int64_t us_of(double seconds) { return int64_t(seconds * 1e6); }

template <class C>
std::string_view recorded_game() {
  if constexpr (requires { C::kRecordedGame; }) return C::kRecordedGame;
  return C::kId;
}

// The match whole on the wire, a block of its own begun.
template <class C>
void key_wire(g3::TvWire& w, const g3::TvState<typename C::Tv>& state, int64_t now_ms) {
  std::vector<uint8_t> bytes;
  g3::tv_write_keyframe(state, bytes);  // its lines told already, in the frames that brought them
  g3::tv_wire_keyframe(w, recorded_game<C>(),
                       g3::packet_info_value(state.strings[g3::kCsServerInfo], "mapname"), bytes,
                       now_ms);
}

template <class C>
void start_face(Gen3TvRelay<C>& r) {
  r.wire.server = r.config.face.name;
  Gen3TvRelay<C>* self = &r;
  g3::tv_face_start(
      r.face, r.config.face, [self](const gn::Address& to, std::span<const uint8_t> datagram) {
        gn::transport_send(*self->face_port, to, datagram.data(), datagram.size(), self->now_us);
      });
}

// The source's stream forgotten: the next bytes are a stream's first.
template <class C>
void forget(Gen3TvRelay<C>& r) {
  r.stream.clear();
  r.have_header = false;
  r.at = 0;
  r.steps.clear();
  r.anchored = false;
  r.started = false;
}

template <class C>
void dial(Gen3TvRelay<C>& r, int64_t now_us) {
  forget(r);
  r.up = std::make_unique<ge::tv::TvClient>();
  ge::tv::tv_client_init(*r.up, *r.up_port, r.server, r.config.face.name, false,
                         r.config.seed + uint64_t(r.dials), now_us);
  r.up->watch.keep = false;  // a broadcast has no end: its bytes are held here only until read
  r.dials++;
  r.retry_at_us = -1;
  r.last_bytes_us = now_us;
}

// Whole blocks of `stream` not yet read, into steps. False when the stream cannot be read.
template <class C>
bool read_blocks(Gen3TvRelay<C>& r, std::string& error) {
  rp::StreamReader reader;
  if (!r.have_header) {
    if (!rp::is_stream(r.stream) || !rp::read_stream_header(r.stream, reader, error))
      return r.stream.size() < 65536;  // not all of the header yet, or not a stream at all
    r.have_header = true;
    r.header = reader.header;
    r.at = reader.at;
  }
  reader.bytes = r.stream;
  reader.header = r.header;
  for (;;) {
    rp::BlockPeek peek;
    const int whole = rp::peek_block(r.stream, r.at, peek, error);
    if (whole <= 0) {
      if (r.file.empty()) {  // a live source's read bytes are let go
        r.stream.erase(r.stream.begin(), r.stream.begin() + std::ptrdiff_t(r.at));
        r.at = 0;
      }
      return whole == 0 || error.empty();
    }
    reader.at = r.at;
    rp::Block block;
    if (!rp::next_block(reader, block, error)) return false;
    r.at = reader.at;
    // A block's keyframe is the match at its start: before its frames.
    for (const bool keyframe : {true, false})
      for (rp::Chunk& c : block.chunks)
        if (c.track ==
            (keyframe ? ge::server::kRecordKeyframeTrack : ge::server::kRecordFramesTrack))
          r.steps.push_back({c.time_ms, keyframe, std::move(c.bytes)});
  }
}

// The steps whose time has come, read into the match; the face is shown it when one moved it.
template <class C>
void play(Gen3TvRelay<C>& r, int64_t now_us) {
  const int64_t now_ms = now_us / 1000;
  const int64_t delay_ms = us_of(r.config.delay_s) / 1000;
  bool moved = false;
  std::vector<g3::TvLine> lines;
  while (!r.steps.empty()) {
    typename Gen3TvRelay<C>::Step& step = r.steps.front();
    if (!r.anchored) {
      r.anchored = true;
      r.anchor_stream_ms = step.time_ms;
      r.anchor_clock_ms = now_ms;
    }
    if (now_ms < r.anchor_clock_ms + (step.time_ms - r.anchor_stream_ms) + delay_ms) break;
    // A keyframe is where a viewer of the stream starts; one already watching has the match.
    if (!step.keyframe || !r.started) {
      const int32_t before = r.state.server_time;
      // Our windows' broadcast keyed now and then, the match before this frame whole.
      if (r.config.wire && !step.keyframe && r.started && g3::tv_wire_due(r.wire, now_ms))
        key_wire<C>(r.wire, r.state, now_ms);
      std::string error;
      if (!g3::tv_read(r.state, step.bytes, error)) {
        r.error = "the source is not a " + std::string(C::kTitle) +
                  " match of one of our servers (" + error + ")";
        r.log.push_back(r.error);
        r.steps.clear();
        return;
      }
      if (r.config.wire && step.keyframe)  // the source began, or began again: keyed there
        key_wire<C>(r.wire, r.state, now_ms);
      else if (r.config.wire && r.started)
        g3::tv_wire_frame(r.wire, step.bytes, now_ms);
      if (step.keyframe || r.state.server_time != before || !r.state.lines.empty()) moved = true;
      for (g3::TvLine& line : r.state.lines) lines.push_back(std::move(line));
      r.started = r.started || step.keyframe;
      r.steps_shown++;
    }
    r.steps.pop_front();
  }
  if (r.config.wire) g3::tv_wire_tick(r.wire, now_ms);
  if (!moved || !r.started) return;
  r.state.lines = std::move(lines);
  g3::tv_face_show(r.face, r.state);
  r.state.lines.clear();
  r.shows++;
}

// Whoever waits for the match, on a page or in a window of ours, told why there is none yet.
template <class C>
void tell(Gen3TvRelay<C>& r, const std::string& text) {
  if (r.pages != nullptr) tv_notice_say(r.pages->notice, text);
  tv_notice_say(r.wire_notice, text);
}

template <class C>
void from_server(Gen3TvRelay<C>& r, int64_t now_us) {
  if (r.retry_at_us >= 0) {
    if (now_us >= r.retry_at_us) dial(r, now_us);
    return;
  }
  ge::tv::TvClient& up = *r.up;
  ge::tv::tv_client_update(up, now_us);
  for (const std::vector<uint8_t>& bytes : up.fresh) {
    r.stream.insert(r.stream.end(), bytes.begin(), bytes.end());
    r.last_bytes_us = now_us;
  }
  std::string lost;
  std::string told = kTvNoAnswer;
  if (!up.watch.refused.empty())
    lost = "the server's TV turned the relay away: " + up.watch.refused,
    told = tv_turned_away(up.watch.refused);
  else if (!up.watch.error.empty())
    lost = up.watch.error;
  else if (up.watch.ended && r.steps.empty())
    lost = "the broadcast ended";
  else if ((r.anchored || !r.steps.empty()) && now_us - r.last_bytes_us > us_of(r.config.quiet_s))
    lost = "the server's TV went quiet";
  else if (std::string why; !read_blocks(r, why))
    lost = "the server's stream could not be read (" + why + ")";
  if (lost.empty() && up.watch.have_header) tell(r, "Waiting for the match");
  if (lost.empty()) return;
  tell(r, told);
  r.log.push_back(lost + "; dialling again in " + std::to_string(int(r.config.retry_s)) + " s");
  r.retry_at_us = now_us + us_of(r.config.retry_s);
}

// The relay's seat on a server of the game: a spectator, named as the face is.
template <class C>
void seat(Gen3TvRelay<C>& r, int64_t now_us) {
  forget(r);
  r.eye_keyed = false;
  r.eye_lines.clear();
  std::string name;
  for (const char c : r.config.face.name)
    if (c != '\\' && c != '"' && c != ';') name += c;
  g3::ClientConfig cc;
  cc.info = C::seat_info(name, r.config.server_password);
  cc.packs_for = r.config.packs_for;
  r.watch = std::make_unique<Gen3Join<typename C::End>>();
  gen3_join_start(*r.watch, *r.up_port, cc, r.server, false, r.config.seed + uint64_t(r.dials),
                  now_us);
  r.dials++;
  r.retry_at_us = -1;
  r.last_bytes_us = now_us;
  r.follow_asked_us = r.moved_us = now_us;
}

// A pass of the seat: each snapshot sent to it becomes a step at the time it came.
template <class C>
void from_game(Gen3TvRelay<C>& r, int64_t now_us) {
  if (r.retry_at_us >= 0) {
    if (now_us >= r.retry_at_us) seat(r, now_us);
    return;
  }
  Gen3Join<typename C::End>& j = *r.watch;
  g3::ClientEnd<typename C::End>& end = j.end;
  const int32_t now_ms = int32_t(now_us / 1000);
  gen3_join_frame(j, now_us);
  std::string lost, told = kTvNoAnswer;
  for (g3::ClientEvent& e : end.events) {
    if (e.kind == g3::ClientEvent::Kind::dropped) {
      lost = "the server dropped the relay: " + e.text;
      told = tv_turned_away(e.text);
    } else if (e.kind == g3::ClientEvent::Kind::refused) {
      lost = "the server turned the relay away: " + e.text;
      told = tv_turned_away(e.text);
    } else if (e.kind == g3::ClientEvent::Kind::game_state) {
      r.eye_lines.clear();
    } else if (e.kind == g3::ClientEvent::Kind::command) {
      if (!e.text.starts_with("cs ")) r.eye_lines.push_back({-1, std::move(e.text)});
    } else if (e.kind == g3::ClientEvent::Kind::snapshot && end.stream.newest.valid) {
      const auto& snap = end.stream.newest;
      r.last_bytes_us = now_us;
      // Until the seat is in the game the server sends it empty snapshots: no match is in them, so
      // a viewer shown one would see an empty level first.
      if (snap.flags & g3::kSnapNotActive) continue;
      const int player = std::clamp(C::rider(snap.player), 0, int(r.eye_now.players.size()) - 1);
      C::eye(end.stream, snap, player, r.eye_now);
      std::vector<uint8_t> bytes;
      if (!r.eye_keyed) {
        r.eye_last = r.eye_now;
        g3::tv_write_keyframe(r.eye_last, bytes);
        r.steps.push_back({now_ms, true, std::move(bytes)});
        bytes.clear();
        r.eye_keyed = true;
      }
      r.eye_now.lines = std::move(r.eye_lines);
      r.eye_lines.clear();
      g3::tv_write_frame(r.eye_last, r.eye_now, bytes);
      r.steps.push_back({now_ms, false, std::move(bytes)});
      r.eye_now.lines.clear();
      r.eye_last = r.eye_now;
      r.eye_snapshots++;
      // Riding with nobody: ask for the next player, now and then.
      if (!C::riding(snap.player) && now_us - r.follow_asked_us >= 2'000'000) {
        g3::client_command(end, C::kFollowNext);
        r.follow_asked_us = now_us;
        r.follow_asks++;
      }
    }
  }
  end.events.clear();
  // A viewer who asked the face for the next player asks for the node's own ride to change: it
  // is the one eye there is. Once a second at most, whatever the viewers press.
  if (r.face.switches != r.switches_seen && now_us - r.follow_asked_us >= 1'000'000 &&
      end.stage >= g3::ClientStage::primed) {
    r.switches_seen = r.face.switches;
    g3::client_command(end, C::kFollowNext);
    r.follow_asked_us = now_us;
    r.follow_asks++;
  }
  // A seat that sends no moves is taken for a lost one: an idle move twenty times a second.
  if (end.stage >= g3::ClientStage::primed && now_us - r.moved_us >= 50'000) {
    typename C::End::Command move = {};
    move.server_time = end.stream.newest.valid ? end.stream.newest.server_time : now_ms;
    g3::client_move(end, move, now_ms);
    r.moved_us = now_us;
  }
  gen3_join_flush(j, now_us);
  if (lost.empty() && j.failed) lost = "the server could not be reached";
  if (lost.empty() && now_us - r.last_bytes_us > us_of(r.config.quiet_s))
    lost = "the server went quiet";
  if (lost.empty()) return;
  tell(r, told);
  r.log.push_back(lost + "; joining again in " + std::to_string(int(r.config.retry_s)) + " s");
  r.retry_at_us = now_us + us_of(r.config.retry_s);
}

// The recording from its start again, as a new level to the viewers.
template <class C>
void rewind(Gen3TvRelay<C>& r) {
  forget(r);
  r.stream = r.file;
  r.face.have = false;
  r.rounds++;
  std::string error;
  read_blocks(r, error);
}

// A heartbeat to each master when one is due: the face is a server of the game to them.
template <class C>
void beat(Gen3TvRelay<C>& relay, int64_t now_us, bool force) {
  if (relay.config.masters.empty() || relay.face_port == nullptr) return;
  relay.beats.masters = relay.config.masters;
  const std::vector<uint8_t> packet = g3::oob_text(g3::heartbeat_text(C::kHeartbeatWord));
  for (const gn::Address& to :
       g3::beats_due(relay.beats, now_us / 1000, g3::tv_face_viewers(relay.face),
                     relay.config.face.max_viewers, force))
    gn::transport_send(*relay.face_port, to, packet.data(), packet.size(), now_us);
}

}  // namespace gen3_tv_detail

template <class C>
void gen3_tv_relay_open(Gen3TvRelay<C>& relay, ge::net::Transport& up_port,
                        ge::net::Transport& face_port, const ge::net::Address& server,
                        const Gen3TvRelayConfig& config, int64_t now_us) {
  relay.config = config;
  relay.up_port = &up_port;
  relay.face_port = &face_port;
  relay.server = server;
  relay.now_us = now_us;
  relay.file.clear();
  gen3_tv_detail::start_face(relay);
  gen3_tv_detail::dial(relay, now_us);
}

template <class C>
void gen3_tv_relay_watch(Gen3TvRelay<C>& relay, ge::net::Transport& up_port,
                         ge::net::Transport& face_port, const ge::net::Address& server,
                         const Gen3TvRelayConfig& config, int64_t now_us) {
  relay.config = config;
  relay.up_port = &up_port;
  relay.face_port = &face_port;
  relay.server = server;
  relay.now_us = now_us;
  relay.file.clear();
  gen3_tv_detail::start_face(relay);
  gen3_tv_detail::seat(relay, now_us);
}

template <class C>
bool gen3_tv_relay_play(Gen3TvRelay<C>& relay, ge::net::Transport& face_port,
                        std::span<const uint8_t> recording, const Gen3TvRelayConfig& config,
                        std::string& error) {
  relay.config = config;
  relay.config.delay_s = 0;  // nothing to hold a finished match back from
  relay.face_port = &face_port;
  // One player's own recording is played as a match of that one player: the same file a server
  // would have kept had it shown nobody else.
  std::string why;
  if (ge::replay::is_stream(recording) || !C::from_demo(recording, relay.file, why))
    relay.file.assign(recording.begin(), recording.end());
  gen3_tv_detail::forget(relay);
  relay.stream = relay.file;
  // The first keyframe read once here, so a file of another game is refused before anyone joins.
  ge::gen3::TvState<typename C::Tv> probe;
  if (!ge::replay::is_stream(relay.stream) || !gen3_tv_detail::read_blocks(relay, error) ||
      relay.steps.empty() || !relay.steps.front().keyframe ||
      !ge::gen3::tv_read(probe, relay.steps.front().bytes, error)) {
    error = "it is not a recording of a " + std::string(C::kTitle) +
            " match, a server's or a player's own" +
            (error.empty() ? std::string() : " (" + error + ")");
    return false;
  }
  gen3_tv_detail::start_face(relay);
  return true;
}

template <class C>
void gen3_tv_relay_serve_wire(Gen3TvRelay<C>& relay, ge::net::Transport& port, int max_viewers) {
  relay.config.wire = true;
  relay.wire_host = std::make_unique<ge::tv::TvHost>();
  ge::tv::Config tc;
  tc.name = relay.config.face.name;
  tc.max_viewers = max_viewers;
  ge::tv::tv_host_init(*relay.wire_host, tc, port, std::min(max_viewers, 32),
                       relay.config.seed + 101);
}

template <class C>
void gen3_tv_relay_update(Gen3TvRelay<C>& relay, int64_t now_us) {
  relay.now_us = now_us;
  const int32_t now_ms = int32_t(now_us / 1000);
  if (relay.watch != nullptr) {
    if (relay.dials == 1 && relay.retry_at_us < 0) gen3_tv_detail::tell(relay, kTvJoining);
    gen3_tv_detail::from_game(relay, now_us);
  } else if (relay.file.empty()) {
    gen3_tv_detail::from_server(relay, now_us);
  } else if (relay.steps.empty() && relay.error.empty()) {
    gen3_tv_detail::rewind(relay);
  }
  gen3_tv_detail::play(relay, now_us);
  if (relay.config.wire) {  // our own windows and pages: the match as the face was shown it
    // A server not in yet: the header goes ahead, so whoever waits can be told why.
    if (relay.file.empty())
      ge::gen3::tv_wire_header(relay.wire, gen3_tv_detail::recorded_game<C>(), "");
    const std::vector<uint8_t> fresh = ge::gen3::tv_wire_fresh(relay.wire);
    const auto feed = [&](ge::tv::Node& node, std::string_view to) {
      if (fresh.empty() || ge::tv::tv_feed(node, fresh, now_us / 1000) ||
          node.error == relay.wire_error)
        return;
      relay.wire_error = node.error;
      relay.log.push_back("the broadcast to " + std::string(to) + " stopped: " + relay.wire_error);
    };
    const auto map = [&](ge::tv::Node& node) {
      if (relay.started)
        tv_node_map(node, ge::gen3::packet_info_value(relay.state.strings[ge::gen3::kCsServerInfo],
                                                      "mapname"));
    };
    if (relay.wire_host != nullptr) {
      feed(relay.wire_host->tv, "our own windows");
      map(relay.wire_host->tv);
      tv_notice_send(relay.wire_notice, relay.wire_host->tv);
      ge::tv::tv_host_update(*relay.wire_host, now_us);
    }
    if (relay.pages != nullptr) {
      feed(relay.pages->host.tv, "the pages");
      map(relay.pages->host.tv);
      tv_pages_update(*relay.pages, now_us);
    }
  }
  uint8_t bytes[gen3_tv_detail::kLargestDatagram];
  ge::net::Address from;
  for (int n;
       (n = ge::net::transport_receive(*relay.face_port, bytes, sizeof bytes, from, now_us)) > 0;)
    ge::gen3::tv_face_receive(relay.face, from, {bytes, size_t(n)}, now_ms);
  ge::gen3::tv_face_frame(relay.face, now_ms);
  gen3_tv_detail::beat(relay, now_us, false);
}

template <class C>
void gen3_tv_relay_close(Gen3TvRelay<C>& relay, int64_t now_us) {
  gen3_tv_detail::beat(relay, now_us, true);
  if (relay.watch == nullptr || relay.retry_at_us >= 0) return;
  ge::gen3::client_disconnect(relay.watch->end, int32_t(now_us / 1000));  // the seat given back
  gen3_join_flush(*relay.watch, now_us);
}

template <class C>
std::string gen3_tv_relay_status(const Gen3TvRelay<C>& relay) {
  const std::string map =
      ge::gen3::packet_info_value(relay.state.strings[ge::gen3::kCsServerInfo], "mapname");
  std::string out = relay.file.empty()
                        ? (relay.watch != nullptr ? "a spectator on " : "watching ") +
                              ge::net::to_string(relay.server)
                        : "playing a recording, round " + std::to_string(relay.rounds + 1);
  if (!relay.error.empty()) return out + ": " + relay.error;
  out += relay.started ? ", " + map + " at " + std::to_string(relay.state.server_time / 1000) + " s"
                       : ", waiting for the match";
  out += ", " + std::to_string(ge::gen3::tv_face_viewers(relay.face)) + " viewers";
  if (relay.wire_host != nullptr)
    out += ", " + std::to_string(ge::tv::tv_viewer_count(relay.wire_host->tv)) + " windows";
  if (relay.pages != nullptr) out += ", " + tv_pages_status(*relay.pages);
  return out;
}

}  // namespace shooters_edge::net
