// THE SPOTS A MAP IS COMPARED FROM: a few places a player could stand and ways they could look
// that show most of the map's materials between them, picked from the map alone, so any map of any
// family gets its views without a person walking it. Then the tour's files: the list of spots a
// script walks the original game through, and the scores of many maps in one table, worst first.
//
//   std::vector<TourSpot> spots = tour_spots(map, 8, 22);    // origins; the eye 22 units over
//   std::string text = tour_text("e1m1", spots);             // "e1m1-1 x y z pitch yaw" a line
//
// HOW A SPOT IS CHOSEN. A candidate is where the map's own entities stand (its items, monsters and
// starts), a player's box clear of solid, liquids and every trigger, spread over the map by taking
// the farthest from those taken until `kPlaces` are. Each looks eight ways, a little up and a
// little down, and the world's triangles are drawn into a small depth buffer to see which material
// fills how much. Then the best view is taken `most` times over: the one that adds most to what
// the views before it showed. A material counts in full from `kFull` of the frame, so a sliver of
// a wall is not a wall seen. A view is passed over with a wall in its face, with a door or a lift
// in it (the comparison draws neither, and the original draws nothing behind a shut one), or with
// open void in it.
//
// Everything is arithmetic on the map's own numbers in a fixed order: one map, one answer.
//
// ge:summary The spots a map is compared with the original from: picked to show its materials
// ge:keywords map-tour tour spots views materials coverage many-spots original compare-original
// ge:keywords paint_holes holes black-gaps clear-colour
// ge:keywords tour_spots tour_text depth-buffer greedy farthest classic-compare worst-first
// ge:skill classic-compare labs
// ge:test tests/shooters_edge_map_tour_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"

