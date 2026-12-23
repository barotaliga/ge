// A MATERIAL AS ONE FACE: what a 46 map's material is to a renderer that draws ONE picture a
// surface under its own light (the modern look, app/draw_data.hpp's scene), where the classic
// picture plays every stage (app/material_scene.hpp). A material is stages blended over one
// another; this reads them once and answers the questions such a renderer asks:
//
// - **Which picture.** The first drawn stage that paints the surface itself: a picture file laid
//   by the surface's own coordinates (never the lightmap, plain white or a reflection), drawn
//   opaque or multiplied into what is there. A see-through first stage (blended by its alpha with
//   nothing opaque under it) makes the face a WINDOW; a material whose stages only add light to
//   the frame (a flame, a beam, a glow in the air) has no picture and is HIDDEN, as is one the
//   map says is not drawn, a decal laid over another surface, and one whose pictures are only
//   multiplied into what is behind (a fog's drifting cloud).
// - **More pictures in the one.** Later stages that lay a still picture over the first by its
//   alpha, or multiply one in, are made part of the face's picture, each read where the face's
//   texel is (`layers`). The face is sized by the first of them that does not move: a wall's
//   picture laid over a scrolling fire is the wall's size, the fire a still frame in its holes.
// - **Cut or whole.** A picture stage with an alpha test is a CUTOUT: the texels the test keeps.
// - **What lights it.** A material with a lightmap layer takes the map's light (`map_or_full`: a
//   face the map gave no lightmap is drawn at full light, as the material draws it; a picture
//   with no script, or one its script colours by the vertices, takes `map`: their colours where it
//   has no lightmap); one with no lightmap layer coloured by its vertices takes those; any other
//   is drawn as painted.
// - **What glows.** A later stage that adds a still picture laid by the surface's coordinates
//   (a lamp's lit part) names the face's glow: where it is bright the face lights itself.
// - **A sky** gives the picture its colours are read from (its box's top, else its cloud layers
//   laid as its stages blend them, still); a liquid gives its first picture, whatever its blend:
//   the map marks both.
//
// `face_picture` then makes the pixels (`MapPicture`, pictures.hpp) and `material_pictures` does
// both for every texture of a map, in the map's order: what `TextureSource::pictures` takes.
// Animated frames, moving coordinates, waves and deforms are not carried: the face is still.
//
// ge:summary A material read as one face: its picture, cut or window, its light, its glow
// ge:keywords material face material-face modern-look one-picture base-stage cutout window glow
// ge:keywords hidden face-light material_face face_picture material_pictures map-picture q3
// ge:keywords terrain blend corner-alpha vertex-alpha second-picture tcmod-scale repeats
// ge:keywords played_over played-over additive flame beam decal shine highlight lighting-specular
// ge:skill brush
// ge:test tests/brush_material_face_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "brush/pictures.hpp"

