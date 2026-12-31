// The metadata block's bytes (metadata_block.hpp).
//
// ge:summary The demo metadata block's bytes: its end, its checks, its writing
// ge:keywords demo-metadata metadata-block crc32 little-endian footer
// ge:skill replay
// ge:test tests/replay_metadata_block_test.cpp
#include "replay/metadata_block.hpp"

#include <algorithm>
#include <string_view>

#include "replay/metadata_own.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "vfs/zip.hpp"

namespace ge::replay::metadata {

namespace {

constexpr std::string_view kBegins = "DEMOMETA", kEnds = "DEMOMEND";
constexpr size_t kFoot = 24;     // from the description's end to the block's
constexpr int64_t kAround = 32;  // a block's bytes beside the description's

uint64_t number(std::span<const uint8_t> b) {
  uint64_t v = 0;
  for (size_t i = b.size(); i-- > 0;) v = v << 8 | b[i];
  return v;
}

void put(std::vector<uint8_t>& out, uint64_t v, int bytes) {
  for (int i = 0; i < bytes; i++) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

bool says(std::span<const uint8_t> b, std::string_view word) {
  return std::equal(b.begin(), b.end(), word.begin(), word.end(),
                    [](uint8_t x, char c) { return x == static_cast<uint8_t>(c); });
}

}  // namespace

std::optional<BlockPlace> find_block(std::span<const uint8_t> tail, int64_t size) {
  if (size < kAround || tail.size() < kFoot) return std::nullopt;
  // What follows it: a last record of the format's own.
  size_t after = 0;
  const size_t most = std::min(tail.size(), static_cast<size_t>(kBlockEnd)) - kFoot;
  while (after <= most && !says(tail.subspan(tail.size() - after - 8, 8), kEnds)) after++;
  if (after > most) return std::nullopt;
  const std::span<const uint8_t> end = tail.subspan(tail.size() - after - kFoot, kFoot);
  size -= static_cast<int64_t>(after);
  tail = tail.first(tail.size() - after);
  const uint64_t n = number(end.first(8));
  if (size < kAround || n > static_cast<uint64_t>(size - kAround)) return std::nullopt;
  BlockPlace p;
  p.size = static_cast<int64_t>(n);
  p.at = size - kAround - p.size;
  p.crc = static_cast<uint32_t>(number(end.subspan(8, 4)));
  p.version = static_cast<uint32_t>(number(end.subspan(12, 2)));
  p.bare = after == 0 && number(end.subspan(14, 2)) == 0;
  const int64_t before = size - static_cast<int64_t>(tail.size());
  if (p.at >= before && !says(tail.subspan(static_cast<size_t>(p.at - before), 8), kBegins))
    return std::nullopt;
  return p;
}

bool take_block(std::span<const uint8_t> bytes, Demo& out, std::string& why, int64_t from) {
  why.clear();
  const std::optional<BlockPlace> p = find_block(bytes, from + static_cast<int64_t>(bytes.size()));
  if (!p || p->at < from) return false;
  if (p->version != kBlockVersion) {
    why = "its metadata block is of version " + std::to_string(p->version) +
          ", which this program does not know";
    return false;
  }
  const std::span<const uint8_t> packed =
      bytes.subspan(static_cast<size_t>(p->at - from) + 8, static_cast<size_t>(p->size));
  if (vfs::crc32_of(packed) != p->crc) {
    why = "its metadata block is damaged";
    return false;
  }
  if (unpack_own(packed, out, why)) return true;
  why.insert(0, "its metadata block cannot be read: ");
  return false;
}

std::span<const uint8_t> without_block(std::span<const uint8_t> file) {
  const std::optional<BlockPlace> p = find_block(file, static_cast<int64_t>(file.size()));
  return p && p->bare ? file.first(static_cast<size_t>(p->at)) : file;
}

bool write_block(std::vector<uint8_t>& file, const Demo& demo, std::string& error) {
  if (is_stream(file) || is_series(file)) {
    error = "a .ged keeps its description among its closing words, not in a metadata block";
    return false;
  }
  Demo had;
  std::string why;
  const std::optional<BlockPlace> p = find_block(file, static_cast<int64_t>(file.size()));
  if (p && !p->bare) {
    error =
        "its metadata block is inside a record of the demo's own format, which this program "
        "cannot write";
    return false;
  }
  // A damaged one may go; one of a later version may say more than this program can write again.
  if (p && !take_block(file, had, why)) {
    const std::span<const uint8_t> packed = std::span<const uint8_t>(file).subspan(
        static_cast<size_t>(p->at) + 8, static_cast<size_t>(p->size));
    if (p->version != kBlockVersion || vfs::crc32_of(packed) == p->crc) {
      error = "the metadata in it is left as it is: " + why;
      return false;
    }
  }
  if (p) file.resize(static_cast<size_t>(p->at));
  const std::vector<uint8_t> packed = pack_own(demo);
  file.insert(file.end(), kBegins.begin(), kBegins.end());
  file.insert(file.end(), packed.begin(), packed.end());
  put(file, packed.size(), 8);
  put(file, vfs::crc32_of(packed), 4);
  put(file, kBlockVersion, 2);
  put(file, 0, 2);  // bare
  file.insert(file.end(), kEnds.begin(), kEnds.end());
  return true;
}

}  // namespace ge::replay::metadata
