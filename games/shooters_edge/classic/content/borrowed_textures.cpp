// The player's own textures in a free build of a stock map (borrowed_textures.hpp).
//
// ge:summary Reads the packs' maps' texture records by name and size and copies them into a map
// ge:keywords borrow_textures miptex texture-lump donor-map moving-frames
// ge:skill classic vfs
// ge:test tests/classic_content_borrowed_textures_test.cpp
#include "shooters_edge/classic/content/borrowed_textures.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace ge::classic::content {

namespace {

constexpr size_t kLumps = 15, kHeader = 4 + 8 * kLumps, kTextures = 2;
constexpr size_t kRecord = 40;                      // name[16], width, height, four levels' offsets
constexpr uint32_t kBsp29 = 29, kBsp2 = 844124994;  // "BSP2"
constexpr uint32_t kMostWide = 4096;

uint32_t u32(std::span<const uint8_t> b, size_t at) {
  uint32_t v = 0;
  if (at + 4 <= b.size()) std::memcpy(&v, b.data() + at, 4);
  return v;
}
void put(std::vector<uint8_t>& b, size_t at, uint32_t v) { std::memcpy(b.data() + at, &v, 4); }

struct Texture {
  std::string name;  // lower case
  uint32_t wide = 0, high = 0;
  size_t at = 0;  // the record, in the file
};

// Level `k`'s bytes in a texture's record.
size_t level_bytes(const Texture& t, int k) { return size_t(t.wide >> k) * (t.high >> k); }

// The map's textures whose record and four levels lie inside the file.
std::vector<Texture> textures_of(std::span<const uint8_t> bsp) {
  std::vector<Texture> out;
  if (bsp.size() < kHeader || (u32(bsp, 0) != kBsp29 && u32(bsp, 0) != kBsp2)) return out;
  const size_t lump = u32(bsp, 4 + 8 * kTextures), size = u32(bsp, 8 + 8 * kTextures);
  if (size < 4 || lump > bsp.size() || size > bsp.size() - lump) return out;
  const size_t count = u32(bsp, lump);
  if (count > (size - 4) / 4) return out;
  for (size_t i = 0; i < count; ++i) {
    const uint32_t ofs = u32(bsp, lump + 4 + 4 * i);
    if (ofs > size || size - ofs < kRecord) continue;  // 0xffffffff: a texture the map lacks
    Texture t;
    t.at = lump + ofs;
    const char* n = reinterpret_cast<const char*>(bsp.data() + t.at);
    t.name.assign(n, strnlen(n, 16));
    for (char& c : t.name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    t.wide = u32(bsp, t.at + 16);
    t.high = u32(bsp, t.at + 20);
    if (t.wide == 0 || t.high == 0 || t.wide > kMostWide || t.high > kMostWide) continue;
    bool whole = true;
    for (int k = 0; k < 4; ++k) {
      const size_t from = u32(bsp, t.at + 24 + 4 * size_t(k));
      whole = whole && from >= kRecord && t.at + from + level_bytes(t, k) <= bsp.size();
    }
    if (whole) out.push_back(std::move(t));
  }
  return out;
}

std::span<const uint8_t> level(std::span<const uint8_t> bsp, const Texture& t, int k) {
  return bsp.subspan(t.at + u32(bsp, t.at + 24 + 4 * size_t(k)), level_bytes(t, k));
}

// One texture out of a pack's map: its four levels, one after the other.
struct Lent {
  uint32_t wide = 0, high = 0;
  std::vector<uint8_t> levels;
};

// A moving texture's name ("+0slip", "+aslip") without its frame ("slip"), "" when it is still.
std::string_view moving(std::string_view name) {
  return name.size() > 2 && name[0] == '+' ? name.substr(2) : std::string_view();
}

// The packs' newest copy of a map, whatever loose file lies over it.
std::optional<ge::vfs::FileRef> in_packs(const ge::vfs::SearchPath& sp, const std::string& path) {
  const ge::vfs::FileRef* top = ge::vfs::find(sp, path);
  std::optional<ge::vfs::FileRef> at =
      top != nullptr ? std::optional<ge::vfs::FileRef>(*top) : std::nullopt;
  while (at && sp.sources[at->source].kind == ge::vfs::SourceKind::directory)
    at = ge::vfs::find_below(sp, path, at->source);
  return at;
}

std::vector<std::string> stock_maps() {
  std::vector<std::string> out = {"start", "end"};
  constexpr std::pair<const char*, int> kSets[] = {
      {"dm", 6}, {"e1m", 8}, {"e2m", 7}, {"e3m", 7}, {"e4m", 8}};
  for (const auto& [set, count] : kSets)
    for (int i = 1; i <= count; ++i) out.push_back(set + std::to_string(i));
  return out;
}

// The moving frames of `have`'s textures that only the packs have, as records after the map's own
// textures. The lump is moved to the end of the file; a map with more after its lumps (whose
// offsets count from the file's start) is left without them.
int add_frames(std::vector<uint8_t>& bsp, const std::vector<Texture>& have,
               const std::map<std::string, Lent>& lent) {
  size_t end = kHeader;
  for (size_t i = 0; i < kLumps; ++i)
    end = std::max(end, size_t(u32(bsp, 4 + 8 * i)) + u32(bsp, 8 + 8 * i));
  if (end + 4 <= bsp.size() && std::memcmp(bsp.data() + end, "BSPX", 4) == 0) return 0;
  std::vector<std::pair<const std::string*, const Lent*>> add;
  for (const auto& [name, from] : lent) {
    const std::string_view kind = moving(name);
    if (kind.empty()) continue;
    bool moves = false, held = false;
    for (const Texture& t : have) {
      moves = moves || (moving(t.name) == kind && t.wide == from.wide && t.high == from.high);
      held = held || t.name == name;
    }
    if (moves && !held) add.emplace_back(&name, &from);
  }
  if (add.empty()) return 0;
  const size_t lump = u32(bsp, 4 + 8 * kTextures), size = u32(bsp, 8 + 8 * kTextures);
  const uint32_t count = u32(bsp, lump);
  const std::vector<uint8_t> old(bsp.begin() + static_cast<std::ptrdiff_t>(lump),
                                 bsp.begin() + static_cast<std::ptrdiff_t>(lump + size));
  const size_t grown = 4 * add.size();  // the directory's new entries, before every record
  std::vector<uint8_t> out(old.size() + grown);
  std::copy(old.begin() + 4 + 4 * std::ptrdiff_t(count), old.end(),
            out.begin() + 4 + 4 * std::ptrdiff_t(count) + static_cast<std::ptrdiff_t>(grown));
  put(out, 0, count + static_cast<uint32_t>(add.size()));
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t ofs = u32(old, 4 + 4 * size_t(i));
    put(out, 4 + 4 * size_t(i), ofs == UINT32_MAX ? ofs : ofs + static_cast<uint32_t>(grown));
  }
  for (size_t i = 0; i < add.size(); ++i) {
    while (out.size() % 4 != 0) out.push_back(0);
    const auto& [name, from] = add[i];
    put(out, 4 + 4 * (count + i), static_cast<uint32_t>(out.size()));
    std::vector<uint8_t> record(kRecord);
    std::memcpy(record.data(), name->data(), std::min<size_t>(name->size(), 15));
    put(record, 16, from->wide);
    put(record, 20, from->high);
    const Texture as{.name = {}, .wide = from->wide, .high = from->high};
    size_t at = kRecord;
    for (int k = 0; k < 4; ++k) {
      put(record, 24 + 4 * size_t(k), static_cast<uint32_t>(at));
      at += level_bytes(as, k);
    }
    out.insert(out.end(), record.begin(), record.end());
    out.insert(out.end(), from->levels.begin(), from->levels.end());
  }
  while (bsp.size() % 4 != 0) bsp.push_back(0);
  put(bsp, 4 + 8 * kTextures, static_cast<uint32_t>(bsp.size()));
  put(bsp, 8 + 8 * kTextures, static_cast<uint32_t>(out.size()));
  bsp.insert(bsp.end(), out.begin(), out.end());
  return static_cast<int>(add.size());
}

}  // namespace

