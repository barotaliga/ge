// LAB `gen3-formats`: every map, bot map and route cache a set of packs ships, read through the
// kit: each map by the brush reader (its version), each bot map (its version, held to its map's
// checksum), each route cache (held to its bot map by counts and lump checksums), and a sample of
// each cache's area tables against the routes the kit works out itself over the same bot map: the
// share of starts whose time and first way agree, and the largest gap in time.
//
// `--content` is a `.pk3` or a directory of them (read in name order, a later pack's file over an
// earlier one's); with none, the fixture: a version 47 map and a version 8 bot map with its cache,
// built here. `--tables` caps the area tables compared a cache (0: none). The packs stay on the
// player's own disk: the report names files and counts, never their contents.
//
// ge:summary Lab: a game's maps, bot maps and route caches read through the kit, routes compared
// ge:keywords lab gen3 formats bsp v47 aas version-8 route-cache rcd checksum routes compare
// ge:skill gen3 labs
// ge:test tests/gen3_aas_cache_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "brush/md4.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_cache.hpp"
#include "gen3/aas_route.hpp"
#include "lab/lab.hpp"
#include "vfs/zip.hpp"

namespace {

namespace br = ge::brush;
namespace gn = ge::gen3;
namespace lab = ge::lab;
namespace fs = std::filesystem;

std::string lower(std::string s) {
  for (char& c : s) c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return s;
}

bool ends_with(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// The files the lab reads, by lower-case path: maps, bot maps and route caches.
using Files = std::map<std::string, std::vector<uint8_t>>;

bool wanted(const std::string& path) {
  return path.rfind("maps/", 0) == 0 &&
         (ends_with(path, ".bsp") || ends_with(path, ".aas") || ends_with(path, ".rcd"));
}

bool read_file(const fs::path& path, std::vector<uint8_t>& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

bool load(lab::Lab& l, const std::string& content, Files& files) {
  std::vector<fs::path> packs;
  std::error_code ec;
  if (fs::is_directory(content, ec)) {
    for (const auto& e : fs::directory_iterator(content, ec))
      if (e.is_regular_file() && lower(e.path().extension().string()) == ".pk3")
        packs.push_back(e.path());
    std::sort(packs.begin(), packs.end());
  } else {
    packs.emplace_back(content);
  }
  if (packs.empty()) {
    l.fail("gen3-formats: no .pk3 in " + content, "next: point --content at a game's base folder");
    return false;
  }
  for (const fs::path& p : packs) {
    std::vector<uint8_t> bytes;
    ge::vfs::Zip zip;
    std::string error;
    if (!read_file(p, bytes) || !ge::vfs::read_zip(bytes, &zip, &error)) {
      l.fail("gen3-formats: " + p.string() + " does not read as a zip: " + error,
             "next: check the pack is whole");
      return false;
    }
    for (const ge::vfs::ZipEntry& e : zip.entries) {
      const std::string path = lower(e.name);
      if (!wanted(path)) continue;
      std::vector<uint8_t> file;
      if (!ge::vfs::zip_unpack(bytes, e, &file, &error)) {
        l.note("not unpacked: " + e.name + " in " + p.filename().string() + ": " + error);
        continue;
      }
      files[path] = std::move(file);
    }
  }
  return true;
}

// The fixture: the brush fixture map as version 47, and a two-area version 8 bot map with a cache
// that agrees with the kit's own routes.
void fixture(Files& files) {
  std::vector<uint8_t> map;
  std::string error;
  br::write_bsp(br::sample_fixture(), br::Family::v46, &map, &error);
  map[4] = 47;
  gn::Aas a;
  a.version = 8;
  a.map_checksum = static_cast<int32_t>(br::md4_word(map));
  a.corners = {{0, 0, 0}, {0, -64, 0}, {0, 64, 0}};
  a.planes = {{{1, 0, 0}, 0, 0}, {{-1, 0, 0}, 0, 0}};
  a.edges = {{{0, 0}}, {{1, 2}}};
  a.edge_index = {1};
  a.faces = {{}, {0, 0, 1, 0, 2, 1}};
  a.face_index = {1, -1};
  a.areas = {{},
             {1, 1, 1, {-128, -64, 0}, {0, 64, 64}, {-64, 0, 0}},
             {2, 1, 0, {0, -64, 0}, {128, 64, 64}, {64, 0, 0}}};
  a.settings = {{},
                {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 0, 1, 1, 0.1f},
                {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 1, 1, 2}};
  const auto walk = static_cast<int32_t>(gn::Travel::walk);
  a.ways = {
      {}, {2, 1, 1, {-1, 0, 0}, {1, 0, 0}, walk, 20}, {1, -1, 1, {1, 0, 0}, {-1, 0, 0}, walk, 20}};
  a.nodes = {{}, {0, {-2, -1}}};
  a.clusters = {{}, {2, 2, 0, 0}};
  gn::AasCache c;
  c.area_count = 3;
  c.cluster_count = 2;
  const gn::AasLumpCrcs crc = gn::aas_lump_crcs(a);
  c.area_crc = crc.areas, c.cluster_crc = crc.clusters, c.way_crc = crc.ways;
  constexpr int32_t kAllowed = gn::tfl::kWalk | gn::tfl::kAir;
  gn::AasRoutes routes = gn::aas_routes(a);
  for (int32_t goal = 1; goal <= 2; ++goal) {
    gn::AasCacheTable t{1, goal, a.areas[static_cast<size_t>(goal)].center, 1, kAllowed, 0, {}, {}};
    for (int32_t start = 1; start <= 2; ++start) {
      int32_t time = 0, way = 0;
      gn::aas_route(routes, start, nullptr, goal, kAllowed, time, way);
      t.time.push_back(static_cast<uint16_t>(time));
      const int32_t first = a.settings[static_cast<size_t>(start)].first_way;
      t.first_way.push_back(static_cast<uint8_t>(start == goal ? 0 : way - first));
    }
    c.area_tables.push_back(t);
  }
  c.sight = {{}, {0b110}, {0b110}};
  c.floor = {{0, 0, 0}, {-64, 0, 0}, {64, 0, 0}};
  files["maps/fixture.bsp"] = map;
  files["maps/fixture_b0.aas"] = gn::aas_bytes(a);
  files["maps/fixture_b0.rcd"] = gn::aas_cache_bytes(c);
}

std::string stem(const std::string& path) { return path.substr(0, path.rfind('.')); }

// The map a bot map belongs to: its name without the `_b<N>` the game adds per body.
std::string map_of(const std::string& aas_path) {
  std::string s = stem(aas_path);
  const size_t cut = s.rfind("_b");
  if (cut != std::string::npos && cut + 2 < s.size() &&
      s.find_first_not_of("0123456789", cut + 2) == std::string::npos)
    s.resize(cut);
  return s + ".bsp";
}

struct Compared {
  int64_t starts = 0, times = 0, ways = 0;
  int largest_gap = 0;
};

// The cache's area tables (up to `cap`) against the kit's own routes over the same bot map.
void compare(const gn::Aas& a, const gn::AasCache& c, int cap, Compared& out) {
  // Each cluster's areas by their number inside it.
  std::map<std::pair<int32_t, int32_t>, int32_t> area_at;
  for (size_t i = 1; i < a.settings.size(); ++i)
    if (a.settings[i].cluster > 0)
      area_at[{a.settings[i].cluster, a.settings[i].cluster_area}] = static_cast<int32_t>(i);
  gn::AasRoutes routes = gn::aas_routes(a);
  const int tables = std::min<int>(cap, static_cast<int>(c.area_tables.size()));
  for (int n = 0; n < tables; ++n) {
    const gn::AasCacheTable& t = c.area_tables[static_cast<size_t>(n)];
    for (size_t k = 0; k < t.time.size(); ++k) {
      const auto at = area_at.find({t.cluster, static_cast<int32_t>(k)});
      if (at == area_at.end() || t.time[k] == 0) continue;
      int32_t time = 0, way = 0;
      if (!gn::aas_route(routes, at->second, nullptr, t.goal, t.allowed, time, way)) time = 0;
      ++out.starts;
      if (time == t.time[k]) ++out.times;
      const int32_t first = a.settings[static_cast<size_t>(at->second)].first_way;
      if (at->second == t.goal || way - first == t.first_way[k]) ++out.ways;
      out.largest_gap = std::max(out.largest_gap, std::abs(time - static_cast<int>(t.time[k])));
    }
  }
}

void run(lab::Lab& l) {
  Files files;
  const std::string content = l.arg("content");
  if (content.empty())
    fixture(files);
  else if (!load(l, content, files))
    return;
  const int cap = static_cast<int>(l.arg_num("tables"));

  lab::LabTable maps{"maps", {"map", "version", "triangles", "patches", "brushes"}, {}};
  std::map<std::string, uint32_t> checksum;
  int maps_read = 0, maps_total = 0;
  for (const auto& [path, bytes] : files) {
    if (!ends_with(path, ".bsp")) continue;
    ++maps_total;
    br::Map m;
    std::string error;
    if (!br::read_bsp(bytes, &m, &error)) {
      l.note(std::string("map refused: ").append(path).append(": ").append(error));
      continue;
    }
    ++maps_read;
    checksum[path] = br::md4_word(bytes);
    maps.rows.push_back({path, std::to_string(m.version), std::to_string(m.triangles()),
                         std::to_string(m.patches), std::to_string(m.brushes.size())});
  }

  lab::LabTable bots{"bot maps",
                     {"bot map", "version", "areas", "checksum", "cache", "times agree",
                      "ways agree", "largest gap"},
                     {}};
  int aas_read = 0, aas_total = 0, aas_matched = 0, caches_total = 0, caches_fit = 0;
  Compared all;
  for (const auto& [path, bytes] : files) {
    if (!ends_with(path, ".aas")) continue;
    ++aas_total;
    gn::Aas a;
    std::string error;
    if (!gn::aas_read(bytes, a, error)) {
      l.note(std::string("bot map refused: ").append(path).append(": ").append(error));
      continue;
    }
    ++aas_read;
    const auto map = checksum.find(map_of(path));
    const bool matched =
        map != checksum.end() && static_cast<uint32_t>(a.map_checksum) == map->second;
    aas_matched += matched ? 1 : 0;
    std::string cache_said = "none";
    Compared here;
    const auto rcd = files.find(stem(path) + ".rcd");
    if (rcd != files.end()) {
      ++caches_total;
      gn::AasCache c;
      std::string why;
      if (!gn::aas_cache_read(rcd->second, c, why) || !gn::aas_cache_fits(c, a, true, why)) {
        cache_said = "refused";
        l.note("route cache refused: " + rcd->first + ": " + why);
      } else {
        ++caches_fit;
        cache_said = "fits";
        compare(a, c, cap, here);
        all.starts += here.starts, all.times += here.times, all.ways += here.ways;
        all.largest_gap = std::max(all.largest_gap, here.largest_gap);
      }
    }
    const auto share = [&](int64_t n) {
      return here.starts == 0 ? std::string("-") : std::to_string(100 * n / here.starts) + "%";
    };
    bots.rows.push_back({path, std::to_string(a.version), std::to_string(a.areas.size()),
                         matched ? "its map's" : "other", cache_said, share(here.times),
                         share(here.ways), std::to_string(here.largest_gap)});
  }

  l.table(maps);
  l.table(bots);
  l.metric("maps-read", maps_read, "count");
  l.metric("maps", maps_total, "count");
  l.metric("bot-maps-read", aas_read, "count");
  l.metric("bot-maps", aas_total, "count");
  l.metric("bot-maps-matching-their-map", aas_matched, "count");
  l.metric("caches-fitting", caches_fit, "count");
  l.metric("caches", caches_total, "count");
  l.metric("starts-compared", static_cast<double>(all.starts), "count");
  if (all.starts > 0) {
    l.metric("times-agreeing",
             100.0 * static_cast<double>(all.times) / static_cast<double>(all.starts), "%");
    l.metric("ways-agreeing",
             100.0 * static_cast<double>(all.ways) / static_cast<double>(all.starts), "%");
  }
  l.metric("largest-time-gap", all.largest_gap, "count");
  if (maps_read != maps_total || aas_read != aas_total || caches_fit != caches_total)
    l.fail("gen3-formats: " + std::to_string(maps_total - maps_read) + " maps, " +
               std::to_string(aas_total - aas_read) + " bot maps and " +
               std::to_string(caches_total - caches_fit) + " route caches were refused",
           "next: read the notes for each refusal and fix the reader it names");
}

const lab::LabSpec kSpec{
    "gen3-formats",
    lab::LabKind::scenario,
    "plugin:gen3",
    "kits/gen3/aas, aas_cache, aas_route and kits/brush/read (version 47 maps, version 8 bot "
    "maps, route caches)",
    "gen3",
    "Does every map, bot map and route cache a game ships read through the kit, and do the "
    "cache's routes agree with the ones the kit works out?",
    {
        {"content", "", "a .pk3 or a directory of them (none: the fixture)"},
        {"tables", "200", "the area tables compared a route cache (0: none)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
