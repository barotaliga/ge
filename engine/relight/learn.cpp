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

// Kin: how far one is from the next and from the middle of them all, m, and how alike in hue.
constexpr double kNextFace = 0.6, kLampshade = 1.2, kOneHue = 0.35;

struct Seen {
  uint32_t tile;
  float light, dist;
};

// The tiles seen from the side of what lights them, the kin and after them the sky, and what is
// left of each tile's light. `parts`: a kin's lamps one by one, in the tiles' order; `sees`: their
// light summed, one a tile.
struct Lesson {
  const Kin& kin;
  size_t sky;
  std::vector<std::vector<Seen>> parts, sees;
  std::vector<double> weight;
  std::vector<std::array<double, 3>> left;
  std::vector<std::array<double, 3>> colour;  // each kin's

  Lesson(const std::vector<LearnTile>& tiles, const Kin& kin_, const Learnt& at)
      : kin(kin_),
        sky(kin.count),
        parts(sky + 1),
        sees(sky + 1),
        weight(tiles.size()),
        left(tiles.size()),
        colour(of_kin(at)) {
    for (uint32_t t = 0; t < tiles.size(); t++) {
      const LearnTile& tile = tiles[t];
      if (tile.area <= 0) continue;
      weight[t] = tile.area / (lum({tile.want[0], tile.want[1], tile.want[2]}) + kDark);
      for (size_t k = 0; k < 3; k++) left[t][k] = double{tile.want[k]} - tile.rest[k];
      for (const LearnTile::Lit& l : tile.lamps) {
        const uint32_t g = kin.of[l.lamp];
        const auto light = static_cast<float>(l.light * kin.share[l.lamp]);
        parts[g].push_back({t, light, l.dist});
        if (sees[g].empty() || sees[g].back().tile != t) sees[g].push_back({t, 0, 0});
        sees[g].back().light += light;
      }
      if (tile.sky > 0) sees[sky].push_back({t, tile.sky, 0});
    }
    for (size_t i = 0; i <= sky; i++) {
      for (const Seen& s : sees[i])
        for (size_t k = 0; k < 3; k++) left[s.tile][k] -= s.light * colour[i][k];
    }
  }

  // Each kin's colour out of its lamps', the sky's last.
  std::vector<std::array<double, 3>> of_kin(const Learnt& from) const {
    std::vector<std::array<double, 3>> out(sky + 1, {0, 0, 0});
    std::vector<double> shares(sky, 0);
    for (size_t i = 0; i < from.lamps.size(); i++) {
      shares[kin.of[i]] += kin.share[i];
      for (size_t k = 0; k < 3; k++) out[kin.of[i]][k] += from.lamps[i].colour[k];
    }
    for (size_t g = 0; g < sky; g++)
      for (double& c : out[g]) c = shares[g] > 0 ? c / shares[g] : 0;
    out[sky] = from.sky;
    return out;
  }

  void tell(Learnt& at) const {
    for (size_t i = 0; i < at.lamps.size(); i++)
      for (size_t k = 0; k < 3; k++) at.lamps[i].colour[k] = colour[kin.of[i]][k] * kin.share[i];
    at.sky = colour[sky];
  }
};

std::array<double, 3> hue(const bake::Light& l) {
  const double most = std::max({l.colour[0], l.colour[1], l.colour[2]});
  if (most <= 0) return {0, 0, 0};
  return {l.colour[0] / most, l.colour[1] / most, l.colour[2] / most};
}

double apart2(const std::array<double, 3>& a, const double* b) {
  double out = 0;
  for (size_t k = 0; k < 3; k++) out += (a[k] - b[k]) * (a[k] - b[k]);
  return out;
}

bool one_hue(const bake::Light& a, const bake::Light& b) {
  const std::array<double, 3> x = hue(a), y = hue(b);
  for (size_t k = 0; k < 3; k++)
    if (std::fabs(x[k] - y[k]) > kOneHue) return false;
  return true;
}
}  // namespace

Kin find_kin(std::span<const bake::Light> lights) {
  constexpr uint32_t kNobody = 0xffffffffu;
  Kin out;
  out.of.assign(lights.size(), kNobody);
  for (const bake::Light& l : lights)
    out.share.push_back(lum({l.colour[0], l.colour[1], l.colour[2]}));
  std::vector<double> most;
  std::vector<size_t> own;
  for (size_t i = 0; i < lights.size(); i++) {
    if (out.of[i] != kNobody) continue;
    // Grown from this one: whoever is near one of them and not far from the middle of all.
    own.assign(1, i);
    out.of[i] = static_cast<uint32_t>(most.size());
    std::array<double, 3> sum = {lights[i].pos[0], lights[i].pos[1], lights[i].pos[2]};
    for (size_t n = 0; n < own.size() && lights[i].kind != bake::LightKind::sun; n++) {
      const bake::Light& by = lights[own[n]];
      for (size_t o = i + 1; o < lights.size(); o++) {
        if (out.of[o] != kNobody || lights[o].kind != by.kind) continue;
        const auto count = static_cast<double>(own.size());
        const std::array<double, 3> middle = {sum[0] / count, sum[1] / count, sum[2] / count};
        if (apart2({by.pos[0], by.pos[1], by.pos[2]}, lights[o].pos) > kNextFace * kNextFace ||
            apart2(middle, lights[o].pos) > kLampshade * kLampshade ||
            !one_hue(lights[i], lights[o]))
          continue;
        out.of[o] = out.of[i];
        own.push_back(o);
        for (size_t k = 0; k < 3; k++) sum[k] += lights[o].pos[k];
      }
    }
    double best = 0;
    for (const size_t o : own) best = std::max(best, out.share[o]);
    most.push_back(best);
  }
  for (size_t i = 0; i < lights.size(); i++) {
    const double of = most[out.of[i]];
    out.share[i] = of > 0 ? out.share[i] / of : 1;
  }
  out.count = most.size();
  return out;
}

