// Our TV for Quake III Arena (q3_tv_relay.hpp).
//
// ge:summary Our TV for Quake III Arena: the source's blocks into timed steps, shown to the face
// ge:keywords q3 tv relay blocks steps delay redial round-and-round
// ge:skill net replay
#include "shooters_edge/q3/net/q3_tv_relay.hpp"

#include <algorithm>
#include <utility>

#include "gen3/oob.hpp"
#include "replay/stream.hpp"
#include "server/record.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/net/q3_demo_convert.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;
namespace gn = ge::net;
namespace rp = ge::replay;
constexpr size_t kLargestDatagram = 2048;

int64_t us_of(double seconds) { return int64_t(seconds * 1e6); }

void start_face(Q3TvRelay& r) {
  r.wire.server = r.config.face.name;
  Q3TvRelay* self = &r;
  q3_tv_face_start(
      r.face, r.config.face, [self](const gn::Address& to, std::span<const uint8_t> datagram) {
        gn::transport_send(*self->face_port, to, datagram.data(), datagram.size(), self->now_us);
      });
}

// The source's stream forgotten: the next bytes are a stream's first.
void forget(Q3TvRelay& r) {
  r.stream.clear();
  r.have_header = false;
  r.at = 0;
  r.steps.clear();
  r.anchored = false;
  r.started = false;
}

