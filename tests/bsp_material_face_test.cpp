// A material read as one face (kits/bsp/material_face.hpp): the stage that paints the
// surface is its picture whether the lightmap is drawn before it or after, a reflection under a
// blended picture leaves the face whole, an alpha test makes a cutout, a blended first stage a
// window, stages that only add light and a decal are hidden, as is a surface the map does not
// draw; the light follows the lightmap layer or the vertices' colours; a still added picture is
// the glow; a sky and a liquid give the picture their colours are read from. The pixels: a
// cutout keeps the texels its test keeps, a pane's opacity is its alpha's mean, a grate drawn by
// blending is cut, the glow is added and marked. Every texture of a map gets one entry.
//
// ge:summary Tests a material read as one face: picture, cut, window, hidden, light, glow
// ge:keywords test brush material face material-face cutout window glow hidden face-light
// ge:skill bsp testing
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/material_face.hpp"
#include "check.hpp"

namespace {

namespace br = ge::bsp;

const char* kScript = R"(
textures/t/wall
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/wall.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/t/lamp
{
	{
		map textures/t/lamp.tga
		rgbGen identity
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
	{
		map textures/t/lamp_lit.tga
		blendFunc GL_ONE GL_ONE
	}
}
textures/t/shiny
{
	{
		map textures/t/sheen.tga
		tcGen environment
		rgbGen identity
	}
	{
		map textures/t/plate.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/t/plated
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/plate.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
	{
		map textures/t/sheen.tga
		tcGen environment
		blendFunc GL_ONE GL_ONE
	}
	{
		map textures/t/plate.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/t/mouth
{
	{
		map textures/t/fire.tga
		tcMod scroll 0 .001
		tcMod scale 2 2
		rgbGen identity
	}
	{
		map textures/t/mouth.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/t/dirty
{
	{
		map textures/t/wall.tga
		rgbGen identity
	}
	{
		map textures/t/dirt.tga
		blendFunc GL_DST_COLOR GL_ZERO
	}
	{
		map textures/t/pulse.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen wave sin 0.5 0.5 0 1
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/grate
{
	cull none
	{
		map textures/t/grate.tga
		alphaFunc GE128
		depthWrite
		rgbGen vertex
	}
}
textures/t/statue
{
	{
		map $lightmap
	}
	{
		map textures/t/plate.tga
		blendFunc GL_DST_COLOR GL_SRC_ALPHA
		rgbGen vertex
		alphaGen lightingSpecular
	}
}
textures/t/pane
{
	surfaceparm nolightmap
	{
		map textures/t/pane.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
	}
}
textures/t/flame
{
	surfaceparm nolightmap
	{
		map textures/t/flame.tga
		blendFunc GL_ONE GL_ONE
	}
}
textures/t/murk
{
	surfaceparm nolightmap
	surfaceparm fog
	fogparms ( 0.5 0.1 0.1 ) 200
	{
		map textures/t/cloud.tga
		blendFunc GL_DST_COLOR GL_ZERO
		tcMod scroll 0.01 0.01
	}
}
textures/t/stain
{
	polygonOffset
	{
		map textures/t/stain.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
}
textures/t/clip
{
	surfaceparm nodraw
	{
		map textures/t/wall.tga
	}
}
textures/t/screen
{
	surfaceparm nolightmap
	{
		map textures/t/screen.tga
		rgbGen identity
	}
	{
		map textures/t/scan.tga
		blendFunc GL_ONE GL_ONE
		tcMod scroll 0 1
	}
}
textures/t/sky
{
	surfaceparm sky
	skyparms env/far 512 -
	{
		map textures/t/clouds.tga
		tcMod scroll 0.05 0
	}
}
textures/t/clouds
{
	surfaceparm sky
	skyparms - 512 -
	q3map_sun 1 0.9 0.8 100 120 65
	{
		map textures/t/clouds.tga
		tcMod scroll 0.05 0
	}
	{
		map textures/t/haze.tga
		blendFunc GL_ONE GL_ONE
		tcMod scroll 0.02 0
	}
}
textures/t/pool
{
	surfaceparm water
	surfaceparm trans
	{
		map textures/t/pool.tga
		blendFunc GL_ONE GL_ONE
		tcMod scroll 0.1 0
	}
}
textures/t/rings
{
	cull disable
	{
		clampmap textures/t/swirl.tga
		blendFunc add
		tcMod rotate 327
	}
	{
		clampmap textures/t/rings.tga
		alphaFunc GE128
		depthWrite
		tcMod rotate 20
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
		depthFunc equal
	}
}
textures/t/gear
{
	{
		map textures/t/fire.tga
		tcMod scroll 0 1
	}
	{
		clampmap textures/t/gear.tga
		blendFunc blend
		tcMod rotate 30
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/ring_glow
{
	{
		map textures/t/wall.tga
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
	{
		clampmap textures/t/swirl.tga
		blendFunc add
		tcMod stretch sin .8 0.2 0 .2
	}
}
textures/t/tin
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/tin.tga
		blendFunc GL_DST_COLOR GL_SRC_ALPHA
		rgbGen identity
		alphaGen lightingSpecular
	}
}
textures/t/grille
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/grille.tga
		blendFunc GL_DST_COLOR GL_SRC_ALPHA
		rgbGen identity
		alphaGen lightingSpecular
	}
	{
		map textures/t/chrome.tga
		tcGen environment
		blendFunc GL_ONE GL_ONE
		rgbGen identity
	}
	{
		map textures/t/grille.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/t/chromed
{
	{
		map textures/t/wall.tga
	}
	{
		map textures/t/chrome.tga
		tcGen environment
		blendFunc GL_ONE GL_ONE
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/steel_pane
{
	{
		map textures/t/chrome.tga
		tcGen environment
		tcMod scale .25 2
		rgbGen identity
	}
	{
		map textures/t/steel_pane.tga
		blendFunc GL_ONE_MINUS_SRC_ALPHA GL_SRC_ALPHA
		rgbGen identity
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
// a plate that mirrors where its picture is clear, one where it is solid, and one of two pictures
textures/t/plate_pane
{
	{
		map textures/t/plate_pane.tga
	}
	{
		map textures/t/chrome.tga
		tcGen environment
		blendFunc GL_ONE_MINUS_DST_ALPHA GL_ONE
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ONE_MINUS_DST_ALPHA
	}
}
textures/t/worn_plate_pane
{
	{
		map textures/t/plate_pane.tga
	}
	{
		map textures/t/chrome.tga
		tcGen environment
		blendFunc GL_DST_ALPHA GL_ONE
	}
	{
		map textures/t/sheen.tga
		blendFunc GL_DST_COLOR GL_ZERO
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/tin_pane
{
	{
		map textures/t/chrome.tga
		tcGen environment
	}
	{
		map textures/t/tin_pane.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
}
textures/t/cracks
{
	{
		map textures/t/fire.tga
		tcMod scroll 0 1
		tcMod turb 0 .25 .5 1.6
		tcMod scale 2 4
		blendFunc GL_ONE GL_ZERO
	}
	{
		map textures/t/pane.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/noise_screen
{
	{
		map textures/t/fire.tga
		tcMod scroll 3 3
	}
	{
		map textures/t/sheen.tga
		tcGen environment
		blendFunc GL_ONE GL_ONE
		rgbGen wave sin .98 .02 0 5
	}
	{
		map textures/t/pane.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ONE_MINUS_DST_ALPHA
	}
}
textures/t/banner
{
	{
		map textures/t/pane.tga
	}
	{
		map textures/t/sheen.tga
		tcMod scroll .1 .7
		blendFunc GL_ONE GL_ONE
	}
	{
		map textures/t/pane.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/flag
{
	{
		map textures/t/pane.tga
		rgbGen identity
	}
	{
		map textures/t/chrome.tga
		rgbGen identity
		tcGen environment
		tcMod scale 2 4
		tcMod scroll .1 .8
		blendFunc GL_ONE GL_ONE
	}
	{
		map textures/t/pane.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
	}
	{
		map textures/t/sheen.tga
		tcGen environment
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
textures/t/chrome_last
{
	{
		map $lightmap
	}
	{
		map textures/t/wall.tga
		blendFunc GL_DST_COLOR GL_ZERO
	}
	{
		map textures/t/chrome.tga
		tcGen environment
		blendFunc GL_ONE GL_ONE
	}
}
textures/t/head
{
	{
		map textures/t/fire.tga
		tcMod scroll 0.1 1
		rgbGen identity
	}
	{
		map textures/t/mouth.tga
		blendFunc blend
		rgbGen vertex
	}
}
textures/t/head_still
{
	{
		map textures/t/fire.tga
		rgbGen vertex
	}
	{
		map textures/t/mouth.tga
		blendFunc blend
		rgbGen vertex
	}
}
textures/t/terrain
{
	surfaceparm nolightmap
	{
		map textures/t/grass.tga
		rgbGen vertex
		alphaGen vertex
		tcMod scale 0.125 0.125
	}
	{
		map textures/t/rock.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
		tcMod scale 0.25 0.25
	}
	{
		map textures/t/dirt_shade.tga
		blendFunc GL_ZERO GL_SRC_COLOR
		rgbGen identity
		tcMod scale 0.01 0.01
	}
}
textures/t/mirror
{
	portal
	{
		map textures/t/mirror.tga
		blendFunc GL_ONE GL_ONE_MINUS_SRC_ALPHA
		depthWrite
	}
}
)";

br::MaterialBook book() {
  const br::ScriptFile file{"scripts/t.shader", kScript};
  return br::read_materials({&file, 1});
}

br::MaterialFace face_of(const br::MaterialBook& b, std::string_view name) {
  const br::Material* m = b.find(name);
  CHECK(m != nullptr && !m->refused());
  return m != nullptr ? br::material_face(*m) : br::MaterialFace{};
}

// A 2 × 2 picture by name: its colour by its name's length, its alpha by which picture it is.
bool picture(std::string_view name, ge::assets::Image* out) {
  if (name.find("missing") != std::string_view::npos) return false;
  out->width = 2;
  out->height = 2;
  out->rgba.assign(16, uint8_t(name.size() * 3));
  const uint8_t solid[4] = {255, 255, 255, 255};
  const uint8_t holes[4] = {0, 255, 130, 100};
  const uint8_t glass[4] = {60, 100, 140, 180};
  const uint8_t worn[4] = {255, 64, 0, 128};
  const uint8_t* alpha = name.find("grate") != std::string_view::npos  ? holes
                         : name.find("pane") != std::string_view::npos ? glass
                         : name == "textures/t/tin.tga"                ? worn
                                                                       : solid;
  for (size_t i = 0; i < 4; ++i) out->rgba[i * 4 + 3] = alpha[i];
  if (name.find("lamp_lit") != std::string_view::npos) {
    const uint8_t lit[4][3] = {{0, 0, 0}, {250, 200, 100}, {20, 20, 20}, {0, 255, 0}};
    for (size_t i = 0; i < 4; ++i)
      for (size_t k = 0; k < 3; ++k) out->rgba[i * 4 + k] = lit[i][k];
  }
  if (name.find("fire") != std::string_view::npos) {
    for (size_t i = 0; i < 4; ++i) out->rgba[i * 4] = uint8_t(10 * (i + 1));
  }
  if (name.find("mouth") != std::string_view::npos) {
    // 4 x 2, a column solid and a column clear, twice.
    out->width = 4;
    out->rgba.assign(32, 200);
    for (size_t i = 0; i < 8; ++i) out->rgba[i * 4 + 3] = i % 2 == 0 ? 255 : 0;
  }
  if (name.find("dirt") != std::string_view::npos) {
    for (size_t i = 0; i < 4; ++i) out->rgba[i * 4 + 1] = 51;
  }
  return true;
}

}  // namespace

TEST(the_stage_that_paints_the_surface_is_its_picture) {
  const br::MaterialBook b = book();
  const br::MaterialFace wall = face_of(b, "textures/t/wall");
  CHECK(wall.kind == br::FaceKind::solid && wall.picture == "textures/t/wall.tga");
  CHECK(wall.light == br::FaceLight::map_or_full && wall.glow.empty());
  // A statue's picture coloured by its vertices: a model has no lightmap, and keeps their light
  // (q3dm14's hanging body was lit full).
  CHECK(face_of(b, "textures/t/statue").light == br::FaceLight::map);
  // The lightmap drawn after the picture, and a still picture added over both: the glow.
  const br::MaterialFace lamp = face_of(b, "textures/t/lamp");
  CHECK(lamp.kind == br::FaceKind::solid && lamp.picture == "textures/t/lamp.tga");
  CHECK(lamp.light == br::FaceLight::map_or_full && lamp.glow == "textures/t/lamp_lit.tga");
  // A reflection under a picture blended by its alpha: the picture, whole.
  const br::MaterialFace shiny = face_of(b, "textures/t/shiny");
  CHECK(shiny.kind == br::FaceKind::solid && shiny.picture == "textures/t/plate.tga");
  // A picture that moves is no glow, and with no lightmap layer the face is drawn as painted.
  const br::MaterialFace screen = face_of(b, "textures/t/screen");
  CHECK(screen.picture == "textures/t/screen.tga" && screen.glow.empty());
  CHECK(screen.light == br::FaceLight::full);
}

TEST(a_test_cuts_a_blend_makes_a_window_and_added_light_alone_is_hidden) {
  const br::MaterialBook b = book();
  const br::MaterialFace grate = face_of(b, "textures/t/grate");
  CHECK(grate.kind == br::FaceKind::cutout && grate.cut == br::AlphaTest::from_128);
  CHECK(grate.light == br::FaceLight::vertices);
  // It culls neither side: seen from below as from above..
  CHECK(grate.both_sides && !face_of(b, "textures/t/wall").both_sides);
  const br::MaterialFace pane = face_of(b, "textures/t/pane");
  CHECK(pane.kind == br::FaceKind::window && pane.picture == "textures/t/pane.tga");
  CHECK(pane.light == br::FaceLight::full);
  CHECK(face_of(b, "textures/t/flame").kind == br::FaceKind::hidden);
  CHECK(face_of(b, "textures/t/stain").kind == br::FaceKind::hidden);
  CHECK(face_of(b, "textures/t/murk").kind == br::FaceKind::hidden);
  CHECK(face_of(b, "textures/t/clip").kind == br::FaceKind::hidden);
}

TEST(a_named_sky_stands_over_every_sky_of_the_book) {
  const br::ScriptFile more{"scripts/black.shader",
                            "textures/t/black\n{\nsurfaceparm sky\n{\nmap black.tga\n}\n}\n"};
  br::MaterialBook b = book();
  b.fill_in(br::read_materials({&more, 1}));
  CHECK(!b.find("textures/t/black")->sky);
  const std::string wall = [&] {
    for (const br::Material& m : b.materials())
      if (!m.sky) return m.name;
    return std::string();
  }();
  const size_t stages = b.find(wall)->stages.size();
  b.stand_sky("env/mine");
  int skies = 0;
  for (const br::Material& m : b.materials()) {
    if (!m.sky) continue;
    ++skies;
    CHECK(m.sky_outer == "env/mine" && m.sky_inner.empty() && m.cloud_height == 0);
    CHECK(m.stages.empty() && m.sun_material.empty());
  }
  CHECK(b.find("textures/t/black")->sky);  // one marked as sky alone is a sky too
  CHECK(skies >= 3 && b.find(wall)->stages.size() == stages);
}

TEST(a_sky_and_a_liquid_give_the_picture_their_colours_are_read_from) {
  const br::MaterialBook b = book();
  const br::MaterialFace boxed = face_of(b, "textures/t/sky");
  CHECK(boxed.kind == br::FaceKind::solid && boxed.picture == "env/far_up.tga");
  CHECK(boxed.light == br::FaceLight::full);
  // A box the files do not hold leaves the sky's own stage.
  br::MaterialFiles none;
  none.has_picture = [](std::string_view) { return false; };
  const br::Material* far = b.find("textures/t/sky");
  CHECK(far != nullptr && br::material_face(*far, none).picture == "textures/t/clouds.tga");
  // Cloud layers: the first sizes the picture, the next is added into it.
  const br::MaterialFace clouds = face_of(b, "textures/t/clouds");
  CHECK(clouds.picture == "textures/t/clouds.tga" && clouds.layers.size() == 2);
  const br::MapPicture sky = br::face_picture("s", clouds, picture);
  const auto cloud = int(std::string_view("textures/t/clouds.tga").size() * 3);
  const auto haze = int(std::string_view("textures/t/haze.tga").size() * 3);
  CHECK(sky.rgba.size() == 16 && sky.rgba[0] == uint8_t(cloud + haze));
  // A liquid's first picture, though the stage only adds it.
  const br::MaterialFace pool = face_of(b, "textures/t/pool");
  CHECK(pool.kind == br::FaceKind::solid && pool.picture == "textures/t/pool.tga");
}

TEST(the_pixels_are_cut_made_a_pane_and_marked_where_they_glow) {
  const br::MaterialBook b = book();
  const br::MapPicture wall = br::face_picture("w", face_of(b, "textures/t/wall"), picture);
  CHECK(wall.name == "w" && wall.rgba_width == 2 && wall.rgba_height == 2);
  CHECK(wall.rgba.size() == 16 && wall.opacity < 0 && !wall.hidden && wall.glow.empty());
  // A picture that is its file alone carries the file's name (an enhanced copy is found by it);
  // one with light added over it is a picture of its own, named by nothing.
  CHECK(wall.file == "textures/t/wall");
  // The cutout keeps the texels of alpha 128 and over.
  const br::MapPicture grate = br::face_picture("g", face_of(b, "textures/t/grate"), picture);
  CHECK(grate.rgba[3] == 0 && grate.rgba[7] == 255 && grate.rgba[11] == 255 && grate.rgba[15] == 0);
  CHECK(grate.light == br::FaceLight::vertices);
  // The pane: its alpha's mean, the pixels whole.
  const br::MapPicture pane = br::face_picture("p", face_of(b, "textures/t/pane"), picture);
  CHECK(pane.opacity > 0.46f && pane.opacity < 0.48f);  // (60 + 100 + 140 + 180) / 4 / 255
  for (size_t i = 3; i < 16; i += 4) CHECK(pane.rgba[i] == 255);
  // A window whose alpha is nearly all clear or solid is cut by it instead.
  br::MaterialFace blended = face_of(b, "textures/t/pane");
  blended.picture = "textures/t/sharp.tga";
  const br::FacePictures sharp = [](std::string_view, ge::assets::Image* out) {
    out->width = 10;
    out->height = 1;
    out->rgba.assign(40, 90);
    for (size_t i = 0; i < 10; ++i) out->rgba[i * 4 + 3] = i < 5 ? 0 : 255;
    return true;
  };
  const br::MapPicture cut = br::face_picture("c", blended, sharp);
  CHECK(cut.opacity < 0 && cut.rgba[3] == 0 && cut.rgba[39] == 255);
  // One solid all over is drawn whole.
  const br::MapPicture whole = br::face_picture("s", blended, picture);
  CHECK(whole.opacity < 0 && whole.rgba[3] == 255);
  // The glow: added to the colour, its brightest part a texel's mark.
  const br::MapPicture lamp = br::face_picture("l", face_of(b, "textures/t/lamp"), picture);
  const auto base = uint8_t(std::string_view("textures/t/lamp.tga").size() * 3);
  CHECK(lamp.glow.size() == 4);
  CHECK(lamp.glow[0] == 0 && lamp.glow[1] == 250 && lamp.glow[2] == 20 && lamp.glow[3] == 255);
  CHECK(lamp.rgba[0] == base && lamp.rgba[4] == 255 && lamp.rgba[6] == uint8_t(base + 100));
  CHECK(lamp.file.empty());
  // Hidden, and a picture the files do not hold.
  CHECK(br::face_picture("h", face_of(b, "textures/t/flame"), picture).hidden);
  br::MaterialFace lost = face_of(b, "textures/t/wall");
  lost.picture = "textures/t/missing.tga";
  const br::MapPicture none = br::face_picture("n", lost, picture);
  CHECK(none.rgba.empty() && none.rgba_width == 0 && !none.hidden);
}

TEST(every_texture_of_a_map_gets_one_entry) {
  br::Map map;
  map.family = br::Family::v46;
  for (const char* name : {"textures/t/wall", "textures/t/flame", "textures/t/unscripted",
                           "textures/t/missing", "textures/t/grate", "textures/t/WALL"}) {
    br::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  br::Texture clip;  // marked by the map as never drawn, whatever its name would show
  clip.name = "textures/t/wall";
  clip.flags = 0x80;
  map.textures.push_back(clip);
  int asked = 0;  // for the wall's picture
  const br::FacePictures counted = [&asked](std::string_view name, ge::assets::Image* out) {
    asked += name == "textures/t/wall.tga" ? 1 : 0;
    return picture(name, out);
  };
  const std::vector<br::MapPicture> out = br::material_pictures(map, book(), counted);
  CHECK(out.size() == map.textures.size());
  for (size_t i = 0; i < out.size(); ++i) CHECK(out[i].name == map.textures[i].name);
  CHECK(out[0].rgba.size() == 16 && out[0].light == br::FaceLight::map_or_full);
  CHECK(out[1].hidden);
  // A name with no script: its picture, lit by the map (its vertices where a face has no lightmap).
  CHECK(out[2].rgba.size() == 16 && out[2].light == br::FaceLight::map && !out[2].hidden);
  // A name with neither a script nor a picture: no pixels.
  CHECK(out[3].rgba.empty() && !out[3].hidden);
  CHECK(out[4].light == br::FaceLight::vertices);
  // A picture is read once, however many textures show it.
  CHECK(out[5].rgba == out[0].rgba);
  CHECK(asked == 1);
  CHECK(out[6].hidden && out[6].rgba.empty());
}

TEST(pictures_read_first_in_a_batch_make_the_same_entries) {
  br::Map map;
  map.family = br::Family::v46;
  for (const char* name : {"textures/t/wall", "textures/t/flame", "textures/t/unscripted",
                           "textures/t/missing", "textures/t/grate", "textures/t/WALL"}) {
    br::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  const std::vector<br::MapPicture> alone = br::material_pictures(map, book(), picture);
  size_t batched = 0;
  const br::FacePictureBatch batch = [&batched](std::span<const std::string> names) {
    batched += names.size();
    std::vector<std::optional<ge::assets::Image>> got(names.size());
    for (size_t i = 0; i < names.size(); ++i) {
      ge::assets::Image img;
      if (picture(names[i], &img)) got[i] = std::move(img);
    }
    return got;
  };
  int asked = 0;  // one at a time, after the batch: only what it was not given
  const br::FacePictures after = [&asked](std::string_view name, ge::assets::Image* out) {
    ++asked;
    return picture(name, out);
  };
  const std::vector<br::MapPicture> first = br::material_pictures(map, book(), after, false, batch);
  CHECK(batched > 0);
  CHECK(asked == 0);
  CHECK(first.size() == alone.size());
  for (size_t i = 0; i < first.size() && i < alone.size(); ++i) {
    CHECK(first[i].name == alone[i].name);
    CHECK(first[i].rgba == alone[i].rgba);
    CHECK(first[i].hidden == alone[i].hidden);
    CHECK(first[i].light == alone[i].light);
    CHECK(first[i].glow == alone[i].glow);
  }
}

TEST(pictures_laid_over_the_first_or_multiplied_in_are_made_part_of_the_one) {
  const br::MaterialBook b = book();
  // A wall's picture over a moving fire: sized by the wall's, the fire twice across it.
  const br::MaterialFace mouth = face_of(b, "textures/t/mouth");
  CHECK(mouth.kind == br::FaceKind::solid && mouth.picture == "textures/t/mouth.tga");
  CHECK(mouth.light == br::FaceLight::map_or_full);
  CHECK(mouth.layers.size() == 2);
  if (mouth.layers.size() == 2) {
    CHECK(mouth.layers[0].picture == "textures/t/fire.tga");
    CHECK(mouth.layers[0].join == br::FaceJoin::over && mouth.layers[0].repeats[0] == 2);
    CHECK(mouth.layers[1].join == br::FaceJoin::by_alpha && mouth.layers[1].repeats[1] == 1);
  }
  const br::MapPicture made = br::face_picture("m", mouth, picture);
  CHECK(made.rgba_width == 4 && made.rgba_height == 2 && made.rgba.size() == 32);
  // The solid columns show the wall's picture; the clear ones the fire's texel under each one's
  // middle (the fire's 2 x 2 twice across 4 texels and twice down 2: its column 1, its row 1).
  CHECK(made.rgba[0] == 200 && made.rgba[8] == 200);
  CHECK(made.rgba[4] == 40 && made.rgba[12] == 40 && made.rgba[20] == 40);
  for (size_t i = 3; i < 32; i += 4) CHECK(made.rgba[i] == 255);
  // A picture multiplied in darkens the first; one whose colour pulses is left out.
  const br::MaterialFace dirty = face_of(b, "textures/t/dirty");
  CHECK(dirty.picture == "textures/t/wall.tga" && dirty.layers.size() == 2);
  const br::MapPicture dark = br::face_picture("d", dirty, picture);
  const auto wall = int(std::string_view("textures/t/wall.tga").size() * 3);
  const auto dirt = int(std::string_view("textures/t/dirt.tga").size() * 3);
  CHECK(dark.rgba[0] == uint8_t((wall * dirt + 127) / 255));
  CHECK(dark.rgba[1] == uint8_t((wall * 51 + 127) / 255));
  // One picture alone keeps no list.
  CHECK(face_of(b, "textures/t/wall").layers.empty());
}

TEST(a_stage_that_adds_the_light_again_by_its_highlight_makes_the_face_shine) {
  const br::MaterialBook b = book();
  // Its picture alone: the face is that picture, its shine the picture's alpha (how much of the
  // highlight each texel lets through).
  const br::MaterialFace tin = face_of(b, "textures/t/tin");
  CHECK(tin.shine && tin.picture == "textures/t/tin.tga" && tin.layers.empty());
  const br::MapPicture plain = br::face_picture("t", tin, picture);
  CHECK(plain.shine.size() == 4 && plain.glow.empty());
  if (plain.shine.size() == 4)
    CHECK(plain.shine[0] == 255 && plain.shine[1] == 64 && plain.shine[2] == 0 &&
          plain.shine[3] == 128);
  // Multiplied in once more after: the face is the picture twice over, its shine the picture once.
  const br::MaterialFace grille = face_of(b, "textures/t/grille");
  CHECK(grille.shine && grille.layers.size() == 2);
  if (grille.layers.size() == 2) CHECK(grille.layers[0].shines && !grille.layers[1].shines);
  const br::MapPicture made = br::face_picture("g", grille, picture);
  const auto t = int(std::string_view("textures/t/grille.tga").size() * 3);
  CHECK(made.rgba[0] == uint8_t((t * t + 127) / 255));
  CHECK(made.shine.size() == 4 && made.shine[0] == uint8_t(t));
  // A face with no such stage has none.
  CHECK(!face_of(b, "textures/t/wall").shine && face_of(b, "textures/t/tin").reflection.empty());
  CHECK(br::face_picture("w", face_of(b, "textures/t/wall"), picture).shine.empty());
}

TEST(a_reflection_that_later_stages_multiply_is_carried_with_the_face) {
  const br::MaterialBook b = book();
  // Multiplied by the face's picture after it: the reflection is laid times that picture, unlit.
  const br::MaterialFace grille = face_of(b, "textures/t/grille");
  CHECK(grille.reflection == "textures/t/chrome.tga" && !grille.reflection_lit);
  CHECK(grille.light_stages == 0);
  if (grille.layers.size() == 2)
    CHECK(!grille.layers[0].over_reflection && grille.layers[1].over_reflection);
  const br::MapPicture made = br::face_picture("g", grille, picture);
  const auto t = int(std::string_view("textures/t/grille.tga").size() * 3);
  CHECK(made.reflection_name == "textures/t/chrome.tga" && made.reflection_width == 2 &&
        made.reflection.size() == 16 && !made.reflection_lit);
  CHECK(made.shine.size() == 4 && made.shine[0] == uint8_t(t));
  // Multiplied by the map's light alone: laid whole, under the light.
  const br::MaterialFace lit = face_of(b, "textures/t/chromed");
  CHECK(lit.reflection == "textures/t/chrome.tga" && lit.reflection_lit && !lit.shine);
  const br::MapPicture whole = br::face_picture("c", lit, picture);
  CHECK(whole.shine.size() == 4 && whole.shine[0] == 255 && whole.reflection_lit);
  // Added last, it is light over the finished face, played over it: no reflection carried.
  const br::MaterialFace last = face_of(b, "textures/t/chrome_last");
  CHECK(last.reflection.empty() && last.light_stages != 0);
  CHECK(br::face_picture("l", last, picture).shine.empty());
}

// A plate whose reflection is blended by the alpha its picture left in the frame mirrors only
// there: laid whole, a painted wall is as bright as its metal.
TEST(a_reflection_takes_the_part_the_picture_under_it_leaves) {
  const br::MaterialBook b = book();
  const int alpha[4] = {60, 100, 140, 180};  // the picture's, as `picture` writes it
  const br::MaterialFace plate = face_of(b, "textures/t/plate_pane");
  CHECK(plate.kind == br::FaceKind::solid && plate.reflection == "textures/t/chrome.tga");
  CHECK(plate.reflection_share == br::ReflectionShare::by_clear);
  const br::MapPicture clear = br::face_picture("p", plate, picture);
  CHECK(clear.shine.size() == 4);
  for (size_t i = 0; i < clear.shine.size(); ++i) CHECK(clear.shine[i] == uint8_t(255 - alpha[i]));
  // and by how solid it is, under a picture that then multiplies both
  const br::MaterialFace worn = face_of(b, "textures/t/worn_plate_pane");
  CHECK(worn.reflection_share == br::ReflectionShare::by_solid);
  const br::MapPicture solid = br::face_picture("w", worn, picture);
  const auto over = int(std::string_view("textures/t/sheen.tga").size() * 3);
  CHECK(solid.shine.size() == 4);
  for (size_t i = 0; i < solid.shine.size(); ++i)
    CHECK(std::abs(int(solid.shine[i]) - alpha[i] * over / 255) <= 1);
  // A stage that takes no such part lays its reflection whole.
  CHECK(face_of(b, "textures/t/chromed").reflection_share == br::ReflectionShare::whole);
}

// A flag's cloth over a sliding sheen (one stage of two pictures with the cloth's first), both
// under the shade of its folds.
TEST(a_reflection_slides_and_a_shade_over_it_dims_the_face) {
  const br::MaterialBook b = book();
  const br::MaterialFace flag = face_of(b, "textures/t/flag");
  CHECK(b.find("textures/t/flag")->combine == br::Combine::add);
  CHECK(flag.reflection == "textures/t/chrome.tga" && !flag.reflection_runs);
  CHECK(flag.run.slide[0] == 0.05f && flag.run.slide[1] == 0.2f);
  const br::MapPicture cloth = br::face_picture("f", flag, picture);
  CHECK(cloth.reflection_run.slide[1] == 0.2f);
  const auto pane = int(std::string_view("textures/t/pane.tga").size() * 3);
  const auto shade = int(std::string_view("textures/t/sheen.tga").size() * 3);
  CHECK(cloth.rgba.size() == 16 && cloth.rgba[0] == uint8_t((pane * shade + 127) / 255));
}

TEST(paint_over_a_reflecting_metal_lets_the_reflection_through) {
  const br::MaterialBook b = book();
  // A steel door: its paint covers where its alpha is CLEAR, the metal shows where it is solid.
  const br::MaterialFace steel = face_of(b, "textures/t/steel_pane");
  CHECK(steel.kind == br::FaceKind::solid && steel.picture == "textures/t/steel_pane.tga");
  CHECK(steel.reflection == "textures/t/chrome.tga" && steel.reflection_lit);
  CHECK(steel.layers.size() == 1 && steel.layers[0].join == br::FaceJoin::by_clear);
  const br::MapPicture door = br::face_picture("s", steel, picture);
  const auto paint = int(std::string_view("textures/t/steel_pane.tga").size() * 3);
  const int alpha[4] = {60, 100, 140, 180};  // the picture's, as `picture` writes it
  CHECK(door.rgba.size() == 16 && door.shine.size() == 4 && door.reflection_lit);
  for (size_t i = 0; i < 4 && door.shine.size() == 4; ++i) {
    CHECK(door.rgba[i * 4] == uint8_t((paint * (255 - alpha[i]) + 127) / 255));
    CHECK(door.rgba[i * 4 + 3] == 255 && door.shine[i] == uint8_t(alpha[i]));
  }
  // The reflection by the script's scale: a quarter across, twice down, under a name of its own.
  CHECK(steel.reflection_repeats[0] == 0.25f && steel.reflection_repeats[1] == 2.0f);
  CHECK(door.reflection_width == 2 && door.reflection_height == 4);
  CHECK(door.reflection.size() == 32 && door.reflection_name != steel.reflection);
  // Laid by its alpha as usual, the metal shows where the paint's is clear; no light: unlit.
  const br::MaterialFace tin = face_of(b, "textures/t/tin_pane");
  CHECK(tin.reflection == "textures/t/chrome.tga" && !tin.reflection_lit);
  const br::MapPicture sheet = br::face_picture("t", tin, picture);
  CHECK(sheet.shine.size() == 4);
  for (size_t i = 0; i < 4 && sheet.shine.size() == 4; ++i)
    CHECK(sheet.shine[i] == uint8_t(255 - alpha[i]));
}

// A grille of brown metal under its sheen: a texel keeps only how bright the grille is there, so
// the brown is given to the sheen's own picture, under a name of its own.
TEST(a_reflection_takes_the_colour_of_the_picture_that_multiplies_it) {
  const br::MaterialBook b = book();
  const auto brown = [](std::string_view name, ge::assets::Image* out) {
    const uint8_t to[3] = {160, 120, 60};
    const bool sheen = name.find("chrome") != std::string_view::npos;
    if (!picture(name, out)) return false;
    for (size_t i = 0; i < out->rgba.size(); ++i)
      if (i % 4 != 3) out->rgba[i] = sheen ? 100 : to[i % 4];
    return true;
  };
  const br::MapPicture made = br::face_picture("g", face_of(b, "textures/t/grille"), brown);
  CHECK(made.reflection.size() == 16 && made.reflection_name != "textures/t/chrome.tga");
  if (made.reflection.size() != 16 || made.shine.size() != 4) return;
  // 160, 120, 60 over its brightness of 125, in sixteenths.
  CHECK(made.reflection[0] == 125 && made.reflection[1] == 93 && made.reflection[2] == 50);
  CHECK(made.reflection[3] == 255 && made.shine[0] == 125);
}

// A model's metal coloured by its vertices: the reflection is as dark as its dark corners.
TEST(a_reflection_coloured_by_the_vertices_is_dimmed_with_the_face) {
  const br::ScriptFile file{"scripts/desk.shader", R"(models/t/desk
{
	{
		map textures/t/chrome.tga
		tcGen environment
		rgbGen vertex
	}
	{
		map models/t/desk.tga
		blendFunc blend
		rgbGen vertex
	}
}
)"};
  const br::MaterialBook b = br::read_materials({&file, 1}, {}, {});
  const br::Material* desk = b.find("models/t/desk");
  CHECK(desk != nullptr);
  if (desk == nullptr) return;
  const br::MaterialFace face = br::material_face(*desk);
  CHECK(face.light == br::FaceLight::vertices && face.reflection == "textures/t/chrome.tga");
  CHECK(face.reflection_lit);
}

TEST(a_picture_that_moves_behind_a_wall_is_carried_apart_from_it) {
  const br::MaterialBook b = book();
  const int alpha[4] = {60, 100, 140, 180};  // the pane's, as `picture` writes it
  const auto pane = int(std::string_view("textures/t/pane.tga").size() * 3);
  // A fire that slides and sways behind a wall's cracks: the wall is drawn over dark, and the fire
  // shows by how clear the wall is, moving as its script's steps in order make it.
  const br::MaterialFace cracks = face_of(b, "textures/t/cracks");
  CHECK(cracks.kind == br::FaceKind::solid && cracks.picture == "textures/t/pane.tga");
  CHECK(cracks.reflection_runs && cracks.reflection == "textures/t/fire.tga");
  CHECK(cracks.reflection_lit);
  const br::RunningPicture& run = cracks.run;
  CHECK(run.repeats[0] == 2 && run.repeats[1] == 4 && run.slide[0] == 0 && run.slide[1] == 4);
  CHECK(run.sway[0] == 0.5f && run.sway[1] == 1 && run.sway_hz == 1.6f && run.sway_from == 0.5f);
  const br::MapPicture wall = br::face_picture("w", cracks, picture);
  CHECK(wall.shine.size() == 4 && wall.reflection_runs && wall.reflection_run.slide[1] == 4);
  for (size_t i = 0; i < 4 && wall.shine.size() == 4; ++i) {
    CHECK(wall.rgba[i * 4] == uint8_t((pane * alpha[i] + 127) / 255));
    CHECK(wall.shine[i] == uint8_t(255 - alpha[i]) && wall.rgba[i * 4 + 3] == 255);
  }
  // A screen's noise under its glass: the noise runs, the glass is a faint even light.
  const br::MaterialFace screen = face_of(b, "textures/t/noise_screen");
  CHECK(screen.reflection_runs && screen.reflection == "textures/t/fire.tga");
  const br::MapPicture glass = br::face_picture("s", screen, picture);
  const auto sheen = int(std::string_view("textures/t/sheen.tga").size() * 3) / 2;
  for (size_t i = 0; i < 4; ++i) {
    const int want = (pane * alpha[i] + sheen * (255 - alpha[i]) + 127) / 255;
    CHECK(glass.rgba[i * 4] == uint8_t(want) && glass.shine[i] == uint8_t(255 - alpha[i]));
  }
  // A sheen that crosses a banner under its cloth's solid part: the cloth whole, the sheen apart.
  const br::MaterialFace banner = face_of(b, "textures/t/banner");
  CHECK(banner.reflection_runs && banner.reflection == "textures/t/sheen.tga");
  const br::MapPicture cloth = br::face_picture("b", banner, picture);
  CHECK(cloth.rgba[0] == uint8_t(pane) && cloth.shine.size() == 4);
  if (cloth.shine.size() == 4) CHECK(cloth.shine[3] == uint8_t(255 - alpha[3]));
  // One that all but stands still is part of the face, and a reflection is no running picture.
  CHECK(!face_of(b, "textures/t/mouth").reflection_runs);
  CHECK(face_of(b, "textures/t/mouth").reflection.empty());
  CHECK(!face_of(b, "textures/t/steel_pane").reflection_runs);
}

TEST(light_added_to_the_finished_surface_is_played_over_it) {
  const br::MaterialBook b = book();
  // A lamp's lit part is its last stage, with nothing after it: light on the finished face.
  const br::Material* lamp_m = b.find("textures/t/lamp");
  const br::MaterialFace lamp = face_of(b, "textures/t/lamp");
  CHECK(lamp_m != nullptr && lamp.light_stages == 1u << (lamp_m->drawn() - 1));
  CHECK(lamp.glow == "textures/t/lamp_lit.tga" && lamp.glow_played);
  CHECK(!br::played_over(*lamp_m, lamp));
  CHECK(br::stages_played_over(*lamp_m, lamp) == lamp.light_stages);
  // A screen's scrolling lines too, though they hold no still picture for a glow.
  const br::MaterialFace screen = face_of(b, "textures/t/screen");
  CHECK(screen.light_stages != 0 && screen.glow.empty() && !screen.glow_played);
  // A sheen a later stage multiplies is part of the surface's own colour: not played.
  const br::MaterialFace plated = face_of(b, "textures/t/plated");
  CHECK(plated.kind == br::FaceKind::solid && plated.light_stages == 0 && !plated.glow_played);
  CHECK(face_of(b, "textures/t/wall").light_stages == 0);
  // A face with no picture that still draws is played whole; a sky, a liquid and a face the
  // map does not draw are not.
  const br::Material* flame_m = b.find("textures/t/flame");
  CHECK(flame_m != nullptr && br::played_over(*flame_m, face_of(b, "textures/t/flame")));
  CHECK(br::stages_played_over(*flame_m, face_of(b, "textures/t/flame")) == ~0u);
  const br::Material* clip_m = b.find("textures/t/clip");
  CHECK(clip_m != nullptr && !br::played_over(*clip_m, face_of(b, "textures/t/clip")));
  const br::Material* sky_m = b.find("textures/t/sky");
  CHECK(sky_m != nullptr && !br::played_over(*sky_m, face_of(b, "textures/t/sky")));
  const br::Material* pool_m = b.find("textures/t/pool");
  CHECK(pool_m != nullptr && !br::played_over(*pool_m, face_of(b, "textures/t/pool")));
}

TEST(a_maps_textures_are_marked_by_the_stages_played_and_made_without_their_light) {
  br::Map map;
  map.family = br::Family::v46;
  for (const char* name : {"textures/t/lamp", "textures/t/flame", "textures/t/wall",
                           "textures/t/sky", "textures/t/unscripted"}) {
    br::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  br::Texture clip;  // a flame's name on a texture the map marks as never drawn
  clip.name = "textures/t/flame";
  clip.flags = 0x80;
  map.textures.push_back(clip);
  const br::MaterialBook b = book();
  const std::vector<uint32_t> played = br::textures_played_over(map, b);
  CHECK(played.size() == 6);
  if (played.size() != 6) return;
  CHECK(played[0] == face_of(b, "textures/t/lamp").light_stages && played[0] != 0);
  CHECK(played[1] == ~0u && played[2] == 0 && played[3] == 0 && played[4] == 0 && played[5] == 0);
  // The map's own sky is played only when asked for.
  CHECK(br::textures_played_over(map, b, {}, true)[3] == ~0u);
  // Another family has no materials to play.
  br::Map other = map;
  other.family = br::Family::v38;
  for (const uint32_t bits : br::textures_played_over(other, b)) CHECK(bits == 0);

  // The lamp's picture with its glow, and without it for a renderer that plays the light.
  const std::vector<br::MapPicture> lit = br::material_pictures(map, b, picture);
  const std::vector<br::MapPicture> bare = br::material_pictures(map, b, picture, true);
  CHECK(lit.size() == 6 && bare.size() == 6);
  if (lit.size() != 6 || bare.size() != 6) return;
  CHECK(!lit[0].glow.empty() && bare[0].glow.empty());
  // The glow's colour is out of the pixels too.
  const auto base = uint8_t(std::string_view("textures/t/lamp.tga").size() * 3);
  CHECK(lit[0].rgba.size() == 16 && lit[0].rgba[4] == 255);
  CHECK(bare[0].rgba.size() == 16 && bare[0].rgba[4] == base);
  CHECK(lit[2].rgba == bare[2].rgba);
}

TEST(light_added_under_a_cut_face_makes_a_frame_that_plays_stages_play_it_whole) {
  const br::MaterialBook b = book();
  const br::Material* rings = b.find("textures/t/rings");
  const br::Material* fence = b.find("textures/t/grate");
  CHECK(rings != nullptr && fence != nullptr);
  if (rings == nullptr || fence == nullptr) return;
  // The rings' face is the cutout, and the swirl added before it lies in its holes.
  const br::MaterialFace face = br::material_face(*rings);
  CHECK(face.kind == br::FaceKind::cutout && face.picture == "textures/t/rings.tga");
  CHECK(face.light_under && br::stages_played_over(*rings, face) == ~0u);
  // A cutout with nothing under it keeps its face.
  const br::MaterialFace plain_cut = br::material_face(*fence);
  CHECK(plain_cut.kind == br::FaceKind::cutout && !plain_cut.light_under);
  CHECK(br::stages_played_over(*fence, plain_cut) == 0);
  br::Map map;
  map.family = br::Family::v46;
  br::Texture t;
  t.name = "textures/t/rings";
  map.textures.push_back(t);
  const std::vector<br::MapPicture> plain = br::material_pictures(map, b, picture);
  const std::vector<br::MapPicture> played = br::material_pictures(map, b, picture, true);
  CHECK(plain.size() == 1 && played.size() == 1);
  if (plain.size() != 1 || played.size() != 1) return;
  CHECK(!plain[0].hidden && played[0].hidden);
}

// A map's model with a fire running inside it, its stone laid over by its alpha and lit by the
// vertices: the stone covers the fire but for its holes, and such a frame plays both.
TEST(a_picture_running_under_one_lit_by_its_vertices_is_played_whole) {
  const br::MaterialBook b = book();
  const br::Material* head = b.find("textures/t/head");
  CHECK(head != nullptr);
  if (head == nullptr) return;
  const br::MaterialFace face = br::material_face(*head);
  CHECK(face.kind == br::FaceKind::solid && face.picture == "textures/t/mouth.tga");
  CHECK(face.layers.size() == 2 && face.layers[1].join == br::FaceJoin::by_alpha);
  CHECK(face.light_under && br::stages_played_over(*head, face) == ~0u);
  // With nothing running one still picture holds both.
  const br::MaterialFace still = face_of(b, "textures/t/head_still");
  CHECK(!still.light_under && still.layers.size() == 2);
  CHECK(still.light == br::FaceLight::vertices);
}

// A gear turning over a fire: a still picture of it stops the gear. A ring of light that swells on
// a finished wall is played on the wall's own face, which stays.
TEST(a_picture_that_turns_is_played_whole_and_a_light_that_turns_over_a_wall_is_not) {
  const br::MaterialBook b = book();
  const br::Material* gear = b.find("textures/t/gear");
  const br::Material* glow = b.find("textures/t/ring_glow");
  CHECK(gear != nullptr && glow != nullptr);
  if (gear == nullptr || glow == nullptr) return;
  CHECK(br::stages_played_over(*gear, br::material_face(*gear)) == ~0u);
  const br::MaterialFace wall = br::material_face(*glow);
  CHECK(wall.kind == br::FaceKind::solid && !wall.light_under);
  CHECK(br::stages_played_over(*glow, wall) == 1u << 2);
}

TEST(a_portals_surface_is_looked_through_and_left_out_of_a_frame_that_plays_it) {
  const br::MaterialBook b = book();
  const br::Material* mirror = b.find("textures/t/mirror");
  const br::Material* wall = b.find("textures/t/wall");
  const br::Material* flame = b.find("textures/t/flame");
  CHECK(mirror != nullptr && wall != nullptr && flame != nullptr);
  if (mirror == nullptr || wall == nullptr || flame == nullptr) return;
  CHECK(br::looked_through(*mirror) && !br::looked_through(*wall) && !br::looked_through(*flame));
  // Every stage of it is played over the view shown in it, whatever its face came to.
  const br::MaterialFace face = br::material_face(*mirror);
  CHECK(br::stages_played_over(*mirror, face) == ~0u);
  br::Map map;
  map.family = br::Family::v46;
  for (const char* name : {"textures/t/mirror", "textures/t/wall"}) {
    br::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  br::Texture unseen;  // the mirror's name on a texture the map marks as never drawn
  unseen.name = "textures/t/mirror";
  unseen.flags = 0x80;
  map.textures.push_back(unseen);
  const std::vector<uint32_t> played = br::textures_played_over(map, b);
  CHECK(played.size() == 3 && played[0] == ~0u && played[1] == 0 && played[2] == 0);
  // A frame that plays it leaves a hole where it lies; one that does not draws its picture.
  const std::vector<br::MapPicture> plain = br::material_pictures(map, b, picture);
  const std::vector<br::MapPicture> holed = br::material_pictures(map, b, picture, true);
  CHECK(plain.size() == 3 && holed.size() == 3);
  if (plain.size() != 3 || holed.size() != 3) return;
  CHECK(!plain[0].hidden && holed[0].hidden);
  CHECK(!holed[1].hidden && plain[1].rgba == holed[1].rgba);
}

TEST(a_maps_sun_is_the_one_its_sky_names) {
  br::Map map;
  map.family = br::Family::v46;
  for (const char* name : {"textures/t/wall", "textures/t/sky", "textures/t/clouds"}) {
    br::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  const br::MaterialBook b = book();
  // The boxed sky names none; the clouds' does: its bearing and height as written.
  const br::Sun* sun = br::map_sun(map, b);
  CHECK(sun != nullptr);
  if (sun == nullptr) return;
  CHECK(sun->set && sun->degrees == 120 && sun->elevation == 65 && sun->intensity == 100);
  map.textures.pop_back();
  CHECK(br::map_sun(map, b) == nullptr);
  // Another family's maps have no materials.
  map.textures.push_back({});
  map.textures.back().name = "textures/t/clouds";
  map.family = br::Family::v38;
  CHECK(br::map_sun(map, b) == nullptr);
}

TEST(a_picture_blended_by_the_corners_alpha_is_the_faces_second_one) {
  const br::MaterialBook b = book();
  const br::Material* m = b.find("textures/t/terrain");
  CHECK(m != nullptr);
  if (m == nullptr) return;
  // Where the corners' alpha fades: the first picture sizes the face at its own scale, the second
  // is apart, and the shade spread wide over both is an average.
  const br::MaterialFace f = br::material_face(*m, {}, true);
  CHECK(f.kind == br::FaceKind::solid && f.picture == "textures/t/grass.tga");
  CHECK(f.repeats[0] == 0.125f && f.repeats[1] == 0.125f);
  CHECK(f.blend.picture == "textures/t/rock.tga" && f.blend.repeats[0] == 2);
  CHECK(f.blend_shade.size() == 1 && f.blend_shade[0] == "textures/t/dirt_shade.tga");
  CHECK(f.layers.size() == 2 && f.layers.back().even);
  // Where every corner's alpha is whole the second picture covers the first, and nothing blends.
  const br::MaterialFace whole = br::material_face(*m);
  CHECK(whole.blend.picture.empty() && whole.blend_shade.empty());
}

TEST(where_the_stages_play_over_the_frame_a_pane_is_left_to_them) {
  br::Map map;
  map.family = br::Family::v46;
  map.textures.resize(2);
  map.textures[0].name = "textures/t/pane";
  map.textures[1].name = "textures/t/wall";
  const br::MaterialBook b = book();
  const std::vector<br::MapPicture> alone = br::material_pictures(map, b, picture);
  CHECK(alone[0].opacity > 0 && !alone[0].hidden && !alone[0].pane);
  const std::vector<br::MapPicture> played = br::material_pictures(map, b, picture, true);
  CHECK(played[0].opacity < 0 && played[0].hidden && played[0].pane);
  CHECK(!played[1].hidden && !played[1].pane);
}
