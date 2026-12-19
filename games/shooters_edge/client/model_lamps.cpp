// The map's lamps on a model: the share and the way of its light (model_lamps.hpp).
//
// ge:summary The map's lamps on a model: the share and the way of its light, the self-shading split
// ge:keywords model-light self-shadow lamps_on_model shade_by_lamps
// ge:skill render shooter
// ge:test tests/shooters_edge_model_lamps_test.cpp
#include "shooters_edge/client/model_lamps.hpp"

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"

namespace shooters_edge::client {

namespace {

double tint_of(double r, double g, double b) {
  const double top = std::max({r, g, b, 1e-9});
  return (0.2126 * r + 0.7152 * g + 0.0722 * b) / top;
}

}  // namespace

void lamps_of(std::span<const ge::brush::app::GpuLight> lights, std::vector<Lamp>& out) {
  out.clear();
  for (const ge::brush::app::GpuLight& l : lights) {
    if (l.more[2] < 0.5 || l.info[2] > 0.5 || l.colour[3] > 0.5) continue;
    out.push_back({{l.pos[0], l.pos[1], l.pos[2]},
                   l.pos[3] / 1.5,
                   tint_of(l.colour[0], l.colour[1], l.colour[2])});
  }
}

void lamps_of(std::span<const ge::brush::app::PointLight> lights, std::vector<Lamp>& out) {
  out.clear();
  for (const ge::brush::app::PointLight& l : lights) {
    if (l.physical || l.reach <= 0) continue;
    out.push_back(
        {{l.pos[0], l.pos[1], l.pos[2]}, l.reach, tint_of(l.colour[0], l.colour[1], l.colour[2])});
  }
}

LampsOnModel lamps_on_model(std::span<const Lamp> lamps, const double mid[3], double floor_light,
                            const LampClear& clear) {
  LampsOnModel on;
  if (floor_light <= 0) return on;
  double given = 0;
  double pull[3] = {0, 0, 0};
  for (const Lamp& lamp : lamps) {
    const double way[3] = {lamp.pos[0] - mid[0], lamp.pos[1] - mid[1], lamp.pos[2] - mid[2]};
    const double d = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    if (d >= lamp.end || d < 1e-6) continue;
    const double weight = (lamp.end - d) / ge::brush::kUnitM / 255.0 * lamp.tint;
    if (weight <= 0 || (clear && !clear(lamp.pos, mid))) continue;
    given += weight;
    for (int c = 0; c < 3; c++) pull[c] += way[c] / d * weight;
  }
  const double size = std::sqrt(pull[0] * pull[0] + pull[1] * pull[1] + pull[2] * pull[2]);
  if (given <= 0 || size <= 1e-9) return on;
  on.share = std::min(given / floor_light, kLampMost);
  for (int c = 0; c < 3; c++) on.toward[c] = pull[c] / size;
  return on;
}

LampsOnModel lamps_on_model(std::span<const ge::brush::app::GpuLight> lamps, const double mid[3],
                            double floor_light, const LampClear& clear) {
  std::vector<Lamp> as;
  lamps_of(lamps, as);
  return lamps_on_model(std::span<const Lamp>(as), mid, floor_light, clear);
}

ModelShade shade_by_lamps(const LampsOnModel& on, const float l[3], float ambient_share,
                          float shade_share, const float classic_dir[3]) {
  ModelShade out;
  const double s = std::clamp(on.share, 0.0, 1.0);
  const double both = double(ambient_share) + shade_share;
  double v[3];
  for (int c = 0; c < 3; c++)
    v[c] = shade_share * (1 - s) * classic_dir[c] + (1 - kLampBounce) * both * s * on.toward[c];
  const double size = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  for (int c = 0; c < 3; c++) {
    out.ambient[c] = float(l[c] * (ambient_share * (1 - s) + kLampBounce * both * s));
    out.shade[c] = float(l[c] * size);
    out.dir[c] = size > 1e-9 ? float(v[c] / size) : classic_dir[c];
  }
  const double lamps = (1 - kLampBounce) * both * s, classic = shade_share * (1 - s);
  out.self_shadow = lamps > 0 ? float(lamps / (lamps + classic)) : 0.0f;
  return out;
}

}  // namespace shooters_edge::client
