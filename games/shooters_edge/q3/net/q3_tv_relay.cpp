// Our TV for Quake III Arena (q3_tv_relay.hpp).
//
// ge:summary Our TV for Quake III Arena: the source's blocks into timed steps, shown to the face
// ge:keywords q3 tv relay blocks steps delay redial round-and-round
// ge:skill net replay
#include "shooters_edge/q3/net/q3_tv_relay.hpp"

#include <algorithm>
#include <utility>

#include "replay/stream.hpp"
#include "server/record.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"

namespace shooters_edge::net {

namespace {

namespace gn = ge::net;
namespace rp = ge::replay;
constexpr size_t kLargestDatagram = 2048;

int64_t us_of(double seconds) { return int64_t(seconds * 1e6); }

void start_face(Q3TvRelay& r) {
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
      std::string error;
      if (!q3_tv_read(r.state, step.bytes, error)) {
        r.error = "the source is not a Quake III Arena match of one of our servers (" + error + ")";
        r.log.push_back(r.error);
        r.steps.clear();
        return;
      }
      if (step.keyframe || r.state.server_time != before || !r.state.lines.empty()) moved = true;
      for (Q3TvLine& line : r.state.lines) lines.push_back(std::move(line));
      r.started = r.started || step.keyframe;
      r.steps_shown++;
    }
    r.steps.pop_front();
  }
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

bool q3_tv_relay_play(Q3TvRelay& relay, gn::Transport& face_port,
                      std::span<const uint8_t> recording, const Q3TvRelayConfig& config,
                      std::string& error) {
  relay.config = config;
  relay.config.delay_s = 0;  // nothing to hold a finished match back from
  relay.face_port = &face_port;
  relay.file.assign(recording.begin(), recording.end());
  forget(relay);
  relay.stream = relay.file;
  // The first keyframe read once here, so a file of another game is refused before anyone joins.
  Q3TvState probe;
  if (!rp::is_stream(relay.stream) || !read_blocks(relay, error) || relay.steps.empty() ||
      !relay.steps.front().keyframe || !q3_tv_read(probe, relay.steps.front().bytes, error)) {
    error = "it is not a recording of a Quake III Arena match made by one of our servers" +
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
  const std::vector<uint8_t> packet = q3_oob_text(q3_heartbeat_text());
  for (const gn::Address& to :
       q3_beats_due(relay.beats, now_us / 1000, q3_tv_face_viewers(relay.face),
                    relay.config.face.max_viewers, force))
    gn::transport_send(*relay.face_port, to, packet.data(), packet.size(), now_us);
}

}  // namespace

void q3_tv_relay_update(Q3TvRelay& relay, int64_t now_us) {
  relay.now_us = now_us;
  const int32_t now_ms = int32_t(now_us / 1000);
  if (relay.file.empty()) {
    from_server(relay, now_us);
  } else if (relay.steps.empty() && relay.error.empty()) {
    rewind(relay);
  }
  play(relay, now_us);
  uint8_t bytes[kLargestDatagram];
  gn::Address from;
  for (int n; (n = gn::transport_receive(*relay.face_port, bytes, sizeof bytes, from, now_us)) > 0;)
    q3_tv_face_receive(relay.face, from, {bytes, size_t(n)}, now_ms);
  q3_tv_face_frame(relay.face, now_ms);
  beat(relay, now_us, false);
}

void q3_tv_relay_close(Q3TvRelay& relay, int64_t now_us) { beat(relay, now_us, true); }

std::string q3_tv_relay_status(const Q3TvRelay& relay) {
  const std::string map = q3_info_value(relay.state.strings[kQ3CsServerInfo], "mapname");
  std::string out = relay.file.empty()
                        ? "watching " + gn::to_string(relay.server)
                        : "playing a recording, round " + std::to_string(relay.rounds + 1);
  if (!relay.error.empty()) return out + ": " + relay.error;
  out += relay.started ? ", " + map + " at " + std::to_string(relay.state.server_time / 1000) + " s"
                       : ", waiting for the match";
  return out + ", " + std::to_string(q3_tv_face_viewers(relay.face)) + " viewers";
}

}  // namespace shooters_edge::net
