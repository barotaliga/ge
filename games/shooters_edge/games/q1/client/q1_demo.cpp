// Quake's recording formats begun and walked (q1_demo.hpp): the format told by its first bytes
// (a voice recording's header taken off), a single-player block, a client recording's records and
// a multiview frame read, the view's player found; and the conversions between the formats,
// chained where a pair goes through another.
//
// ge:summary Quake's recordings begun and walked frame by frame, and its conversion pairs
// ge:keywords q1_demo_begin q1_demo_next single-header client-record usercmd-size track ride
// ge:keywords q1_convert_stream client-to-single single-through-15
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/games/q1/client/q1_demo.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/games/q1/client/q1_items_back.hpp"
#include "shooters_edge/games/q1/net/qw_wide.hpp"

namespace shooters_edge::client {

namespace {

constexpr size_t kMostMessage = 1u << 20;  // a block or packet larger than this is damage, bytes

uint32_t u32_at(const std::vector<uint8_t>& b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

float f32_at(const std::vector<uint8_t>& b, size_t at) {
  const uint32_t u = u32_at(b, at);
  float f = 0;
  std::memcpy(&f, &u, sizeof f);
  return f;
}

// The single format's first line: the music track as an optional sign and digits, a newline; and
// the first block's length after it a block's (when its 4 bytes are there). A client recording
// whose first record's time reads as a digit and a newline (552.16 s: '4', '\n') is not one.
size_t single_header(const std::vector<uint8_t>& b) {
  size_t i = 0;
  while (i < b.size() && i < 16 && b[i] == ' ') i++;
  if (i < b.size() && b[i] == '-') i++;
  const size_t digits = i;
  while (i < b.size() && i < 16 && b[i] >= '0' && b[i] <= '9') i++;
  if (i == digits || i >= b.size() || b[i] != '\n') return 0;
  if (i + 5 <= b.size()) {
    const uint32_t len = u32_at(b, i + 1);
    if (len == 0 || len > kMostMessage) return 0;
  }
  return i + 1;
}

// A plausible client record at `at`: a finite time and a type the format has.
bool record_at(const std::vector<uint8_t>& b, size_t at) {
  if (at + 5 > b.size()) return at == b.size();  // the file's end is a record boundary too
  const float t = f32_at(b, at);
  return std::isfinite(t) && std::fabs(t) < 1e7f && b[at + 4] <= 2;
}

// The client records from `at` read with commands of `cmd_size` bytes: true when the next
// `count` records (or all up to the file's end) have plausible times, types and lengths.
bool chain_ok(const std::vector<uint8_t>& b, size_t at, int cmd_size, int count) {
  for (int i = 0; i < count && at < b.size(); i++) {
    if (!record_at(b, at) || at + 5 > b.size()) return at == b.size();
    const uint8_t type = b[at + 4];
    at += 5;
    if (type == 0) {
      at += static_cast<size_t>(cmd_size) + 12;
    } else if (type == 2) {
      at += 8;
    } else {
      if (at + 4 > b.size()) return true;  // cut short: the last record
      const uint32_t len = u32_at(b, at);
      if (!client_packet_ok(b, at + 4, len, static_cast<uint32_t>(kMostMessage))) return false;
      at += 4 + len;
    }
  }
  return true;
}

std::string at_offset(size_t pos) { return " at byte " + std::to_string(pos); }

// The multiview format's tracked player: the one asked for, else the one already tracked while he
// plays, else the lowest slot playing; his stats become the view's.
void track_player(Demo& d) {
  DemoState& s = d.state;
  const auto playing = [&](int k) {
    return k >= 0 && static_cast<size_t>(k) < s.players.size() &&
           s.players[static_cast<size_t>(k)].present;
  };
  if (d.track >= 0) {
    s.player = d.track;
  } else if (!playing(s.player)) {
    for (int k = 0; k < static_cast<int>(s.players.size()); k++) {
      if (playing(k)) {
        s.player = k;
        break;
      }
    }
  }
  if (static_cast<size_t>(s.player) < d.player_stats.size()) {
    const auto& st = d.player_stats[static_cast<size_t>(s.player)];
    std::copy(st.begin(), st.end(), s.stats);
  }
  // In the intermission the view looks the way its message says, not the way the player does.
  if (playing(s.player) && !s.intermission)
    s.angles = s.players[static_cast<size_t>(s.player)].angles;
}

// A spectator's client recording that tracked a player rides him (demo.hpp § Client): the player
// whose command's view matches the recorded view and who stands near the recorder.
void ride_tracked(Demo& d) {
  DemoState& s = d.state;
  if (!d.recorder_watches || d.recorder < 0 || d.recorder >= 32) return;
  const auto near = [](float a, float b) {
    float diff = a - b;
    while (diff > 180) diff -= 360;
    while (diff < -180) diff += 360;
    return diff <= 2 && diff >= -2;
  };
  const DemoEntity& me = s.players[static_cast<size_t>(d.recorder)];
  const auto matches = [&](int k) {
    if (k < 0 || k >= 32 || k == d.recorder) return false;
    const DemoEntity& p = s.players[static_cast<size_t>(k)];
    if (!p.present || s.spectator[static_cast<size_t>(k)] ||
        s.names[static_cast<size_t>(k)].empty())
      return false;
    if (!near(p.angles.x, s.angles.x) || !near(p.angles.y, s.angles.y)) return false;
    if (!me.present) return true;
    return std::fabs(p.origin.x - me.origin.x) <= 200 &&
           std::fabs(p.origin.y - me.origin.y) <= 200 && std::fabs(p.origin.z - me.origin.z) <= 200;
  };
  int found = matches(s.player) ? s.player : -1;
  for (int k = 0; k < 32 && found < 0; k++)
    if (matches(k)) found = k;
  if (found >= 0) {
    s.player = found;
    d.unmatched_since = -1;
    return;
  }
  if (d.unmatched_since < 0) d.unmatched_since = s.time;
  if (s.time - d.unmatched_since >= 0.3) s.player = d.recorder;
}

// The server sends everyone's command but the recorder's own, so his figure would face one fixed
// way: it takes his recorded view, and fallen keeps the way it fell, as the server turns the rest.
void face_recorder(Demo& d) {
  DemoState& s = d.state;
  if (d.recorder < 0 || static_cast<size_t>(d.recorder) >= s.players.size() || s.intermission)
    return;
  DemoEntity& me = s.players[static_cast<size_t>(d.recorder)];
  if (!me.present || s.spectator[static_cast<size_t>(d.recorder)]) return;
  const bool alive = !me.dead && !me.gib && s.stats[kStatHealth] > 0;
  if (alive) d.recorder_yaw = s.angles.y;
  me.angles = alive ? s.angles : sh::Vec3f{0, d.recorder_yaw, 0};
}

void finish_frame(Demo& d) {
  DemoState& s = d.state;
  s.frames++;
  if (s.format == DemoFormat::multiview) track_player(d);
  if (s.format == DemoFormat::client) ride_tracked(d), face_recorder(d);
  // A single-player demo's intermission views from the view entity's own origin and angles,
  // wherever the server puts it; the multiplayer formats' intermission message sets the eye.
  if (s.intermission && s.format == DemoFormat::single) {
    if (s.view_entity >= 0 && static_cast<size_t>(s.view_entity) < s.entities.size()) {
      s.eye = s.entities[static_cast<size_t>(s.view_entity)].origin;
      s.angles = s.entities[static_cast<size_t>(s.view_entity)].angles;
      s.eye_unset = false;
    }
    return;
  }
  if (s.intermission) return;
  if (s.format == DemoFormat::single) {
    if (s.view_entity >= 0 && static_cast<size_t>(s.view_entity) < s.entities.size()) {
      s.eye = s.entities[static_cast<size_t>(s.view_entity)].origin;
      s.eye.z += s.view_height;
      // Placed once the view entity came in a frame (before that it is the cleared entity at the
      // map's origin).
      if (s.entities[static_cast<size_t>(s.view_entity)].present) s.eye_unset = false;
    }
  } else if (s.player >= 0 && static_cast<size_t>(s.player) < s.players.size() &&
             s.players[static_cast<size_t>(s.player)].present) {
    s.eye = s.players[static_cast<size_t>(s.player)].origin;
    s.eye.z += s.view_height;
    s.eye_unset = false;
  }
}

DemoRead next_single(Demo& d, std::string& error) {
  const std::vector<uint8_t>& b = d.bytes;
  if (d.pos + 16 > b.size()) return DemoRead::end;
  const int32_t len = static_cast<int32_t>(u32_at(b, d.pos));
  if (len < 0 || static_cast<size_t>(len) > kMostMessage) {
    error = "the block length " + std::to_string(len) + at_offset(d.pos) +
            " is not a block's: the file is damaged, or not a demo";
    return DemoRead::error;
  }
  if (d.pos + 16 + static_cast<size_t>(len) > b.size()) return DemoRead::end;  // cut short
  d.state.angles = {f32_at(b, d.pos + 4), f32_at(b, d.pos + 8), f32_at(b, d.pos + 12)};
  DemoMsg m{std::span<const uint8_t>(b).subspan(d.pos + 16, static_cast<size_t>(len))};
  const size_t block = d.pos;
  d.pos += 16 + static_cast<size_t>(len);
  if (!read_single_messages(d, m, error)) {
    error += " (in the block" + at_offset(block) + ")";
    return DemoRead::error;
  }
  finish_frame(d);
  return d.ended ? DemoRead::end : DemoRead::frame;
}

// A packet states every player its recorder may see. Whoever it leaves out went out of his sight,
// and stands nowhere until he is stated again; one with no player in it says nothing of them.
void players_unsent(DemoState& s) {
  if (s.player_velocity_read == 0) return;
  for (size_t k = 0; k < s.players.size() && k < 32; k++)
    if ((s.player_velocity_read & (1u << k)) == 0 && s.players[k].present) s.players[k] = {};
}

DemoRead next_client(Demo& d, std::string& error) {
  const std::vector<uint8_t>& b = d.bytes;
  for (;;) {
    if (d.pos + 5 > b.size()) return DemoRead::end;
    const size_t rec = d.pos;
    const float t = f32_at(b, rec);
    const uint8_t type = b[rec + 4];
    size_t at = rec + 5;
    if (type == 0) {
      if (d.cmd_size == 0) d.cmd_size = chain_ok(b, rec, 24, 16) ? 24 : 28;
      const size_t n = static_cast<size_t>(d.cmd_size) + 12;
      if (at + n > b.size()) return DemoRead::end;
      {
        // The command struct: the msec byte, three bytes of padding, the angles as three f32, the
        // three axes as i16, the buttons and the impulse; a padded one ends in four bytes more.
        DemoCmd c;
        c.time = t;
        c.msec = b[at];
        c.angles = {f32_at(b, at + 4), f32_at(b, at + 8), f32_at(b, at + 12)};
        const auto i16 = [&](size_t o) {
          return static_cast<int>(static_cast<int16_t>(b[o] | b[o + 1] << 8));
        };
        c.forward = i16(at + 16);
        c.side = i16(at + 18);
        c.up = i16(at + 20);
        c.buttons = b[at + 22];
        c.impulse = b[at + 23];
        if (d.outgoing >= 0) c.sequence = d.outgoing++;
        d.state.commands.push_back(c);
      }
      at += static_cast<size_t>(d.cmd_size);
      // The command's angles are the view's, but in the intermission its message's stand.
      if (!d.state.intermission)
        d.state.angles = {f32_at(b, at), f32_at(b, at + 4), f32_at(b, at + 8)};
      d.pos = at + 12;
    } else if (type == 2) {
      // The sequences: the outgoing one the next command's packet takes, then the incoming one.
      if (at + 8 > b.size()) return DemoRead::end;
      d.outgoing = u32_at(b, at) & 0x7FFFFFFFu;
      d.pos = at + 8;
    } else if (type == 1) {
      if (at + 4 > b.size()) return DemoRead::end;
      const int32_t len = static_cast<int32_t>(u32_at(b, at));
      if (len < 0 || !client_packet_ok(b, at + 4, static_cast<uint32_t>(len),
                                       static_cast<uint32_t>(kMostMessage))) {
        error = "the packet length " + std::to_string(len) + at_offset(rec) +
                " is not a packet's: the file is damaged, or not a client recording";
        return DemoRead::error;
      }
      at += 4;
      if (at + static_cast<size_t>(len) > b.size()) return DemoRead::end;  // cut short
      d.pos = at + static_cast<size_t>(len);
      const uint32_t seq = u32_at(b, at);
      if (seq == 0xFFFFFFFFu) continue;  // out of band: no messages for the game
      d.incoming = seq & 0x7FFFFFFFu;
      d.state.acked = u32_at(b, at + 4) & 0x7FFFFFFFu;
      DemoMsg m{std::span<const uint8_t>(b).subspan(at + 8, static_cast<size_t>(len) - 8)};
      d.state.player_velocity_read = 0;
      if (!read_client_messages(d, m, error)) {
        error += " (in the packet" + at_offset(rec) + ")";
        return DemoRead::error;
      }
      players_unsent(d.state);
      d.state.time = t;
      finish_frame(d);
      return d.ended ? DemoRead::end : DemoRead::frame;
    } else {
      error = "the record type " + std::to_string(type) + at_offset(rec) +
              " is none of command, packet or sequences: the file is damaged";
      return DemoRead::error;
    }
  }
}

// A client recording to a single-player demo, in two stages: the recording made a multiview one
// (every player its recorder saw), then that read back riding the recorder's slot.
struct ClientToSingle final : ConvertStream {
  DemoConvert first, second;
  bool begun = false;
  std::vector<uint8_t> between;

  bool step(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) override {
    if (!begun) {
      first.from = DemoFormat::client;
      first.to = second.from = DemoFormat::multiview;
      second.to = DemoFormat::single;
      first.options = second.options = c.options;
      first.stream = client_to_multiview_stream();
      second.stream = multiview_to_single_stream();
      begun = true;
    }
    first.in.insert(first.in.end(), c.in.begin(), c.in.end());
    c.in.clear();
    first.ended = c.ended;
    between.clear();
    if (!first.stream->step(first, between, error)) return false;
    if (c.options.pov == -1 && first.recorder >= 0) second.options.pov = first.recorder;
    c.recorder = first.recorder;
    second.in.insert(second.in.end(), between.begin(), between.end());
    second.ended = first.ended;
    if (!second.stream->step(second, out, error)) return false;
    // The notes: what the first stage dropped and rewrote, what the second did; its counts.
    c.notes = second.notes;
    for (const auto& [k, n] : first.notes.dropped) c.notes.dropped[k] += n;
    for (const auto& [k, n] : first.notes.rewritten) c.notes.rewritten[k] += n;
    return true;
  }
};

// A single-player demo through two stages: its levels made protocol 15's first (the larger limits
// rewritten, a protocol 15 level as it is), then that converted to the target.
struct SingleThrough15 final : ConvertStream {
  DemoConvert first, second;
  explicit SingleThrough15(std::unique_ptr<ConvertStream> target) {
    first.stream = single_to_15_stream();
    second.stream = std::move(target);
  }
  std::vector<uint8_t> between;

  bool step(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) override {
    first.from = second.from = DemoFormat::single;
    second.to = c.to;
    second.options = c.options;
    first.in.insert(first.in.end(), c.in.begin(), c.in.end());
    c.in.clear();
    first.ended = c.ended;
    between.clear();
    if (!first.stream->step(first, between, error)) return false;
    second.in.insert(second.in.end(), between.begin(), between.end());
    second.ended = first.ended;
    if (!second.stream->step(second, out, error)) return false;
    c.recorder = second.recorder;
    c.notes = second.notes;
    for (const auto& [k, n] : first.notes.dropped) c.notes.dropped[k] += n;
    for (const auto& [k, n] : first.notes.rewritten) c.notes.rewritten[k] += n;
    return true;
  }
};

}  // namespace

int q1_demo_begin(std::vector<uint8_t>& bytes, Demo& out, std::string& error) {
  int voice_base = 0;  // the voice header's base format (1 client, 2 multiview), 0: none
  if (bytes.size() >= kVoiceHeader && std::equal(kVoiceMagic, kVoiceMagic + 4, bytes.begin())) {
    if (bytes[4] != 1 || (bytes[5] != 1 && bytes[5] != 2) || bytes[6] != kVoiceOpus) {
      error = "the voice recording's header names version " + std::to_string(bytes[4]) +
              ", base format " + std::to_string(bytes[5]) + " and codec " +
              std::to_string(bytes[6]) +
              "; only version 1 of a client (1) or multiview (2) recording with Opus (2) is "
              "read, so record it again with this version of the game";
      return -1;
    }
    voice_base = bytes[5];
    bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(kVoiceHeader));
  }
  if (is_multiview(bytes)) {
    net::wide_recording(bytes);
    out.state.format = DemoFormat::multiview;
    out.state.view_height = 22;
    out.ring.resize(1);
    out.player_stats.resize(32);
  } else if (const size_t head = single_header(bytes); head != 0) {
    out.state.format = DemoFormat::single;
    out.pos = head;
  } else if (!bytes.empty() && record_at(bytes, 0) && bytes.size() >= 5) {
    out.state.format = DemoFormat::client;
    out.state.view_height = 22;
    out.ring.resize(64);
  } else {
    return 0;
  }
  if (voice_base != 0) {
    const DemoFormat said = voice_base == 2 ? DemoFormat::multiview : DemoFormat::client;
    if (out.state.format != said) {
      error = std::string("the voice recording's header says a ") +
              (said == DemoFormat::multiview ? "multiview" : "client") +
              " recording follows, and the records are not one: the file is damaged";
      return -1;
    }
    out.state.voice_format = true;
  }
  return 1;
}

namespace {

DemoRead next_of_format(Demo& d, std::string& error) {
  if (d.state.format == DemoFormat::client) return next_client(d, error);
  if (d.state.format == DemoFormat::multiview) {
    const DemoRead r = next_multiview(d, error);
    if (r == DemoRead::frame) finish_frame(d);
    return r;
  }
  // A single-player entity is seen only in the frames whose message updates it.
  for (DemoEntity& e : d.state.entities) e.present = false;
  return next_single(d, error);
}

}  // namespace

DemoRead q1_demo_next(Demo& d, std::string& error) {
  const DemoRead r = next_of_format(d, error);
  // The items taken clocked back for r_respawns, where the stream tells none of its own.
  if (r == DemoRead::frame) q1_clock_items_back(d.state);
  return r;
}

std::unique_ptr<ConvertStream> client_to_single_stream() {
  return std::make_unique<ClientToSingle>();
}

namespace {

std::unique_ptr<ConvertStream> single_through_multiview() {
  return std::make_unique<SingleThrough15>(single_to_multiview_stream());
}

std::unique_ptr<ConvertStream> single_through_client() {
  return std::make_unique<SingleThrough15>(single_to_client_stream());
}

// Every conversion Quake's recordings take: a single-player one goes through the 15 protocol
// on its way to a QuakeWorld kind.
struct Route {
  DemoFormat from, to;
  std::unique_ptr<ConvertStream> (*open)();
};
constexpr Route kRoutes[] = {
    {DemoFormat::single, DemoFormat::single, &single_to_15_stream},
    {DemoFormat::single, DemoFormat::multiview, &single_through_multiview},
    {DemoFormat::single, DemoFormat::client, &single_through_client},
    {DemoFormat::client, DemoFormat::multiview, &client_to_multiview_stream},
    {DemoFormat::client, DemoFormat::single, &client_to_single_stream},
    {DemoFormat::multiview, DemoFormat::client, &multiview_to_client_stream},
    {DemoFormat::multiview, DemoFormat::single, &multiview_to_single_stream},
};

}  // namespace

std::unique_ptr<ConvertStream> q1_convert_stream(DemoFormat from, DemoFormat to) {
  for (const Route& r : kRoutes)
    if (r.from == from && r.to == to) return r.open();
  return nullptr;
}

}  // namespace shooters_edge::client
