// The recording's stream state, apart from the formats (demo.hpp): the message reader every
// format's messages are read with, the voices in a message, the kept blows, notices and items taken
// back, the map's name from its model, and a multiview record walked (whether a file opens as
// one, which the replay file and the command line ask). No reader and no client module here, so a
// network client that reads the server's stream as a recording (Quake II's,
// games/q2/net/q2_client.hpp) links this alone.
//
// ge:summary The recording's stream state: the message reader, voices, kept blows and notices
// ge:keywords demo-msg demo-state stream message-reader voice take-blow take-notice item-back
// ge:keywords is_multiview mvd_record_at multiview-record
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_test.cpp
#include <algorithm>
#include <cstring>

#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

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
  if (s.format == DemoFormat::multiview && s.vweps.empty()) return kFixed;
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
  s.items_told = true;
}

namespace {

constexpr uint32_t kMostRecord = 1u << 20;  // a multiview body larger than this is damage, bytes
constexpr int kServerData = 11;

uint32_t mvd_u32(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

// Whether the record's messages reach the server data past prints, stuffed text and nops only
// (a converter's banner may stand before it).
bool opens_with_server_data(std::span<const uint8_t> body) {
  size_t at = 0;
  for (int k = 0; k < 64 && at < body.size(); k++) {
    const uint8_t id = body[at];
    if (id == kServerData) return true;
    if (id == 1) {  // nop
      at++;
      continue;
    }
    if (id != 8 && id != 9) return false;  // a print (its level first) or stuffed text
    at += id == 8 ? 2 : 1;
    while (at < body.size() && body[at] != 0) at++;
    at++;
  }
  return false;
}

}  // namespace

bool mvd_record_at(std::span<const uint8_t> b, size_t at, MvdRecord& r) {
  if (at + 2 > b.size()) return false;
  r.ms = b[at];
  r.kind = b[at + 1] & 7;
  r.target = b[at + 1] >> 3;
  at += 2;
  if (r.kind == MvdRecord::kSet) {
    if (at + 8 > b.size()) return false;
    r.body = at;
    r.size = 8;
    r.next = at + 8;
    return true;
  }
  if (r.kind == MvdRecord::kCommand || r.kind > MvdRecord::kAll) return false;
  if (r.kind == MvdRecord::kMultiple) {
    if (at + 4 > b.size()) return false;
    r.mask = mvd_u32(b, at);
    at += 4;
  }
  if (at + 4 > b.size()) return false;
  const uint32_t len = mvd_u32(b, at);
  if (len > kMostRecord || at + 4 + len > b.size()) return false;
  r.body = at + 4;
  r.size = len;
  r.next = r.body + len;
  return true;
}

bool is_multiview(std::span<const uint8_t> bytes) {
  MvdRecord r;
  if (!mvd_record_at(bytes, 0, r) || (r.kind != MvdRecord::kAll && r.kind != MvdRecord::kRead) ||
      r.size == 0 || !opens_with_server_data(bytes.subspan(r.body, r.size)))
    return false;
  // The next record reads too (or the file ends on its edge); damage further on is the reader's
  // to report with its place, not a reason to read the file as another format.
  if (r.next < bytes.size() && !mvd_record_at(bytes, r.next, r)) return false;
  return true;
}

}  // namespace shooters_edge::client
