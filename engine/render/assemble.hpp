// A FIGURE BUILT FROM PIECES (docs/rendering.md § Built from pieces): somebody appearing out of
// nothing on a dry teleporter's pad, put together by dust and glowing flakes that stream in on a
// wind, chip after chip from the feet up, the way a figure falling to dust looks run backwards. The
// same for the weapon in the hands of the one who arrived, from the grip to the muzzle.
//
// It is one setting of the morph pass's and the view-model pass's warp (render/morph.hpp's
// MorphWarp with `flakes` over 0): a game keeps when somebody arrived and hands each draw of him
// `assemble_body`'s warp for his age, and the passes draw the rest:
// - THE PIECES: the surface comes in irregular chips, each glowing as it lands and cooling.
// - THE GRAINS: what is not built yet shows at once as sparse glowing specks, so he is seen, and
//   can be aimed at, from the first frame.
// - THE FLAKES: chips of ash and embers flying to where each piece lands, on the GPU alone: no
//   particle is kept or uploaded, they follow the figure's own animation, and fewer are drawn the
//   smaller he stands in the picture.
// Whole (`shown` 1) the draw is the plain draw again, bit for bit, and costs what it always did.
//
// ge:summary A figure or a held weapon built from dust and glowing flakes: its timing and its
// ge:summary flakes
// ge:keywords assemble construct built-from-pieces flakes embers ash dust teleport arrival appear
// ge:keywords pad spawn materialize assemble_body assemble_held assemble_glow flake_count
// ge:keywords flake_picks
// ge:skill render
// ge:test tests/render_assemble_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "render/morph.hpp"

namespace ge::render {

// Matches wgsl/flakes.wgsl. A model's landing triangles, strewn over its surface by area.
inline constexpr uint32_t kFlakePicks = 512;
inline constexpr uint32_t kBodyFlakes = 1600;  // of a figure that fills the picture, `flakes` 1
inline constexpr uint32_t kHeldFlakes = 700;   // of a held weapon

struct AssembleLook {
  double body_s = 0.8;  // from nothing to whole
  double held_s = 0.6;
  float flakes = 1;                        // 0..1: how many flakes and grains (0: neither)
  float glow[3] = {1.0f, 0.36f, 0.08f};    // the embers' light, linear, over the scene's white
  float ash[3] = {0.23f, 0.205f, 0.185f};  // the flakes' own colour on their way
};

// The warp of a figure that appeared `age_s` ago: built from the feet up. `feet` and `head`: its
// height below and above the draw's position, m (feet below 0). `seed`: any number, one a figure;
// it turns the wind too. Past `body_s`, whole.
MorphWarp assemble_body(const AssembleLook& look, double age_s, float feet, float head, float seed);
// The warp of the weapon in his hands (HeldDraw::warp): from the grip (`back`, the held frame's z,
// m) to the muzzle (`front`).
MorphWarp assemble_held(const AssembleLook& look, double age_s, float back, float front,
                        float seed);
// How strongly the pieces light the room round him, 0..1, for a lamp a game may set in his middle:
// up at once, gone when he is whole.
float assemble_glow(const AssembleLook& look, double age_s);

// The triangles flakes land on, `kFlakePicks` of them appended to `out`: each triangle as often as
// its share of the surface. Nothing for a model with no surface.
bool flake_picks(std::span<const float> positions, std::span<const uint32_t> indices,
                 std::vector<uint32_t>& out);
// The flakes of a figure under `warp`, `most` of them when it fills the picture: fewer the farther
// it stands (`away_m`) under the lens `fov_y`; none when whole, gone, or not built from pieces.
uint32_t flake_count(const MorphWarp& warp, double away_m, double fov_y, uint32_t most);

}  // namespace ge::render