namespace shooters_edge::labs {

struct TourSpot {
  float origin[3] = {};  // where the player stands (the eye is the game's height over it)
  float pitch = 0, yaw = 0;
  int materials = 0;  // materials it shows in full
  int fresh = 0;      // of them, those no spot before it showed in full
};

struct TourPick {
  std::vector<TourSpot> spots;
  int places = 0;  // candidates looked from
  int shown = 0;   // materials the spots show between them
  int seen = 0;    // materials any candidate shows
};

namespace tour_detail {

namespace br = ge::brush;

inline constexpr int kPlaces = 40;                            // candidates looked from
inline constexpr int kWide = 64, kHigh = 48;                  // the depth buffer, pixels
inline constexpr double kFull = 0.02;                         // of the frame: a material seen
inline constexpr double kNearest = 96;                        // the middle depth's least, units
inline constexpr double kMostDoor = 0.01, kMostVoid = 0.02;   // of the frame
inline constexpr double kNear = 4;                            // the near plane, units
inline constexpr float kHalf = 16, kBelow = 24, kAbove = 32;  // a standing player's box
inline constexpr float kTriggerRoom = 40;                     // kept clear of a trigger, units
inline constexpr uint32_t kNoDraw = 0x80;                     // 38 and 46: a face never drawn
inline constexpr int32_t kDoor = -2, kVoid = -1;              // what a pixel holds, no material

// What the views draw: the world's faces and the brush models', each with a ball round it.
struct Face {
  uint32_t first = 0, count = 0;
  int32_t what = kVoid;  // the material, or kDoor
  double centre[3] = {}, radius = 0;
};

inline bool names_model(const br::Entity& e, const br::Map& m, size_t& model) {
  const std::string& name = e.get("model");
  if (name.size() < 2 || name[0] != '*') return false;
  model = 0;
  for (const char c : std::string_view(name).substr(1)) {
    if (c < '0' || c > '9') return false;
    model = model * 10 + size_t(c - '0');
    if (model >= m.models.size()) return false;
  }
  return model > 0;
}

inline void add_faces(const br::Map& m, const br::Model& model, bool door, std::vector<Face>& out) {
  for (uint32_t s = model.first_surface; s < model.first_surface + model.surface_count; ++s) {
    const br::Surface& f = m.surfaces[s];
    if (f.count < 3) continue;
    const bool numbered = m.family == br::Family::v38 || m.family == br::Family::v46;
    if (numbered && (m.textures[f.texture].flags & kNoDraw) != 0) continue;
    Face face{f.first, f.count, door ? kDoor : int32_t(f.texture), {}, 0};
    double lo[3], hi[3];
    for (int k = 0; k < 3; ++k) lo[k] = 1e30, hi[k] = -1e30;
    for (uint32_t i = f.first; i < f.first + f.count; ++i)
      for (int k = 0; k < 3; ++k) {
        const double at = m.vertices[m.indices[i]].pos[k];
        lo[k] = std::min(lo[k], at), hi[k] = std::max(hi[k], at);
      }
    double square = 0;
    for (int k = 0; k < 3; ++k) {
      face.centre[k] = (lo[k] + hi[k]) / 2;
      square += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4;
    }
    face.radius = std::sqrt(square);
    out.push_back(face);
  }
}

// Whether a standing player fits at `p` in open air, clear of the triggers.
inline bool stands(const br::Map& m, const std::vector<br::Model>& triggers, const float p[3],
                   float eye) {
  for (const br::Model& t : triggers) {
    bool in = true;
    for (int k = 0; k < 3; ++k)
      in = in && p[k] > t.mins[k] - kTriggerRoom && p[k] < t.maxs[k] + kTriggerRoom;
    if (in) return false;
  }
  for (const float up : {-kBelow + 1, 0.0f, eye, kAbove - 1})
    for (const float x : {-kHalf, 0.0f, kHalf})
      for (const float y : {-kHalf, 0.0f, kHalf}) {
        const float q[3] = {p[0] + x, p[1] + y, p[2] + up};
        if (br::cell_at(m, q) != br::Cell::empty) return false;
        if (m.clusters > 0 && m.leaves[br::leaf_at(m, q)].cluster < 0) return false;
      }
  return true;
}

inline double apart2(const std::array<float, 3>& a, const std::array<float, 3>& b) {
  double d = 0;
  for (size_t k = 0; k < 3; ++k) d += (double(a[k]) - b[k]) * (double(a[k]) - b[k]);
  return d;
}

// The candidates: where the map's entities stand, spread over the map.
inline std::vector<std::array<float, 3>> places(const br::Map& m, float eye) {
  std::vector<br::Model> triggers;
  for (const br::Entity& e : m.entities) {
    size_t model = 0;
    if (e.get("classname").starts_with("trigger_") && names_model(e, m, model))
      triggers.push_back(m.models[model]);
  }
  std::vector<std::array<float, 3>> open;
  for (const br::Entity& e : m.entities) {
    std::array<float, 3> at{};
    // A lamp hangs in a corner or a wall's face: no place to look from. A power taken where it
    // lies tints the original's picture for the next half minute.
    if (e.get("classname").starts_with("light") ||
        e.get("classname").starts_with("item_artifact") ||
        std::sscanf(e.get("origin").c_str(), "%f %f %f", &at[0], &at[1], &at[2]) != 3)
      continue;
    // A thing's origin may be at its foot, a box's corner: up a step, then the next.
    for (const float up : {1.0f, 25.0f}) {
      const std::array<float, 3> p{at[0], at[1], at[2] + up};
      if (!stands(m, triggers, p.data(), eye)) continue;
      open.push_back(p);
      break;
    }
  }
  if (open.size() < 4)  // a map of few things: a grid of its open air as well
    for (const std::array<float, 3>& p : br::open_spots(m, 128))
      if (stands(m, triggers, p.data(), eye)) open.push_back(p);
  std::vector<std::array<float, 3>> out;
  std::vector<double> gap(open.size(), std::numeric_limits<double>::max());
  for (size_t next = 0; !open.empty() && out.size() < size_t(kPlaces);) {
    out.push_back(open[next]);
    for (size_t i = 0; i < open.size(); ++i) gap[i] = std::min(gap[i], apart2(open[i], open[next]));
    next = size_t(std::max_element(gap.begin(), gap.end()) - gap.begin());
    if (gap[next] < 64.0 * 64.0) break;  // what is left stands beside one taken
  }
  return out;
}

// One view drawn: each material's share of the frame; false when the view is passed over.
struct Lens {
  std::vector<double> depth = std::vector<double>(size_t(kWide) * kHigh);
  std::vector<int32_t> what = std::vector<int32_t>(size_t(kWide) * kHigh);

