// A HELD SKIN'S MATERIAL LIT ON THE CPU: the reference of the view-model pass's material look
// (render/viewmodel.wgsl with its `material` feature), for the labs and tests. A skin with a normal
// or a surface picture (`Skin::has_material`) is lit by the same held light as any other
// (light.hpp), with
//
// - its FINE NORMAL from the picture, in a frame worked out from the triangle's own points and
//   texture coordinates (no tangents stored; right in either hand);
// - GGX highlights by its roughness, head-on reflectance 4 % or, for metal, its own colour (the
//   light's own `gloss` and `shininess` are the plain look's and are not read here);
// - its OCCLUSION on the even light and on the reflections;
// - a REFLECTION of the held light's ambient, brighter overhead than under. The GPU reflects the
//   room itself where the game gives it a probe; with none it draws this one;
// - its OWN LIGHT, past white when it is told to be: a bloom picks it up.
//
// ge:summary The held skin's material on the CPU: normal picture, GGX, occlusion, reflection
// ge:keywords viewmodel material pbr normal-map ggx roughness metalness occlusion reflection
// ge:keywords shade_material read_material cpu-reference emissive
// ge:skill render
// ge:test tests/viewmodel_material_test.cpp
#pragma once

#include "viewmodel/held.hpp"
#include "viewmodel/light.hpp"

namespace ge::viewmodel {

// What a point of a material skin is made of.
struct MaterialPoint {
  float albedo[3] = {0.5f, 0.5f, 0.5f};  // linear
  float bump[3] = {0, 0, 1};             // the picture's normal: along u, up the picture, out
  float rough = 0.5f, metal = 0;
  float occ = 1;                  // the occlusion, 1 open
  float emissive[3] = {0, 0, 0};  // its own light, the held unit
};

// The skin at (u, v), each picture between its four nearest texels, repeating.
MaterialPoint read_material(const Skin& skin, float u, float v);

// A picture's normal `bump` about the unit normal `n` of a surface whose edges are `e1`, `e2` with
// the coordinates' changes `d1`, `d2` along them (view).
void bump_normal(const float bump[3], const float n[3], const float e1[3], const float e2[3],
                 const float d1[2], const float d2[2], float out[3]);

// The light (the held unit) leaving `m` toward the eye at `p` (view, m), its fine normal `n` over
// the smooth surface's `face`.
void shade_material(const Lighting& l, const MaterialPoint& m, const float p[3], const float n[3],
                    const float face[3], float out[3]);

}  // namespace ge::viewmodel