namespace ge::brush {

enum class FaceKind : uint8_t { solid, cutout, window, hidden };

// One picture of a face made of several: how it joins what is under it, and how many times it
// repeats across the picture the face is sized by.
// `by_clear` covers where the picture's alpha is clear, and shows what is under it where it is
// solid.
enum class FaceJoin : uint8_t { over, by_alpha, by_clear, multiplied, added };
// What decides how much of a reflection a texel takes: nothing, or how clear or how solid the
// alpha of the picture under it is.
enum class ReflectionShare : uint8_t { whole, by_clear, by_solid };
struct FaceLayer {
  std::string picture;
  FaceJoin join = FaceJoin::over;
  float repeats[2] = {1, 1};
  bool shines = false;           // its stage is the face's shine (MaterialFace::shine)
  bool runs = false;             // drawn apart (MaterialFace::reflection_runs): here only dark
  bool over_reflection = false;  // its stage lies over the face's reflection, or multiplies it
  // Laid as its picture's average: a sheen under a running picture (no room for two apart), a
  // reflection multiplied over the finished face, or a shade spread wider than the face's picture
  // (a cloud's shadow), which would show each repeat's edge.
  bool even = false;
};

struct MaterialFace {
  FaceKind kind = FaceKind::solid;
  FaceLight light = FaceLight::map;
  std::string picture;              // as the script wrote it; "" none
  AlphaTest cut = AlphaTest::none;  // a cutout's test: the texels that stay
  std::string glow;                 // the picture added over it; "" none
  // The face's pictures in the order they are laid when later stages blend or multiply more
  // into the first (a wall's face over a fire seen through its holes, dirt multiplied in);
  // `picture` is the one among them that sizes the face. Empty: `picture` alone.
  std::vector<FaceLayer> layers;
  // The drawn stages that add light to the finished face (a lamp's glow, pulsing or still, an
  // energy that scrolls over it, a shine), with nothing after them but more light: a bit a
  // stage. (An added stage that a later one covers or multiplies is part of the surface's own
  // colour and is not among them.) `picture` holds none of them; a renderer that plays stages
  // over its frame draws these (`stages_played_over`), and then `glow_played` says the glow
  // above is one of them and must not be drawn as well.
  uint32_t light_stages = 0;
  bool glow_played = false;
  // Light the material adds BEFORE the stage that paints the face, where that stage leaves
  // holes (a cutout, a window): a swirl behind a teleporter's turning rings, a glow under a
  // grate. Or a picture that runs under one lit by its vertices: a stone head with a fire inside.
  // Or a picture of the surface's own that turns or swells (a fan, a floor's ring).
  // `picture` cannot hold it (it lies in the face's holes, or its texels turn); a renderer that
  // plays stages over its frame plays such a material whole and leaves the face out.
  bool light_under = false;
  // THE SHINE: a stage that multiplies its picture into the light under it and adds that light
  // once more by the material's highlight (blended by the destination's colour and its own alpha,
  // the alpha the highlight: `alphaGen lightingSpecular`). The surface then shows its light times
  // its pictures, plus the light times the highlight times its OTHER pictures (the shining one's
  // layer taken as white): `face_picture` writes that brightness as `MapPicture::shine`.
  bool shine = false;
  // THE REFLECTION: a stage that adds a picture laid by the view's reflection in the surface (a
  // chrome's sheen), which later stages multiply as they do the rest of the face (by more of its
  // pictures, `FaceLayer::over_reflection`; by the map's light, `reflection_lit`). A renderer of
  // one picture cannot hold it (it moves with the eye) nor play it over its frame (it is under the
  // multiplies): it draws `reflection` by the view and lays it as the material does.
  // A metal is the same with the reflection first: its material's first stage, whole, and every
  // picture blended or multiplied over it (`layers[0].over_reflection`). What shows of the
  // reflection is then what those pictures let through.
  std::string reflection;  // the picture; "" none
  bool reflection_lit = false;
  // How much of it each texel takes where its stage is blended by what the opaque picture under it
  // wrote as its alpha: a painted plate that mirrors only where that alpha is clear.
  ReflectionShare reflection_share = ReflectionShare::whole;
  // How many times the picture repeats across all the view can mirror (the script's scale; under
  // 1 only that part of it shows, larger): `face_picture` writes the picture as it is then seen.
  float reflection_repeats[2] = {1, 1};
  // THE RUNNING PICTURE: a stage whose picture slides or sways over the surface, with stages after
  // it that cover part of it (a fire behind a wall's cracks, a screen's text behind its frame, a
  // sheen that crosses a banner). It takes the reflection's place, laid by the surface instead of
  // the view: `reflection` names it, `run` says how it moves, and every layer after it says what
  // shows of it. The face's own picture then holds everything else.
  bool reflection_runs = false;
  // A reflection laid by the view has only its slide here, in widths of the picture as repeated.
  RunningPicture run;
  // THE SECOND PICTURE of a terrain: a stage blended by the corners' stored alpha over an opaque
  // one, rock running into grass. `blend` names it ("" none), its `repeats` counted across the
  // face's picture; it takes the reflection's place (a face carries one picture apart from its
  // own). What later stages multiply over both is in `blend_shade` too, each as its average.
  FaceLayer blend;
  std::vector<std::string> blend_shade;
  // How many times `picture` repeats across one step of the surface's own coordinates.
  float repeats[2] = {1, 1};
  // Its faces are seen from behind too (the material culls neither side: a grate, a banner).
  bool both_sides = false;
};

// `files` says which pictures are there (a sky whose far box is not in the files is read from
// its cloud layers); none given: every picture is.
// `fades`: some corner of the faces that wear it stores an alpha that is not whole, so a stage
// blended by the corners' alpha is a second picture (`blend`), not one that covers the first.
MaterialFace material_face(const Material& m, const MaterialFiles& files = {}, bool fades = false);

// A face with no picture whose material still draws: light added to the frame (a flame, a beam,
// a teleporter's glow), a decal laid over another surface, a tint multiplied into what is
// behind, a plain colour. A renderer of one picture a surface leaves it out; one that can play
// a material's own stages over its frame (app/material_over.hpp) draws these by them. Never a
// sky, a liquid, a material the map says is not drawn or one that did not read.
bool played_over(const Material& m, const MaterialFace& face);

// A material whose surface another eye's view is looked through: a mirror, a camera's screen
// (it sorts as a portal). A renderer that plays stages over its frame leaves the face out of
// its own picture and plays the material whole over that view (app/material_over.hpp).
bool looked_through(const Material& m);

// The stages of `m` such a renderer plays over its frame, a bit a stage: every one (~0u) for a
// face that is `played_over` or `looked_through` or has `light_under`; for any other face with
// its picture, its `light_stages`; else 0.
uint32_t stages_played_over(const Material& m, const MaterialFace& face);

// The sun the map's own sky names (the first of its textures whose material is a sky that sets
// one); null when none does.
const Sun* map_sun(const Map& map, const MaterialBook& book);

// `stages_played_over` for every texture of `map` (a 46 map), in the map's order; with `skies`,
// every stage of a sky's material too (the map's own sky played in place of another). A texture
// the map marks as never drawn, one with no script and one whose script did not read are 0.
std::vector<uint32_t> textures_played_over(const Map& map, const MaterialBook& book,
                                           const MaterialFiles& files = {}, bool skies = false);

// A picture by the name a script wrote, as the game finds one; false when it has none.
using FacePictures = std::function<bool(std::string_view name, assets::Image* out)>;

// The face's pixels and marks. A picture that is not found leaves the entry without pixels (the
// scene draws its check). A window whose picture's alpha is solid all over is drawn whole; one
// nearly all clear or solid is cut by it instead (a grate drawn by blending); any other window's
// `opacity` is its alpha's mean, kept within 0.2 .. 0.9.
MapPicture face_picture(std::string_view name, const MaterialFace& face,
                        const FacePictures& pictures);

// One entry a texture of `map` (a 46 map), in the map's order: each name's material found in
// `book` (one with no script is its picture under the map's light; a refused one has no pixels;
// one the map itself marks as never drawn, a clip or a hint, is hidden whatever its script).
std::vector<MapPicture> material_pictures(const Map& map, const MaterialBook& book,
                                          const FacePictures& pictures);
// The same for a renderer that plays `textures_played_over` over its frame (`light_played`): a
// face whose glow is one of the stages played (`glow_played`) is made without it, so that light
// is in the frame once, and a face that is `looked_through` or has `light_under` is hidden, as is
// a window with an opacity on the still world (`MapPicture::pane`: every stage of its material is
// to be played; one a door or a lift wears too stays a window).
std::vector<MapPicture> material_pictures(const Map& map, const MaterialBook& book,
                                          const FacePictures& pictures, bool light_played);

// Many pictures read at once, each answer (none: not there) the one `FacePictures` gives for the
// same name: a caller that can read them side by side does so here.
using FacePictureBatch =
    std::function<std::vector<std::optional<assets::Image>>(std::span<const std::string> names)>;

// The same, the pictures the faces will ask for read first through `batch` (one it did not
// answer is asked of `pictures`): the same entries.
std::vector<MapPicture> material_pictures(const Map& map, const MaterialBook& book,
                                          const FacePictures& pictures, bool light_played,
                                          const FacePictureBatch& batch);

}  // namespace ge::brush