  void triangle(const double (&v)[3][3], int32_t id) {
    double x[3], y[3], w[3];
    for (int k = 0; k < 3; ++k) {
      w[k] = 1 / v[k][0];
      x[k] = kWide / 2.0 * (1 - v[k][1] * w[k]);
      y[k] = kHigh / 2.0 - kWide / 2.0 * v[k][2] * w[k];
    }
    const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::abs(area) < 1e-9) return;
    const auto from = [](double a, double b, double c) { return std::floor(std::min({a, b, c})); };
    const auto to = [](double a, double b, double c) { return std::ceil(std::max({a, b, c})); };
    const int x0 = int(std::max(0.0, from(x[0], x[1], x[2])));
    const int x1 = int(std::min(double(kWide), to(x[0], x[1], x[2])));
    const int y0 = int(std::max(0.0, from(y[0], y[1], y[2])));
    const int y1 = int(std::min(double(kHigh), to(y[0], y[1], y[2])));
    for (int py = y0; py < y1; ++py)
      for (int px = x0; px < x1; ++px) {
        const double qx = px + 0.5, qy = py + 0.5;
        const double a = ((x[1] - qx) * (y[2] - qy) - (x[2] - qx) * (y[1] - qy)) / area;
        const double b = ((x[2] - qx) * (y[0] - qy) - (x[0] - qx) * (y[2] - qy)) / area;
        const double c = 1 - a - b;
        if (a < 0 || b < 0 || c < 0) continue;
        const double far = 1 / (a * w[0] + b * w[1] + c * w[2]);
        const size_t at = size_t(py) * kWide + size_t(px);
        if (far < depth[at]) depth[at] = far, what[at] = id;
      }
  }

  // A triangle in the eye's frame (ahead, left, up), cut at the near plane.
  void cut(const double (&v)[3][3], int32_t id) {
    double kept[4][3];
    int n = 0;
    for (int k = 0; k < 3; ++k) {
      const double* a = v[k];
      const double* b = v[(k + 1) % 3];
      if (a[0] >= kNear) {
        for (int c = 0; c < 3; ++c) kept[n][c] = a[c];
        ++n;
      }
      if ((a[0] >= kNear) != (b[0] >= kNear)) {
        const double t = (kNear - a[0]) / (b[0] - a[0]);
        for (int c = 0; c < 3; ++c) kept[n][c] = a[c] + t * (b[c] - a[c]);
        kept[n++][0] = kNear;
      }
    }
    for (int k = 1; k + 1 < n; ++k) {
      double t[3][3];
      for (int c = 0; c < 3; ++c)
        t[0][c] = kept[0][c], t[1][c] = kept[k][c], t[2][c] = kept[k + 1][c];
      triangle(t, id);
    }
  }

  bool look(const br::Map& m, const std::vector<Face>& faces, const double eye[3], double pitch,
            double yaw, std::vector<double>& share) {
    const double p = pitch * (std::numbers::pi / 180), h = yaw * (std::numbers::pi / 180);
    const double cp = ge::core::libm::cos(p), sp = ge::core::libm::sin(p);
    const double cy = ge::core::libm::cos(h), sy = ge::core::libm::sin(h);
    const double axes[3][3] = {{cp * cy, cp * sy, -sp}, {-sy, cy, 0}, {sp * cy, sp * sy, cp}};
    std::fill(depth.begin(), depth.end(), 1e30);
    std::fill(what.begin(), what.end(), kVoid);
    const auto turned = [&](const auto& at, double(&out)[3]) {
      for (int k = 0; k < 3; ++k)
        out[k] = (at[0] - eye[0]) * axes[k][0] + (at[1] - eye[1]) * axes[k][1] +
                 (at[2] - eye[2]) * axes[k][2];
    };
    for (const Face& f : faces) {
      double c[3];
      turned(f.centre, c);
      // Outside the view: behind, or past a side by its radius (the sides lean 45 degrees).
      if (c[0] + f.radius < kNear || std::abs(c[1]) - c[0] > f.radius * 1.4143 ||
          std::abs(c[2]) - c[0] > f.radius * 1.4143)
        continue;
      for (uint32_t i = f.first; i + 2 < f.first + f.count; i += 3) {
        double v[3][3];
        for (uint32_t k = 0; k < 3; ++k) turned(m.vertices[m.indices[i + k]].pos, v[k]);
        cut(v, f.what);
      }
    }
    share.assign(m.textures.size(), 0);
    const double one = 1.0 / double(what.size());
    double door = 0, open = 0;
    for (const int32_t id : what)
      (id == kDoor ? door : id == kVoid ? open : share[size_t(id)]) += one;
    std::vector<double> sorted = depth;
    std::nth_element(sorted.begin(), sorted.begin() + ptrdiff_t(sorted.size() / 2), sorted.end());
    return door <= kMostDoor && open <= kMostVoid && sorted[sorted.size() / 2] >= kNearest;
  }
};

}  // namespace tour_detail

