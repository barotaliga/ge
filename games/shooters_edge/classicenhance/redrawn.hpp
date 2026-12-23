// THE WALLS REDRAWN: a texture drawn anew, large, by an upscaler that keeps its pictures apart from
// the textures stage's (classic/enhance/upscalers.hpp: `r_upscaler` 2 and any after it). Today that
// is the texture grower (blueprint/draw.hpp): the painted texture traced into shapes, told apart by
// what it is made of, and drawn again with a height, normal and roughness of its own.
//
// - What it is made of comes from the texture's name by the grower's words, else from the game's
//   own words for its textures (`material_of`), else from the picture.
// - The glow is the textures stage's own (the kernel's, over the texels the game draws at full
//   brightness), so a lamp lights the same whoever drew it.
// - Skies, liquids and flames are LEFT to the textures stage (`left_as_enhanced`): they move, and
//   the picture draws them its own way. So is a texture too small to hold a shape, or so large that
//   its redrawing would not fit in memory beside the others.
// - Several are drawn at once: a texture takes about a second of one core at 4 times the size.
//
// ge:summary A wall's texture redrawn large from its shapes and materials, for r_upscaler 2
// ge:keywords redrawn redraw_texture blueprint grower r_upscaler walls floors left_as_enhanced
// ge:skill classicenhance textures
// ge:test tests/shooters_edge_classicenhance_redrawn_test.cpp
#pragma once

#include <cstddef>
#include <span>

#include "shooters_edge/classic/enhance/upscalers.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

namespace ge::classicenhance {

// Raised when what the stage writes changes: its own steps', or the grower's drawing.
inline constexpr int kRedrawnStageVersion = 1;

// Whether `t`, of `material`, stays as the textures stage made it.
bool left_as_enhanced(const PackTexture& t, Material material, int scale);

// `t` redrawn `o.scale` times larger by `by`; `palette` colours a paletted one.
Enhanced redraw_texture(const PackTexture& t, Material material, const classic::Palette& palette,
                        const classic::UpscalerRow& by, const EnhanceOptions& o);

// How many to redraw at once: this machine's cores less one, and no more than their size lets into
// memory together.
size_t redraw_workers(std::span<const PackTexture> textures, int scale);

}  // namespace ge::classicenhance
