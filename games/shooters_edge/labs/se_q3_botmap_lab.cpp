// LAB `se-q3-botmap`: A BOT MAP BUILT FROM A MAP FILE (q3/server/q3_botmap_space.hpp, M83c). With
// `--pack` and `--map`, the map is read from the player's pack and its space built: the solids
// grown by the standing and the ducked box, the tree of them, every leaf a box fits. The shipped
// bot map beside the map is the yardstick: each of its areas' middles is looked up in the built
// space, which should hold it open and for the same boxes. The floors of the built space are
// drawn from above, shaded by height (standing in blue, ducked only in violet), the shipped
// areas' middles over them (green where the built space agrees, red where it is solid there,
// amber where it fits other boxes). Without a pack, the brush reader's fixture of rooms is built
// in two families, so the smoke run needs no game data.
//
// ge:summary Lab: a bot map's space built from a map file, set against the shipped bot map
// ge:keywords lab q3 bot-map aas-build botmap se-q3-botmap grown-brushes presence plan-view m83c
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/labs/q3_lab_maps.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_botmap_areas.hpp"
#include "shooters_edge/q3/server/q3_botmap_clusters.hpp"
#include "shooters_edge/q3/server/q3_botmap_space.hpp"
#include "shooters_edge/q3/server/q3_botmap_ways.hpp"
#include "shooters_edge/server/md4.hpp"