// Up to `most` spots of `map`, the eye `eye_height` over each origin; fewer where the map has
// fewer places a view can be had from.
inline TourPick tour_spots(const ge::brush::Map& map, int most, float eye_height) {
  namespace td = tour_detail;
  TourPick out;
  if (map.models.empty()) return out;
  std::vector<td::Face> faces;
  td::add_faces(map, map.models[0], false, faces);
  for (const ge::brush::Entity& e : map.entities) {
    size_t model = 0;
    if (td::names_model(e, map, model) && !e.get("classname").starts_with("trigger_"))
      td::add_faces(map, map.models[model], true, faces);
  }
  struct View {
    TourSpot spot;
    std::vector<double> full;  // each material, 0 none .. 1 in full
  };
  std::vector<View> views;
  td::Lens lens;
  std::vector<double> any(map.textures.size(), 0);
  const std::vector<std::array<float, 3>> places = td::places(map, eye_height);
  out.places = int(places.size());
  for (const std::array<float, 3>& at : places) {
    const double eye[3] = {at[0], at[1], double(at[2]) + eye_height};
    for (int turn = 0; turn < 8; ++turn)
      for (const float pitch : {-10.0f, 15.0f}) {
        View v;
        if (!lens.look(map, faces, eye, pitch, 45.0 * turn, v.full)) continue;
        for (size_t k = 0; k < 3; ++k) v.spot.origin[k] = at[k];
        v.spot.pitch = pitch, v.spot.yaw = 45.0f * float(turn);
        for (size_t t = 0; t < v.full.size(); ++t) {
          v.full[t] = std::min(1.0, v.full[t] / td::kFull);
          v.spot.materials += v.full[t] >= 1;
          any[t] = std::max(any[t], v.full[t]);
        }
        views.push_back(std::move(v));
      }
  }
  std::vector<double> had(map.textures.size(), 0);
  for (int n = 0; n < most && !views.empty(); ++n) {
    size_t best = 0;
    double best_worth = -1;
    for (size_t i = 0; i < views.size(); ++i) {
      double worth = 0;
      for (size_t t = 0; t < had.size(); ++t) worth += std::max(0.0, views[i].full[t] - had[t]);
      // Between equals, the one farthest from the spots taken (never worth a material).
      double near = 1e12;
      for (const TourSpot& s : out.spots)
        near = std::min(near, td::apart2({s.origin[0], s.origin[1], s.origin[2]},
                                         {views[i].spot.origin[0], views[i].spot.origin[1],
                                          views[i].spot.origin[2]}));
      if (near < 1) worth *= 0.5;  // the same place again only for much
      worth += 0.25 * std::min(1.0, near / (2048.0 * 2048.0));
      if (worth > best_worth) best_worth = worth, best = i;
    }
    View& v = views[best];
    for (size_t t = 0; t < had.size(); ++t) {
      v.spot.fresh += v.full[t] >= 1 && had[t] < 1;
      had[t] = std::max(had[t], v.full[t]);
    }
    out.spots.push_back(v.spot);
    views.erase(views.begin() + ptrdiff_t(best));
  }
  for (size_t t = 0; t < had.size(); ++t) out.shown += had[t] >= 1, out.seen += any[t] >= 1;
  return out;
}

// The spots as the tour script reads them: `<map>-<n> <x> <y> <z> <pitch> <yaw>` a line.
inline std::string tour_text(std::string_view map, const std::vector<TourSpot>& spots) {
  using ge::core::num::to_fixed;
  std::string out;
  for (size_t n = 0; n < spots.size(); ++n) {
    const TourSpot& s = spots[n];
    out.append(map).append("-").append(std::to_string(n + 1));
    for (const float v : {s.origin[0], s.origin[1], s.origin[2]})
      out.append(" ").append(to_fixed(v, 3));
    out.append(" ")
        .append(to_fixed(s.pitch, 0))
        .append(" ")
        .append(to_fixed(s.yaw, 0))
        .append("\n");
  }
  return out;
}

// One view's score against the original's picture.
struct TourScore {
  std::string map, view;
  double within4 = 0, within16 = 0, mean = 0;
};

// Worst first: by the share within 16 levels (a fault), then within 4, then by name.
inline void worst_first(std::vector<TourScore>& scores) {
  std::sort(scores.begin(), scores.end(), [](const TourScore& a, const TourScore& b) {
    if (a.within16 != b.within16) return a.within16 < b.within16;
    if (a.within4 != b.within4) return a.within4 < b.within4;
    return a.view < b.view;
  });
}

// THE HOLES of an original's picture: where the map has nothing to draw and the frame still holds
// the colour it was cleared to (original_tour.sh's `wipe`: full red, no green, half blue, which no
// map's own picture comes to). They are painted black, as they are on a fresh start, and counted.
inline size_t paint_holes(std::vector<uint8_t>& rgba) {
  size_t holes = 0;
  for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
    if (rgba[i] != 255 || rgba[i + 1] != 0 || rgba[i + 2] != 128) continue;
    rgba[i] = rgba[i + 2] = 0;
    ++holes;
  }
  return holes;
}

}  // namespace shooters_edge::labs
