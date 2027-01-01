// The MVDZ file (mvdz.hpp): its segments, where a recording is cut into them, its sums.
//
// THE CUTS follow the recording: whole records up to a segment's most bytes, and a new segment
// where a map's first words tell of other coordinates than the last one's. Bytes that are no
// record (a recording broken off, or damaged in the middle) are stored up to where eight whole
// records in a row start again.
//
// ge:summary MVDZ files: a recording cut into segments, packed and unpacked in parallel, sums held
// ge:keywords mvdz segment trailer cut resync protocol-announcement parallel crc32 sha256
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_mvdz_test.cpp
#include "shooters_edge/games/q1/net/mvdz.hpp"

#include <algorithm>
#include <atomic>
#include <memory>

#include "assets/sha256.hpp"
#include "core/inflate.hpp"
#include "core/parallel.hpp"
#include "shooters_edge/games/q1/net/mvdz_walk.hpp"

namespace shooters_edge::net {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr uint32_t word_of(const char (&s)[5]) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v |= uint32_t{static_cast<uint8_t>(s[i])} << (8 * i);
  return v;
}
constexpr uint32_t kMagic = word_of("MVDZ");
constexpr size_t kFileHead = 8, kSegmentHead = 16, kTrailer = 40;
constexpr size_t kRunOfRecords = 8;  // whole records in a row that mean a recording again

