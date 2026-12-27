// THE PICTURES A MAP FILE CARRIES ITSELF: a version 29 or BSP2 map holds every texture's pixels in
// its own file (lump 2: a miptex record a texture, its name, its size and four levels of palette
// indices, each half the last across); a version 38 or 46 map holds only the names, its pictures
// living in other files of the game. `read_map_pictures` is the first kind's reader: one entry a
// texture of the map, in the map's texture order, each level a VIEW into the file (valid while
// the file's bytes are), so the scene's atlas (app/draw_data.hpp) and a game's own reader of its
// textures take the same pixels without a copy. A game's own reader may also hand a full-colour
// picture with alpha in a texture's place (`MapPicture::rgba`).
//
// A record that does not fit the lump (a bad offset, a level past the end) is an entry with no
// pixels (`width` 0, every level null): the scene draws a check for it, as before. A file of
// another family, or one too short for a lump directory, gives no entries.
//
// ge:summary The pictures a 29 or BSP2 map carries itself: each miptex's size and four levels
// ge:keywords pictures miptex mips texture-pixels lump palette-indices map-pictures embedded
// ge:keywords read_map_pictures v29 bsp2 textures full-colour rgba alpha replacement
// ge:keywords surface-maps own-texture
// ge:keywords face-light opacity hidden glow repeats texture-scale terrain-blend
// ge:skill brush
// ge:test tests/brush_pictures_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "brush/surface_maps.hpp"

namespace ge::brush {

// What lights a texture's faces: the map's lightmap of each face (`map`: a face with none takes
// its vertices' colours where the map stores them, else the family's rule; `map_or_full`: a
// face with none is lit full), its vertices' colours alone, or nothing (drawn as painted).
enum class FaceLight : uint8_t { map, map_or_full, vertices, full };

// A picture that moves over a face: how many times it repeats across the face's own picture, how
// many of its own widths it slides a second, and how it sways (a sine over the world and the
// clock: how far in its widths, how many times a second, the turn it starts at).
struct RunningPicture {
  float repeats[2] = {1, 1};
  float slide[2] = {0, 0};
  float sway[2] = {0, 0};
  float sway_hz = 0;
  float sway_from = 0;
};

struct MapPicture {
  std::string name;                // as stored, up to 16 bytes
  uint32_t width = 0, height = 0;  // level 0's; 0 when the record does not fit
  const uint8_t* level[4] = {nullptr, nullptr, nullptr, nullptr};  // (width >> k) x (height >> k)
  // A FULL-COLOUR PICTURE in its place (a game's own file of the texture: a PNG or a TGA, read by
  // the game's adapter): RGBA8 from the top row, straight alpha, `rgba_width` x `rgba_height`,
  // any size. Its alpha is see-through (0) to solid (255): the scene cuts its faces where it is
  // under a half. Empty: the indexed levels above are the picture.
  std::vector<uint8_t> rgba;
  uint32_t rgba_width = 0, rgba_height = 0;
  // The file `rgba` was read from, without its extension (`textures/base_wall/metal1`), when the
  // picture is that file alone (no layers laid over it, no glow added): an enhanced copy of it is
  // found by this.
  std::string file;
  // The file its first layer came from, without its extension, whatever was laid over it ("" where
  // the game's reader does not say).
  std::string base;
  // `rgba` is a picture of the player's own, in the game's place; its maps and theirs beside the
  // game's own picture are in `maps`.
  bool own = false;
  SurfaceMaps maps;
  // HOW ITS FACES ARE DRAWN, where the game's reader knows more than the map stores (a 46 map's
  // textures are materials: material_face.hpp). Left as they stand, the map's own marks rule.
  // - `light`: what lights its faces.
  // - `opacity`: a window drawn this opaque as a whole (0 .. 1); under 0 the map's mark.
  // - `hidden`: its faces are not drawn.
  // - `glow`: one byte a texel of `rgba` (empty: none); over 127 the texel lights itself.
  FaceLight light = FaceLight::map;
  float opacity = -1;
  // - `pane`: hidden here because a renderer that plays its material's stages over the frame shows
  //   it as it is: each texel by its own alpha, under its own light (glass, a cobweb).
  bool hidden = false;
  bool pane = false;
  std::vector<uint8_t> glow;
  // `shine`: one byte a texel of `rgba` (empty: none) where its material shines or reflects
  // (material_face.hpp's MaterialFace::shine and ::reflection): the highlight and the reflection
  // are laid times this, 255 their whole colour. Never with `glow`.
  // - `reflection`: the picture laid by the view's reflection (RGBA8, `reflection_width` x
  //   `reflection_height`; empty: none), `reflection_name` its file and how it was
  //   repeated (faces of one name share one), lit by the map's light when `reflection_lit`.
  std::vector<uint8_t> shine;
  std::string reflection_name;
  std::vector<uint8_t> reflection;
  uint32_t reflection_width = 0, reflection_height = 0;
  bool reflection_lit = false;
  // `running`: that picture is not mirrored but laid along the surface and moving over it, under
  // the face's own (`reflection_run`).
  bool reflection_runs = false;
  RunningPicture reflection_run;  // of one laid by the view, its slide alone
  // - `reflection_blends`: that picture is a second one of the surface's own, laid along it
  //   (`reflection_run.repeats` of it across the face's) and mixed over the first by its alpha
  //   times each corner's stored alpha: a terrain's rock running into its grass. Needs no `shine`.
  bool reflection_blends = false;
  // How many times `rgba` repeats across one whole step of the surface's own coordinates (its
  // material's scale: under 1 the picture is laid larger).
  float repeats[2] = {1, 1};
  // `both_sides`: its faces are seen from behind too, so none is left out for facing away.
  bool both_sides = false;
};

// Every texture's pictures in a 29 or BSP2 map file; none for another family.
std::vector<MapPicture> read_map_pictures(std::span<const uint8_t> file);

// True when the file is a family that carries its pictures (29 or BSP2), by its first bytes.
bool carries_pictures(std::span<const uint8_t> file);

}  // namespace ge::brush
