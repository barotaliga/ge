// The field's solve, tile by tile on the worker pool: each tile's lamps and their shadow edges, the
// links its corners send, the light going round them, the gain that keeps the map's mood, the rest.
//
// ge:summary Defines build_field: lamps a tile, corner links, the bounce, the mood's gain, the rest
// ge:keywords relight build_field solve lamp-slots links bounce radiosity gain mood occlusion rest
// ge:skill render perf
// ge:test tests/relight_field_test.cpp
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <tuple>

#include "bake/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/parallel.hpp"
#include "relight/bend.hpp"
#include "relight/crew.hpp"
#include "relight/field.hpp"
#include "relight/fixture.hpp"
#include "relight/lattice.hpp"
#include "relight/links.hpp"
#include "relight/shaft.hpp"
#include "relight/unsaid.hpp"

namespace ge::relight {

namespace {

constexpr int kAll = kPoints * kPoints;
constexpr int kRestAll = kRestPoints * kRestPoints;
constexpr int kCorner[4] = {0, kPoints - 1, (kPoints - 1) * kPoints, kAll - 1};
constexpr double kSunAway = 30;  // the sun stands this many times the world's width away
constexpr double kGlowCut =
    0.137;                     // m: a flat pool seldom lies right on the cut between two pieces
constexpr int kNearRays = 32;  // rays a point sends to find the crevice it is in

double lum(const double c[3]) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }
double lum(const std::array<float, 3>& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

// A lamp as the solve asks it: the sun is a far lamp whose light does not fall off.
struct Asked {
  ShaftLamp at;
  bool sun = false;
  double colour = 0;  // luminance
};

// Directions over the hemisphere, cosine-weighted, the same for every point: neighbours see the
// room through the same eyes, so what is left of the sampling is a smooth error, never grain.
std::vector<std::array<float, 3>> hemisphere(int count) {
  std::vector<std::array<float, 3>> out(static_cast<size_t>(count));
  for (int i = 0; i < count; i++) {
    const double r2 = (i + 0.5) / count, r = std::sqrt(r2), a = i * 2.399963229728653;
    out[static_cast<size_t>(i)] = {static_cast<float>(r * core::libm::cos(a)),
                                   static_cast<float>(r * core::libm::sin(a)),
                                   static_cast<float>(std::sqrt(1 - r2))};
  }
  return out;
}

// A tile's working half: what the serial pass at the end packs.
struct Work {
  std::vector<uint8_t> edges;                     // kAll a lamp with an edge here
  std::array<float, kRestAll> open;               // each rest point's share of the sky near it
  std::array<float, size_t{kRestAll} * 3> crowd;  // the light of lamps not named
  std::array<float, 3> mood{};
  float moods = 0;
};

struct Took {
  uint16_t lamp;
  Seen seen;
  double weight;
  float mean;
  std::array<float, kAll> share;
};

// The faces that stop a lamp's light, for a tree that is asked only whether something is hit.
bake::Scene without_sky(const bake::Scene& s) {
  bake::Scene out;
  out.positions = s.positions;
  out.uvs = s.uvs;
  out.holes = s.holes;
  for (size_t t = 0; t < s.triangles(); t++) {
    if (s.materials[s.tri_material[t]].sky || !s.stops(t)) continue;
    for (int c = 0; c < 3; c++) out.indices.push_back(s.indices[t * 3 + c]);
    if (!s.holes.empty())
      out.tri_holes.push_back(t < s.tri_holes.size() ? s.tri_holes[t] : bake::kNoHoles);
  }
  return out;
}

constexpr double kBendReach = 1.0;  // corners this near share the mood round a curve, m

struct Solver {
  const bake::Scene& scene;
  const Spec& spec;
  const MoodSample& mood;
  Field& field;
  Lattice lattice;
  bake::Bvh solid, whole;  // without the sky's faces, with them
  bool shut = false;       // the sky is faces of its own, so nothing lies past the last face
  std::vector<Asked> asked;
  std::vector<Work> work;
  std::vector<std::array<float, 3>> still;      // each corner's light from the sky and what glows
  std::vector<std::array<float, 3>> still_way;  // the way it comes from, times its luminance
  std::vector<std::array<float, 3>> ways;       // each link's, the mean of its rays
  std::vector<std::array<float, 3>> lean;       // each corner's: the way its light comes from
  std::vector<float> gain;                      // at each corner (keep_mood); empty: 1
  std::vector<std::array<float, 3>> left;       // the light no lamp explains, at each corner
  std::vector<float> open_sky;                  // the share of each corner's view that is sky
  std::vector<float> sky_lit;                   // the light straight from a sky with a dome there
  std::vector<LearnTile>* lessons = nullptr;    // learning: every lamp each tile sees
  bool round_whole = false;                     // the bounce is past the gain already
  bool learnt = false;                          // the lamps' colours came out of the lightmap
  size_t workers = 0;
  bool stopped() const { return told(spec.stop); }
  bool sky_face(uint32_t tri) const { return scene.materials[scene.tri_material[tri]].sky; }

  std::atomic<uint64_t> rays{0}, shafts{0}, n_whole{0}, n_hidden{0}, n_edged{0}, n_crowd{0};

  Solver(const bake::Scene& a, const Spec& b, const MoodSample& c, Field& d)
      : scene(a), spec(b), mood(c), field(d) {}

  void ask() {
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i < scene.positions.size(); i++) {
      lo[i % 3] = std::min(lo[i % 3], scene.positions[i]);
      hi[i % 3] = std::max(hi[i % 3], scene.positions[i]);
    }
    const double wide = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], 1.0f});
    for (const bake::Light& l : scene.lights) {
      Asked a;
      a.sun = l.kind == bake::LightKind::sun;
      a.colour = lum(l.colour);
      for (int k = 0; k < 3; k++) {
        a.at.pos[k] =
            static_cast<float>(a.sun ? (lo[k] + hi[k]) / 2 - l.dir[k] * wide * kSunAway : l.pos[k]);
      }
      a.at.radius = static_cast<float>(a.sun ? l.radius * wide * kSunAway : l.radius);
      asked.push_back(a);
    }
  }

  // Everything the lamps are asked against: the tiles, the trees, the corners.
  void prepare() {
    workers = spec.workers ? spec.workers : crew_size();
    build_lattice(scene, spec, field, lattice);
    if (stopped()) return;
    solid = bake::build_bvh(without_sky(scene));
    for (uint32_t t = 0; t < scene.triangles() && !shut; t++) shut = sky_face(t) && scene.stops(t);
    if (stopped()) return;
    whole = bake::build_bvh(scene);
    ask();
    work.resize(field.tiles.size());
    corners();
  }

  void lamps() {
    crew(field.tiles.size(), workers, spec.stop, [&](size_t from, size_t to) {
      TilePoints pts;
      Blockers scratch;
      std::vector<Took> took;
      for (size_t t = from; t < to && !stopped(); t++)
        tile_lamps(static_cast<uint32_t>(t), pts, scratch, took);
    });
  }

  // The light lamp `i` gives point p of a face turned to n, per unit of its colour and unshadowed.
  double given(uint32_t i, const float p[3], const double n[3]) const {
    const bake::Light& l = scene.lights[i];
    if (asked[i].sun) {
      const double c = -(l.dir[0] * n[0] + l.dir[1] * n[1] + l.dir[2] * n[2]);
      return std::max(c, 0.0);
    }
    double to[3], d2 = 0;
    for (int k = 0; k < 3; k++) {
      to[k] = l.pos[k] - p[k];
      d2 += to[k] * to[k];
    }
    const double dist = std::sqrt(d2);
    if (dist < 1e-6) return 0;
    const double c = lamp_turn(l, to[0] * n[0] + to[1] * n[1] + to[2] * n[2], dist);
    if (c <= 0) return 0;
    double fall = lamp_fall(l, dist);
    if (l.kind == bake::LightKind::spot) {
      const double a = -(to[0] * l.dir[0] + to[1] * l.dir[1] + to[2] * l.dir[2]) / dist;
      const double t = std::clamp((a - l.cone_cos[1]) / (l.cone_cos[0] - l.cone_cos[1]), 0.0, 1.0);
      fall *= t * t * (3 - 2 * t);
    }
    return fall * c;
  }

  // Whether a point of a face lies inside a wall, where nobody sees it: none of the ways up from it
  // comes to a side that is shown.
  bool buried(const Sheet& sheet, const float p[3]) const {
    constexpr float kLean = 0.6f;
    constexpr float kWays[5][2] = {{0, 0}, {kLean, 0}, {-kLean, 0}, {0, kLean}, {0, -kLean}};
    for (const auto& w : kWays) {
      bake::Ray r;
      for (int k = 0; k < 3; k++) {
        r.o[k] = p[k] + static_cast<float>(sheet.n[k]) * kLift;
        r.d[k] = static_cast<float>(sheet.n[k] + sheet.u[k] * w[0] + sheet.v[k] * w[1]);
      }
      const bake::Hit h = bake::closest_hit(whole, r);
      if (h.hit() ? h.front || sky_face(h.tri) : !shut) return false;
    }
    return true;
  }

  // The tile's points inside a wall are asked nothing, and take what the nearest one in the open
  // does: a face that runs on under its neighbour is lit up to the seam. `like`: that point, each
  // its own where it is in the open.
  void open_points(const Sheet& sheet, TilePoints& pts, std::array<uint8_t, kAll>& like) const {
    std::array<bool, kAll> under{};
    int open = 0;
    for (int i = 0; i < kAll; i++) {
      like[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
      if (!pts.used[i]) continue;
      under[static_cast<size_t>(i)] = buried(sheet, pts.p[i]);
      open += under[static_cast<size_t>(i)] ? 0 : 1;
    }
    if (open == 0) return;
    for (int i = 0; i < kAll; i++) {
      if (!under[static_cast<size_t>(i)]) continue;
      int best = 1 << 20;
      for (int o = 0; o < kAll; o++) {
        if (!pts.used[o] || under[static_cast<size_t>(o)]) continue;
        const int dx = o % kPoints - i % kPoints, dy = o / kPoints - i / kPoints;
        if (dx * dx + dy * dy >= best) continue;
        best = dx * dx + dy * dy;
        like[static_cast<size_t>(i)] = static_cast<uint8_t>(o);
      }
    }
    for (int i = 0; i < kAll; i++) pts.used[i] = pts.used[i] && !under[static_cast<size_t>(i)];
  }

  void tile_lamps(uint32_t t, TilePoints& pts, Blockers& scratch, std::vector<Took>& took) {
    Tile& tile = field.tiles[t];
    const Sheet& sheet = field.sheets[tile.sheet];
    tile_points(scene, field, lattice, t, pts);
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    double albedo[3] = {0, 0, 0};
    for (int i = 0; i < kAll; i++) {
      if (!pts.used[i]) continue;
      tile.used[i / 32] |= 1u << (i % 32);
      const bake::Material& m = scene.materials[scene.tri_material[pts.tri[i]]];
      for (int k = 0; k < 3; k++) {
        lo[k] = std::min(lo[k], pts.p[i][k]);
        hi[k] = std::max(hi[k], pts.p[i][k]);
        albedo[k] += m.albedo[k];
      }
    }
    const double all = 1.0 / std::max(pts.count, 1);
    // Given back many times over, a paint's tint would dye the room: half of it goes. A field that
    // keeps a mood has its brightness from the lightmap, and needs half as much back and all the
    // hue.
    const double kept = std::clamp(spec.mood, 0.0, 1.0);
    const double fill = spec.fill * (1 - kept / 2), pale = (1 - kept) / 2;
    const double grey = 0.2126 * albedo[0] + 0.7152 * albedo[1] + 0.0722 * albedo[2];
    float r2 = 0;
    for (int k = 0; k < 3; k++) {
      tile.centre[k] = (lo[k] + hi[k]) / 2;
      r2 += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4;
      tile.albedo[k] =
          static_cast<float>(std::min((albedo[k] + (grey - albedo[k]) * pale) * all * fill, 0.8));
    }
    tile.radius = std::sqrt(r2);
    std::array<uint8_t, kAll> like;
    open_points(sheet, pts, like);
    const double each = 1.0 / static_cast<double>(std::max<ptrdiff_t>(
                                  std::count(pts.used, pts.used + kAll, true), 1));
    took.clear();
    for (uint32_t i = 0; i < asked.size(); i++) {
      const Asked& a = asked[i];
      if (a.colour <= 0) continue;
      double above = -sheet.d, away = 0;
      for (int k = 0; k < 3; k++) {
        above += sheet.n[k] * a.at.pos[k];
        away += (a.at.pos[k] - tile.centre[k]) * (a.at.pos[k] - tile.centre[k]);
      }
      if (above <= 1e-3) continue;
      if (!a.sun) {
        const double near = std::max(std::sqrt(away) - tile.radius, 0.0);
        const double reach = scene.lights[i].reach;
        if ((reach > 0 && near >= reach) ||
            a.colour * lamp_fall(scene.lights[i], near) < spec.faint)
          continue;
      }
      double best = 0;
      for (int k = 0; k < kAll; k++)
        if (pts.used[k]) best = std::max(best, given(i, pts.p[k], sheet.n));
      if (best * a.colour < spec.faint) continue;
      shafts++;
      Took one;
      one.lamp = static_cast<uint16_t>(i);
      one.seen = lamp_seen(solid, sheet, pts, a.at, spec.lamp_samples,
                           static_cast<float>(field.spacing), scratch, one.share.data());
      (one.seen == Seen::hidden ? n_hidden : one.seen == Seen::whole ? n_whole : n_edged)++;
      if (one.seen == Seen::hidden) continue;
      double sum = 0;
      for (int k = 0; k < kAll; k++)
        if (pts.used[k]) sum += given(i, pts.p[k], sheet.n) * one.share[static_cast<size_t>(k)];
      for (size_t k = 0; k < kAll; k++) one.share[k] = one.share[like[k]];
      one.mean = static_cast<float>(sum * each);
      one.weight = one.mean * a.colour;
      if (one.weight > spec.faint * 0.05) took.push_back(one);
    }
    if (lessons != nullptr) {
      LearnTile& l = (*lessons)[t];
      l.area = static_cast<float>(pts.count);
      for (const Took& one : took) {
        double d2 = 0;
        for (int k = 0; k < 3; k++) {
          const double d = scene.lights[one.lamp].pos[k] - tile.centre[k];
          d2 += d * d;
        }
        l.lamps.push_back({one.lamp, one.mean, static_cast<float>(std::sqrt(d2))});
      }
      float asks = 0;
      sample_mood(pts, 10, [&](const float rgb[3]) {
        for (size_t c = 0; c < 3; c++) l.want[c] += rgb[c];
        asks++;
      });
      for (size_t c = 0; c < 3; c++) l.want[c] /= std::max(asks, 1.0f);
      if (asks <= 0) l.area = 0;
    }
    std::stable_sort(took.begin(), took.end(),
                     [](const Took& a, const Took& b) { return a.weight > b.weight; });
    Work& w = work[t];
    w.crowd.fill(0);
    if (took.size() > kSlots) {
      n_crowd += took.size() - kSlots;
      for (size_t s = kSlots; s < took.size(); s++) {
        for (int k = 0; k < kRestAll; k++) {
          const int at = (k / kRestPoints) * 2 * kPoints + (k % kRestPoints) * 2;
          const double g =
              given(took[s].lamp, pts.p[at], sheet.n) * took[s].share[static_cast<size_t>(at)];
          for (int c = 0; c < 3; c++)
            w.crowd[size_t(k) * 3 + size_t(c)] +=
                static_cast<float>(g * scene.lights[took[s].lamp].colour[c]);
        }
      }
      took.resize(kSlots);
    }
    std::stable_partition(took.begin(), took.end(),
                          [](const Took& a) { return a.seen == Seen::edged; });
    std::fill(std::begin(tile.lamps), std::end(tile.lamps), kNoLamp);
    std::fill(std::begin(tile.share), std::end(tile.share), 0.0f);
    tile.page[0] = tile.page[1] = kNone;
    for (size_t s = 0; s < took.size(); s++) {
      tile.lamps[s] = took[s].lamp;
      tile.share[s] = took[s].mean;
      tile.named++;
      if (took[s].seen != Seen::edged) continue;
      tile.partial++;
      for (int k = 0; k < kAll; k++)
        w.edges.push_back(
            static_cast<uint8_t>(std::lround(took[s].share[static_cast<size_t>(k)] * 255)));
    }
    crevices(sheet, pts, like, scratch, w);
    if (mood && lessons == nullptr) {
      sample_mood(pts, 2, [&](const float rgb[3]) {
        for (size_t c = 0; c < 3; c++) w.mood[c] += rgb[c];
        w.moods++;
      });
    }
  }

  // The lightmap's light at every `step`th point of a tile that has any.
  template <class Take>
  void sample_mood(const TilePoints& pts, int step, const Take& take) const {
    for (int k = 0; k < kAll; k += step) {
      if (!pts.used[k]) continue;
      const double p[3] = {pts.p[k][0], pts.p[k][1], pts.p[k][2]};
      float rgb[3];
      if (mood(pts.tri[k], p, rgb)) take(rgb);
    }
  }

  void crevices(const Sheet& sheet, const TilePoints& pts, const std::array<uint8_t, kAll>& like,
                Blockers& near, Work& w) {
    w.open.fill(1);
    const auto reach = static_cast<float>(spec.occlusion);
    if (reach <= 0) return;
    faces_near(solid, sheet, pts, reach, near);
    if (near.empty()) return;
    static const auto dirs = hemisphere(kNearRays);
    for (int k = 0; k < kRestAll; k++) {
      const int own = (k / kRestPoints) * 2 * kPoints + (k % kRestPoints) * 2;
      const int at = like[static_cast<size_t>(own)];
      if (!pts.used[at]) continue;
      float o[3], sum = 0;
      for (int c = 0; c < 3; c++) o[c] = pts.p[at][c] + static_cast<float>(sheet.n[c]) * kLift;
      for (const auto& d : dirs) {
        float to[3];
        for (int c = 0; c < 3; c++)
          to[c] = static_cast<float>(sheet.u[c] * d[0] + sheet.v[c] * d[1] + sheet.n[c] * d[2]);
        const float x = nearest_block(near, o, to, 1e-4f, reach) / reach;
        sum += x * x;
      }
      w.open[static_cast<size_t>(k)] = sum / kNearRays;
    }
  }

  void corners() {
    std::map<std::tuple<uint32_t, int32_t, int32_t>, uint32_t> known;
    std::vector<float> away;
    TilePoints pts;
    for (uint32_t t = 0; t < field.tiles.size() && !stopped(); t++) {
      Tile& tile = field.tiles[t];
      tile_points(scene, field, lattice, t, pts);
      for (int c = 0; c < 4; c++) {
        const auto [at, fresh] =
            known.try_emplace({tile.sheet, tile.x + (c & 1), tile.y + (c >> 1)},
                              static_cast<uint32_t>(field.nodes.size()));
        const int p = kCorner[c];
        if (fresh) {
          field.nodes.push_back({});
          away.push_back(1e30f);
        }
        tile.node[c] = at->second;
        if (pts.away[p] >= away[at->second]) continue;
        away[at->second] = pts.away[p];
        Node& n = field.nodes[at->second];
        for (int k = 0; k < 3; k++) {
          n.p[k] = pts.p[p][k];
          n.n[k] = static_cast<float>(field.sheets[tile.sheet].n[k]);
        }
      }
    }
  }

  void gather() {
    const auto dirs = hemisphere(std::max(spec.gather, 8));
    std::vector<std::vector<Found>> links(field.nodes.size());
    std::vector<std::vector<Glint>> glints(field.nodes.size());
    still.assign(field.nodes.size(), {0, 0, 0});
    still_way.assign(field.nodes.size(), {0, 0, 0});
    open_sky.assign(field.nodes.size(), 0);
    sky_lit.assign(field.nodes.size(), 0);
    std::vector<uint8_t> blind(field.nodes.size(), 0);
    std::vector<uint32_t> sheet_of(field.nodes.size());
    for (const Tile& t : field.tiles)
      for (const uint32_t n : t.node) sheet_of[n] = t.sheet;
    crew(field.nodes.size(), workers, spec.stop, [&](size_t from, size_t to) {
      std::vector<SeenTile> hits;
      for (size_t i = from; i < to && !stopped(); i++) {
        const Node& node = field.nodes[i];
        const Sheet& sh = field.sheets[sheet_of[i]];
        hits.clear();
        int good = 0, open = 0;
        std::array<int, bake::kDomePieces> sky{};  // its rays that met each piece
        double light[3] = {0, 0, 0}, way[3] = {0, 0, 0};
        auto world = [&](uint32_t d, float out[3]) {
          for (int k = 0; k < 3; k++)
            out[k] = static_cast<float>(sh.u[k] * dirs[d][0] + sh.v[k] * dirs[d][1] +
                                        sh.n[k] * dirs[d][2]);
        };
        auto glow = [&](const float c[3], const float d[3]) {
          const double l = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
          for (int k = 0; k < 3; k++) {
            light[k] += c[k];
            way[k] += l * d[k];
          }
        };
        for (uint32_t d = 0; d < dirs.size(); d++) {
          bake::Ray r;
          for (int k = 0; k < 3; k++) r.o[k] = node.p[k] + node.n[k] * kLift;
          world(d, r.d);
          const bake::Hit h = bake::closest_hit(whole, r);
          // Out through a crack between two faces, or inside a wall: this way says nothing.
          if (h.hit() ? !h.front && !sky_face(h.tri) : shut) continue;
          if (!h.hit() || sky_face(h.tri)) {
            good++;
            open++;
            glow(scene.sky_toward(r.d), r.d);
            if (scene.dome) sky[static_cast<size_t>(bake::dome_piece(r.d))]++;
            continue;
          }
          good++;
          const uint32_t made = scene.tri_material[h.tri];
          double p[3], at[2];
          for (int k = 0; k < 3; k++) p[k] = r.o[k] + r.d[k] * h.t;
          const float* e = scene.materials[made].emit;
          if (std::max({e[0], e[1], e[2]}) > 0) {
            glow(e, r.d);
            std::array<int, 4> piece = {static_cast<int>(made), 0, 0, 0};
            for (size_t k = 0; k < 3; k++)
              piece[k + 1] = static_cast<int>(std::floor((p[k] + kGlowCut) / kGlowPiece));
            auto g = std::find_if(glints[i].begin(), glints[i].end(),
                                  [&](const Glint& x) { return x.piece == piece; });
            if (g == glints[i].end()) g = glints[i].insert(g, {piece, 0, {}, {}});
            g->rays++;
            for (size_t k = 0; k < 3; k++) {
              g->way[k] += r.d[k];
              g->at[k] += p[k];
            }
          }
          const uint32_t s = field.tri_sheet[h.tri];
          if (s == kNone) continue;
          const uint32_t t = tile_under(field, s, p, at);
          if (t != kNone) hits.push_back({t, d});
        }
        // A corner inside a wall, or all but: its neighbour's light is truer than what it glimpsed.
        blind[i] = good * 16 < static_cast<int>(dirs.size()) ? 1 : 0;
        if (good == 0) continue;
        open_sky[i] = static_cast<float>(open) / static_cast<float>(good);
        for (size_t k = 0; k < 3; k++) {
          still[i][k] = static_cast<float>(light[k] / good);
          still_way[i][k] = static_cast<float>(way[k] / good);
        }
        keep_links(hits, good, world, links[i]);
        for (size_t p = 0; scene.dome && p < sky.size(); p++) {
          if (sky[p] == 0) continue;
          sky_lit[i] += static_cast<float>(lum(scene.dome->light[p]) * sky[p] / good);
          links[i].push_back({{kSkyLink + static_cast<uint32_t>(p),
                               static_cast<float>(sky[p]) / static_cast<float>(good)},
                              {0, 0, 0}});
        }
        for (const Glint& g : glints[i]) {  // its number comes once every corner has looked
          const auto n = static_cast<double>(g.rays);
          links[i].push_back({{kNone, static_cast<float>(n / good)},
                              {static_cast<float>(g.way[0] / n), static_cast<float>(g.way[1] / n),
                               static_cast<float>(g.way[2] / n)}});
        }
      }
      rays += (to - from) * dirs.size();
    });
    if (stopped()) return;
    name_glows(scene, glints, links, field);
    field.dome = scene.dome;
    const auto first_sky = static_cast<uint32_t>(field.tiles.size() + field.glows.size());
    borrow(blind, links);
    size_t total = 0;
    for (const auto& l : links) total += l.size();
    field.links.reserve(total);
    ways.reserve(total);
    for (size_t i = 0; i < links.size(); i++) {
      field.nodes[i].first = static_cast<uint32_t>(field.links.size());
      field.nodes[i].count = static_cast<uint32_t>(links[i].size());
      for (const Found& f : links[i]) {
        field.links.push_back(f.link);
        uint32_t& to = field.links.back().tile;
        if (to >= kSkyLink) to = first_sky + (to - kSkyLink);
        ways.push_back(f.way);
      }
    }
  }

  // Each blind corner takes what one that sees does, the nearest along its sheet, tile by tile.
  template <class Links>
  void borrow(std::vector<uint8_t>& blind, Links& links) {
    constexpr int kFar = 16;  // tiles: past that a face is all inside
    std::vector<std::pair<uint32_t, uint32_t>> takes;
    for (int pass = 0; pass < kFar; pass++) {
      takes.clear();
      for (const Tile& t : field.tiles) {
        const auto* sees = std::find_if(std::begin(t.node), std::end(t.node),
                                        [&](uint32_t n) { return blind[n] == 0; });
        if (sees == std::end(t.node)) continue;
        for (const uint32_t n : t.node)
          if (blind[n] != 0) takes.emplace_back(n, *sees);
      }
      if (takes.empty()) return;
      for (const auto& [to, from] : takes) {
        if (blind[to] == 0) continue;
        blind[to] = 0;
        links[to] = links[from];
        still[to] = still[from];
        open_sky[to] = open_sky[from];
        sky_lit[to] = sky_lit[from];
        still_way[to] = still_way[from];
      }
    }
  }

  // The lamps' light on each tile, its mean.
  std::vector<std::array<float, 3>> direct() const {
    std::vector<std::array<float, 3>> out(field.tiles.size());
    for (size_t t = 0; t < out.size(); t++) {
      const Tile& tile = field.tiles[t];
      for (size_t c = 0; c < 3; c++) {
        double sum = 0;
        for (size_t s = 0; s < tile.named; s++)
          sum += scene.lights[tile.lamps[s]].colour[c] * tile.share[s];
        for (size_t k = 0; k < kRestAll; k++) sum += work[t].crowd[k * 3 + c] / kRestAll;
        out[t][c] = static_cast<float>(sum);
      }
    }
    return out;
  }

  void bounce(const std::vector<std::array<float, 3>>& lamps) {
    // What glows and the sky send nothing here: `still` has their light.
    std::vector<std::array<float, 3>> sent(field.senders(), {0, 0, 0});
    lean.assign(field.nodes.size(), {0, 0, 0});
    for (size_t i = 0; i < field.nodes.size(); i++)
      for (size_t k = 0; k < 3; k++) field.nodes[i].light[k] = 0;
    for (int pass = 0; pass <= spec.bounces && !stopped(); pass++) {
      core::parallel_bands(field.tiles.size(), workers, [&](size_t from, size_t to) {
        for (size_t t = from; t < to; t++) {
          const Tile& tile = field.tiles[t];
          for (size_t k = 0; k < 3; k++) {
            float e = lamps[t][k];
            for (const uint32_t n : tile.node) e += field.nodes[n].light[k] * 0.25f;
            sent[t][k] = e * tile.albedo[k];
          }
        }
      });
      core::parallel_bands(field.nodes.size(), workers, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++) {
          Node& n = field.nodes[i];
          float sum[3] = {still[i][0], still[i][1], still[i][2]};
          for (uint32_t l = n.first; l < n.first + n.count; l++) {
            const Link& link = field.links[l];
            for (size_t k = 0; k < 3; k++) sum[k] += sent[link.tile][k] * link.weight;
          }
          for (size_t k = 0; k < 3; k++) n.light[k] = sum[k];
          if (pass < spec.bounces) continue;
          double way[3] = {still_way[i][0], still_way[i][1], still_way[i][2]};
          for (uint32_t l = n.first; l < n.first + n.count; l++) {
            const std::array<float, 3>& s = sent[field.links[l].tile];
            const double y =
                (0.2126 * s[0] + 0.7152 * s[1] + 0.0722 * s[2]) * field.links[l].weight;
            for (size_t k = 0; k < 3; k++) way[k] += y * ways[l][k];
          }
          const double y = std::max(0.2126 * sum[0] + 0.7152 * sum[1] + 0.0722 * sum[2], 1e-9);
          for (size_t k = 0; k < 3; k++)
            lean[i][k] = y > 1e-7 ? static_cast<float>(way[k] / y) : n.n[k] * 0.67f;
        }
      });
    }
  }

  // The bounce again from the lamps' light as the gain leaves it. What reaches a corner by the
  // walls is then true to what those walls show, and the corner's own gain does not dim it: the
  // wall a lamp is set into has no other light.
  std::vector<std::array<float, 3>> bounce_held(std::vector<std::array<float, 3>> lamps) {
    for (size_t t = 0; t < lamps.size(); t++) {
      float g = 0;
      for (const uint32_t n : field.tiles[t].node) g += gain[n] * 0.25f;
      for (float& c : lamps[t]) c *= g;
    }
    bounce(lamps);
    round_whole = true;
    return lamps;
  }

  // What the lightmap and the field each give the corners, shared along the wall `rounds` times.
  Painted painted(const std::vector<std::array<float, 3>>& lamps, int rounds) const {
    Painted out;
    auto& [weigh, want, ours] = out;
    weigh.assign(field.nodes.size(), 0);
    want.assign(field.nodes.size(), {0, 0, 0});
    ours = want;
    for (size_t t = 0; t < field.tiles.size(); t++) {
      if (work[t].moods <= 0) continue;
      const Tile& tile = field.tiles[t];
      double e[3];
      for (size_t k = 0; k < 3; k++) {
        e[k] = lamps[t][k];
        for (const uint32_t n : tile.node) e[k] += field.nodes[n].light[k] * 0.25;
      }
      for (const uint32_t n : tile.node) {
        weigh[n] += work[t].moods;
        for (size_t k = 0; k < 3; k++) {
          ours[n][k] += e[k] * work[t].moods;
          want[n][k] += work[t].mood[k];
        }
      }
    }
    for (int round = 0; round < rounds; round++) {
      std::vector<double> w(ours.size(), 0);
      std::vector<std::array<double, 3>> a(ours.size(), {0, 0, 0}), o = a;
      for (const Tile& tile : field.tiles) {
        double sw = 0, so[3] = {0, 0, 0}, sa[3] = {0, 0, 0};
        for (const uint32_t n : tile.node) {
          sw += weigh[n] / 4;
          for (size_t k = 0; k < 3; k++) {
            so[k] += ours[n][k] / 4;
            sa[k] += want[n][k] / 4;
          }
        }
        for (const uint32_t n : tile.node) {
          w[n] += sw;
          for (size_t k = 0; k < 3; k++) {
            o[n][k] += so[k];
            a[n][k] += sa[k];
          }
        }
      }
      ours.swap(o);
      weigh.swap(w);
      want.swap(a);
    }
    return out;
  }

  // The gain at each corner: the lightmap's brightness over the field's, both taken over the tiles
  // round it, and what the lamps cannot explain left as light of its own.
  void keep_mood(const std::vector<std::array<float, 3>>& lamps) {
    // Two rounds of a tile's corners sharing: a metre or two of the wall. Lamps that learnt their
    // strength from this very light are near it already, so what is left keeps its own shape.
    const auto [weigh, want, ours] = painted(lamps, learnt ? 0 : 2);
    gain.assign(field.nodes.size(), 1);
    left.assign(field.nodes.size(), {0, 0, 0});
    for (size_t n = 0; n < field.nodes.size(); n++) {
      if (weigh[n] <= 0) continue;
      double aim[3], have[3];
      for (size_t k = 0; k < 3; k++) {
        aim[k] = want[n][k] / weigh[n];
        have[k] = ours[n][k] / weigh[n];
      }
      const double goal = lum(aim), mean = lum(have);
      // A lamp that learnt its strength everywhere else is wrong where the map has it dark.
      double g = std::clamp(goal / std::max(mean, 1e-5), learnt ? 0.1 : 0.35, 2.5);
      // The sky as it is drawn is no guess of the map's: the more of a corner's light is the sky's,
      // the less the lightmap may dim it.
      const double free = std::min(double{sky_lit[n]} / std::max(mean, 1e-5), 1.0);
      const auto let = [free](double x) { return x + (std::max(x, 1.0) - x) * free; };
      if (!learnt) {
        g = let(g);
        const double short_of = std::max(goal - mean * g, 0.0) * spec.mood / std::max(goal, 1e-6);
        for (size_t k = 0; k < 3; k++) left[n][k] = static_cast<float>(aim[k] * short_of);
      } else {
        // Where the lamps' colour is off, they step back until none of it is too much, by half at
        // the most, and what is left brings the map's own colour.
        double most = g;
        for (size_t k = 0; k < 3; k++) most = std::min(most, aim[k] / std::max(have[k], 1e-5));
        g = let(std::max(most, g * 0.5));
        for (size_t k = 0; k < 3; k++)
          left[n][k] = static_cast<float>(std::max(aim[k] - have[k] * g, 0.0) * spec.mood);
      }
      gain[n] = static_cast<float>(1 + (g - 1) * spec.mood);
    }
    share_round_bends(field.nodes, kBendReach, workers, spec.stop, gain, left);
  }

  void write() {
    field.rest.assign(field.tiles.size() * kRestAll * 3, 0);
    field.lean.assign(field.tiles.size() * kRestAll * 4, 0);
    size_t pages = 0;
    for (Tile& tile : field.tiles) {
      for (int p = 0; p * kPageLamps < tile.partial; p++)
        tile.page[p] = static_cast<uint32_t>(pages++);
    }
    field.pages.assign(pages * kAll * kPageLamps, 0);
    crew(field.tiles.size(), workers, spec.stop, [&](size_t from, size_t to) {
      for (size_t t = from; t < to; t++) {
        Tile& tile = field.tiles[t];
        const Work& w = work[t];
        for (size_t s = 0; s < tile.partial; s++) {
          uint8_t* page = &field.pages[size_t{tile.page[s / kPageLamps]} * kAll * kPageLamps];
          for (size_t k = 0; k < kAll; k++)
            page[k * kPageLamps + s % kPageLamps] = w.edges[s * kAll + k];
        }
        float g[4];
        for (int c = 0; c < 4; c++) g[c] = tile.gain[c] = gain.empty() ? 1.0f : gain[tile.node[c]];
        const float corner_open[4] = {w.open[0], w.open[kRestPoints - 1],
                                      w.open[kRestAll - kRestPoints], w.open[kRestAll - 1]};
        for (size_t k = 0; k < kRestAll; k++) {
          const float x = static_cast<float>(k % kRestPoints) / (kRestPoints - 1);
          const size_t row = k / kRestPoints;
          const float y = static_cast<float>(row) / (kRestPoints - 1);
          const float b[4] = {(1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y};
          float open = 0, gk = 0;
          for (size_t c = 0; c < 4; c++) {
            open += corner_open[c] * b[c];
            gk += g[c] * b[c];
          }
          const float crevice = std::clamp(w.open[k] / std::max(open, 0.05f), 0.3f, kOpenMost);
          int8_t* way = &field.lean[(t * kRestAll + k) * 4];
          way[3] = static_cast<int8_t>(std::lround(crevice / kOpenMost * 127));
          for (size_t c = 0; c < 3; c++) {
            float from_way = 0;
            for (size_t n = 0; n < 4; n++) from_way += lean[tile.node[n]][c] * b[n];
            way[c] = static_cast<int8_t>(std::clamp(from_way, -1.0f, 1.0f) * 127);
            float e = 0, extra = 0;
            for (size_t n = 0; n < 4; n++) {
              e += field.nodes[tile.node[n]].light[c] * b[n];
              if (!left.empty()) extra += left[tile.node[n]][c] * b[n];
            }
            field.rest[(t * kRestAll + k) * 3 + c] =
                (e * (round_whole ? 1.0f : gk) + extra) * crevice + w.crowd[k * 3 + c] * gk;
          }
        }
      }
    });
  }
};

}  // namespace

