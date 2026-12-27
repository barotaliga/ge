// H.264 and HEVC bitstreams as a file carries them (annexb.hpp).
//
// ge:summary The NAL unit walk, the length-prefixed packet, the avcC and hvcC records
// ge:keywords annex-b nal start-code avcc hvcc parameter-sets length-prefixed
// ge:skill replay
// ge:test tests/capture_h264_test.cpp
#include "capture/annexb.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::capture {

namespace {

constexpr int kH264Idr = 5, kH264Sps = 7, kH264Pps = 8, kH264Aud = 9, kH264Filler = 12;
constexpr int kHevcIdrW = 19, kHevcCra = 21, kHevcVps = 32, kHevcSps = 33, kHevcPps = 34;
constexpr int kHevcAud = 35, kHevcFiller = 38;

void u8(std::vector<uint8_t>& b, size_t v) { b.push_back(static_cast<uint8_t>(v & 0xFF)); }
void u16(std::vector<uint8_t>& b, size_t v) {
  u8(b, v >> 8);
  u8(b, v);
}
void u32(std::vector<uint8_t>& b, size_t v) {
  u16(b, v >> 16);
  u16(b, v);
}
void bytes(std::vector<uint8_t>& b, std::span<const uint8_t> v) {
  b.insert(b.end(), v.begin(), v.end());
}
void start_code(std::vector<uint8_t>& b) { u32(b, 1); }

size_t read_u16(std::span<const uint8_t> b, size_t at) {
  return static_cast<size_t>(b[at]) << 8 | b[at + 1];
}

// The offset of the next 00 00 01 at or after `at`, or the end.
size_t next_code(std::span<const uint8_t> b, size_t at) {
  for (size_t i = at; i + 3 <= b.size(); i++) {
    if (b[i] == 0 && b[i + 1] == 0 && b[i + 2] == 1) return i;
  }
  return b.size();
}

}  // namespace

std::vector<std::span<const uint8_t>> nal_units(std::span<const uint8_t> annex_b) {
  std::vector<std::span<const uint8_t>> out;
  size_t code = next_code(annex_b, 0);
  while (code < annex_b.size()) {
    const size_t from = code + 3;
    code = next_code(annex_b, from);
    size_t to = code;
    // The zeros before a start code belong to it (or pad the stream), never to the unit.
    while (to > from && annex_b[to - 1] == 0) to--;
    if (to > from) out.push_back(annex_b.subspan(from, to - from));
  }
  return out;
}

int nal_type(PlatformCodec c, std::span<const uint8_t> nal) {
  if (nal.empty()) return -1;
  return c == PlatformCodec::kHevc ? (nal[0] >> 1) & 0x3F : nal[0] & 0x1F;
}

std::vector<uint8_t> without_escapes(std::span<const uint8_t> nal) {
  std::vector<uint8_t> out;
  out.reserve(nal.size());
  int zeros = 0;
  for (const uint8_t b : nal) {
    if (zeros >= 2 && b == 3) {
      zeros = 0;
      continue;
    }
    zeros = b == 0 ? zeros + 1 : 0;
    out.push_back(b);
  }
  return out;
}

void ParameterSets::take(PlatformCodec c, std::span<const uint8_t> annex_b) {
  const bool hevc = c == PlatformCodec::kHevc;
  for (const std::span<const uint8_t> n : nal_units(annex_b)) {
    const int t = nal_type(c, n);
    if (t == (hevc ? kHevcSps : kH264Sps)) sps.assign(n.begin(), n.end());
    if (t == (hevc ? kHevcPps : kH264Pps)) pps.assign(n.begin(), n.end());
    if (hevc && t == kHevcVps) vps.assign(n.begin(), n.end());
  }
}

