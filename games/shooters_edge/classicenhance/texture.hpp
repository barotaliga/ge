// ONE CLASSIC TEXTURE ENHANCED: the palette-indexed picture a map carries, turned into the
// surface set a modern material reads, all of it tileable because the textures repeat across a
// wall:
//
// - **albedo**: the picture upscaled (`EnhanceOptions::scale`, 4 by default) by anisotropic
//   kernel regression: each output texel is a weighted mean of the 4 × 4 source texels round it,
//   the weights an ellipse stretched along the local edge (the structure tensor of the source's
//   luminance), so edges stay sharp and are not stair-stepped while flat areas stay smooth; then
//   a light unsharp mask at the output's scale, and fine grain in proportion to the source's own
//   local contrast, so the larger picture keeps the original's busy, painted surface instead of
//   going soft. Worked in linear light.
// - **height**: the albedo's luminance band-passed (the shapes a few texels to a few dozen texels
//   across, such as bricks, panels and rivets, over the finest grain), stretched to 0..1 between
//   its 2nd and 98th percentiles. Dark reads as low: a crevice, a seam, mortar.
// - **normal**: the height's slopes (Sobel) in tangent space, +Y up the picture, encoded
//   `n * 0.5 + 0.5`.
// - **roughness**: a base by the texture's material (`material_of`: the map's own sky and liquid
//   marks, else the words of its name the game's content row lists), rougher in the crevices.
// - **emissive**: the colour of the texels drawn from the palette's last 32 entries, which the
//   classic renderer draws at full brightness whatever the light, upscaled by the same kernel;
//   black where nothing glows (`Enhanced::glows` false).
//
// A liquid gets a flattened relief and a smooth surface; a sky gets the albedo only. Pure and
// deterministic: the grain is hashed from the texel and the name, and the work is split in bands
// whose outputs never overlap.
//
// ge:summary One classic texture upscaled with its height, normal, roughness and glow maps
// ge:keywords texture upscale super-resolution kernel-regression anisotropic structure-tensor
// ge:keywords albedo normal-map height-map roughness emissive fullbright palette tileable wrap
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_texture_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/palette.hpp"
#include "vfs/pak.hpp"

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

struct Upscaler;
class UpscaleDevice;

struct EnhanceOptions {
  int scale = 4;         // output texels a source texel, along each side (1..8)
  double sharpen = 0.3;  // the unsharp mask's amount
  double grain = 0.35;   // fine grain, as a share of the source's local contrast
  double relief = 1.0;   // the normal map's strength
  // The trained upscaler (upscaler.hpp): when set and its factor is `scale`, the albedo is its
  // picture (the texture wrapped round a margin so its edges tile, then cropped) in place of the
  // kernel's, with no sharpening or grain added; the glow is still the kernel's.
  const Upscaler* network = nullptr;
  // Where the network runs: the CPU when null, else this device (a picture it refuses runs on the
  // CPU).
  UpscaleDevice* device = nullptr;
  // The first fullbright palette index (`Profile::fullbright_first`): those texels glow. 256: none.
  int fullbright_first = classic::kFullbrightFirst;
};

struct Enhanced {
  assets::Image albedo, height, normal, roughness, emissive;
  bool glows = false;  // some texel is fullbright
  Material material = Material::other;
};

// The surface set for texture `name` of `material`; `indexed` holds width × height palette
// indices. The name seeds the grain.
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

// A picture's colours (`rgb`'s alpha ignored) upscaled `options.scale` times the way a texture's
// albedo is: the trained network's picture when it is set at that factor, else the kernel's with
// its sharpening and grain (seeded by `name`). The picture is read as wrapping round its edges,
// so a picture that does not tile is padded first (pictures.hpp's `enhance_picture` does).
assets::Image upscale_albedo(const assets::Image& rgb, std::string_view name,
                             const EnhanceOptions& options = {});

}  // namespace ge::classicenhance
