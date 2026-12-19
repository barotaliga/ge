// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The bot map (aas.hpp): the file read lump by lump and checked, written back,
// and a point's area.
//
// ge:summary The bot map read, checked and written; the area a point is in
// ge:keywords aas bot-map lumps checked-read aas_read aas_bytes aas_area_at
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/aas.hpp"

#include <array>
#include <cstring>
#include <functional>

namespace ge::gen3 {

namespace {

constexpr uint32_t kMark =
    (uint32_t{'S'} << 24) | (uint32_t{'A'} << 16) | (uint32_t{'A'} << 8) | uint32_t{'E'};
constexpr int32_t kOldVersion = 4, kVersion = 5, kSteepVersion = 8;
constexpr int kLumps = 14;
constexpr size_t kTableAt = 12, kHeaderSize = kTableAt + static_cast<size_t>(kLumps) * 8;

// Little-endian numbers in and out.
int32_t i32(const uint8_t* p) {
  return static_cast<int32_t>(uint32_t{p[0]} | uint32_t{p[1]} << 8 | uint32_t{p[2]} << 16 |
                              uint32_t{p[3]} << 24);
}
float f32(const uint8_t* p) {
  const uint32_t bits = static_cast<uint32_t>(i32(p));
  float f;
  std::memcpy(&f, &bits, sizeof f);
  return f;
}
sh::Vec3f v3(const uint8_t* p) { return {f32(p), f32(p + 4), f32(p + 8)}; }

void put32(std::vector<uint8_t>& out, int32_t v) {
  const auto u = static_cast<uint32_t>(v);
  for (int k = 0; k < 4; ++k) out.push_back(static_cast<uint8_t>(u >> (8 * k)));
}
void putf(std::vector<uint8_t>& out, float f) {
  uint32_t bits;
  std::memcpy(&bits, &f, sizeof bits);
  put32(out, static_cast<int32_t>(bits));
}
void putv(std::vector<uint8_t>& out, sh::Vec3f v) {
  putf(out, v.x);
  putf(out, v.y);
  putf(out, v.z);
}

// Versions 5 and 8 hide the lump table (and the checksum) under a mask, byte by byte from the
// 9th.
void unmask(uint8_t* p, size_t n) {
  for (size_t i = 0; i < n; ++i) p[i] ^= static_cast<uint8_t>(i * 119);
}

// THE LUMPS, in the file's order: each one's name, record size, and how a record is read into
// and written out of the map.
struct Lump {
  const char* name;
  size_t size;
  size_t size8;  // a version 8 record's bytes (the area settings add the ground's steepness)
  std::function<void(Aas&, const uint8_t*)> read;
  std::function<size_t(const Aas&)> count;
  std::function<void(const Aas&, size_t, std::vector<uint8_t>&)> write;
};

template <typename T>
Lump lump(const char* name, size_t size, std::vector<T> Aas::*list,
          std::function<T(const uint8_t*)> from,
          std::function<void(const T&, std::vector<uint8_t>&)> to) {
  return {name,
          size,
          size,
          [list, from](Aas& a, const uint8_t* p) { (a.*list).push_back(from(p)); },
          [list](const Aas& a) { return (a.*list).size(); },
          [list, to](const Aas& a, size_t i, std::vector<uint8_t>& out) { to((a.*list)[i], out); }};
}

// The area settings: seven words, and in version 8 the ground's steepness after them (the map's
// version is known before any lump is read or written).
Lump settings_lump() {
  return {"area settings",
          28,
          32,
          [](Aas& a, const uint8_t* p) {
            AasAreaSettings s{i32(p),      i32(p + 4),  i32(p + 8), i32(p + 12),
                              i32(p + 16), i32(p + 20), i32(p + 24)};
            if (a.version == kSteepVersion) s.steepness = f32(p + 28);
            a.settings.push_back(s);
          },
          [](const Aas& a) { return a.settings.size(); },
          [](const Aas& a, size_t i, std::vector<uint8_t>& o) {
            const AasAreaSettings& s = a.settings[i];
            for (const int32_t v : {s.contents, s.flags, s.presence, s.cluster, s.cluster_area,
                                    s.way_count, s.first_way})
              put32(o, v);
            if (a.version == kSteepVersion) putf(o, s.steepness);
          }};
}

const std::array<Lump, kLumps>& lumps() {
  static const std::array<Lump, kLumps> kAll = {
      lump<AasBox>(
          "presence box", 32, &Aas::boxes,
          [](const uint8_t* p) { return AasBox{i32(p), i32(p + 4), v3(p + 8), v3(p + 20)}; },
          [](const AasBox& b, std::vector<uint8_t>& o) {
            put32(o, b.presence);
            put32(o, b.flags);
            putv(o, b.mins);
            putv(o, b.maxs);
          }),
      lump<sh::Vec3f>(
          "corner", 12, &Aas::corners, [](const uint8_t* p) { return v3(p); },
          [](const sh::Vec3f& v, std::vector<uint8_t>& o) { putv(o, v); }),
      lump<AasPlane>(
          "plane", 20, &Aas::planes,
          [](const uint8_t* p) { return AasPlane{v3(p), f32(p + 12), i32(p + 16)}; },
          [](const AasPlane& pl, std::vector<uint8_t>& o) {
            putv(o, pl.normal);
            putf(o, pl.dist);
            put32(o, pl.type);
          }),
      lump<AasEdge>(
          "edge", 8, &Aas::edges, [](const uint8_t* p) { return AasEdge{{i32(p), i32(p + 4)}}; },
          [](const AasEdge& e, std::vector<uint8_t>& o) {
            put32(o, e.v[0]);
            put32(o, e.v[1]);
          }),
      lump<int32_t>(
          "edge index", 4, &Aas::edge_index, [](const uint8_t* p) { return i32(p); },
          [](const int32_t& v, std::vector<uint8_t>& o) { put32(o, v); }),
      lump<AasFace>(
          "face", 24, &Aas::faces,
          [](const uint8_t* p) {
            return AasFace{i32(p), i32(p + 4), i32(p + 8), i32(p + 12), i32(p + 16), i32(p + 20)};
          },
          [](const AasFace& f, std::vector<uint8_t>& o) {
            for (const int32_t v : {f.plane, f.flags, f.edge_count, f.first_edge, f.front, f.back})
              put32(o, v);
          }),
      lump<int32_t>(
          "face index", 4, &Aas::face_index, [](const uint8_t* p) { return i32(p); },
          [](const int32_t& v, std::vector<uint8_t>& o) { put32(o, v); }),
      lump<AasArea>(
          "area", 48, &Aas::areas,
          [](const uint8_t* p) {
            return AasArea{i32(p), i32(p + 4), i32(p + 8), v3(p + 12), v3(p + 24), v3(p + 36)};
          },
          [](const AasArea& a, std::vector<uint8_t>& o) {
            put32(o, a.number);
            put32(o, a.face_count);
            put32(o, a.first_face);
            putv(o, a.mins);
            putv(o, a.maxs);
            putv(o, a.center);
          }),
      settings_lump(),
      lump<AasWay>(
          "way", 44, &Aas::ways,
          [](const uint8_t* p) {
            return AasWay{i32(p),
                          i32(p + 4),
                          i32(p + 8),
                          v3(p + 12),
                          v3(p + 24),
                          i32(p + 36),
                          static_cast<uint16_t>(p[40] | p[41] << 8)};
          },
          [](const AasWay& w, std::vector<uint8_t>& o) {
            put32(o, w.area);
            put32(o, w.face);
            put32(o, w.edge);
            putv(o, w.start);
            putv(o, w.end);
            put32(o, w.kind);
            o.push_back(static_cast<uint8_t>(w.time));
            o.push_back(static_cast<uint8_t>(w.time >> 8));
            o.push_back(0);
            o.push_back(0);
          }),
      lump<AasNode>(
          "node", 12, &Aas::nodes,
          [](const uint8_t* p) { return AasNode{i32(p), {i32(p + 4), i32(p + 8)}}; },
          [](const AasNode& n, std::vector<uint8_t>& o) {
            put32(o, n.plane);
            put32(o, n.child[0]);
            put32(o, n.child[1]);
          }),
      lump<AasPortal>(
          "portal", 20, &Aas::portals,
          [](const uint8_t* p) {
            return AasPortal{i32(p), i32(p + 4), i32(p + 8), {i32(p + 12), i32(p + 16)}};
          },
          [](const AasPortal& pt, std::vector<uint8_t>& o) {
            for (const int32_t v :
                 {pt.area, pt.front, pt.back, pt.cluster_area[0], pt.cluster_area[1]})
              put32(o, v);
          }),
      lump<int32_t>(
          "portal index", 4, &Aas::portal_index, [](const uint8_t* p) { return i32(p); },
          [](const int32_t& v, std::vector<uint8_t>& o) { put32(o, v); }),
      lump<AasCluster>(
          "cluster", 16, &Aas::clusters,
          [](const uint8_t* p) { return AasCluster{i32(p), i32(p + 4), i32(p + 8), i32(p + 12)}; },
          [](const AasCluster& c, std::vector<uint8_t>& o) {
            for (const int32_t v : {c.area_count, c.way_area_count, c.portal_count, c.first_portal})
              put32(o, v);
          }),
  };
  return kAll;
}

// THE CHECKS: every number that points into a list points inside it.
struct Check {
  std::string& error;
  bool ok = true;
  // `value` in [lo, hi), or the record named.
  void within(int64_t value, int64_t lo, int64_t hi, const char* what, size_t record,
              const char* into) {
    if (!ok || (value >= lo && value < hi)) return;
    ok = false;
    error = std::string("the bot map's ") + what + " " + std::to_string(record) + " points at " +
            into + " " + std::to_string(value) + ", outside 0.." + std::to_string(hi - 1);
  }
  // A run [first, first + count) inside a list of `size`.
  void run(int64_t first, int64_t count, size_t size, const char* what, size_t record,
           const char* into) {
    if (!ok) return;
    if (first < 0 || count < 0 || first + count > static_cast<int64_t>(size)) {
      ok = false;
      error = std::string("the bot map's ") + what + " " + std::to_string(record) + " runs " +
              std::to_string(count) + " " + into + " from " + std::to_string(first) +
              ", past the end (" + std::to_string(size) + ")";
    }
  }
};

int64_t size_of(size_t n) { return static_cast<int64_t>(n); }
int64_t magnitude(int32_t v) { return v < 0 ? -int64_t{v} : int64_t{v}; }

bool checked(const Aas& a, std::string& error) {
  Check c{error};
  const int64_t corners = size_of(a.corners.size()), edges = size_of(a.edges.size()),
                faces = size_of(a.faces.size()), planes = size_of(a.planes.size()),
                areas = size_of(a.areas.size()), nodes = size_of(a.nodes.size()),
                portals = size_of(a.portals.size()), clusters = size_of(a.clusters.size());
  for (size_t i = 0; i < a.edges.size(); ++i)
    for (const int32_t v : a.edges[i].v) c.within(v, 0, corners, "edge", i, "corner");
  for (size_t i = 0; i < a.edge_index.size(); ++i)
    c.within(magnitude(a.edge_index[i]), 0, edges, "edge index entry", i, "edge");
  for (size_t i = 0; i < a.faces.size(); ++i) {
    const AasFace& f = a.faces[i];
    c.within(f.plane, 0, planes, "face", i, "plane");
    c.run(f.first_edge, f.edge_count, a.edge_index.size(), "face", i, "edges");
    c.within(f.front, 0, areas, "face", i, "area");
    c.within(f.back, 0, areas, "face", i, "area");
  }
  for (size_t i = 0; i < a.face_index.size(); ++i)
    c.within(magnitude(a.face_index[i]), 0, faces, "face index entry", i, "face");
  for (size_t i = 0; i < a.areas.size(); ++i)
    c.run(a.areas[i].first_face, a.areas[i].face_count, a.face_index.size(), "area", i, "faces");
  if (c.ok && a.settings.size() != a.areas.size()) {
    error = "the bot map has " + std::to_string(a.areas.size()) + " areas but settings for " +
            std::to_string(a.settings.size());
    return false;
  }
  for (size_t i = 0; i < a.settings.size(); ++i) {
    const AasAreaSettings& s = a.settings[i];
    c.run(s.first_way, s.way_count, a.ways.size(), "area", i, "ways");
    if (s.cluster < 0)
      c.within(-int64_t{s.cluster}, 0, portals, "area", i, "portal");
    else
      c.within(s.cluster, 0, clusters, "area", i, "cluster");
  }
  for (size_t i = 0; i < a.ways.size(); ++i) {
    // A way's face and edge are not checked: some kinds of way keep other numbers there (a
    // mover's model, a bobbing platform's packed travel), and a trimmed map keeps no faces.
    c.within(a.ways[i].area, 0, areas, "way", i, "area");
  }
  for (size_t i = 0; i < a.nodes.size(); ++i) {
    c.within(a.nodes[i].plane, 0, planes, "node", i, "plane");
    for (const int32_t child : a.nodes[i].child) {
      if (child >= 0)
        c.within(child, 0, nodes, "node", i, "node");
      else
        c.within(-int64_t{child}, 0, areas, "node", i, "area");
    }
  }
  for (size_t i = 0; i < a.portals.size(); ++i) {
    c.within(a.portals[i].area, 0, areas, "portal", i, "area");
    c.within(a.portals[i].front, 0, clusters, "portal", i, "cluster");
    c.within(a.portals[i].back, 0, clusters, "portal", i, "cluster");
  }
  for (size_t i = 0; i < a.portal_index.size(); ++i)
    c.within(a.portal_index[i], 0, portals, "portal index entry", i, "portal");
  for (size_t i = 0; i < a.clusters.size(); ++i)
    c.run(a.clusters[i].first_portal, a.clusters[i].portal_count, a.portal_index.size(), "cluster",
          i, "portals");
  return c.ok;
}

}  // namespace

bool aas_read(std::span<const uint8_t> bytes, Aas& out, std::string& error) {
  out = Aas{};
  if (bytes.size() < kHeaderSize) {
    error = "the bot map is " + std::to_string(bytes.size()) + " bytes, shorter than its header";
    return false;
  }
  if (static_cast<uint32_t>(i32(bytes.data())) != kMark) {
    error = "the file is not a bot map (no EAAS mark)";
    return false;
  }
  const int32_t version = i32(bytes.data() + 4);
  if (version != kOldVersion && version != kVersion && version != kSteepVersion) {
    error = "the bot map is version " + std::to_string(version) + "; versions 4, 5 and 8 are read";
    return false;
  }
  std::array<uint8_t, kHeaderSize> header;
  std::memcpy(header.data(), bytes.data(), kHeaderSize);
  if (version != kOldVersion) unmask(header.data() + 8, kHeaderSize - 8);
  out.version = version;
  out.map_checksum = i32(header.data() + 8);
  for (int l = 0; l < kLumps; ++l) {
    const Lump& kind = lumps()[static_cast<size_t>(l)];
    const int64_t at = i32(header.data() + kTableAt + static_cast<size_t>(l) * 8);
    const int64_t length = i32(header.data() + kTableAt + static_cast<size_t>(l) * 8 + 4);
    if (at < 0 || length < 0 || at + length > size_of(bytes.size())) {
      error = std::string("the bot map's ") + kind.name + " lump (" + std::to_string(length) +
              " bytes at " + std::to_string(at) + ") lies outside the file's " +
              std::to_string(bytes.size()) + " bytes";
      return false;
    }
    const auto size = static_cast<int64_t>(version == kSteepVersion ? kind.size8 : kind.size);
    if (length % size != 0) {
      error = std::string("the bot map's ") + kind.name + " lump is " + std::to_string(length) +
              " bytes, not a whole number of " + std::to_string(size) + "-byte records";
      return false;
    }
    for (int64_t p = at; p < at + length; p += size) kind.read(out, bytes.data() + p);
  }
  // A trimmed bot map keeps only the corners, edges and faces its ways need, and may keep none:
  // each list's first entry is the empty one the others point at for "none", so it stands in.
  if (out.corners.empty()) out.corners.emplace_back();
  if (out.edges.empty()) out.edges.emplace_back();
  if (out.edge_index.empty()) out.edge_index.push_back(0);
  if (out.faces.empty()) out.faces.emplace_back();
  if (out.face_index.empty()) out.face_index.push_back(0);
  return checked(out, error);
}

std::vector<uint8_t> aas_bytes(const Aas& aas) {
  std::vector<uint8_t> body;
  std::vector<uint8_t> header;
  put32(header, static_cast<int32_t>(kMark));
  put32(header, aas.version == kSteepVersion ? kSteepVersion : kVersion);
  put32(header, aas.map_checksum);
  for (const Lump& kind : lumps()) {
    put32(header, static_cast<int32_t>(kHeaderSize + body.size()));
    const size_t before = body.size();
    for (size_t i = 0; i < kind.count(aas); ++i) kind.write(aas, i, body);
    put32(header, static_cast<int32_t>(body.size() - before));
  }
  unmask(header.data() + 8, header.size() - 8);
  header.insert(header.end(), body.begin(), body.end());
  return header;
}

AasMarks aas_marks(int32_t version) {
  if (version == kSteepVersion) return {kAas8Mover, kAas8DoNotEnterLarge, 0, 0, 0};
  return {kAasMover, 0, kAasNotRed, kAasNotBlue, kAasBridge};
}

int32_t aas_area_at(const Aas& aas, sh::Vec3f point) {
  // Node 0 stands for solid, so the walk starts at node 1.
  int32_t at = 1;
  while (at > 0 && at < static_cast<int32_t>(aas.nodes.size())) {
    const AasNode& node = aas.nodes[static_cast<size_t>(at)];
    const AasPlane& plane = aas.planes[static_cast<size_t>(node.plane)];
    const float side = sh::dot(point, plane.normal) - plane.dist;
    at = node.child[side > 0 ? 0 : 1];
  }
  return at < 0 ? -at : 0;
}

}  // namespace ge::gen3