std::vector<uint8_t> ParameterSets::record(PlatformCodec c) const {
  if (!complete(c)) return {};
  std::vector<uint8_t> b;
  if (c == PlatformCodec::kH264) {
    b = {1, sps[1], sps[2], sps[3], 0xFF, 0xE1};  // profile, constraints, level; 4-byte lengths
    u16(b, sps.size());
    bytes(b, sps);
    u8(b, 1);
    u16(b, pps.size());
    bytes(b, pps);
    // High and above also name the chroma format and the bit depths: 4:2:0, 8 bits.
    if (sps[1] >= 100) bytes(b, std::vector<uint8_t>{0xFD, 0xF8, 0xF8, 0});
    return b;
  }
  // The general profile, tier and level: the 12 bytes after the SPS's header and first byte.
  const std::vector<uint8_t> s = without_escapes(sps);
  if (s.size() < 15) return {};
  u8(b, 1);
  bytes(b, std::span(s).subspan(3, 12));
  u16(b, 0xF000);  // min_spatial_segmentation_idc: not said
  u8(b, 0xFC);     // parallelism: not said
  u8(b, 0xFD);     // 4:2:0
  u8(b, 0xF8);     // 8-bit luma
  u8(b, 0xF8);     // 8-bit chroma
  u16(b, 0);       // the average frame rate: not said
  // One temporal layer, the SPS's nesting flag, 4-byte lengths.
  const size_t layers = ((s[2] >> 1) & 7U) + 1, nested = s[2] & 1U;
  u8(b, layers << 3 | nested << 2 | 3U);
  u8(b, 3);
  for (const auto& [type, set] :
       {std::pair{kHevcVps, &vps}, std::pair{kHevcSps, &sps}, std::pair{kHevcPps, &pps}}) {
    u8(b, 0x80U | static_cast<size_t>(type));  // every set of its kind is here
    u16(b, 1);
    u16(b, set->size());
    bytes(b, *set);
  }
  return b;
}

std::vector<uint8_t> record_to_annex_b(PlatformCodec c, std::span<const uint8_t> r) {
  std::vector<uint8_t> out;
  size_t at = 0;
  const auto sets = [&](size_t count) {
    for (size_t k = 0; k < count; k++) {
      if (at + 2 > r.size()) return false;
      const size_t n = read_u16(r, at);
      at += 2;
      if (at + n > r.size()) return false;
      start_code(out);
      bytes(out, r.subspan(at, n));
      at += n;
    }
    return true;
  };
  if (c == PlatformCodec::kH264) {
    if (r.size() < 7) return {};
    at = 6;
    if (!sets(r[5] & 0x1FU) || at >= r.size()) return {};
    const size_t count = r[at++];
    if (!sets(count)) return {};
    return out;
  }
  if (r.size() < 23) return {};
  at = 23;
  for (int a = 0; a < r[22]; a++) {
    if (at + 3 > r.size()) return {};
    const size_t count = read_u16(r, at + 1);
    at += 3;
    if (!sets(count)) return {};
  }
  return out;
}

std::vector<uint8_t> track_to_annex_b(std::span<const uint8_t> p) {
  std::vector<uint8_t> out;
  size_t at = 0;
  while (at < p.size()) {
    if (at + 4 > p.size()) return {};
    const size_t n = read_u16(p, at) << 16 | read_u16(p, at + 2);
    at += 4;
    if (n > p.size() - at) return {};
    start_code(out);
    bytes(out, p.subspan(at, n));
    at += n;
  }
  return out;
}

bool to_track(PlatformCodec c, std::span<const uint8_t> annex_b, std::vector<uint8_t>& out) {
  const bool hevc = c == PlatformCodec::kHevc;
  bool key = false;
  for (const std::span<const uint8_t> n : nal_units(annex_b)) {
    const int t = nal_type(c, n);
    if (hevc) {
      if ((t >= kHevcVps && t <= kHevcAud) || t == kHevcFiller) continue;
      key = key || (t >= kHevcIdrW && t <= kHevcCra);
    } else {
      if (t == kH264Sps || t == kH264Pps || t == kH264Aud || t == kH264Filler) continue;
      key = key || t == kH264Idr;
    }
    u32(out, n.size());
    bytes(out, n);
  }
  return key;
}

}  // namespace ge::capture
