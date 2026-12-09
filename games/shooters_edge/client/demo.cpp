// Recorded games read frame by frame (demo.hpp): the formats told apart, the records of each
// walked, the message reader both formats' messages are read with.
//
// ge:summary The demo file's records: the format detected, blocks and records walked, the reader
// ge:keywords open_demo next_frame demo-msg detect block record usercmd-size gzip track ged q2
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demo.hpp"

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo_dzip.hpp"
#include "shooters_edge/client/demo_keys.hpp"
#include "shooters_edge/client/demo_pack.hpp"
#include "shooters_edge/client/demo_v2.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/classic/vweps.hpp"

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

void finish_frame(Demo& d) {
  DemoState& s = d.state;
  s.frames++;
  if (s.format == DemoFormat::multiview) track_player(d);
  if (s.format == DemoFormat::client) ride_tracked(d);
  // A single-player demo's intermission views from the view entity's own origin and angles,
  // wherever the server puts it; the multiplayer formats' intermission message sets the eye.
  if (s.intermission && s.format == DemoFormat::single) {
    if (s.view_entity >= 0 && static_cast<size_t>(s.view_entity) < s.entities.size()) {
      s.eye = s.entities[static_cast<size_t>(s.view_entity)].origin;
      s.angles = s.entities[static_cast<size_t>(s.view_entity)].angles;
    }
    return;
  }
  if (s.intermission) return;
  if (s.format == DemoFormat::single) {
    if (s.view_entity >= 0 && static_cast<size_t>(s.view_entity) < s.entities.size()) {
      s.eye = s.entities[static_cast<size_t>(s.view_entity)].origin;
      s.eye.z += s.view_height;
    }
  } else if (s.player >= 0 && static_cast<size_t>(s.player) < s.players.size() &&
             s.players[static_cast<size_t>(s.player)].present) {
    s.eye = s.players[static_cast<size_t>(s.player)].origin;
    s.eye.z += s.view_height;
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
      if (!read_client_messages(d, m, error)) {
        error += " (in the packet" + at_offset(rec) + ")";
        return DemoRead::error;
      }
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

}  // namespace

int DemoMsg::u8() {
  if (at + 1 > b.size()) {
    bad = true;
    at = b.size();
    return 0;
  }
  return b[at++];
}

int DemoMsg::i8() { return static_cast<int8_t>(static_cast<uint8_t>(u8())); }

int DemoMsg::u16() {
  if (at + 2 > b.size()) {
    bad = true;
    at = b.size();
    return 0;
  }
  const int v = b[at] | b[at + 1] << 8;
  at += 2;
  return v;
}

int DemoMsg::i16() { return static_cast<int16_t>(static_cast<uint16_t>(u16())); }

int32_t DemoMsg::i32() {
  if (at + 4 > b.size()) {
    bad = true;
    at = b.size();
    return 0;
  }
  const uint32_t v = static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
                     static_cast<uint32_t>(b[at + 2]) << 16 |
                     static_cast<uint32_t>(b[at + 3]) << 24;
  at += 4;
  return static_cast<int32_t>(v);
}

float DemoMsg::f32() {
  const uint32_t u = static_cast<uint32_t>(i32());
  float f = 0;
  std::memcpy(&f, &u, sizeof f);
  return f;
}

std::string DemoMsg::str() {
  std::string s;
  while (at < b.size()) {
    const uint8_t c = b[at++];
    if (c == 0) return s;
    if (c != 0xFF) s.push_back(static_cast<char>(c));
  }
  return s;  // a string the message's end cut: as read
}

void DemoMsg::skip(size_t n) {
  if (at + n > b.size()) {
    bad = true;
    at = b.size();
    return;
  }
  at += n;
}

std::string map_of_model(const std::string& model) {
  constexpr std::string_view kPre = "maps/", kExt = ".bsp";
  if (model.size() <= kPre.size() + kExt.size() || model.compare(0, kPre.size(), kPre) != 0 ||
      model.compare(model.size() - kExt.size(), kExt.size(), kExt) != 0)
    return "";
  return model.substr(kPre.size(), model.size() - kPre.size() - kExt.size());
}

std::span<const std::string> demo_vweps(const DemoState& s) {
  static const std::vector<std::string> kFixed(ge::classic::kFixedVweps.begin(),
                                               ge::classic::kFixedVweps.end());
  if (s.format == DemoFormat::multiview) return kFixed;
  return s.vweps;
}

std::vector<uint8_t> voice_header(DemoFormat base) {
  return {kVoiceMagic[0],
          kVoiceMagic[1],
          kVoiceMagic[2],
          kVoiceMagic[3],
          1,
          static_cast<uint8_t>(base == DemoFormat::multiview ? 2 : 1),
          kVoiceOpus,
          0};
}

std::string voice_extension(DemoFormat base) {
  return base == DemoFormat::multiview ? ".mvdv" : ".qwdv";
}

bool voice_name(const std::string& path) {
  if (path.size() < 5) return false;
  std::string ext = path.substr(path.size() - 5);
  for (char& c : ext) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return ext == voice_extension(DemoFormat::client) ||
         ext == voice_extension(DemoFormat::multiview);
}

int demo_series_next(Demo& d, std::string& error) {
  if (d.series == nullptr || d.series_at + 1 >= d.series->entries.size()) return 0;
  std::shared_ptr<const DemoSeries> series = d.series;
  const size_t at = d.series_at + 1;
  const DemoFormat format = d.state.format;
  Demo next;
  if (!open_demo(series->entries[at], next, error)) {
    error = "the series' recording " + std::to_string(at + 1) + ", " + series->names[at] +
            ", does not open: " + error;
    return -1;
  }
  if ((next.state.format == DemoFormat::q2) != (format == DemoFormat::q2)) {
    error = "the series' recording " + std::to_string(at + 1) + ", " + series->names[at] +
            ", is of another game, so the series stops here";
    return -1;
  }
  next.track = d.track;
  next.series = std::move(series);
  next.series_at = at;
  d = std::move(next);
  return 1;
}

bool open_demo(std::vector<uint8_t> bytes, Demo& out, std::string& error) {
  out = Demo{};
  if (ge::vfs::wrapping_of(bytes) != ge::vfs::Wrapping::none) {
    ge::vfs::Unpacked u;
    if (!ge::vfs::unpack_one(std::move(bytes), u, error, demo_name)) {
      error = "the demo does not unpack: " + error;
      return false;
    }
    bytes = std::move(u.bytes);
    out.layers = std::move(u.layers);
    out.inner_name = std::move(u.name);
    out.truncated = u.truncated;
  }
  if (is_dzip(bytes)) {  // a Dzip archive (on its own or inside one above): the demo written back
    std::vector<uint8_t> plain;
    std::string name;
    if (!dzip_unpack(bytes, plain, name, error, demo_name)) {
      error = "the demo does not unpack: " + error;
      return false;
    }
    bytes = std::move(plain);
    out.dzip = true;
    out.inner_name = std::move(name);
  }
  if (ge::replay::is_series(bytes)) {  // a demo series (.geds): its first recording, the rest kept
    ge::replay::SeriesView view;
    if (!ge::replay::read_series(bytes, view, error)) {
      error = "the demo series does not open: " + error;
      return false;
    }
    if (view.entries.empty()) {
      error = "the demo series holds no whole recording" +
              (view.cut.empty() ? std::string() : " (" + view.cut + ")");
      return false;
    }
    auto series = std::make_shared<DemoSeries>();
    series->title = ge::replay::meta_get(view.meta, ge::replay::kSeriesTitle);
    series->cut = view.cut;
    for (const ge::replay::SeriesEntry& e : view.entries) {
      series->names.push_back(e.name);
      series->entries.emplace_back(e.bytes.begin(), e.bytes.end());
    }
    std::vector<ge::vfs::Wrapping> layers = std::move(out.layers);
    const bool truncated = out.truncated || !view.cut.empty();
    if (!open_demo(series->entries[0], out, error)) {
      error = "the series' first recording, " + series->names[0] + ", does not open: " + error;
      return false;
    }
    out.layers = std::move(layers);
    out.truncated = out.truncated || truncated;
    out.series = std::move(series);
    out.series_at = 0;
    return true;
  }
  std::vector<std::pair<std::string, std::string>> q2_info;  // kQ2InfoMeta's keys
  if (ge::replay::is_stream(bytes)) {  // the replay file version 2 (.ged): back to the recording
    if (auto keys = std::make_shared<DemoKeys>(); track_keys(bytes, *keys)) out.keys = keys;
    for (const auto& [key, value] : ge::replay::ged_meta(bytes))
      if (key == kQ2InfoMeta && value.find('\t') != std::string::npos)
        q2_info.emplace_back(value.substr(0, value.find('\t')), value.substr(value.find('\t') + 1));
    std::vector<uint8_t> plain;
    std::string cut;
    if (unpack_demo(bytes, plain, cut)) {
      bytes = std::move(plain);
      out.truncated = out.truncated || !cut.empty();
    } else {
      // Not a recording packed whole: a match a server kept, when a module reads its game's.
      int taken = 0;
      for (const ClientModule* m : client_modules())
        if (taken == 0 && m->demo_unwrap != nullptr) taken = m->demo_unwrap(bytes, out, error);
      if (taken < 0) return false;
      if (taken == 0) {
        error = "the replay file does not open: " + cut;
        return false;
      }
    }
    out.replay_v2 = true;
  }
  for (const ClientModule* m : client_modules())  // a module's own container: the view it plays
    if (m->demo_unwrap != nullptr) {
      const int unwrapped = m->demo_unwrap(bytes, out, error);
      if (unwrapped < 0) return false;
      if (unwrapped > 0) break;
    }
  int voice_base = 0;  // the voice header's base format (1 client, 2 multiview), 0: none
  if (bytes.size() >= kVoiceHeader && std::equal(kVoiceMagic, kVoiceMagic + 4, bytes.begin())) {
    if (bytes[4] != 1 || (bytes[5] != 1 && bytes[5] != 2) || bytes[6] != kVoiceOpus) {
      error = "the voice recording's header names version " + std::to_string(bytes[4]) +
              ", base format " + std::to_string(bytes[5]) + " and codec " +
              std::to_string(bytes[6]) +
              "; only version 1 of a client (1) or multiview (2) recording with Opus (2) is "
              "read, so record it again with this version of the game";
      return false;
    }
    voice_base = bytes[5];
    bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(kVoiceHeader));
  }
  const ClientModule* begun = nullptr;  // a game module's own format
  if (voice_base == 0)
    for (const ClientModule* m : client_modules())
      if (m->demo_begin != nullptr && m->demo_begin(bytes, out)) {
        begun = m;
        break;
      }
  if (begun != nullptr) {
    out.q2_info_base = std::move(q2_info);  // its server's, as the replay file kept them
    out.state.serverinfo = out.q2_info_base;
  } else if (is_multiview(bytes)) {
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
    error =
        "the file is not a single-player demo (it opens with the music track: digits and a "
        "newline), a client recording (a time and a record type 0..2) or a multiview recording "
        "(a milliseconds byte, a record type and the server data), nor Quake II's recording "
        "(a block's length and the server data)";
    return false;
  }
  if (voice_base != 0) {
    const DemoFormat said = voice_base == 2 ? DemoFormat::multiview : DemoFormat::client;
    if (out.state.format != said) {
      error = std::string("the voice recording's header says a ") +
              (said == DemoFormat::multiview ? "multiview" : "client") +
              " recording follows, and the records are not one: the file is damaged";
      return false;
    }
    out.state.voice_format = true;
  }
  out.state.players.resize(32);
  out.bytes = std::move(bytes);
  return true;
}

