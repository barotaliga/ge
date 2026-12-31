// What the tests of Shooter's Edge's fallen bodies (client/figures/fallen.hpp) share: a made-up man
// with a rifle (engine/ragdoll/mannequin.hpp) standing in the world, his bones, and floors to fall
// on.
//
// ge:summary A made-up man, his bones and the floors he falls on, for the fallen bodies' tests
// ge:keywords test ragdoll fallen makeup mannequin support floor
// ge:skill shooter testing
#pragma once

#include <memory>
#include <vector>

#include "ragdoll/mannequin.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/client/figures/fallen.hpp"

namespace ge::test {

inline constexpr double kManScale = 0.025;  // the mannequin's units, m

struct Man {
  ragdoll::Mannequin mesh = ragdoll::make_mannequin();
  std::shared_ptr<const shooters_edge::client::Makeup> makeup;

  // Its mesh in frame `f` with its feet at `at` in the world, m.
  std::vector<core::Vec3> stand(const core::Vec3& at, int32_t f = 0) const {
    std::vector<core::Vec3> out;
    for (int32_t v = 0; v < mesh.verts; ++v) {
      const core::Vec3& p = mesh.at[size_t(f) * size_t(mesh.verts) + size_t(v)];
      out.push_back({at.x + p.x * kManScale, at.y + p.y * kManScale, at.z - p.z * kManScale});
    }
    return out;
  }
};

inline const Man& man() {
  static const Man m = [] {
    Man made;
    shooters_edge::client::MakeupFrames f;
    f.at = made.mesh.at;
    f.tris = made.mesh.tris;
    f.verts = uint32_t(made.mesh.verts);
    f.frames = uint32_t(made.mesh.frames);
    made.makeup = shooters_edge::client::make_up(made.mesh.skeleton, f);
    return made;
  }();
  return m;
}

// Solid ground under height 0, 200 m across; with a `gap` nothing past x = `gap` (an edge, m).
struct Floor {
  shooter::BoxHull box;
  shooter::Hull hull;
  explicit Floor(float gap = 100)
      : box(shooter::make_box_hull({-4000, -4000, -400}, {gap * 40, 4000, 0})), hull(box.hull()) {}
  Floor(const Floor&) = delete;
};

// `man` laid down dead at `at` (his feet), as entity `entity`; his place.
inline int32_t drop_man(shooters_edge::client::FallenBodies& f,
                        const shooters_edge::client::FallenWorld& world, const core::Vec3& at,
                        double t, int entity = 5, const core::Vec3& velocity = {0, 0, 0}) {
  shooters_edge::client::Born born;
  born.figure.entity = entity;
  born.figure.dead = true;
  born.figure.at[0] = at.x, born.figure.at[1] = at.y + 0.6, born.figure.at[2] = at.z;
  born.makeup = man().makeup;
  born.scale = kManScale;
  born.velocity = velocity;
  const std::vector<core::Vec3> verts = man().stand(at);
  born.verts = verts;
  const double eye[3] = {0, 1, 0};
  return shooters_edge::client::lay_down(f, world, born, eye, t);
}

}  // namespace ge::test