namespace {

namespace gl = ge::lab;
namespace br = ge::brush;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;
namespace mapc = ge::brush::mapc;
namespace sh = ge::shooter;

constexpr gl::Rgba kAgree{90, 230, 120, 255}, kSolid{255, 70, 60, 255}, kOther{250, 190, 60, 255};

// A floor of the built space: an open leaf's portal onto a solid one below it.
struct Floor {
  mapc::Winding w;
  int32_t presence = 0;
};

std::vector<Floor> floors_of(const sv::Q3BotSpace& s) {
  std::vector<Floor> out;
  for (const mapc::Portal& p : s.tree.portals) {
    if (p.nodes[0] < 0 || p.nodes[1] < 0) continue;
    const auto front = static_cast<size_t>(p.nodes[0]), back = static_cast<size_t>(p.nodes[1]);
    const double up = s.planes.canonical(p.plane).n[2];
    const bool front_open = s.presence[front] != 0, back_open = s.presence[back] != 0;
    if (front_open && !back_open && up > 0.7) out.push_back({p.w, s.presence[front]});
    if (back_open && !front_open && up < -0.7) out.push_back({p.w, s.presence[back]});
  }
  return out;
}

// Polygons filled over the plan, the highest at each pixel showing, each lit by its height.
struct Fill {
  std::vector<mapc::V3> w;
  gl::Rgba colour;
};
void draw_fills(lb::Plan& plan, const std::vector<Fill>& fills) {
  const int w = plan.picture.width, h = plan.picture.height;
  std::vector<double> top(static_cast<size_t>(w) * static_cast<size_t>(h), -1e18);
  double zlo = 1e18, zhi = -1e18;
  for (const Fill& f : fills)
    for (const mapc::V3& c : f.w) {
      zlo = std::min(zlo, c[2]);
      zhi = std::max(zhi, c[2]);
    }
  const double span = std::max(1.0, zhi - zlo);
  for (const Fill& f : fills) {
    for (size_t t = 1; t + 1 < f.w.size(); ++t) {
      const mapc::V3 &a = f.w[0], &b = f.w[t], &c = f.w[t + 1];
      const double ax = plan.px(a[0]), ay = plan.py(a[1]), bx = plan.px(b[0]), by = plan.py(b[1]),
                   cx = plan.px(c[0]), cy = plan.py(c[1]);
      const double area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
      if (std::fabs(area) < 1e-9) continue;
      const int x0 = std::max(0, static_cast<int>(std::floor(std::min({ax, bx, cx}))));
      const int x1 = std::min(w - 1, static_cast<int>(std::ceil(std::max({ax, bx, cx}))));
      const int y0 = std::max(0, static_cast<int>(std::floor(std::min({ay, by, cy}))));
      const int y1 = std::min(h - 1, static_cast<int>(std::ceil(std::max({ay, by, cy}))));
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
          const double qx = x + 0.5, qy = y + 0.5;
          const double wa = ((bx - qx) * (cy - qy) - (cx - qx) * (by - qy)) / area;
          const double wb = ((cx - qx) * (ay - qy) - (ax - qx) * (cy - qy)) / area;
          const double wc = 1 - wa - wb;
          if (wa < 0 || wb < 0 || wc < 0) continue;
          const double z = wa * a[2] + wb * b[2] + wc * c[2];
          double& at =
              top[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
          if (z <= at) continue;
          at = z;
          const double lit = 0.45 + 0.55 * (z - zlo) / span;
          const auto shade = [lit](uint8_t v) {
            return static_cast<uint8_t>(std::min(255.0, static_cast<double>(v) * lit));
          };
          gl::set_pixel(plan.picture, x, y,
                        {shade(f.colour.r), shade(f.colour.g), shade(f.colour.b), 255});
        }
    }
  }
}

// The built bot map's floor faces, each area in a colour of its own.
std::vector<Fill> area_floors(const sv::Q3Aas& a) {
  std::vector<Fill> out;
  for (size_t f = 1; f < a.faces.size(); ++f) {
    const sv::Q3AasFace& face = a.faces[f];
    if ((face.flags & sv::kQ3AasFaceGround) == 0) continue;
    Fill fill;
    for (int32_t e = 0; e < face.edge_count; ++e) {
      const int32_t signed_edge =
          a.edge_index[static_cast<size_t>(face.first_edge) + static_cast<size_t>(e)];
      const sv::Q3AasEdge& edge = a.edges[static_cast<size_t>(std::abs(signed_edge))];
      const auto& c = a.corners[static_cast<size_t>(edge.v[signed_edge < 0 ? 1 : 0])];
      fill.w.push_back({c.x, c.y, c.z});
    }
    const auto hue = static_cast<uint32_t>(face.front) * 2654435761u;
    fill.colour = {static_cast<uint8_t>(70 + (hue >> 8) % 160),
                   static_cast<uint8_t>(70 + (hue >> 16) % 160),
                   static_cast<uint8_t>(70 + (hue >> 24) % 160), 255};
    out.push_back(std::move(fill));
  }
  return out;
}

// The floors filled over the plan, the highest at each pixel showing, shaded by its height.
void draw_floors(lb::Plan& plan, const std::vector<Floor>& floors) {
  const int w = plan.picture.width, h = plan.picture.height;
  std::vector<double> top(static_cast<size_t>(w) * static_cast<size_t>(h), -1e18);
  double zlo = 1e18, zhi = -1e18;
  for (const Floor& f : floors)
    for (const mapc::V3& c : f.w) {
      zlo = std::min(zlo, c[2]);
      zhi = std::max(zhi, c[2]);
    }
  const double span = std::max(1.0, zhi - zlo);
  for (const Floor& f : floors) {
    const bool standing = (f.presence & sv::kQ3AasPresenceStand) != 0;
    for (size_t t = 1; t + 1 < f.w.size(); ++t) {
      const mapc::V3 &a = f.w[0], &b = f.w[t], &c = f.w[t + 1];
      const double ax = plan.px(a[0]), ay = plan.py(a[1]), bx = plan.px(b[0]), by = plan.py(b[1]),
                   cx = plan.px(c[0]), cy = plan.py(c[1]);
      const double area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
      if (std::fabs(area) < 1e-9) continue;
      const int x0 = std::max(0, static_cast<int>(std::floor(std::min({ax, bx, cx}))));
      const int x1 = std::min(w - 1, static_cast<int>(std::ceil(std::max({ax, bx, cx}))));
      const int y0 = std::max(0, static_cast<int>(std::floor(std::min({ay, by, cy}))));
      const int y1 = std::min(h - 1, static_cast<int>(std::ceil(std::max({ay, by, cy}))));
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
          const double qx = x + 0.5, qy = y + 0.5;
          const double wa = ((bx - qx) * (cy - qy) - (cx - qx) * (by - qy)) / area;
          const double wb = ((cx - qx) * (ay - qy) - (ax - qx) * (cy - qy)) / area;
          const double wc = 1 - wa - wb;
          if (wa < 0 || wb < 0 || wc < 0) continue;
          const double z = wa * a[2] + wb * b[2] + wc * c[2];
          double& at =
              top[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
          if (z <= at) continue;
          at = z;
          const double lit = 0.35 + 0.65 * (z - zlo) / span;
          const auto shade = [lit](double v) {
            return static_cast<uint8_t>(std::min(255.0, v * lit));
          };
          const gl::Rgba colour = standing ? gl::Rgba{shade(90), shade(150), shade(255), 255}
                                           : gl::Rgba{shade(200), shade(110), shade(255), 255};
          gl::set_pixel(plan.picture, x, y, colour);
        }
    }
  }
}

void report_space(gl::Lab& lab, const sv::Q3BotSpace& s, const std::string& shown,
                  const std::string& id) {
  gl::LabTable t{"the space built for " + shown, {"what", "count"}, {}};
  const auto row = [&](const char* what, int64_t n) {
    t.rows.push_back({what, std::to_string(n)});
    lab.metric(id + "." + what, static_cast<double>(n), "count");
  };
  row("solids", s.solids);
  row("patch-facets", s.patches);
  row("marks", s.marks);
  row("bevels", s.bevels);
  row("grown-pieces", s.grown);
  row("tree-nodes", static_cast<int64_t>(s.tree.nodes.size()));
  row("open-leaves", s.open);
  row("standing-leaves", s.standing);
  row("ducked-only-leaves", s.ducked_only);
  row("seeds", s.seeds);
  row("buried-seeds", s.buried_seeds);
  row("open-to-void", s.open_to_void ? 1 : 0);
  row("mended-leaves", s.mended);
  row("flat-leaves", s.flat);
  row("left-out", static_cast<int64_t>(s.warnings.size()));
  for (size_t k = 0; k < s.warnings.size() && k < 10; ++k) lab.note(s.warnings[k]);
  lab.table(t);
}

// The built bot map's counts, beside the shipped one's where there is one.
void report_areas(gl::Lab& lab, const sv::Q3BotAreas& b, const sv::Q3Aas& stored,
                  const sv::Q3Aas* shipped, const std::string& id) {
  int64_t s_grounded = 0, s_ducked = 0, s_floors = 0;
  if (shipped != nullptr) {
    for (size_t a = 1; a < shipped->settings.size(); ++a) {
      s_grounded += (shipped->settings[a].flags & sv::kQ3AasGrounded) != 0;
      s_ducked += shipped->settings[a].presence == sv::kQ3AasPresenceCrouch;
    }
    for (size_t f = 1; f < shipped->faces.size(); ++f)
      s_floors += (shipped->faces[f].flags & sv::kQ3AasFaceGround) != 0;
  }
  gl::LabTable t{
      "the bot map built (" + id + "), beside the shipped one", {"what", "built", "shipped"}, {}};
  const auto row = [&](const char* what, int64_t built, int64_t ship) {
    t.rows.push_back({what, std::to_string(built), shipped ? std::to_string(ship) : "-"});
    lab.metric(id + "." + what, static_cast<double>(built), "count");
  };
  const auto size_of = [](size_t n) { return static_cast<int64_t>(n) - 1; };
  row("leaves", b.leaves, 0);
  row("floor-cuts", b.cuts, 0);
  row("joins", b.joins, 0);
  row("face-joins", b.face_joins, 0);
  row("tiny-faces", b.tiny, 0);
  row("areas", b.areas, shipped ? size_of(shipped->areas.size()) : 0);
  row("grounded", b.grounded, s_grounded);
  row("ducked-only", b.ducked_only, s_ducked);
  row("faces", b.faces, shipped ? size_of(shipped->faces.size()) : 0);
  row("floor-faces", b.floors, s_floors);
  row("nodes", size_of(stored.nodes.size()), shipped ? size_of(shipped->nodes.size()) : 0);
  row("bytes", static_cast<int64_t>(sv::q3_aas_bytes(stored).size()), 0);
  lab.table(t);
}

// The ways' kinds the lab names, with a colour each on the ways' picture.
struct WayKind {
  const char* name;
  sv::Q3Travel kind;
  gl::Rgba colour;
};
constexpr WayKind kWayKinds[] = {
    {"walk", sv::Q3Travel::walk, {150, 150, 150, 255}},
    {"barrier-jump", sv::Q3Travel::barrier_jump, {250, 200, 60, 255}},
    {"jump", sv::Q3Travel::jump, {240, 96, 80, 255}},
    {"walk-off-ledge", sv::Q3Travel::walk_off_ledge, {80, 160, 250, 255}},
    {"swim", sv::Q3Travel::swim, {90, 220, 220, 255}},
    {"water-jump", sv::Q3Travel::water_jump, {120, 220, 130, 255}},
    {"ladder", sv::Q3Travel::ladder, {200, 200, 200, 255}},
    {"teleport", sv::Q3Travel::teleport, {220, 120, 240, 255}},
    {"jump-pad", sv::Q3Travel::jump_pad, {250, 150, 60, 255}},
    {"elevator", sv::Q3Travel::elevator, {200, 160, 120, 255}},
    {"func-bob", sv::Q3Travel::func_bob, {160, 120, 200, 255}},
    {"rocket-jump", sv::Q3Travel::rocket_jump, {255, 60, 160, 255}},
};

// The ways built, by kind, beside the shipped bot map's.
void report_ways(gl::Lab& lab, const sv::Q3BotWays& b, const sv::Q3Aas* shipped,
                 const std::string& id) {
  std::array<int64_t, sv::kQ3TravelKinds> ship{};
  int64_t ship_areas = 0;
  if (shipped != nullptr) {
    for (size_t w = 1; w < shipped->ways.size(); ++w)
      ++ship[static_cast<size_t>(sv::q3_travel_of(shipped->ways[w]))];
    for (size_t a = 1; a < shipped->settings.size(); ++a)
      ship_areas += shipped->settings[a].way_count > 0;
  }
  gl::LabTable t{"the ways built (" + id + "), by kind, beside the shipped ones",
                 {"kind", "built", "shipped"},
                 {}};
  const auto row = [&](const std::string& what, int64_t made, int64_t had) {
    t.rows.push_back({what, std::to_string(made), shipped ? std::to_string(had) : "-"});
    lab.metric(id + "." + what, static_cast<double>(made), "count");
  };
  for (const WayKind& k : kWayKinds)
    row(k.name, b.by_kind[static_cast<size_t>(k.kind)], ship[static_cast<size_t>(k.kind)]);
  row("ways", b.ways, shipped ? static_cast<int64_t>(shipped->ways.size()) - 1 : 0);
  row("way-areas", b.way_areas, ship_areas);
  row("pairs", b.pairs, 0);
  row("foresights", b.foresights, 0);
  lab.table(t);
}

// The routing's clusters built, beside the shipped bot map's.
void report_clusters(gl::Lab& lab, const sv::Q3BotClusters& b, const sv::Q3Aas* shipped,
                     const std::string& id) {
  int64_t ship_largest = 0;
  if (shipped != nullptr)
    for (size_t c = 1; c < shipped->clusters.size(); ++c)
      ship_largest = std::max<int64_t>(ship_largest, shipped->clusters[c].way_area_count);
  gl::LabTable t{"the routing's clusters built (" + id + ") beside the shipped ones",
                 {"what", "built", "shipped"},
                 {}};
  const auto row = [&](const std::string& what, int64_t made, int64_t had, bool both) {
    t.rows.push_back({what, std::to_string(made), shipped && both ? std::to_string(had) : "-"});
    lab.metric(id + "." + what, static_cast<double>(made), "count");
  };
  row("clusters", b.clusters, shipped ? static_cast<int64_t>(shipped->clusters.size()) - 1 : 0,
      true);
  row("portals", b.portals, shipped ? static_cast<int64_t>(shipped->portals.size()) - 1 : 0, true);
  row("doorways-found", b.doorways, 0, false);
  row("doorways-given-back", b.given_back, 0, false);
  row("largest-cluster", b.largest, ship_largest, true);
  row("table-cost", b.cost, shipped ? sv::q3_botmap_cluster_cost(*shipped) : 0, true);
  lab.table(t);
}

// The floor areas, each in its cluster's colour; doorways white.
std::vector<Fill> cluster_floors(const sv::Q3Aas& a) {
  std::vector<Fill> out = area_floors(a);
  size_t k = 0;
  for (size_t f = 1; f < a.faces.size(); ++f) {
    const sv::Q3AasFace& face = a.faces[f];
    if ((face.flags & sv::kQ3AasFaceGround) == 0) continue;
    const int32_t c = a.settings[static_cast<size_t>(face.front)].cluster;
    const auto hue = static_cast<uint32_t>(c) * 2654435761u;
    out[k++].colour = c < 0 ? gl::Rgba{255, 255, 255, 255}
                            : gl::Rgba{static_cast<uint8_t>(60 + (hue >> 8) % 170),
                                       static_cast<uint8_t>(60 + (hue >> 16) % 170),
                                       static_cast<uint8_t>(60 + (hue >> 24) % 170), 255};
  }
  return out;
}

// Each way drawn from its start to its end over the floors, in its kind's colour.
void draw_ways(lb::Plan& plan, const sv::Q3Aas& a) {
  for (size_t w = 1; w < a.ways.size(); ++w) {
    const sv::Q3AasWay& way = a.ways[w];
    gl::Rgba colour{255, 255, 255, 255};
    for (const WayKind& k : kWayKinds)
      if (k.kind == sv::q3_travel_of(way)) colour = k.colour;
    if (sv::q3_travel_of(way) == sv::Q3Travel::walk) continue;
    gl::draw_line(plan.picture, plan.px(way.start.x), plan.py(way.start.y), plan.px(way.end.x),
                  plan.py(way.end.y), colour);
    gl::fill_disc(plan.picture, plan.px(way.end.x), plan.py(way.end.y), 1.5, colour);
  }
}

// Built from the fixture of rooms in one family: the smoke run.
void fixture_run(gl::Lab& lab, br::Family family, const char* id) {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  if (!br::write_bsp(br::sample_fixture(), family, &bytes, &error) ||
      !br::read_bsp(bytes, &map, &error)) {
    lab.fail(std::string("the fixture of rooms does not write and read as ") + id + ": " + error,
             "next: run tests/brush_read_test.cpp. Skill: brush.");
    return;
  }
  sv::Q3BotSpace space;
  if (!sv::q3_botmap_space(map, space, error)) {
    lab.fail(std::string("no space is built for the fixture as ") + id + ": " + error,
             "next: read q3_botmap_space (q3/server/q3_botmap_space.cpp). Skill: bots.");
    return;
  }
  report_space(lab, space, std::string("the fixture of rooms as ") + id, id);
  sv::Q3BotAreas built;
  sv::Q3Aas stored;
  if (!sv::q3_botmap_areas(space, 0, built, error) ||
      !sv::q3_aas_read(sv::q3_aas_bytes(built.aas), stored, error)) {
    lab.fail(
        std::string("no bot map is built and read back for the fixture as ") + id + ": " + error,
        "next: read q3_botmap_areas (q3/server/q3_botmap_areas.cpp). Skill: bots.");
    return;
  }
  report_areas(lab, built, stored, nullptr, std::string(id) + ".areas");
  sv::Q3BotWays ways;
  sv::q3_botmap_ways(stored, map, sv::q3_bot_settings(), sv::q3_bot_blast_gear(), ways);
  report_ways(lab, ways, nullptr, std::string(id) + ".ways");
  report_clusters(lab, ways.clusters, nullptr, std::string(id) + ".clusters");
}

// `--probe=x y z;...`: the area at each point in the built bot map and the shipped one, what it
// holds, and the ways into and out of it by kind: where bots die, this says how they got there.
void report_probes(gl::Lab& lab, const sv::Q3Aas& built, const sv::Q3Aas* shipped) {
  gl::LabTable t{"the areas at the probed points",
                 {"point", "map", "area", "holds", "flags", "ways in (kind from-area)", "ways out"},
                 {}};
  const auto line = [&](const std::string& point, const char* which, const sv::Q3Aas& aas,
                        sh::Vec3f at) {
    const int32_t area = sv::q3_aas_area_at(aas, at);
    if (area <= 0) {
      t.rows.push_back({point, which, std::to_string(area), "-", "-", "-", "-"});
      return;
    }
    const sv::Q3AasAreaSettings& set = aas.settings[static_cast<size_t>(area)];
    std::string in, out;
    for (size_t a = 1; a < aas.settings.size(); ++a)
      for (int32_t w = 0; w < aas.settings[a].way_count; ++w) {
        const sv::Q3AasWay& way =
            aas.ways[static_cast<size_t>(aas.settings[a].first_way) + static_cast<size_t>(w)];
        if (way.area != area) continue;
        in += std::to_string(static_cast<int>(sv::q3_travel_of(way))) + ' ' + std::to_string(a) +
              "; ";
      }
    for (int32_t w = 0; w < set.way_count; ++w) {
      const sv::Q3AasWay& way =
          aas.ways[static_cast<size_t>(set.first_way) + static_cast<size_t>(w)];
      out +=
          std::to_string(static_cast<int>(sv::q3_travel_of(way))) + ' ' + std::to_string(way.area);
      if (sv::q3_travel_of(way) != sv::Q3Travel::walk)
        out += " (" + std::to_string(static_cast<int>(way.end.x)) + ' ' +
               std::to_string(static_cast<int>(way.end.y)) + ' ' +
               std::to_string(static_cast<int>(way.end.z)) + ')';
      out += "; ";
    }
    t.rows.push_back({point, which, std::to_string(area), std::to_string(set.contents),
                      std::to_string(set.flags), in.substr(0, 200), out.substr(0, 600)});
  };
  for (std::string_view rest = lab.arg("probe"); !rest.empty();) {
    const size_t end = std::min(rest.find(';'), rest.size());
    const std::string point(rest.substr(0, end));
    rest.remove_prefix(std::min(end + 1, rest.size()));
    sh::Vec3f at{};
    if (std::sscanf(point.c_str(), "%f %f %f", &at.x, &at.y, &at.z) != 3) continue;
    line(point, "built", built, at);
    if (shipped != nullptr) line(point, "shipped", *shipped, at);
  }
  if (!t.rows.empty()) lab.table(t);
}

void run(gl::Lab& lab) {
  const std::string pack = lab.arg("pack"), name = lab.arg("map");
  if (pack.empty()) {
    fixture_run(lab, br::Family::v29, "v29");
    fixture_run(lab, br::Family::v46, "v46");
    return;
  }
  sv::MapSpec spec;
  if (!lb::match_map(lab, spec)) return;
  const br::Map& map = *spec.brushes;
  std::string error;
  sv::Q3BotSpace space;
  const auto began = std::chrono::steady_clock::now();
  if (!sv::q3_botmap_space(map, space, error)) {
    lab.fail("no space is built for " + name + ": " + error,
             "next: read q3_botmap_space (q3/server/q3_botmap_space.cpp). Skill: bots.");
    return;
  }
  const double seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
  lab.metric("build-seconds", seconds, "s", gl::Det::measured);
  report_space(lab, space, name, "space");
  if (space.void_seed >= 0) {
    const br::Entity& e = map.entities[static_cast<size_t>(space.void_seed)];
    lab.note("the space round the " + e.get("classname") + " at (" + e.get("origin") +
             ") is open to the void");
  }

  // The areas, stored and read back.
  sv::Q3BotAreas built;
  const auto areas_began = std::chrono::steady_clock::now();
  if (!sv::q3_botmap_areas(space, 0, built, error)) {
    lab.fail("no areas are made for " + name + ": " + error,
             "next: read q3_botmap_areas (q3/server/q3_botmap_areas.cpp). Skill: bots.");
    return;
  }
  lab.metric("areas-seconds",
             std::chrono::duration<double>(std::chrono::steady_clock::now() - areas_began).count(),
             "s", gl::Det::measured);
  sv::Q3Aas stored;
  if (!sv::q3_aas_read(sv::q3_aas_bytes(built.aas), stored, error)) {
    lab.fail("the bot map built for " + name + " does not read back: " + error,
             "next: read store() in q3/server/q3_botmap_areas.cpp. Skill: bots.");
    return;
  }

  // The shipped bot map's areas looked up in the built space.
  sv::Q3Aas shipped;
  std::string bytes;
  const bool has_shipped =
      lb::pack_reader(pack)("maps/" + name + ".aas", bytes) &&
      sv::q3_aas_read({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, shipped,
                      error);
  lb::Plan plan = lb::plan_of(map);
  draw_floors(plan, floors_of(space));
  int64_t areas = 0, open = 0, same = 0;
  if (has_shipped) {
    for (size_t a = 1; a < shipped.areas.size() && a < shipped.settings.size(); ++a) {
      const auto& c = shipped.areas[a].center;
      const double at[3] = {c.x, c.y, c.z};
      const auto leaf = static_cast<size_t>(sv::q3_botmap_leaf_at(space, at));
      const int32_t fits = space.presence[leaf];
      const int32_t wanted =
          shipped.settings[a].presence & (sv::kQ3AasPresenceStand | sv::kQ3AasPresenceCrouch);
      ++areas;
      open += fits != 0 ? 1 : 0;
      same += fits == wanted ? 1 : 0;
      const gl::Rgba colour = fits == 0 ? kSolid : fits == wanted ? kAgree : kOther;
      gl::fill_disc(plan.picture, plan.px(c.x), plan.py(c.y), 2, colour);
    }
    gl::LabTable t{"the shipped bot map's areas in the built space", {"what", "count"}, {}};
    t.rows.push_back({"areas", std::to_string(areas)});
    t.rows.push_back({"open in the built space", std::to_string(open)});
    t.rows.push_back({"the same boxes fit", std::to_string(same)});
    lab.table(t);
    lab.metric("shipped.areas", static_cast<double>(areas), "count");
    // Whether the shipped bot map names this map file's checksum, as a match start asks of it.
    std::string bsp;
    const bool fits_file =
        lb::pack_reader(pack)("maps/" + name + ".bsp", bsp) &&
        static_cast<int32_t>(sv::md4_word(
            {reinterpret_cast<const uint8_t*>(bsp.data()), bsp.size()})) == shipped.map_checksum;
    lab.metric("shipped.fits-map-file", fits_file ? 1 : 0, "bool");
    lab.metric("shipped.open-share",
               areas > 0 ? static_cast<double>(open) / static_cast<double>(areas) : 0, "ratio");
    lab.metric("shipped.same-share",
               areas > 0 ? static_cast<double>(same) / static_cast<double>(areas) : 0, "ratio");
    // Where a shipped area's middle is, is the built area on the ground as the shipped one is?
    int64_t grounded_same = 0;
    for (size_t a = 1; a < shipped.areas.size() && a < shipped.settings.size(); ++a) {
      const int32_t here = sv::q3_aas_area_at(stored, shipped.areas[a].center);
      const bool built_ground =
          here > 0 && (stored.settings[static_cast<size_t>(here)].flags & sv::kQ3AasGrounded) != 0;
      grounded_same += built_ground == ((shipped.settings[a].flags & sv::kQ3AasGrounded) != 0);
    }
    lab.metric("shipped.grounded-same-share",
               areas > 0 ? static_cast<double>(grounded_same) / static_cast<double>(areas) : 0,
               "ratio");
  } else {
    lab.note("the pack holds no bot map for " + name + ": nothing to set the space against");
  }
  lab.shot({"floors",
            "THE BUILT SPACE OF " + name + ", FROM ABOVE",
            "Where a player's box can stand in the space built from the map file: floors in blue "
            "where a standing player fits, violet where only a ducked one does, lighter the "
            "higher. Dots are the middles of the shipped bot map's areas: green where the built "
            "space fits the same boxes there, amber where it fits others, red where it is solid.",
            "every floor of the map covered, ducked-only floors under low ceilings, few red dots",
            {{"map", name}}},
           plan.picture);
  report_areas(lab, built, stored, has_shipped ? &shipped : nullptr, "areas");
  lb::Plan areas_plan = lb::plan_of(map);
  draw_fills(areas_plan, area_floors(stored));
  lab.shot({"areas",
            "THE BUILT BOT MAP'S FLOOR AREAS OF " + name + ", FROM ABOVE",
            "The floors of the areas built from the map file, each area in a colour of its own, "
            "lighter the higher: where a bot stands in an area it stands on that area's floor.",
            "floors cut where they meet a drop, wide areas on open floors",
            {{"map", name}}},
           areas_plan.picture);
  sv::Q3BotWays ways;
  const auto ways_began = std::chrono::steady_clock::now();
  sv::q3_botmap_ways(stored, map, sv::q3_bot_settings(), sv::q3_bot_blast_gear(), ways);
  lab.metric("ways-seconds",
             std::chrono::duration<double>(std::chrono::steady_clock::now() - ways_began).count(),
             "s", gl::Det::measured);
  sv::Q3Aas again;
  if (!sv::q3_aas_read(sv::q3_aas_bytes(stored), again, error)) {
    lab.fail("the bot map with its ways built for " + name + " does not read back: " + error,
             "next: read q3/server/q3_botmap_ways.cpp. Skill: bots.");
    return;
  }
  report_ways(lab, ways, has_shipped ? &shipped : nullptr, "ways");
  report_clusters(lab, ways.clusters, has_shipped ? &shipped : nullptr, "clusters");
  report_probes(lab, stored, has_shipped ? &shipped : nullptr);
  lb::Plan clusters_plan = lb::plan_of(map);
  draw_fills(clusters_plan, cluster_floors(stored));
  lab.shot({"clusters",
            "THE BUILT BOT MAP'S ROUTING CLUSTERS ON " + name + ", FROM ABOVE",
            "The floor areas built from the map file, each in its routing cluster's colour, "
            "lighter the higher; the doorways that part two clusters (the portals) white.",
            "rooms in colours of their own, white slabs in the doorways between them",
            {{"map", name}}},
           clusters_plan.picture);
  if (const std::string keep = lab.arg("write-aas"); !keep.empty()) {
    const std::vector<uint8_t> file = sv::q3_aas_bytes(stored);
    std::ofstream o(keep, std::ios::binary);
    o.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
    if (!o) {
      lab.fail("the built bot map was not written to " + keep,
               "next: check the folder exists and can be written.");
      return;
    }
    lab.note("the built bot map written to " + keep);
  }
  lb::Plan ways_plan = lb::plan_of(map);
  draw_fills(ways_plan, area_floors(stored));
  draw_ways(ways_plan, stored);
  lab.shot({"ways",
            "THE BUILT BOT MAP'S WAYS ON " + name + ", FROM ABOVE",
            "Every way but a plain walk, drawn from where it starts to where it ends (the dot): "
            "jumps red, drops off a ledge blue, barrier jumps yellow, swims cyan, water jumps "
            "green, teleports violet, jump pads orange, rocket jumps pink, lifts tan, bobbing "
            "platforms purple, over the built floor areas.",
            "drops off every ledge, jumps across the gaps a player jumps, rocket jumps up to the "
            "big items, no line through a wall",
            {{"map", name}}},
           ways_plan.picture);
  if (!has_shipped) return;
  lb::Plan shipped_ways = lb::plan_of(map);
  draw_fills(shipped_ways, area_floors(shipped));
  draw_ways(shipped_ways, shipped);
  lab.shot({"shipped-ways",
            "THE SHIPPED BOT MAP'S WAYS ON " + name + ", FROM ABOVE",
            "The ways in the bot map the pack ships, drawn as the built ones are.",
            "the same jumps and drops as in the built picture",
            {{"map", name}}},
           shipped_ways.picture);
  lb::Plan shipped_plan = lb::plan_of(map);
  draw_fills(shipped_plan, area_floors(shipped));
  lab.shot({"shipped-areas",
            "THE SHIPPED BOT MAP'S FLOOR AREAS OF " + name + ", FROM ABOVE",
            "The floors of the areas in the bot map the pack ships, drawn as the built ones are: "
            "set it beside the built areas' picture.",
            "the same floors covered as in the built picture",
            {{"map", name}}},
           shipped_plan.picture);
  lb::Plan shipped_clusters = lb::plan_of(map);
  draw_fills(shipped_clusters, cluster_floors(shipped));
  lab.shot({"shipped-clusters",
            "THE SHIPPED BOT MAP'S ROUTING CLUSTERS ON " + name + ", FROM ABOVE",
            "The clusters and portals of the bot map the pack ships, drawn as the built ones are.",
            "set it beside the built clusters' picture",
            {{"map", name}}},
           shipped_clusters.picture);
}

const gl::LabSpec kSpec{
    "se-q3-botmap",
    gl::LabKind::picture,
    "game:shooters_edge",
    "A bot map built from a map file (space, areas, ways) and set against the shipped bot map",
    "bots",
    "Does the bot map built from the map's solids hold every place a player's box fits, standing "
    "and ducked, cut into areas and joined by ways as the shipped bot map is?",
    {{"pack", "", "a pack of the game's (pak0.pk3) to read the map and its bot map from"},
     {"map", "q3dm17", "the map read with --pack"},
     {"write-aas", "", "a file to write the built bot map to (for a pack the brain's lab reads)"},
     {"probe", "", "points 'x y z;x y z': the area at each in both bot maps and its ways"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