void dial(Q3TvRelay& r, int64_t now_us) {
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
bool read_blocks(Q3TvRelay& r, std::string& error) {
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
void play(Q3TvRelay& r, int64_t now_us) {
  const int64_t now_ms = now_us / 1000;
  const int64_t delay_ms = us_of(r.config.delay_s) / 1000;
  bool moved = false;
  std::vector<Q3TvLine> lines;
  while (!r.steps.empty()) {
    Q3TvRelay::Step& step = r.steps.front();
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
      if (r.config.wire && !step.keyframe && r.started && q3_tv_wire_due(r.wire, now_ms))
        q3_tv_wire_keyframe(r.wire, r.state, now_ms);
      std::string error;
      if (!q3_tv_read(r.state, step.bytes, error)) {
        r.error = "the source is not a Quake III Arena match of one of our servers (" + error + ")";
        r.log.push_back(r.error);
        r.steps.clear();
        return;
      }
      if (r.config.wire && step.keyframe)  // the source began, or began again: keyed there
        q3_tv_wire_keyframe(r.wire, r.state, now_ms);
      else if (r.config.wire && r.started)
        q3_tv_wire_frame(r.wire, step.bytes, now_ms);
      if (step.keyframe || r.state.server_time != before || !r.state.lines.empty()) moved = true;
      for (Q3TvLine& line : r.state.lines) lines.push_back(std::move(line));
      r.started = r.started || step.keyframe;
      r.steps_shown++;
    }
    r.steps.pop_front();
  }
  if (r.config.wire) q3_tv_wire_tick(r.wire, now_ms);
  if (!moved || !r.started) return;
  r.state.lines = std::move(lines);
  q3_tv_face_show(r.face, r.state);
  r.state.lines.clear();
  r.shows++;
}

void from_server(Q3TvRelay& r, int64_t now_us) {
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
  if (!up.watch.refused.empty())
    lost = "the server's TV turned the relay away: " + up.watch.refused;
  else if (!up.watch.error.empty())
    lost = up.watch.error;
  else if (up.watch.ended && r.steps.empty())
    lost = "the broadcast ended";
  else if (now_us - r.last_bytes_us > us_of(r.config.quiet_s))
    lost = "the server's TV went quiet";
  else if (std::string why; !read_blocks(r, why))
    lost = "the server's stream could not be read (" + why + ")";
  if (lost.empty()) return;
  r.log.push_back(lost + "; dialling again in " + std::to_string(int(r.config.retry_s)) + " s");
  r.retry_at_us = now_us + us_of(r.config.retry_s);
}

// The relay's seat on a server of the game: a spectator, named as the face is.
void seat(Q3TvRelay& r, int64_t now_us) {
  forget(r);
  r.eye_keyed = false;
  r.eye_lines.clear();
  std::string name;
  for (const char c : r.config.face.name)
    if (c != '\\' && c != '"' && c != ';') name += c;
  Q3ClientConfig cc;
  cc.info = "\\name\\" + name + "\\rate\\25000\\snaps\\40\\team\\s";
  if (!r.config.server_password.empty()) cc.info += "\\password\\" + r.config.server_password;
  r.watch = std::make_unique<Q3Join>();
  q3_join_start(*r.watch, *r.up_port, cc, r.server, false, r.config.seed + uint64_t(r.dials),
                now_us);
  r.dials++;
  r.retry_at_us = -1;
  r.last_bytes_us = now_us;
  r.follow_asked_us = r.moved_us = now_us;
}

// A pass of the seat: each snapshot sent to it becomes a step at the time it came.
void from_game(Q3TvRelay& r, int64_t now_us) {
  if (r.retry_at_us >= 0) {
    if (now_us >= r.retry_at_us) seat(r, now_us);
    return;
  }
  Q3Join& j = *r.watch;
  Q3ClientEnd& end = j.end;
  const int32_t now_ms = int32_t(now_us / 1000);
  q3_join_frame(j, now_us);
  std::string lost;
  for (Q3ClientEvent& e : end.events) {
    if (e.kind == Q3ClientEvent::Kind::dropped) {
      lost = "the server dropped the relay: " + e.text;
    } else if (e.kind == Q3ClientEvent::Kind::refused) {
      lost = "the server turned the relay away: " + e.text;
    } else if (e.kind == Q3ClientEvent::Kind::game_state) {
      r.eye_lines.clear();
    } else if (e.kind == Q3ClientEvent::Kind::command) {
      if (!e.text.starts_with("cs ")) r.eye_lines.push_back({-1, std::move(e.text)});
    } else if (e.kind == Q3ClientEvent::Kind::snapshot && end.stream.newest.valid) {
      const Q3Snapshot& snap = end.stream.newest;
      const int player = std::clamp(snap.player.client, 0, int(r.eye_now.players.size()) - 1);
      q3_tv_from_eye(end.stream, snap, player, r.eye_now);
      std::vector<uint8_t> bytes;
      if (!r.eye_keyed) {
        r.eye_last = r.eye_now;
        q3_tv_write_keyframe(r.eye_last, bytes);
        r.steps.push_back({now_ms, true, std::move(bytes)});
        bytes.clear();
        r.eye_keyed = true;
      }
      r.eye_now.lines = std::move(r.eye_lines);
      r.eye_lines.clear();
      q3_tv_write_frame(r.eye_last, r.eye_now, bytes);
      r.steps.push_back({now_ms, false, std::move(bytes)});
      r.eye_now.lines.clear();
      r.eye_last = r.eye_now;
      r.last_bytes_us = now_us;
      r.eye_snapshots++;
      // Riding with nobody: ask for the next player, now and then.
      if ((snap.player.move_flags & gc::kQ3MfFollow) == 0 &&
          now_us - r.follow_asked_us >= 2'000'000) {
        q3_client_command(end, "follownext");
        r.follow_asked_us = now_us;
        r.follow_asks++;
      }
    }
  }
  end.events.clear();
  // A viewer who asked the face for the next player asks for the node's own ride to change: it
  // is the one eye there is. Once a second at most, whatever the viewers press.
  if (r.face.switches != r.switches_seen && now_us - r.follow_asked_us >= 1'000'000 &&
      end.stage >= Q3ClientStage::primed) {
    r.switches_seen = r.face.switches;
    q3_client_command(end, "follownext");
    r.follow_asked_us = now_us;
    r.follow_asks++;
  }
  // A seat that sends no moves is taken for a lost one: an idle move twenty times a second.
  if (end.stage >= Q3ClientStage::primed && now_us - r.moved_us >= 50'000) {
    Q3Command move = {};
    move.server_time = end.stream.newest.valid ? end.stream.newest.server_time : now_ms;
    q3_client_move(end, move, now_ms);
    r.moved_us = now_us;
  }
  q3_join_flush(j, now_us);
  if (lost.empty() && j.failed) lost = "the server could not be reached";
  if (lost.empty() && now_us - r.last_bytes_us > us_of(r.config.quiet_s))
    lost = "the server went quiet";
  if (lost.empty()) return;
  r.log.push_back(lost + "; joining again in " + std::to_string(int(r.config.retry_s)) + " s");
  r.retry_at_us = now_us + us_of(r.config.retry_s);
}

// The recording from its start again, as a new level to the viewers.
void rewind(Q3TvRelay& r) {
  forget(r);
  r.stream = r.file;
  r.face.have = false;
  r.rounds++;
  std::string error;
  read_blocks(r, error);
}

}  // namespace

void q3_tv_relay_open(Q3TvRelay& relay, gn::Transport& up_port, gn::Transport& face_port,
                      const gn::Address& server, const Q3TvRelayConfig& config, int64_t now_us) {
  relay.config = config;
  relay.up_port = &up_port;
  relay.face_port = &face_port;
  relay.server = server;
  relay.now_us = now_us;
  relay.file.clear();
  start_face(relay);
  dial(relay, now_us);
}

void q3_tv_relay_watch(Q3TvRelay& relay, gn::Transport& up_port, gn::Transport& face_port,
                       const gn::Address& server, const Q3TvRelayConfig& config, int64_t now_us) {
  relay.config = config;
  relay.up_port = &up_port;
  relay.face_port = &face_port;
  relay.server = server;
  relay.now_us = now_us;
  relay.file.clear();
  start_face(relay);
  seat(relay, now_us);
}

