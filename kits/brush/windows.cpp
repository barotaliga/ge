// A classic map's windows found and planned as glass (windows.hpp).
//
// ge:summary Defines plan_windows: a map's windows and teleporters found, a plan a brush model
// ge:keywords brush window glass pane plan_windows window_of solid stand cluster portal near_portal
// ge:skill brush
// ge:test tests/brush_windows_test.cpp
#include "brush/windows.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "brush/survey.hpp"

namespace ge::brush {

namespace {

using core::Vec3;

constexpr int32_t kSolidBit = 1;              // a 38 or a 46 brush's contents: stone
constexpr int32_t kLiquidBits = 8 | 16 | 32;  // and lava, slime, water
constexpr int32_t kLightThrough = 1 << 29;    // a 46 brush light passes: a pane, a grate
constexpr float kLookRound = 4;               // units off a sheet its rooms' clusters are taken
constexpr float kStandRound = 48;  // units round a stand in a liquid its way out is sought
constexpr uint32_t kLeavesMost = 64;
// Common window glass, for a pane whose picture says nothing of it.
constexpr uint32_t kPaleSide = 8;
constexpr uint8_t kPale[4] = {226, 236, 232, 40};

Vec3 engine_of(const float p[3], const std::array<float, 3>& origin) {
  const float at[3] = {p[0] + origin[0], p[1] + origin[1], p[2] + origin[2]};
  double out[3];
  to_engine(at, out);
  return {out[0], out[1], out[2]};
}

// Whether a 46 brush of the leaf at `p` is stone there.
bool in_stone(const Map& m, const Leaf& leaf, const float p[3]) {
  for (uint32_t b = 0; b < leaf.brushes; ++b) {
    const Brush& brush = m.brushes[m.leaf_brushes[leaf.first_brush + b]];
    if ((brush.contents & kSolidBit) == 0 || (brush.contents & kLightThrough) != 0) continue;
    bool in = brush.sides > 0;
    for (uint32_t s = 0; in && s < brush.sides; ++s) {
      const Plane& pl = m.planes[m.brush_sides[brush.first_side + s].plane];
      in = pl.n[0] * p[0] + pl.n[1] * p[1] + pl.n[2] * p[2] <= pl.d;
    }
    if (in) return true;
  }
  return false;
}

bool stone_at(const Map& m, const float p[3], uint32_t model) {
  if (m.leaves.empty()) return false;
  const Leaf& leaf = m.leaves[leaf_at(m, p, model)];
  if (m.family == Family::v46) return in_stone(m, leaf, p);
  return m.family == Family::v38 ? (leaf.contents & kSolidBit) != 0 : leaf.solid;
}

// Whether `p` is in a liquid, a teleporter's own included.
bool liquid_at(const Map& m, const float p[3], uint32_t model) {
  if (m.leaves.empty()) return false;
  const int32_t c = m.leaves[leaf_at(m, p, model)].contents;
  if (m.family == Family::v38 || m.family == Family::v46) return (c & kLiquidBits) != 0;
  return c <= -3 && c >= -5;
}

// Whether a liquid's face is the one seen from within it: the liquid is before it, none behind.
bool from_within(const Map& m, const Surface& s, uint32_t model) {
  float mid[3] = {0, 0, 0};
  for (uint32_t i = 0; i < s.count; ++i)
    for (int k = 0; k < 3; ++k)
      mid[k] += m.vertices[m.indices[s.first + i]].pos[k] / float(s.count);
  const float* n = m.vertices[m.indices[s.first]].nrm;
  float before[3], behind[3];
  for (int k = 0; k < 3; ++k) before[k] = mid[k] + n[k], behind[k] = mid[k] - n[k];
  return liquid_at(m, before, model) && !liquid_at(m, behind, model);
}

// Where each brush model's entity stands it, map units.
std::vector<std::array<float, 3>> stood(const Map& m) {
  std::vector<std::array<float, 3>> at(m.models.size(), {0, 0, 0});
  for (const Entity& e : m.entities) {
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    const auto n = std::strtoul(model.c_str() + 1, nullptr, 10);
    if (n == 0 || n >= at.size()) continue;
    const char* text = e.get("origin").c_str();
    for (float& k : at[n]) {
      char* end = nullptr;
      k = std::strtof(text, &end);
      if (end == text) break;
      text = end;
    }
  }
  return at;
}

// The surface's polygon where its triangles are one's fan, else its triangles one by one.
std::vector<std::vector<uint32_t>> polygons(const Map& m, const Surface& s) {
  std::vector<std::vector<uint32_t>> out;
  std::vector<uint32_t> whole;
  bool fan = s.count >= 3;
  for (uint32_t i = 0; fan && i + 2 < s.count; i += 3) {
    const uint32_t a = m.indices[s.first + i], b = m.indices[s.first + i + 1],
                   c = m.indices[s.first + i + 2];
    if (i == 0)
      whole = {a, b, c};
    else if (a == whole.front() && b == whole.back())
      whole.push_back(c);
    else
      fan = false;
  }
  if (fan) {
    out.push_back(std::move(whole));
    return out;
  }
  for (uint32_t i = 0; i + 2 < s.count; i += 3)
    out.push_back({m.indices[s.first + i], m.indices[s.first + i + 1], m.indices[s.first + i + 2]});
  return out;
}

glass::Face face_of(const Map& m, const std::vector<uint32_t>& polygon,
                    const std::array<float, 3>& origin) {
  glass::Face f;
  for (const uint32_t v : polygon) f.points.push_back(engine_of(m.vertices[v].pos, origin));
  const float* n = m.vertices[polygon[0]].nrm;
  f.normal = {n[0], n[2], n[1]};
  return f;
}

glass::Picture read(const MapPicture* p, std::span<const uint8_t> palette, Window kind) {
  std::vector<uint8_t> rgba;
  uint32_t w = 0, h = 0;
  const auto how = kind == Window::painted ? glass::Read::painted : glass::Read::clear;
  if (kind != Window::mirror && p != nullptr) {
    if (!p->rgba.empty()) {
      rgba = p->rgba, w = p->rgba_width, h = p->rgba_height;
    } else if (p->level[0] != nullptr && palette.size() >= 768) {
      w = p->width, h = p->height;
      rgba.reserve(size_t(w) * h * 4);
      for (size_t i = 0; i < size_t(w) * h; ++i) {
        const uint8_t* c = &palette[size_t(p->level[0][i]) * 3];
        rgba.insert(rgba.end(), {c[0], c[1], c[2], 255});
      }
    }
  }
  if (w == 0 || h == 0 || rgba.size() < size_t(w) * h * 4) {
    w = h = kPaleSide;
    rgba.clear();
    for (uint32_t i = 0; i < w * h; ++i)
      rgba.insert(rgba.end(), std::begin(kPale), std::end(kPale));
  }
  return glass::read_picture(rgba, w, h, how);
}

// A teleporter's field drawn as an upright round mesh, open at its foot and top: its axis and its
// radius at each end. False: the mesh is no such column.
bool column_of(const Map& m, const Surface& s, const std::array<float, 3>& origin,
               glass::Column& out) {
  constexpr double kRoundWithin = 0.2;  // how far off its mean a corner may stand, of the radius
  constexpr uint32_t kCornersLeast = 12;
  if (s.kind != SurfaceKind::mesh || s.count < kCornersLeast) return false;
  std::vector<Vec3> at;
  double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
  for (uint32_t i = 0; i < s.count; ++i) {
    at.push_back(engine_of(m.vertices[m.indices[s.first + i]].pos, origin));
    const double p[3] = {at.back().x, at.back().y, at.back().z};
    for (int k = 0; k < 3; ++k) lo[k] = std::min(lo[k], p[k]), hi[k] = std::max(hi[k], p[k]);
  }
  out.middle = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
  out.half = (hi[1] - lo[1]) / 2;
  double sum[2] = {0, 0};
  int count[2] = {0, 0};
  const auto end_of = [&](const Vec3& p) { return p.y > out.middle.y ? 1 : 0; };
  const auto radius = [&](const Vec3& p) {
    return core::hypot3(p.x - out.middle.x, 0, p.z - out.middle.z);
  };
  for (const Vec3& p : at) sum[end_of(p)] += radius(p), ++count[end_of(p)];
  if (count[0] == 0 || count[1] == 0) return false;
  const double mean[2] = {sum[0] / count[0], sum[1] / count[1]};
  for (const Vec3& p : at)
    if (const double r = mean[end_of(p)]; std::fabs(radius(p) - r) > kRoundWithin * r) return false;
  out.foot = mean[0];
  out.top = mean[1];
  return out.foot > 0 && out.top > 0 && out.half > std::max(out.foot, out.top);
}

// `part`, one brush model's, joined onto `whole`.
void join(glass::Plan& whole, const glass::Plan& part) {
  const auto corners = uint32_t(whole.corners.size()), edges = uint32_t(whole.edges.size()),
             stands = uint32_t(whole.stands.size());
  for (glass::Sheet s : part.sheets) {
    s.first_corner += corners;
    s.first_edge += edges;
    s.first_stand += stands;
    s.window += whole.windows;
    whole.sheets.push_back(s);
  }
  whole.corners.insert(whole.corners.end(), part.corners.begin(), part.corners.end());
  whole.edges.insert(whole.edges.end(), part.edges.begin(), part.edges.end());
  whole.stands.insert(whole.stands.end(), part.stands.begin(), part.stands.end());
  whole.windows += part.windows;
}

// The clusters of the leaves round a sheet, on the side it is seen from.
void look_round(const Map& m, WindowPlan& out, const glass::Sheet& s) {
  float lo[3], hi[3];
  std::fill_n(lo, 3, 1e30f);
  std::fill_n(hi, 3, -1e30f);
  for (uint32_t c = 0; c < s.corners; ++c) {
    const Vec3& p = out.plan.corners[s.first_corner + c].at;
    const float at[3] = {float(p.x / kUnitM), float(p.z / kUnitM), float(p.y / kUnitM)};
    for (int k = 0; k < 3; ++k) {
      lo[k] = std::min(lo[k], at[k] - kLookRound);
      hi[k] = std::max(hi[k], at[k] + kLookRound);
    }
  }
  if (s.round[0] > 0) {
    const double r = std::max(s.round[0], s.round[1]);
    const double mid[3] = {s.axis.x, s.axis.z, s.axis.y}, half[3] = {r, r, s.half[1]};
    for (int k = 0; k < 3; ++k) {
      lo[k] = float((mid[k] - half[k]) / kUnitM) - kLookRound;
      hi[k] = float((mid[k] + half[k]) / kUnitM) + kLookRound;
    }
  }
  uint32_t leaves[kLeavesMost];
  const uint32_t found = m.leaves.empty() ? 0 : box_leaves(m, lo, hi, leaves, kLeavesMost);
  const size_t from = out.sheet_clusters.size();
  // More leaves than there is room for: a sheet with no cluster of its own is never left out.
  if (found <= kLeavesMost)
    for (uint32_t i = 0; i < found; ++i)
      if (const int32_t c = m.leaves[leaves[i]].cluster; c >= 0) out.sheet_clusters.push_back(c);
  const auto first = out.sheet_clusters.begin() + std::ptrdiff_t(from);
  std::sort(first, out.sheet_clusters.end());
  out.sheet_clusters.erase(std::unique(first, out.sheet_clusters.end()), out.sheet_clusters.end());
  out.first_cluster.push_back(uint32_t(out.sheet_clusters.size()));
}

}  // namespace

Window window_of(std::span<const WindowRow> rows, std::string_view name, bool seen_through) {
  std::string whole(name);
  for (char& c : whole)
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  const std::string_view full = whole;
  const size_t slash = full.rfind('/');
  const std::string_view last = slash == std::string_view::npos ? full : full.substr(slash + 1);
  for (const WindowRow& r : rows) {
    if ((r.kind != Window::painted) != seen_through) continue;
    const std::string_view of = r.name.find('/') == std::string_view::npos ? last : full;
    if (r.name.ends_with('*') ? of.starts_with(r.name.substr(0, r.name.size() - 1)) : of == r.name)
      return r.kind;
  }
  return Window::none;
}

WindowPlan plan_windows(const Map& map, std::span<const MapPicture> pictures,
                        std::span<const uint8_t> palette, std::span<const WindowRow> rows) {
  WindowPlan out;
  // What each texture is, its faces see-through or not: names are read once.
  std::vector<std::array<Window, 2>> kinds(map.textures.size());
  bool any = false;
  for (size_t t = 0; t < kinds.size(); ++t) {
    const Texture& x = map.textures[t];
    any = any || portal_face(x);
    if (x.sky || x.portal || x.fire || x.liquid != Liquid::none) continue;
    for (int through = 0; through < 2; ++through)
      kinds[t][size_t(through)] = window_of(rows, x.name, through != 0);
    any = any || kinds[t][0] != Window::none || kinds[t][1] != Window::none;
  }
  if (!any) return out;

  const std::vector<std::array<float, 3>> at = stood(map);
  out.taken.assign(map.surfaces.size(), 0);
  out.first_cluster.push_back(0);
  for (const auto& o : at) out.home.push_back({o[0] * kUnitM, o[2] * kUnitM, o[1] * kUnitM});
  std::vector<int32_t> picture_of(map.textures.size() * 2, -1);

  for (uint32_t mi = 0; mi < map.models.size(); ++mi) {
    const Model& model = map.models[mi];
    std::vector<glass::Face> faces;
    std::vector<glass::Column> columns;
    for (uint32_t i = 0; i < model.surface_count; ++i) {
      const uint32_t si = model.first_surface + i;
      if (si >= map.surfaces.size()) break;
      const Surface& s = map.surfaces[si];
      const Texture& x = map.textures[s.texture];
      if (portal_face(x) && s.count >= 3) {
        if (s.kind != SurfaceKind::planar && s.kind != SurfaceKind::liquid) {
          if (glass::Column c; column_of(map, s, at[mi], c))
            columns.push_back(c), ++out.portals;
          else
            ++out.portals_left;
          continue;
        }
        if (from_within(map, s, mi)) continue;
        for (const std::vector<uint32_t>& polygon : polygons(map, s)) {
          faces.push_back(face_of(map, polygon, at[mi]));
          faces.back().portal = true;
        }
        ++out.portals;
        continue;
      }
      if (s.kind != SurfaceKind::planar || s.flowing || s.count < 3) continue;
      const bool through = map.family == Family::v46 ? x.clear : s.alpha > 0 && s.alpha < 1;
      const Window kind = kinds[s.texture][through ? 1 : 0];
      if (kind == Window::none) continue;
      int32_t& pic = picture_of[size_t(s.texture) * 2 + (through ? 1 : 0)];
      const MapPicture* p = s.texture < pictures.size() ? &pictures[s.texture] : nullptr;
      if (pic < 0) {
        pic = int32_t(out.pictures.size());
        out.pictures.push_back(read(p, palette, kind));
      }
      double across[2] = {1, 1};
      if (map.st_texels) {
        const uint32_t w = p != nullptr && p->width > 0 ? p->width : x.width;
        const uint32_t h = p != nullptr && p->height > 0 ? p->height : x.height;
        across[0] = 1.0 / std::max(w, 1u);
        across[1] = 1.0 / std::max(h, 1u);
      }
      for (const std::vector<uint32_t>& polygon : polygons(map, s)) {
        glass::Face f = face_of(map, polygon, at[mi]);
        f.picture = uint32_t(pic);
        f.painted = kind == Window::painted;
        for (const uint32_t v : polygon) {
          f.uv.push_back(map.vertices[v].st[0] * across[0]);
          f.uv.push_back(map.vertices[v].st[1] * across[1]);
        }
        faces.push_back(std::move(f));
      }
      ++out.faces;
      if (kind != Window::painted) out.taken[si] = 1;
    }
    if (faces.empty() && columns.empty()) continue;
    glass::Plan part = glass::plan_glass(faces, [&](const Vec3& p) {
      const float in[3] = {float(p.x / kUnitM), float(p.z / kUnitM), float(p.y / kUnitM)};
      if (stone_at(map, in, 0)) return true;
      if (mi == 0 || map.family == Family::v46) return false;
      const float own[3] = {in[0] - at[mi][0], in[1] - at[mi][1], in[2] - at[mi][2]};
      return stone_at(map, own, mi);
    });
    for (const glass::Column& c : columns) glass::add_column(part, c);
    const size_t from = out.plan.sheets.size();
    join(out.plan, part);
    out.sheet_model.resize(out.plan.sheets.size(), mi);
    for (size_t i = from; i < out.plan.sheets.size(); ++i) look_round(map, out, out.plan.sheets[i]);
  }
  return out;
}

PortalNear near_portal(const glass::Plan& plan, const double at[3], double within) {
  const auto along = [](const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
  PortalNear best;
  best.off = within;
  for (size_t i = 0; i < plan.sheets.size(); ++i) {
    const glass::Sheet& s = plan.sheets[i];
    if (s.kind != glass::Kind::portal) continue;
    Vec3 p, out = s.normal;
    if (s.round[0] > 0) {  // the column's side, all round its axis
      const double dx = at[0] - s.axis.x, dz = at[2] - s.axis.z, far = core::hypot3(dx, 0, dz);
      if (far > 1e-6) out = {dx / far, 0, dz / far};
      const double y = std::clamp(at[1] - s.axis.y, -s.half[1], s.half[1]);
      const double r = s.round[0] + (s.round[1] - s.round[0]) * (y / s.half[1] + 1) / 2;
      p = {s.axis.x + out.x * r, s.axis.y + y, s.axis.z + out.z * r};
    } else {
      const Vec3 d{at[0] - s.middle.x, at[1] - s.middle.y, at[2] - s.middle.z};
      const double x = std::clamp(along(d, s.across), -s.half[0], s.half[0]);
      const double y = std::clamp(along(d, s.up), -s.half[1], s.half[1]);
      p = {s.middle.x + s.across.x * x + s.up.x * y, s.middle.y + s.across.y * x + s.up.y * y,
           s.middle.z + s.across.z * x + s.up.z * y};
    }
    const double off = core::hypot3(at[0] - p.x, at[1] - p.y, at[2] - p.z);
    if (off > best.off) continue;
    best = {int(i), {p.x, p.y, p.z}, {out.x, out.y, out.z}, off, s.round[0] > 0};
  }
  return best;
}

bool window_may_show(const Map& map, const WindowPlan& plan, uint32_t sheet, uint32_t eye_leaf) {
  if (eye_leaf >= map.leaves.size() || sheet + 1 >= plan.first_cluster.size()) return true;
  const int32_t from = map.leaves[eye_leaf].cluster;
  const uint32_t first = plan.first_cluster[sheet], end = plan.first_cluster[sheet + 1];
  if (from < 0 || first == end) return true;
  for (uint32_t i = first; i < end; ++i)
    if (cluster_sees(map, from, plan.sheet_clusters[i])) return true;
  return false;
}

void stand_sees(const Map& map, const float at[3], std::vector<uint8_t>* seen) {
  if (map.leaves.empty()) {
    seen->assign(map.surfaces.size(), 1);
    return;
  }
  const auto in_liquid = [&](uint32_t leaf) {
    const Cell c = leaf_cell(map, map.leaves[leaf]);
    return c == Cell::water || c == Cell::slime || c == Cell::lava;
  };
  const uint32_t own = leaf_at(map, at);
  potentially_visible(map, own, seen);
  if (own >= map.leaves.size() || !in_liquid(own)) return;
  float lo[3], hi[3];
  for (int k = 0; k < 3; ++k) lo[k] = at[k] - kStandRound, hi[k] = at[k] + kStandRound;
  uint32_t leaves[kLeavesMost];
  const uint32_t found = std::min(box_leaves(map, lo, hi, leaves, kLeavesMost), kLeavesMost);
  std::vector<uint8_t> more;
  std::vector<int32_t> asked;
  for (uint32_t i = 0; i < found; ++i) {
    const Leaf& l = map.leaves[leaves[i]];
    if (l.solid || l.cluster < 0 || in_liquid(leaves[i])) continue;
    if (std::ranges::find(asked, l.cluster) != asked.end()) continue;
    asked.push_back(l.cluster);
    potentially_visible(map, leaves[i], &more);
    for (size_t s = 0; s < more.size(); ++s) (*seen)[s] |= more[s];
  }
}

}  // namespace ge::brush
