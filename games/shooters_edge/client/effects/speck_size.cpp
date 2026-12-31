// The classic look's specks sized by their depth (speck_size.hpp).
//
// ge:summary Each classic speck's size by its depth before the eye
// ge:keywords classic-specks speck-size depth size_classic_specks
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_worn_effects_test.cpp
#include "shooters_edge/client/effects/speck_size.hpp"

#include "bsp/map.hpp"
#include "shooters_edge/classic/app/classic_specks.hpp"

namespace shooters_edge::client {

void size_classic_specks(std::span<ge::render::Particle> specks, const SpeckView& view) {
  for (ge::render::Particle& q : specks) {
    if (q.grow > 0) continue;
    double depth = 0;
    for (int k = 0; k < 3; ++k) depth += (double(q.p[k]) - view.eye[k]) * view.forward[k];
    const double units = depth / ge::bsp::kUnitM;
    const double scale =
        view.software ? ge::classic::classic_speck_scale(true, units, view.width_px, view.focal_px)
        : view.quake
            ? ge::classic::quake_gl_dot_scale(units)
            : ge::classic::classic_speck_scale(false, units, view.width_px, view.focal_px) *
                  view.gl_share;
    q.size *= static_cast<float>(scale);
  }
}

}  // namespace shooters_edge::client