bool stock_map(std::string_view name) {
  std::string low(name);
  for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  const std::vector<std::string> all = stock_maps();
  return std::find(all.begin(), all.end(), low) != all.end();
}

int borrow_textures(const ge::vfs::SearchPath& packs, std::string_view name,
                    std::vector<uint8_t>& bsp) {
  if (!stock_map(name)) return 0;
  const std::vector<Texture> have = textures_of(bsp);
  if (have.empty()) return 0;
  std::vector<std::string> from = stock_maps();
  std::string own(name);
  for (char& c : own) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  std::stable_partition(from.begin(), from.end(), [&](const std::string& m) { return m == own; });

  // The packs' pictures of the map's names (one of its size), and of its moving textures' frames.
  std::map<std::string, Lent> lent;
  const auto wants = [&](const Texture& t) {
    if (lent.contains(t.name)) return false;
    const std::string_view kind = moving(t.name);
    return std::any_of(have.begin(), have.end(), [&](const Texture& h) {
      return h.wide == t.wide && h.high == t.high &&
             (h.name == t.name || (!kind.empty() && moving(h.name) == kind));
    });
  };
  const auto lacking = [&] {
    return std::any_of(have.begin(), have.end(),
                       [&](const Texture& h) { return !lent.contains(h.name); });
  };
  for (const std::string& map : from) {
    if (!lacking()) break;
    const std::optional<ge::vfs::FileRef> ref = in_packs(packs, "maps/" + map + ".bsp");
    if (!ref) continue;
    std::vector<uint8_t> store;
    std::span<const uint8_t> bytes = ge::vfs::view(packs, *ref);
    if (bytes.empty() && ge::vfs::read(packs, *ref, &store, nullptr)) bytes = store;
    for (const Texture& t : textures_of(bytes)) {
      if (!wants(t)) continue;
      Lent& l = lent[t.name];
      l.wide = t.wide;
      l.high = t.high;
      for (int k = 0; k < 4; ++k) {
        const std::span<const uint8_t> px = level(bytes, t, k);
        l.levels.insert(l.levels.end(), px.begin(), px.end());
      }
    }
  }

  // Whether it is a free build at all.
  size_t known = 0, alike = 0;
  for (const Texture& t : have) {
    const auto l = lent.find(t.name);
    if (l == lent.end()) continue;
    ++known;
    const std::span<const uint8_t> px = level(bsp, t, 0);
    alike += std::equal(px.begin(), px.end(), l->second.levels.begin()) ? 1 : 0;
  }
  if (known * 5 < have.size() * 4 || alike * 10 > known) return 0;

  int changed = 0;
  for (const Texture& t : have) {
    const auto l = lent.find(t.name);
    if (l == lent.end()) continue;
    size_t at = 0;
    for (int k = 0; k < 4; ++k) {
      const size_t bytes = level_bytes(t, k);
      std::memcpy(bsp.data() + t.at + u32(bsp, t.at + 24 + 4 * size_t(k)),
                  l->second.levels.data() + at, bytes);
      at += bytes;
    }
    ++changed;
  }
  return changed + add_frames(bsp, have, lent);
}

}  // namespace ge::classic::content