bool read_voice(DemoMsg& m, DemoVoice& out) {
  out.sender = m.u8();
  out.gen = m.u8();
  out.seq = m.u8();
  const int n = m.u16();
  if (m.bad || m.at + static_cast<size_t>(n) > m.b.size()) {
    m.skip(static_cast<size_t>(n));
    return false;
  }
  out.data.assign(m.b.begin() + static_cast<std::ptrdiff_t>(m.at),
                  m.b.begin() + static_cast<std::ptrdiff_t>(m.at + static_cast<size_t>(n)));
  m.at += static_cast<size_t>(n);
  return true;
}

bool voice_frames(const DemoVoice& v, std::vector<std::span<const uint8_t>>& out) {
  out.clear();
  size_t at = 0;
  while (at < v.data.size()) {
    if (at + 2 > v.data.size()) return false;
    const size_t n = static_cast<size_t>(v.data[at] | v.data[at + 1] << 8);
    at += 2;
    if (at + n > v.data.size()) return false;
    out.emplace_back(v.data.data() + at, n);
    at += n;
  }
  return true;
}

void take_blow(DemoState& s, const DemoBlow& b) {
  if (s.blows.size() >= kKeptBlows) s.blows.erase(s.blows.begin());
  s.blows.push_back(b);
  s.blows_taken++;
}