double lamp_fall(const bake::Light& light, double dist) {
  if (light.kind == bake::LightKind::sun) return 1;
  if (light.reach > 0 && dist >= light.reach) return 0;
  const double near = std::max(light.radius, light.core);
  double fall = 1 / (dist * dist + near * near);
  if (light.reach > 0) {
    const double q = dist / light.reach, w = 1 - q * q * q * q;
    fall *= w * w;
  }
  return fall;
}

double lamp_turn(const bake::Light& light, double off, double dist) {
  if (off <= 0) return 0;
  // wgsl/relight_types.wgsl's relight_glow.
  const double glow = light.kind == bake::LightKind::point
                          ? std::max(light.radius, light.core) * 0.25
                          : (light.kind == bake::LightKind::spot ? light.radius : 0.0);
  return (off + glow) / (dist + glow);
}

namespace {

// The lamps' colours and the sky's out of the lightmap, over tiles three times as wide as the
// field's. The bounce hangs on the colours sought, so it is worked out again as they settle.
Learnt learn(const bake::Scene& given, const Spec& spec, const MoodSample& mood) {
  constexpr int kPasses = 3;
  constexpr double kFarther = 2.5, kFar = 12;  // how far past its reach a lamp is looked for, m
  bake::Scene scene = given;
  scene.dome.reset();  // the lightmap was lit by a sky of the compiler's, alike all round
  Spec wide = spec;
  wide.spacing = spec.spacing * 3;
  wide.lamp_samples = 8;
  wide.gather = 64;
  wide.faint = spec.faint / 8;
  Learnt from;
  for (size_t i = 0; i < scene.lights.size(); i++) {
    bake::Light& l = scene.lights[i];
    LearntLamp lamp;
    std::copy(l.colour, l.colour + 3, lamp.colour.begin());
    lamp.core = l.core;
    lamp.reach = l.reach;
    from.lamps.push_back(lamp);
    if (l.reach > 0) l.reach = std::max(l.reach * kFarther, kFar);
  }
  for (size_t k = 0; k < 3; k++) from.sky[k] = scene.sky[k];
  const Learnt said = from;
  const Kin kin = find_kin(given.lights);
  Learnt at = said;
  Field field;
  Solver s(scene, wide, mood, field);
  std::vector<LearnTile> tiles;
  s.lessons = &tiles;
  s.prepare();
  if (s.stopped()) return at;
  // One said to be faint may be anything but.
  for (Asked& a : s.asked) a.colour = a.colour > 0 ? std::max(a.colour, 1.0) : 0;
  std::vector<std::array<float, 3>> light;
  const auto see = [&] {
    tiles.assign(field.tiles.size(), {});
    s.lamps();
  };
  const auto bounce = [&] {
    light.assign(tiles.size(), {});
    for (size_t t = 0; t < tiles.size(); t++)
      for (const LearnTile::Lit& l : tiles[t].lamps)
        for (size_t k = 0; k < 3; k++)
          light[t][k] += static_cast<float>(at.lamps[l.lamp].colour[k] * l.light);
    s.bounce(light);
    for (size_t t = 0; t < tiles.size(); t++) {
      LearnTile& tile = tiles[t];
      tile.sky = 0;
      tile.rest = {0, 0, 0};
      for (const uint32_t n : field.tiles[t].node) {
        tile.sky += s.open_sky[n] / 4;
        for (size_t k = 0; k < 3; k++)
          tile.rest[k] += (field.nodes[n].light[k] - s.open_sky[n] * scene.sky[k]) / 4;
      }
    }
  };
  const auto fit = [&] {
    learn_lamps(tiles, kin, from, spec.learn, at, spec.stop);
    for (size_t n = 0; n < s.still.size(); n++)
      for (size_t k = 0; k < 3; k++)
        s.still[n][k] += s.open_sky[n] * static_cast<float>(at.sky[k] - scene.sky[k]);
    for (size_t k = 0; k < 3; k++) scene.sky[k] = static_cast<float>(at.sky[k]);
  };
  see();
  if (s.stopped()) return at;
  s.gather();
  if (s.stopped()) return at;
  for (int pass = 0; pass < kPasses; pass++) {
    bounce();
    fit();
  }
  learn_falling(tiles, kin, scene.lights, spec.learn, at, spec.stop);
  if (s.stopped()) return at;
  for (size_t i = 0; i < scene.lights.size(); i++) {
    scene.lights[i].core = at.lamps[i].core;
    scene.lights[i].reach = at.lamps[i].reach;
    from.lamps[i].colour = at.lamps[i].colour;
  }
  // Seen again as they now are.
  s.asked.clear();
  s.ask();
  for (Asked& a : s.asked) a.colour = std::max(a.colour, 1.0);
  see();
  if (s.stopped()) return at;
  // Before the bounce, which one lamp far too strong would whiten for all its neighbours.
  forget_unseen(tiles, kin, said, at);
  for (int pass = 0; pass < kPasses; pass++) {
    bounce();
    fit();
  }
  dim_near(tiles, at);
  return at;
}

void learnt_lamp(const Learnt& learnt, size_t i, bake::Light& l) {
  if (i >= learnt.lamps.size()) return;
  const LearntLamp& lamp = learnt.lamps[i];
  std::copy(lamp.colour.begin(), lamp.colour.end(), l.colour);
  l.core = lamp.core;
  l.reach = lamp.reach;
}

Field solve(const bake::Scene& scene, const Spec& spec, const MoodSample& mood, bool learnt,
            Stats* stats, double (*now_ms)()) {
  Field field;
  auto now = [&] { return now_ms != nullptr ? now_ms() : 0.0; };
  const double t0 = now();
  Solver s(scene, spec, mood, field);
  s.learnt = learnt;
  s.prepare();
  if (s.stopped()) return {};
  const double t1 = now();
  s.lamps();
  if (s.stopped()) return {};
  const double t2 = now();
  s.gather();
  if (s.stopped()) return {};
  const double t3 = now();
  const auto lamps = s.direct();
  s.bounce(lamps);
  if (mood && spec.mood > 0) {
    s.keep_mood(lamps);
  } else if (mood) {
    const std::span<const float> sky = s.open_sky;
    s.gain = held_gain(s.painted(lamps, 2), s.sky_lit);
    const auto held = s.bounce_held(lamps);
    s.left = unsaid_light(s.painted(held, 0), scene.dome ? sky : sky.first(0));
    share_round_bends(field.nodes, kBendReach, s.workers, spec.stop, s.gain, s.left);
  }
  if (s.stopped()) return {};
  s.write();
  if (s.stopped()) return {};  // the last rows may be missing
  if (stats != nullptr) {
    stats->rays = s.rays;
    stats->shafts = s.shafts;
    stats->lit_whole = s.n_whole;
    stats->hidden = s.n_hidden;
    stats->edged = s.n_edged;
    stats->crowded = s.n_crowd;
    stats->ms_lattice = t1 - t0;
    stats->ms_lamps = t2 - t1;
    stats->ms_gather = t3 - t2;
    stats->ms_finish = now() - t3;
  }
  return field;
}

}  // namespace

