// A SKY OF CLOUD FOR A LAB: a named stack of cloud kinds (render/cloud_kinds.hpp) laid over a view,
// each layer in the middle of its kind's bands.
//
// ge:summary A named stack of cloud kinds laid over a lab's view, moving with its clock
// ge:keywords lab clouds cloud-stack lay_clouds cloud-kinds sky gpu-water
// ge:skill render labs
#pragma once

#include <algorithm>
#include <string>

#include "render/cloud_kinds.hpp"
#include "render/clouds.hpp"
#include "render/view.hpp"

namespace ge::lab {

// The stack's layers, each kind at the middle of its bands (the first layer's cover `cover` where
// that is not negative), all under one wind that veers and freshens with height, `t` seconds on.
inline void lay_clouds(const std::string& stack, double cover, double t, render::FrameView& v) {
  constexpr double kDeg = 3.14159265358979323846 / 180;
  const render::CloudKind* kinds[render::kCloudLayers] = {};
  int n = 0;
  render::cloud_stack_named(stack, kinds, n);
  v.clouds.count = n;
  for (int i = 0; i < n; ++i) {
    const render::CloudKind& k = *kinds[i];
    render::CloudLayer& l = v.clouds.layers[i];
    const auto mid = [](const double b[2]) { return 0.5 * (b[0] + b[1]); };
    const double depth = mid(k.depth);
    l.base_m = mid(k.base);
    l.top_m = l.base_m + depth;
    render::take_form(k, depth, l);
    l.cover = i == 0 && cover >= 0 ? cover : mid(k.cover);
    l.cell_m = mid(k.cell);
    l.warp = 1.0;
    const double speed = std::max(k.speed, 5 + l.base_m * 0.002);
    l.heading = (70 + 25 * i) * kDeg;
    l.drift_m = 9000.0 + 5300.0 * i + speed * t;
    l.evolve = 2.7 + 1.9 * i + t / k.life;
  }
}

}  // namespace ge::lab