void take_notice(DemoState& s, const DemoNotice& n) {
  if (s.notices.size() >= kKeptNotices) s.notices.erase(s.notices.begin());
  s.notices.push_back(n);
  s.notices_taken++;
}

void take_item_back(DemoState& s, const DemoItemBack& b) {
  std::erase_if(s.items_back,
                [&](const DemoItemBack& k) { return k.entity == b.entity || k.at + 1 < s.time; });
  s.items_back.push_back(b);
}

DemoRead next_frame(Demo& d, std::string& error) {
  if (d.ended) return DemoRead::end;
  // A Quake II multiview recording follows the player `track` names (`demo_track`), from here.
  if ((!d.multiview_source.empty() || d.eyes_source != nullptr) && d.track >= 0 &&
      d.track != d.state.player && (d.framed || d.state.frames > 0) && d.state.module != nullptr &&
      d.state.module->demo_follow != nullptr) {
    std::string why;
    if (!d.state.module->demo_follow(d, d.track, why)) d.track = d.state.player;  // not in the game
  }
  d.state.started.clear();
  d.state.stopped.clear();
  d.state.voice.clear();
  d.state.prints.clear();
  d.state.frags_set.clear();
  d.state.effects.clear();
  d.state.commands.clear();
  d.state.centre.clear();
  d.state.set_angles = 0;
  d.state.aim_bend = -1;
  if (d.state.format == DemoFormat::client) return next_client(d, error);
  if (d.state.module != nullptr && d.state.module->demo_next != nullptr)
    return d.state.module->demo_next(d, error);
  if (d.state.format == DemoFormat::multiview) {
    const DemoRead r = next_multiview(d, error);
    if (r == DemoRead::frame) finish_frame(d);
    return r;
  }
  // A single-player entity is seen only in the frames whose message updates it.
  for (DemoEntity& e : d.state.entities) e.present = false;
  return next_single(d, error);
}

}  // namespace shooters_edge::client
