// A bot map's route cache (aas_cache.hpp): read, written, fitted to its bot map, seeded into the
// routes, asked who sees whom.
//
// ge:summary The route cache read and written, fitted by counts and checksums, seeded into routes
// ge:keywords aas route-cache rcd sight-runs floor-point lump-checksum aas_cache_seed
// ge:skill gen3 bots
// ge:test tests/gen3_aas_cache_test.cpp
#include "gen3/aas_cache.hpp"

#include <array>
#include <cstring>

namespace ge::gen3 {

namespace {

constexpr uint32_t kMark = 0x4352454Du;  // "MERC", read low byte first
constexpr int32_t kVersion = 15;
constexpr size_t kHeaderSize = 36;
// A table's fixed part: size, clock, cluster, goal, the goal's centre, its time, the travel bits
// and the writer's three words; after the times, four unused bytes.
constexpr size_t kTableHead = 48, kTableGap = 4;

int32_t i32(const uint8_t* p) {
  return static_cast<int32_t>(static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
                              static_cast<uint32_t>(p[2]) << 16 |
                              static_cast<uint32_t>(p[3]) << 24);
}
float f32(const uint8_t* p) {
  const int32_t bits = i32(p);
  float f = 0;
  std::memcpy(&f, &bits, sizeof f);
  return f;
}
void put32(std::vector<uint8_t>& o, int32_t v) {
  const auto u = static_cast<uint32_t>(v);
  for (int k = 0; k < 4; ++k) o.push_back(static_cast<uint8_t>(u >> (8 * k)));
}
void putf(std::vector<uint8_t>& o, float f) {
  int32_t bits = 0;
  std::memcpy(&bits, &f, sizeof bits);
  put32(o, bits);
}

// A reader over the file that refuses to run past its end, naming the part it was reading.
struct Cursor {
  std::span<const uint8_t> bytes;
  size_t at = 0;
  std::string& error;
  bool ok = true;
  bool need(size_t n, const std::string& what) {
    if (ok && at + n > bytes.size()) {
      ok = false;
      error = "the route cache ends inside " + what + " (" + std::to_string(bytes.size()) +
              " bytes, " + std::to_string(at + n) + " needed)";
    }
    return ok;
  }
  int32_t word() {
    const int32_t v = i32(bytes.data() + at);
    at += 4;
    return v;
  }
  float real() {
    const float v = f32(bytes.data() + at);
    at += 4;
    return v;
  }
};

bool read_table(Cursor& c, size_t starts, const char* kind, size_t record, AasCacheTable& t) {
  const std::string what = std::string(kind) + " table " + std::to_string(record);
  const size_t size = kTableHead + starts * 3 + kTableGap;
  if (!c.need(4, what)) return false;
  const int32_t stored = i32(c.bytes.data() + c.at);
  if (stored != static_cast<int32_t>(size)) {
    c.ok = false;
    c.error = "the route cache's " + what + " says " + std::to_string(stored) + " bytes, but " +
              std::to_string(starts) + " starts make " + std::to_string(size);
    return false;
  }
  if (!c.need(size, what)) return false;
  const size_t from = c.at;
  c.at += 4;
  t.used = c.real();
  t.cluster = c.word();
  t.goal = c.word();
  t.goal_centre.x = c.real();
  t.goal_centre.y = c.real();
  t.goal_centre.z = c.real();
  t.goal_time = c.real();
  t.allowed = c.word();
  c.at = from + kTableHead;  // past the writer's own three words
  t.time.resize(starts);
  for (uint16_t& v : t.time) {
    v = static_cast<uint16_t>(c.bytes[c.at] | c.bytes[c.at + 1] << 8);
    c.at += 2;
  }
  c.at += kTableGap;
  t.first_way.assign(c.bytes.begin() + static_cast<std::ptrdiff_t>(c.at),
                     c.bytes.begin() + static_cast<std::ptrdiff_t>(c.at + starts));
  c.at += starts;
  return true;
}

void write_table(std::vector<uint8_t>& o, const AasCacheTable& t) {
  const size_t starts = t.time.size();
  put32(o, static_cast<int32_t>(kTableHead + starts * 3 + kTableGap));
  putf(o, t.used);
  put32(o, t.cluster);
  put32(o, t.goal);
  putf(o, t.goal_centre.x);
  putf(o, t.goal_centre.y);
  putf(o, t.goal_centre.z);
  putf(o, t.goal_time);
  put32(o, t.allowed);
  for (int k = 0; k < 3; ++k) put32(o, 0);
  for (const uint16_t v : t.time) {
    o.push_back(static_cast<uint8_t>(v));
    o.push_back(static_cast<uint8_t>(v >> 8));
  }
  for (size_t k = 0; k < kTableGap; ++k) o.push_back(0);
  for (size_t k = 0; k < starts; ++k) o.push_back(k < t.first_way.size() ? t.first_way[k] : 0);
}

size_t words_for(int32_t areas) { return (static_cast<size_t>(areas) + 63) / 64; }

bool read_sight(Cursor& c, AasCache& out) {
  out.sight.resize(static_cast<size_t>(out.area_count));
  for (int32_t a = 0; a < out.area_count; ++a) {
    const std::string what = "area " + std::to_string(a) + "'s sight row";
    if (!c.need(4, what)) return false;
    const int32_t length = c.word();
    if (length == 0) continue;
    if (length < 0 || length % 2 != 0 || !c.need(static_cast<size_t>(length), what)) {
      if (c.ok) {
        c.ok = false;
        c.error = "the route cache's " + what + " is " + std::to_string(length) +
                  " bytes, not an even count of value and run pairs";
      }
      return false;
    }
    std::vector<uint64_t>& row = out.sight[static_cast<size_t>(a)];
    row.assign(words_for(out.area_count), 0);
    int64_t j = 0;
    for (int32_t k = 0; k < length; k += 2) {
      const uint8_t value = c.bytes[c.at + static_cast<size_t>(k)];
      const uint8_t run = c.bytes[c.at + static_cast<size_t>(k) + 1];
      if (value > 1 || run == 0 || j + run > out.area_count) {
        c.ok = false;
        c.error = "the route cache's " + what + " has a run of " + std::to_string(run) +
                  " of value " + std::to_string(value) + " at area " + std::to_string(j) +
                  ": a value is 0 or 1, a run 1..255, all runs adding up to " +
                  std::to_string(out.area_count);
        return false;
      }
      for (int r = 0; r < run; ++r, ++j)
        if (value != 0) row[static_cast<size_t>(j) / 64] |= uint64_t{1} << (j % 64);
    }
    if (j != out.area_count) {
      c.ok = false;
      c.error = "the route cache's " + what + " covers " + std::to_string(j) + " areas of " +
                std::to_string(out.area_count);
      return false;
    }
    c.at += static_cast<size_t>(length);
  }
  return true;
}

bool seen(const std::vector<uint64_t>& row, int32_t j) {
  return ((row[static_cast<size_t>(j) / 64] >> (j % 64)) & 1u) != 0;
}

void write_sight(std::vector<uint8_t>& o, const AasCache& cache) {
  for (int32_t a = 0; a < cache.area_count; ++a) {
    const auto at = static_cast<size_t>(a);
    if (at >= cache.sight.size() || cache.sight[at].empty()) {
      put32(o, 0);
      continue;
    }
    const std::vector<uint64_t>& row = cache.sight[at];
    std::vector<uint8_t> runs;
    for (int32_t j = 0; j < cache.area_count;) {
      const bool value = seen(row, j);
      int run = 0;
      while (j < cache.area_count && run < 255 && seen(row, j) == value) ++run, ++j;
      runs.push_back(value ? 1 : 0);
      runs.push_back(static_cast<uint8_t>(run));
    }
    put32(o, static_cast<int32_t>(runs.size()));
    o.insert(o.end(), runs.begin(), runs.end());
  }
}

// The lump `n` of a bot map's file bytes (its header unmasked first).
std::span<const uint8_t> lump_of(std::span<const uint8_t> file, size_t n) {
  std::array<uint8_t, 8> entry{};
  for (size_t k = 0; k < 8; ++k) {
    const size_t pos = 12 + n * 8 + k;  // the mask counts from the 9th byte
    entry[k] = static_cast<uint8_t>(file[pos] ^ static_cast<uint8_t>((pos - 8) * 119));
  }
  const auto at = static_cast<size_t>(i32(entry.data()));
  const auto length = static_cast<size_t>(i32(entry.data() + 4));
  return file.subspan(at, length);
}

}  // namespace

uint16_t aas_lump_crc(std::span<const uint8_t> bytes) {
  uint16_t crc = 0xFFFF;
  for (const uint8_t b : bytes) {
    crc = static_cast<uint16_t>(crc ^ (b << 8));
    for (int k = 0; k < 8; ++k)
      crc = static_cast<uint16_t>((crc & 0x8000) != 0 ? (crc << 1) ^ 0x1021 : crc << 1);
  }
  return crc;
}

AasLumpCrcs aas_lump_crcs(const Aas& aas) {
  const std::vector<uint8_t> file = aas_bytes(aas);  // the lumps in the file's order
  constexpr size_t kAreas = 7, kWays = 9, kClusters = 13;
  return {aas_lump_crc(lump_of(file, kAreas)), aas_lump_crc(lump_of(file, kClusters)),
          aas_lump_crc(lump_of(file, kWays))};
}

bool aas_cache_read(std::span<const uint8_t> bytes, AasCache& out, std::string& error) {
  out = AasCache{};
  Cursor c{bytes, 0, error};
  if (!c.need(kHeaderSize, "its header")) return false;
  if (static_cast<uint32_t>(c.word()) != kMark) {
    error = "the file is not a route cache (no MERC mark)";
    return false;
  }
  const int32_t version = c.word();
  if (version != kVersion) {
    error = "the route cache is version " + std::to_string(version) + "; version 15 is read";
    return false;
  }
  out.area_count = c.word();
  out.cluster_count = c.word();
  out.area_crc = static_cast<uint16_t>(c.word());
  out.cluster_crc = static_cast<uint16_t>(c.word());
  out.way_crc = static_cast<uint16_t>(c.word());
  const int32_t portal_tables = c.word(), area_tables = c.word();
  if (out.area_count < 1 || out.cluster_count < 1 || portal_tables < 0 || area_tables < 0) {
    error = "the route cache's header counts " + std::to_string(out.area_count) + " areas, " +
            std::to_string(out.cluster_count) + " clusters, " + std::to_string(portal_tables) +
            " portal and " + std::to_string(area_tables) + " area tables";
    return false;
  }
  // A portal table's starts are its own size's: its size word says how many.
  out.portal_tables.resize(static_cast<size_t>(portal_tables));
  for (size_t i = 0; i < out.portal_tables.size(); ++i) {
    if (!c.need(4, "portal table " + std::to_string(i))) return false;
    const int32_t size = i32(bytes.data() + c.at);
    const int64_t starts = (int64_t{size} - static_cast<int64_t>(kTableHead + kTableGap)) / 3;
    if (starts < 0) {
      error = "the route cache's portal table " + std::to_string(i) + " says " +
              std::to_string(size) + " bytes, under a table's fixed part";
      return false;
    }
    if (!read_table(c, static_cast<size_t>(starts), "portal", i, out.portal_tables[i]))
      return false;
  }
  // An area table's starts are its cluster's way areas; the size word must agree.
  out.area_tables.resize(static_cast<size_t>(area_tables));
  for (size_t i = 0; i < out.area_tables.size(); ++i) {
    if (!c.need(4, "area table " + std::to_string(i))) return false;
    const int32_t size = i32(bytes.data() + c.at);
    const int64_t starts = (int64_t{size} - static_cast<int64_t>(kTableHead + kTableGap)) / 3;
    if (starts < 0 || !read_table(c, static_cast<size_t>(starts), "area", i, out.area_tables[i])) {
      if (c.ok) error = "the route cache's area table " + std::to_string(i) + " is too short";
      return false;
    }
  }
  if (!read_sight(c, out)) return false;
  if (!c.need(static_cast<size_t>(out.area_count) * 12, "the floor points")) return false;
  out.floor.resize(static_cast<size_t>(out.area_count));
  for (sh::Vec3f& p : out.floor) {
    p.x = c.real();
    p.y = c.real();
    p.z = c.real();
  }
  if (c.at != bytes.size()) {
    error = "the route cache has " + std::to_string(bytes.size() - c.at) +
            " bytes after its floor points";
    return false;
  }
  return true;
}

std::vector<uint8_t> aas_cache_bytes(const AasCache& cache) {
  std::vector<uint8_t> o;
  put32(o, static_cast<int32_t>(kMark));
  put32(o, kVersion);
  put32(o, cache.area_count);
  put32(o, cache.cluster_count);
  put32(o, cache.area_crc);
  put32(o, cache.cluster_crc);
  put32(o, cache.way_crc);
  put32(o, static_cast<int32_t>(cache.portal_tables.size()));
  put32(o, static_cast<int32_t>(cache.area_tables.size()));
  for (const AasCacheTable& t : cache.portal_tables) write_table(o, t);
  for (const AasCacheTable& t : cache.area_tables) write_table(o, t);
  write_sight(o, cache);
  for (int32_t a = 0; a < cache.area_count; ++a) {
    const auto at = static_cast<size_t>(a);
    const sh::Vec3f p = at < cache.floor.size() ? cache.floor[at] : sh::Vec3f{};
    putf(o, p.x);
    putf(o, p.y);
    putf(o, p.z);
  }
  return o;
}

bool aas_cache_fits(const AasCache& cache, const Aas& aas, bool checksums, std::string& why) {
  if (cache.area_count != static_cast<int32_t>(aas.areas.size()) ||
      cache.cluster_count != static_cast<int32_t>(aas.clusters.size())) {
    why = "the route cache counts " + std::to_string(cache.area_count) + " areas and " +
          std::to_string(cache.cluster_count) + " clusters; the bot map has " +
          std::to_string(aas.areas.size()) + " and " + std::to_string(aas.clusters.size());
    return false;
  }
  const auto portals = aas.portals.size();
  for (size_t i = 0; i < cache.portal_tables.size(); ++i) {
    const AasCacheTable& t = cache.portal_tables[i];
    if (t.time.size() != portals || t.goal <= 0 || t.goal >= cache.area_count) {
      why = "the route cache's portal table " + std::to_string(i) + " has " +
            std::to_string(t.time.size()) + " starts for goal " + std::to_string(t.goal) +
            "; the bot map has " + std::to_string(portals) + " portals";
      return false;
    }
  }
  for (size_t i = 0; i < cache.area_tables.size(); ++i) {
    const AasCacheTable& t = cache.area_tables[i];
    const bool in_map =
        t.cluster > 0 && t.cluster < cache.cluster_count && t.goal > 0 && t.goal < cache.area_count;
    if (!in_map ||
        t.time.size() !=
            static_cast<size_t>(aas.clusters[static_cast<size_t>(t.cluster)].way_area_count)) {
      why = "the route cache's area table " + std::to_string(i) + " (cluster " +
            std::to_string(t.cluster) + ", goal " + std::to_string(t.goal) + ") does not match " +
            "the bot map's cluster";
      return false;
    }
  }
  if (checksums) {
    const AasLumpCrcs crc = aas_lump_crcs(aas);
    if (crc.areas != cache.area_crc || crc.clusters != cache.cluster_crc ||
        crc.ways != cache.way_crc) {
      why = "the route cache's lump checksums do not match the bot map's areas, clusters and ways";
      return false;
    }
  }
  return true;
}

void aas_cache_seed(AasRoutes& routes, const AasCache& cache) {
  const auto table_of = [](const AasCacheTable& c) {
    AasTable t;
    t.time = c.time;
    t.way.assign(c.first_way.begin(), c.first_way.end());
    return t;
  };
  for (const AasCacheTable& c : cache.area_tables)
    routes.area_tables[{c.cluster, c.goal, c.allowed}] = table_of(c);
  for (const AasCacheTable& c : cache.portal_tables)
    routes.portal_tables[{c.goal, c.allowed}] = table_of(c);
}

bool aas_cache_sees(const AasCache& cache, int32_t from, int32_t to) {
  if (from < 0 || to < 0 || from >= cache.area_count || to >= cache.area_count) return false;
  const std::vector<uint64_t>& row = cache.sight[static_cast<size_t>(from)];
  return !row.empty() && seen(row, to);
}

}  // namespace ge::gen3
