// ONE CLASSIC TEXTURE ENHANCED: the small painted picture a game carries, drawn anew several times
// larger by the texture grower (blueprint/picture.hpp) and turned into the surface set a modern
// material reads:
//
// - **albedo**: the picture traced into shapes, told apart by what it is made of, and drawn again
//   with its edges sharp and its grain kept; shrunk back it is the source again.
// - **height**, **normal** (tangent space, +Y up the picture, `n * 0.5 + 0.5`), **roughness**: read
//   from the painted light and from what each part is made of.
// - **emissive**: the colour of the texels that light themselves (a paletted game's fullbright
//   ones, or the glow a full-colour game's material names), black everywhere else; only when some
//   texel does (`Enhanced::glows`).
//
// What it is made of comes from the texture's name by the grower's words, else from the game's own
// words for its textures (`material_of`), else from the picture. A wall repeats, so its maps do
// too; a model's skin does not (`EnhanceOptions::tiles`). A liquid keeps a third of its relief; a
// sky has the albedo only. The same input gives the same bytes every time, on any thread; several
// may be made at once, and wait for each other when they would not fit in memory together.
//
// ge:summary One classic texture drawn anew large, with its height, normal, roughness and glow maps
// ge:keywords texture upscale super-resolution blueprint grower redrawn enhance_texture grow_large
// ge:keywords albedo normal-map height-map roughness emissive fullbright palette tileable skin
// ge:skill classicenhance textures
// ge:test tests/shooters_edge_classicenhance_texture_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "assets/image.hpp"
#include "blueprint/picture.hpp"
#include "core/side_work.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/palette.hpp"

namespace ge::classicenhance {

enum class Material : uint8_t { stone, metal, wood, liquid, sky, other };
const char* material_name(Material m);

// What a map says of a texture, as its reader marks it (brush::Texture's `sky` and `liquid`).
struct TextureMarks {
  bool sky = false;
  bool liquid = false;
};
// The texture's material: `sky` or `liquid` by its marks, else the first list of `words` with a
// word in its name; `other` when none has.
Material material_of(
    std::string_view name, const TextureMarks& marks,
    const classic::content::MaterialWords& words = classic::content::classic_words());
// The marks a map of the first family gives by name alone (a '*' name a liquid, a name starting
// "sky" the sky), for a picture known only by its name (a lab's, a test's).
TextureMarks marks_by_name(std::string_view name);
// material_of with marks_by_name's marks and Quake's words.
Material material_of(std::string_view name);
// A texture no one ever sees drawn (trigger volumes, clip brushes): not worth enhancing.
bool never_drawn(std::string_view name);

// The largest side of a picture made here, in texels: one that would pass it is drawn at a smaller
// scale instead (`fitted_scale`).
inline constexpr int kLargestSide = 4096;

// A picture drawn large by the grower, waiting until it fits in memory beside the others being
// drawn; `glow`, a byte a texel (empty: none), over 127 where it lights itself.
blueprint::MapSet grow_large(const assets::Image& rgba, const blueprint::PictureOptions& how,
                             const std::vector<uint8_t>& glow);

struct EnhanceOptions {
  int scale = 4;        // output texels a source texel, along each side: 1, 2, 4 or 8
  double relief = 1.0;  // the normal map's strength
  bool tiles = true;    // whether the picture repeats past its sides; a model's skin does not
  // The first fullbright palette index (`Profile::fullbright_first`): those texels glow. 256: none.
  int fullbright_first = classic::kFullbrightFirst;
  // How many of a stage's items are made at once, at most (0: as the machine has threads). One: in
  // order, so the reports repeat.
  size_t workers = 0;
  // What draws every picture large: the grower, or a test's quick stand-in.
  blueprint::MapSet (*draw)(const assets::Image&, const blueprint::PictureOptions&,
                            const std::vector<uint8_t>& glow) = grow_large;
};
// How a stage's items are shared out: a game goes on drawing while its packs are enhanced.
inline core::SideThreads beside_a_game(const EnhanceOptions& how) {
  return {.beside_a_game = true, .most = how.workers};
}
// Whether `scale` is one a texture can be drawn at.
constexpr bool drawable_scale(int scale) {
  return scale == 1 || scale == 2 || scale == 4 || scale == 8;
}
// The scale a `w` x `h` picture is drawn at when `scale` is asked for.
int fitted_scale(int w, int h, int scale);

struct Enhanced {
  assets::Image albedo, height, normal, roughness, emissive;
  bool glows = false;  // some texel is fullbright
  Material material = Material::other;
};

// The surface set for texture `name` of `material`; `indexed` holds width × height palette
// indices.
Enhanced enhance_texture(std::string_view name, Material material, std::span<const uint8_t> indexed,
                         int width, int height, const classic::Palette& palette,
                         const EnhanceOptions& options = {});
// The same for a full-colour game's texture (Quake III Arena's): `rgba`'s colours (its alpha
// ignored: the game cuts its faces by the stored picture) and `glow`, one byte a texel (empty:
// none), over 127 where the texel lights itself.
Enhanced enhance_texture(std::string_view name, Material material, const assets::Image& rgba,
                         std::span<const uint8_t> glow, const EnhanceOptions& options = {});
// The same with the material `material_of(name)` gives.
Enhanced enhance_texture(std::string_view name, std::span<const uint8_t> indexed, int width,
                         int height, const classic::Palette& palette,
                         const EnhanceOptions& options = {});

}  // namespace ge::classicenhance