uint32_t u32_at(Bytes b, size_t at) {
  uint32_t v = 0;
  for (size_t i = 0; i < 4; i++) v |= uint32_t{b[at + i]} << (8 * i);
  return v;
}
void put_u32(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
uint32_t crc_of(Bytes b) { return ge::core::crc32(b.data(), b.size()); }

// --- reading -------------------------------------------------------------------------------------

struct Part {
  size_t file_at = 0, coded = 0;
  size_t at = 0, plain = 0;
  uint32_t ms = 0, crc = 0;
};

// Every segment's head and the trailer, all inside the file.
bool read_parts(Bytes file, std::vector<Part>& parts, MvdzInfo& info, std::string& error) {
  if (!is_mvdz(file)) {
    error = "this is not an .mvdz recording";
    return false;
  }
  if (file.size() < kFileHead) {
    error = "this .mvdz recording is cut short";
    return false;
  }
  if (const uint32_t v = u32_at(file, 4); v != kMvdzVersion) {
    error = "this .mvdz recording is version " + std::to_string(v) + ", and only version " +
            std::to_string(kMvdzVersion) + " can be read";
    return false;
  }
  size_t at = kFileHead;
  const auto damaged = [&](const char* what) {
    error =
        "this .mvdz recording is damaged at part " + std::to_string(parts.size() + 1) + ": " + what;
    return false;
  };
  for (;;) {
    if (file.size() - at < 4) return damaged("it is cut short");
    const uint32_t coded = u32_at(file, at);
    if (coded == 0) break;
    if (file.size() - at < kSegmentHead) return damaged("it is cut short");
    const uint32_t plain = u32_at(file, at + 4);
    if (coded > plain || plain > kMvdzSegment) return damaged("its size makes no sense");
    if (coded > file.size() - at - kSegmentHead) return damaged("it is cut short");
    parts.push_back({.file_at = at + kSegmentHead,
                     .coded = coded,
                     .at = static_cast<size_t>(info.size),
                     .plain = plain,
                     .ms = u32_at(file, at + 8),
                     .crc = u32_at(file, at + 12)});
    info.size += plain;
    info.duration_ms += parts.back().ms;
    at += kSegmentHead + coded;
  }
  if (file.size() - at != kTrailer) return damaged("its end is not where it should be");
  info.segments = parts.size();
  info.crc32 = u32_at(file, at + 4);
  std::copy_n(file.begin() + static_cast<ptrdiff_t>(at + 8), info.sha256.size(),
              info.sha256.begin());
  return true;
}

// What one thread keeps from segment to segment, so its rows are allocated once.
struct Bench {
  mvdz::Models models;
  std::unique_ptr<mvdz::Memory> memory = std::make_unique<mvdz::Memory>();
  std::unique_ptr<mvdz::Memory> spare = std::make_unique<mvdz::Memory>();

  void clear() {
    models.reset();
    // Made anew where it stands: `*memory = {}` builds its 330 KB on the stack first, and a pool
    // thread on macOS has 512 KB in all.
    std::construct_at(memory.get());
  }
};

bool unpack_segment(Bench& bench, Bytes coded, std::span<uint8_t> out) {
  if (coded.size() == out.size()) {
    std::copy(coded.begin(), coded.end(), out.begin());
    return true;
  }
  if (coded[0] >= mvdz::kShapes) return false;
  bench.clear();
  mvdz::Unpacker side(bench.models, coded.subspan(1), out);
  mvdz::Walk<mvdz::Unpacker>(side, *bench.memory, mvdz::shape_of(coded[0])).records();
  return side.ended();
}

// --- cutting -------------------------------------------------------------------------------------

// The length of the whole record at the front of `b`; 0: none starts here, or it runs past.
size_t record_length(Bytes b) {
  if (b.size() < 2) return 0;
  const int kind = b[1] & 7;
  if (kind == 0 || kind == 7) return 0;
  const size_t head = kind == 2 || kind == 3 ? 10 : 6;
  if (b.size() < head) return 0;
  if (kind == 2) return head;
  const uint32_t payload = u32_at(b, head - 4);
  return payload <= b.size() - head ? head + payload : 0;
}

// The mode a record opening a map tells of, from its list of protocol extensions; -1: none.
int announced(Bytes record) {
  constexpr uint32_t kClassic = 28;
  const int kind = record[1] & 7;
  if ((kind != 1 && kind != 6) || record.size() < 7 || record[6] != 11) return -1;
  int mode = 0;
  bool updates = false;
  for (size_t at = 7; record.size() - at >= 4;) {
    const uint32_t tag = u32_at(record, at);
    if (tag == kClassic) return mode + (updates ? 3 : 0);
    if (record.size() - at < 8) return -1;
    const uint32_t flags = u32_at(record, at + 4);
    if (tag == word_of("FTEX") && (flags & 0x8000) != 0) mode = 2;
    if (tag == word_of("MVD1") && (flags & 1) != 0) mode = std::max(mode, 1);
    if (tag == word_of("FTE2") && (flags & 8) != 0) updates = true;
    at += 8;
  }
  return -1;
}

struct Cut {
  Bytes plain;
  uint32_t ms = 0;
  uint8_t mode = 0;
  bool records = false;  // false: bytes that are no record, stored
};

bool records_start(Bytes b) {
  for (size_t i = 0; i < kRunOfRecords; i++) {
    const size_t n = record_length(b);
    if (n == 0) return false;
    b = b.subspan(n);
  }
  return true;
}

std::vector<Cut> cuts_of(Bytes recording) {
  std::vector<Cut> out;
  uint8_t mode = 0;
  while (!recording.empty()) {
    const Bytes window = recording.first(std::min(recording.size(), kMvdzSegment));
    Cut cut;
    size_t at = 0;
    while (const size_t n = record_length(window.subspan(at))) {
      const Bytes record = window.subspan(at, n);
      if (const int m = announced(record); m >= 0) {
        if (at > 0 && m != mode) break;
        mode = static_cast<uint8_t>(m);
      }
      cut.ms += record[0];
      at += n;
    }
    cut.records = at > 0;
    if (!cut.records)
      for (at = 1; at < window.size() && !records_start(window.subspan(at));) at++;
    cut.mode = mode;
    cut.plain = window.first(at);
    out.push_back(cut);
    recording = recording.subspan(at);
  }
  return out;
}

// One segment as it stands in the file, its head too; empty when it would not unpack again.
std::vector<uint8_t> pack_segment(Bench& bench, const Cut& cut) {
  std::vector<uint8_t> coded;
  if (cut.records) {
    bench.clear();
    const mvdz::Shape shape = mvdz::shape_of(cut.mode);
    mvdz::Packer side(bench.models, cut.plain);
    mvdz::Walk<mvdz::Packer>(side, *bench.memory, shape, bench.spare.get()).records();
    if (side.failed) return {};
    coded = side.finish();
    coded.insert(coded.begin(), cut.mode);
  }
  if (coded.empty() || coded.size() >= cut.plain.size()) {
    coded.assign(cut.plain.begin(), cut.plain.end());
  } else {
    std::vector<uint8_t> again(cut.plain.size());
    if (!unpack_segment(bench, coded, again) || !std::ranges::equal(again, cut.plain)) return {};
  }
  std::vector<uint8_t> out;
  out.reserve(kSegmentHead + coded.size());
  put_u32(out, static_cast<uint32_t>(coded.size()));
  put_u32(out, static_cast<uint32_t>(cut.plain.size()));
  put_u32(out, cut.ms);
  put_u32(out, crc_of(cut.plain));
  out.insert(out.end(), coded.begin(), coded.end());
  return out;
}

}  // namespace