bake::Light field_lamp(const Field& field, std::span<const bake::Light> lights, size_t i) {
  bake::Light l = lights[i];
  if (i < field.fixtures.size()) fit_lamp(field.fixtures[i], l);
  learnt_lamp(field.learnt, i, l);
  return l;
}

Field build_field(const bake::Scene& scene, const Spec& spec, const MoodSample& mood, Stats* stats,
                  double (*now_ms)()) {
  std::vector<Fixture> fixtures = find_fixtures(scene);
  bake::Scene lit = scene;
  for (size_t l = 0; l < fixtures.size(); l++) fit_lamp(fixtures[l], lit.lights[l]);
  Field out;
  if (mood && spec.learn > 0) {
    Learnt learnt = learn(lit, spec, mood);
    if (told(spec.stop)) return {};
    for (size_t l = 0; l < lit.lights.size(); l++) learnt_lamp(learnt, l, lit.lights[l]);
    for (size_t k = 0; k < 3; k++) lit.sky[k] = static_cast<float>(learnt.sky[k]);
    Spec known = spec;
    known.learn = 0;
    out = solve(lit, known, mood, true, stats, now_ms);
    out.learnt = std::move(learnt);
  } else {
    out = solve(lit, spec, mood, false, stats, now_ms);
  }
  if (told(spec.stop)) return {};
  out.fixtures = std::move(fixtures);
  return out;
}

}  // namespace ge::relight
