// The library's index as bytes and back. One function names the fields for both ways, so they
// cannot part.
//
// ge:summary The recordings library's index written and read, every length checked
// ge:keywords recordings demo index bytes varint checksum damaged
// ge:skill replay
// ge:test tests/replay_library_test.cpp
#include "replay/library_index.hpp"

#include <string>
#include <type_traits>

#include "save/xxh64.hpp"

namespace ge::replay {

namespace {

constexpr uint32_t kMark = 0x42494c52;  // "RLIB"
constexpr size_t kSum = 8;

struct Out {
  std::vector<uint8_t> bytes;

  void whole(uint64_t v) {
    for (; v >= 0x80; v >>= 7) bytes.push_back(static_cast<uint8_t>(v | 0x80));
    bytes.push_back(static_cast<uint8_t>(v));
  }
  void signed_whole(int64_t v) {
    whole(static_cast<uint64_t>(v) << 1 ^ static_cast<uint64_t>(v >> 63));
  }
  void text(std::string_view s) {
    whole(s.size());
    bytes.insert(bytes.end(), s.begin(), s.end());
  }
};

struct In {
  std::span<const uint8_t> bytes;
  size_t at = 0;
  bool good = true;

  uint64_t whole() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (at >= bytes.size()) break;
      const uint8_t b = bytes[at++];
      v |= uint64_t{b & 0x7Fu} << shift;
      if (b < 0x80) return v;
    }
    good = false;
    return 0;
  }
  int64_t signed_whole() {
    const uint64_t v = whole();
    return static_cast<int64_t>(v >> 1) ^ -static_cast<int64_t>(v & 1);
  }
  std::string text() {
    const uint64_t n = whole();
    if (n > bytes.size() - at) {
      good = false;
      return "";
    }
    const char* from = reinterpret_cast<const char*>(bytes.data()) + at;
    at += static_cast<size_t>(n);
    return {from, static_cast<size_t>(n)};
  }
  // A list's length: each of its things takes a byte at least.
  size_t count() {
    const uint64_t n = whole();
    if (n > bytes.size() - at) good = false;
    return good ? static_cast<size_t>(n) : 0;
  }
};

template <class T>
void field(Out& io, const T& v) {
  if constexpr (std::is_same_v<T, std::string>)
    io.text(v);
  else if constexpr (std::is_same_v<T, uint64_t>)
    io.whole(v);
  else
    io.signed_whole(static_cast<int64_t>(v));
}
template <class T>
void field(In& io, T& v) {
  if constexpr (std::is_same_v<T, std::string>)
    v = io.text();
  else if constexpr (std::is_same_v<T, uint64_t>)
    v = io.whole();
  else
    v = static_cast<T>(io.signed_whole());
}
template <class T>
void many(Out& io, const std::vector<T>& v) {
  io.whole(v.size());
}
template <class T>
void many(In& io, std::vector<T>& v) {
  v.resize(io.count());
}

template <class Io, class Kept>
void every_field(Io& io, Kept& k) {
  auto& f = k.facts;
  field(io, f.path);
  field(io, f.name);
  field(io, f.bytes);
  field(io, f.written_s);
  field(io, k.stamp);
  field(io, f.read);
  field(io, f.why);
  for (auto* s : {&f.format, &f.game, &f.map, &f.map_title, &f.mode, &f.server, &f.recorder})
    field(io, *s);
  field(io, f.start_s);
  field(io, f.duration_ms);
  field(io, f.teamplay);
  many(io, f.players);
  for (auto& p : f.players) {
    field(io, p.name);
    field(io, p.team);
    for (auto* n : {&p.score, &p.deaths, &p.ping, &p.minutes}) field(io, *n);
    field(io, p.spectator);
    field(io, p.top);
    field(io, p.bottom);
  }
  many(io, f.teams);
  for (auto& t : f.teams) {
    field(io, t.name);
    field(io, t.score);
  }
}

}  // namespace

std::vector<uint8_t> write_library_index(std::string_view reader,
                                         std::span<const KeptRecording* const> kept) {
  Out out;
  out.whole(kMark);
  out.whole(kLibraryIndexVersion);
  out.text(reader);
  out.whole(kept.size());
  for (const KeptRecording* k : kept) every_field(out, *k);
  uint64_t sum = save::xxh64(out.bytes.data(), out.bytes.size());
  for (size_t i = 0; i < kSum; i++, sum >>= 8) out.bytes.push_back(static_cast<uint8_t>(sum));
  return std::move(out.bytes);
}

bool read_library_index(std::span<const uint8_t> bytes, std::string_view reader,
                        std::vector<KeptRecording>& kept) {
  kept.clear();
  if (bytes.size() < kSum) return false;
  In in{bytes.first(bytes.size() - kSum)};
  uint64_t sum = 0;
  for (size_t i = 0; i < kSum; i++) sum |= uint64_t{bytes[in.bytes.size() + i]} << (8 * i);
  if (sum != save::xxh64(in.bytes.data(), in.bytes.size())) return false;
  if (in.whole() != kMark || in.whole() != kLibraryIndexVersion || in.text() != reader)
    return false;
  kept.resize(in.count());
  for (KeptRecording& k : kept) {
    every_field(in, k);
    if (k.facts.read != ReadState::ok && k.facts.read != ReadState::refused) in.good = false;
    if (!in.good) break;
  }
  if (!in.good) kept.clear();
  return in.good;
}

}  // namespace ge::replay
