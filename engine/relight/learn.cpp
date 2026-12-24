// The colours by coordinate descent: each lamp in turn takes the value that leaves least over all
// the tiles it reaches with the others as they are, until they settle.
//
// ge:summary Defines learn_lamps and learn_falling: least squares over tiles, a lamp at a time
// ge:keywords relight learn_lamps learn_falling coordinate-descent non-negative least-squares
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/learn.hpp"

#include <algorithm>
#include <cmath>

#include "relight/crew.hpp"
#include "relight/field.hpp"

namespace ge::relight {

namespace {
constexpr int kRounds = 40;
constexpr double kDark = 0.02;  // light under this is as good as none: no tile weighs more for it

double lum(const std::array<double, 3>& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

struct Seen {
  uint32_t tile;
  float light, dist;
};

// The tiles seen from the side of what lights them, the lamps and after them the sky, and what is
// left of each tile's light.
struct Lesson {
  size_t sky;
  std::vector<std::vector<Seen>> sees;
  std::vector<double> weight;
  std::vector<std::array<double, 3>> left;

  Lesson(const std::vector<LearnTile>& tiles, const Learnt& at)
      : sky(at.lamps.size()), sees(sky + 1), weight(tiles.size()), left(tiles.size()) {
    for (uint32_t t = 0; t < tiles.size(); t++) {
      const LearnTile& tile = tiles[t];
      if (tile.area <= 0) continue;
      weight[t] = tile.area / (lum({tile.want[0], tile.want[1], tile.want[2]}) + kDark);
      for (size_t k = 0; k < 3; k++) left[t][k] = double{tile.want[k]} - tile.rest[k];
      for (const LearnTile::Lit& l : tile.lamps) sees[l.lamp].push_back({t, l.light, l.dist});
      if (tile.sky > 0) sees[sky].push_back({t, tile.sky, 0});
    }
    for (size_t i = 0; i <= sky; i++) {
      const std::array<double, 3>& c = i < sky ? at.lamps[i].colour : at.sky;
      for (const Seen& s : sees[i])
        for (size_t k = 0; k < 3; k++) left[s.tile][k] -= s.light * c[k];
    }
  }
};
}  // namespace

void learn_lamps(const std::vector<LearnTile>& tiles, const Learnt& from, double hold, Learnt& at,
                 const std::atomic<bool>* stop) {
  Lesson lesson(tiles, at);
  std::vector<double> whole(lesson.sky + 1, 0);
  for (size_t i = 0; i <= lesson.sky; i++)
    for (const Seen& s : lesson.sees[i]) whole[i] += lesson.weight[s.tile] * s.light * s.light;
  for (int round = 0; round < kRounds && !told(stop); round++) {
    for (size_t i = 0; i <= lesson.sky; i++) {
      if (whole[i] <= 0) continue;
      const std::array<double, 3>& first = i < lesson.sky ? from.lamps[i].colour : from.sky;
      std::array<double, 3>& value = i < lesson.sky ? at.lamps[i].colour : at.sky;
      const double keep = hold * whole[i];
      for (size_t k = 0; k < 3; k++) {
        double pull = keep * (first[k] - value[k]);
        for (const Seen& s : lesson.sees[i])
          pull += lesson.weight[s.tile] * s.light * lesson.left[s.tile][k];
        const double next = std::max(value[k] + pull / (whole[i] + keep), 0.0);
        const double step = next - value[k];
        if (step == 0) continue;
        value[k] = next;
        for (const Seen& s : lesson.sees[i]) lesson.left[s.tile][k] -= s.light * step;
      }
    }
  }
}

void learn_falling(const std::vector<LearnTile>& tiles, std::span<const bake::Light> lights,
                   double hold, Learnt& at, const std::atomic<bool>* stop) {
  constexpr double kNear[] = {1, 2, 4, 8}, kReach[] = {1, 0.7, 0.5, 0.35, 0.25};
  constexpr double kBetter = 1.02;  // what another shape has to gain to be worth it
  Lesson lesson(tiles, at);
  std::vector<double> best, light;
  for (int round = 0; round < 3; round++) {
    for (size_t i = 0; i < lesson.sky && !told(stop); i++) {
      const std::vector<Seen>& sees = lesson.sees[i];
      if (lights[i].kind == bake::LightKind::sun || sees.empty()) continue;
      LearntLamp& lamp = at.lamps[i];
      bake::Light now = lights[i];
      now.core = lamp.core;
      now.reach = lamp.reach;
      const auto as = [&](const bake::Light& l, const Seen& s) {
        const double whole = lamp_fall(lights[i], s.dist);
        return whole > 0 ? s.light * lamp_fall(l, s.dist) / whole : 0.0;
      };
      for (const Seen& s : sees)
        for (size_t k = 0; k < 3; k++) lesson.left[s.tile][k] += as(now, s) * lamp.colour[k];
      double most = 0;
      LearntLamp pick = lamp;
      best.assign(sees.size(), 0);
      for (const double near : kNear) {
        for (const double reach : kReach) {
          bake::Light l = lights[i];
          l.core = std::max(l.radius, l.core) * near;
          l.reach = lights[i].reach * reach;
          double whole = 0;
          std::array<double, 3> pull{};
          light.clear();
          for (const Seen& s : sees) {
            const double x = as(l, s), w = lesson.weight[s.tile] * x;
            light.push_back(x);
            whole += w * x;
            for (size_t k = 0; k < 3; k++) pull[k] += w * lesson.left[s.tile][k];
          }
          if (whole <= 0) continue;
          double gain = 0;
          std::array<double, 3> colour{};
          for (size_t k = 0; k < 3; k++) {
            colour[k] = std::max(pull[k] / (whole * (1 + hold)), 0.0);
            gain += colour[k] * (2 * pull[k] - colour[k] * whole);
          }
          if (gain <= most * kBetter) continue;
          most = gain;
          best = light;
          pick.colour = colour;
          pick.core = l.core;
          pick.reach = l.reach;
        }
      }
      if (most > 0) lamp = pick;
      for (size_t n = 0; n < sees.size(); n++)
        for (size_t k = 0; k < 3; k++)
          lesson.left[sees[n].tile][k] -= (most > 0 ? best[n] : as(now, sees[n])) * lamp.colour[k];
    }
  }
}

void forget_unseen(const std::vector<LearnTile>& tiles, const Learnt& said, Learnt& at) {
  std::vector<bool> seen(at.lamps.size(), false);
  for (const LearnTile& t : tiles) {
    if (t.area <= 0) continue;
    for (const LearnTile::Lit& l : t.lamps)
      if (l.light > 0) seen[l.lamp] = true;
  }
  for (size_t i = 0; i < at.lamps.size(); i++)
    if (!seen[i]) at.lamps[i] = said.lamps[i];
}

void dim_near(const std::vector<LearnTile>& tiles, Learnt& at) {
  constexpr double kOver = 1.25, kBare = 8;
  struct Reach {
    double most = 0;
    double nearest = 1e9, bare = 1e9;  // the tiles the lightmap covers, and those it does not
  };
  std::vector<Reach> reach(at.lamps.size());
  for (const LearnTile& t : tiles) {
    const double want = t.area > 0 ? lum({t.want[0], t.want[1], t.want[2]}) : 0;
    for (const LearnTile::Lit& l : t.lamps) {
      Reach& r = reach[l.lamp];
      r.most = std::max(r.most, want);
      double& nearest = t.area > 0 ? r.nearest : r.bare;
      nearest = std::min(nearest, double{l.dist});
    }
  }
  for (size_t i = 0; i < at.lamps.size(); i++) {
    LearntLamp& l = at.lamps[i];
    const Reach& r = reach[i];
    if (r.most <= 0) continue;
    const double full = lum(l.colour) / r.most;
    const double wide =
        std::max(full / kOver - r.nearest * r.nearest, full / kBare - r.bare * r.bare);
    if (wide > l.core * l.core) l.core = std::sqrt(wide);
  }
}

}  // namespace ge::relight