void learn_lamps(const std::vector<LearnTile>& tiles, const Kin& kin, const Learnt& from,
                 double hold, Learnt& at, const std::atomic<bool>* stop) {
  Lesson lesson(tiles, kin, at);
  const std::vector<std::array<double, 3>> said = lesson.of_kin(from);
  std::vector<double> whole(lesson.sky + 1, 0);
  for (size_t i = 0; i <= lesson.sky; i++)
    for (const Seen& s : lesson.sees[i]) whole[i] += lesson.weight[s.tile] * s.light * s.light;
  for (int round = 0; round < kRounds && !told(stop); round++) {
    for (size_t i = 0; i <= lesson.sky; i++) {
      if (whole[i] <= 0) continue;
      std::array<double, 3>& value = lesson.colour[i];
      const double keep = hold * whole[i];
      for (size_t k = 0; k < 3; k++) {
        double pull = keep * (said[i][k] - value[k]);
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
  lesson.tell(at);
}

void learn_falling(const std::vector<LearnTile>& tiles, const Kin& kin,
                   std::span<const bake::Light> lights, double hold, Learnt& at,
                   const std::atomic<bool>* stop) {
  constexpr double kNear[] = {1, 2, 4, 8}, kReach[] = {1, 0.7, 0.5, 0.35, 0.25};
  constexpr double kBetter = 1.02;  // what another shape has to gain to be worth it
  Lesson lesson(tiles, kin, at);
  // The kin's shape is looked for on the brightest of its lamps; the others fall as it does.
  std::vector<size_t> chief(lesson.sky);
  for (size_t i = lights.size(); i-- > 0;)
    if (kin.share[i] >= 1) chief[kin.of[i]] = i;
  struct Shape {
    double near = 1, reach = 1;
  };
  std::vector<Shape> shape(lesson.sky);
  std::vector<double> now, best, light;
  // The kin's light on each tile it sees were its shape `x`.
  const auto as = [&](size_t g, const Shape& x, std::vector<double>& out) {
    const bake::Light& lamp = lights[chief[g]];
    bake::Light l = lamp;
    if (x.near != 1) l.core = std::max(l.radius, l.core) * x.near;
    l.reach = lamp.reach * x.reach;
    out.assign(lesson.sees[g].size(), 0);
    size_t n = 0;
    for (const Seen& s : lesson.parts[g]) {
      while (lesson.sees[g][n].tile != s.tile) n++;
      const double whole = lamp_fall(lamp, s.dist);
      if (whole > 0) out[n] += s.light * lamp_fall(l, s.dist) / whole;
    }
  };
  for (int round = 0; round < 3; round++) {
    for (size_t g = 0; g < lesson.sky && !told(stop); g++) {
      const std::vector<Seen>& sees = lesson.sees[g];
      if (lights[chief[g]].kind == bake::LightKind::sun || sees.empty()) continue;
      std::array<double, 3>& mine = lesson.colour[g];
      as(g, shape[g], now);
      for (size_t n = 0; n < sees.size(); n++)
        for (size_t k = 0; k < 3; k++) lesson.left[sees[n].tile][k] += now[n] * mine[k];
      double most = 0;
      for (const double near : kNear) {
        for (const double reach : kReach) {
          as(g, {near, reach}, light);
          double whole = 0;
          std::array<double, 3> pull{};
          for (size_t n = 0; n < sees.size(); n++) {
            const double w = lesson.weight[sees[n].tile] * light[n];
            whole += w * light[n];
            for (size_t k = 0; k < 3; k++) pull[k] += w * lesson.left[sees[n].tile][k];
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
          mine = colour;
          shape[g] = {near, reach};
        }
      }
      const std::vector<double>& held = most > 0 ? best : now;
      for (size_t n = 0; n < sees.size(); n++)
        for (size_t k = 0; k < 3; k++) lesson.left[sees[n].tile][k] -= held[n] * mine[k];
    }
  }
  lesson.tell(at);
  for (size_t i = 0; i < lights.size(); i++) {
    const Shape& x = shape[kin.of[i]];
    if (x.near != 1) at.lamps[i].core = std::max(lights[i].radius, lights[i].core) * x.near;
    at.lamps[i].reach = lights[i].reach * x.reach;
  }
}

void forget_unseen(const std::vector<LearnTile>& tiles, const Kin& kin, const Learnt& said,
                   Learnt& at) {
  std::vector<bool> seen(kin.count, false);
  for (const LearnTile& t : tiles) {
    if (t.area <= 0) continue;
    for (const LearnTile::Lit& l : t.lamps)
      if (l.light > 0) seen[kin.of[l.lamp]] = true;
  }
  for (size_t i = 0; i < at.lamps.size(); i++)
    if (!seen[kin.of[i]]) at.lamps[i] = said.lamps[i];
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