bool q3_tv_relay_play(Q3TvRelay& relay, gn::Transport& face_port,
                      std::span<const uint8_t> recording, const Q3TvRelayConfig& config,
                      std::string& error) {
  relay.config = config;
  relay.config.delay_s = 0;  // nothing to hold a finished match back from
  relay.face_port = &face_port;
  // One player's own recording is played as a match of that one player: the same file a server
  // would have kept had it shown nobody else.
  Q3ConvertNotes notes;
  std::string why;
  if (rp::is_stream(recording) || !q3_demo_to_replay(recording, relay.file, notes, why))
    relay.file.assign(recording.begin(), recording.end());
  forget(relay);
  relay.stream = relay.file;
  // The first keyframe read once here, so a file of another game is refused before anyone joins.
  Q3TvState probe;
  if (!rp::is_stream(relay.stream) || !read_blocks(relay, error) || relay.steps.empty() ||
      !relay.steps.front().keyframe || !q3_tv_read(probe, relay.steps.front().bytes, error)) {
    error = "it is not a recording of a Quake III Arena match, a server's or a player's own" +
            (error.empty() ? std::string() : " (" + error + ")");
    return false;
  }
  start_face(relay);
  return true;
}

namespace {

// A heartbeat to each master when one is due: the face is a server of the game to them.
void beat(Q3TvRelay& relay, int64_t now_us, bool force) {
  if (relay.config.masters.empty() || relay.face_port == nullptr) return;
  relay.beats.masters = relay.config.masters;
  const std::vector<uint8_t> packet =
      ge::gen3::oob_text(ge::gen3::heartbeat_text(kQ3HeartbeatWord));
  for (const gn::Address& to :
       ge::gen3::beats_due(relay.beats, now_us / 1000, q3_tv_face_viewers(relay.face),
                           relay.config.face.max_viewers, force))
    gn::transport_send(*relay.face_port, to, packet.data(), packet.size(), now_us);
}

}  // namespace

void q3_tv_relay_serve_wire(Q3TvRelay& relay, gn::Transport& port, int max_viewers) {
  relay.config.wire = true;
  relay.wire_host = std::make_unique<ge::tv::TvHost>();
  ge::tv::Config tc;
  tc.name = relay.config.face.name;
  tc.max_viewers = max_viewers;
  ge::tv::tv_host_init(*relay.wire_host, tc, port, std::min(max_viewers, 32),
                       relay.config.seed + 101);
}

void q3_tv_relay_update(Q3TvRelay& relay, int64_t now_us) {
  relay.now_us = now_us;
  const int32_t now_ms = int32_t(now_us / 1000);
  if (relay.watch != nullptr) {
    from_game(relay, now_us);
  } else if (relay.file.empty()) {
    from_server(relay, now_us);
  } else if (relay.steps.empty() && relay.error.empty()) {
    rewind(relay);
  }
  play(relay, now_us);
  if (relay.wire_host != nullptr) {  // our own windows: the match as the face was shown it
    const std::vector<uint8_t> fresh = q3_tv_wire_fresh(relay.wire);
    if (!fresh.empty() && !ge::tv::tv_feed(relay.wire_host->tv, fresh, now_us / 1000) &&
        relay.wire_host->tv.error != relay.wire_error) {
      relay.wire_error = relay.wire_host->tv.error;
      relay.log.push_back("the broadcast to our own windows stopped: " + relay.wire_error);
    }
    ge::tv::tv_host_update(*relay.wire_host, now_us);
  }
  uint8_t bytes[kLargestDatagram];
  gn::Address from;
  for (int n; (n = gn::transport_receive(*relay.face_port, bytes, sizeof bytes, from, now_us)) > 0;)
    q3_tv_face_receive(relay.face, from, {bytes, size_t(n)}, now_ms);
  q3_tv_face_frame(relay.face, now_ms);
  beat(relay, now_us, false);
}

void q3_tv_relay_close(Q3TvRelay& relay, int64_t now_us) {
  beat(relay, now_us, true);
  if (relay.watch == nullptr || relay.retry_at_us >= 0) return;
  q3_client_disconnect(relay.watch->end, int32_t(now_us / 1000));  // the seat given back
  q3_join_flush(*relay.watch, now_us);
}

std::string q3_tv_relay_status(const Q3TvRelay& relay) {
  const std::string map =
      ge::gen3::packet_info_value(relay.state.strings[kQ3CsServerInfo], "mapname");
  std::string out =
      relay.file.empty()
          ? (relay.watch != nullptr ? "a spectator on " : "watching ") + gn::to_string(relay.server)
          : "playing a recording, round " + std::to_string(relay.rounds + 1);
  if (!relay.error.empty()) return out + ": " + relay.error;
  out += relay.started ? ", " + map + " at " + std::to_string(relay.state.server_time / 1000) + " s"
                       : ", waiting for the match";
  out += ", " + std::to_string(q3_tv_face_viewers(relay.face)) + " viewers";
  if (relay.wire_host != nullptr)
    out += ", " + std::to_string(ge::tv::tv_viewer_count(relay.wire_host->tv)) + " windows";
  return out;
}

}  // namespace shooters_edge::net