bool is_mvdz(std::span<const uint8_t> bytes) {
  return bytes.size() >= 4 && u32_at(bytes, 0) == kMagic;
}

bool mvdz_info(std::span<const uint8_t> file, MvdzInfo& out, std::string& error) {
  out = {};
  std::vector<Part> parts;
  return read_parts(file, parts, out, error);
}

bool mvdz_unpack(std::span<const uint8_t> file, std::vector<uint8_t>& out, std::string& error) {
  out.clear();
  MvdzInfo info;
  std::vector<Part> parts;
  if (!read_parts(file, parts, info, error)) return false;
  if (info.size > kMvdzMost) {
    error = "this .mvdz recording says it holds " + std::to_string(info.size >> 20) +
            " MB, more than is ever unpacked";
    return false;
  }
  out.resize(static_cast<size_t>(info.size));
  std::atomic<size_t> bad{parts.size()};  // the first part that is damaged
  ge::core::parallel_bands(parts.size(), [&](size_t begin, size_t end) {
    Bench bench;
    for (size_t i = begin; i < end && i < bad.load(); i++) {
      const Part& p = parts[i];
      const std::span<uint8_t> plain = std::span(out).subspan(p.at, p.plain);
      if (unpack_segment(bench, file.subspan(p.file_at, p.coded), plain) && crc_of(plain) == p.crc)
        continue;
      size_t seen = bad.load();
      while (i < seen && !bad.compare_exchange_weak(seen, i)) {
      }
    }
  });
  if (bad.load() < parts.size())
    error = "this .mvdz recording is damaged at part " + std::to_string(bad.load() + 1) + " of " +
            std::to_string(parts.size());
  else if (crc_of(out) != info.crc32)
    error =
        "this .mvdz recording is damaged: its parts do not add up to the match it was made from";
  else
    return true;
  out.clear();
  return false;
}

bool mvdz_pack(std::span<const uint8_t> recording, std::vector<uint8_t>& out, std::string& error) {
  out.clear();
  const std::vector<Cut> cuts = cuts_of(recording);
  std::vector<std::vector<uint8_t>> packed(cuts.size());
  ge::core::parallel_bands(cuts.size(), [&](size_t begin, size_t end) {
    Bench bench;
    for (size_t i = begin; i < end; i++) packed[i] = pack_segment(bench, cuts[i]);
  });
  put_u32(out, kMagic);
  put_u32(out, kMvdzVersion);
  for (const std::vector<uint8_t>& p : packed) {
    if (p.empty()) {
      error = "this recording did not come back the same after packing, so it was left as it is";
      out.clear();
      return false;
    }
    out.insert(out.end(), p.begin(), p.end());
  }
  put_u32(out, 0);
  put_u32(out, crc_of(recording));
  const auto sum = ge::assets::sha256(recording);
  out.insert(out.end(), sum.begin(), sum.end());
  return true;
}

}  // namespace shooters_edge::net
