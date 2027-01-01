// The library's index as bytes and back. One function names the fields for both ways, so they
// cannot part.
//
// ge:summary The recordings library's index written and read, every length checked
// ge:keywords recordings demo index bytes varint checksum damaged
// ge:skill replay
// ge:test tests/replay_library_test.cpp
#include "replay/library_index.hpp"

#include <string>

#include "save/fields.hpp"

namespace ge::replay {

namespace {

constexpr uint32_t kMark = 0x42494c52;  // "RLIB"

using save::field;
using save::many;

template <class Io, class Kept>
void every_field(Io& io, Kept& k, uint64_t version) {
  auto& f = k.facts;
  field(io, f.path);
  field(io, f.name);
  field(io, f.bytes);
  field(io, f.written_s);
  field(io, k.stamp);
  if (version > 1) field(io, k.beside);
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
  if (version > 2) {
    field(io, f.event);
    field(io, f.folder);
  }
}

}  // namespace

std::vector<uint8_t> write_library_index(std::string_view reader,
                                         std::span<const KeptRecording* const> kept) {
  save::FieldOut out;
  out.whole(kMark);
  out.whole(kLibraryIndexVersion);
  out.text(reader);
  out.whole(kept.size());
  for (const KeptRecording* k : kept) every_field(out, *k, kLibraryIndexVersion);
  out.seal();
  return std::move(out.bytes);
}

bool read_library_index(std::span<const uint8_t> bytes, std::string_view reader,
                        std::vector<KeptRecording>& kept) {
  kept.clear();
  save::FieldIn in;
  if (!save::sealed_body(bytes, in.bytes)) return false;
  if (in.whole() != kMark) return false;
  const uint64_t version = in.whole();
  if (version == 0 || version > kLibraryIndexVersion || in.text() != reader) return false;
  kept.resize(in.count());
  for (KeptRecording& k : kept) {
    every_field(in, k, version);
    if (k.facts.read == ReadState::waiting || k.facts.read > ReadState::elsewhere) in.good = false;
    if (!in.good) break;
  }
  if (!in.good) kept.clear();
  return in.good;
}

}  // namespace ge::replay
