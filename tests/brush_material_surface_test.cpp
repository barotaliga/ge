// Tests: a mesh's material given what it is made of (kits/brush/app/material_surface.hpp): its
// normals, roughness and metal join the scene as one picture with its own levels and its occlusion
// goes in the colour's alpha; a stage that is see-through or shows no picture of its own takes
// none.
//
// ge:summary Test: a material's surface pictures joined to its scene, and the stages that take none
// ge:keywords test brush material surface wear_surface wears_surfaces occlusion roughness metal
// ge:skill brush testing
#include <cstdint>
#include <string>
#include <string_view>

#include "assets/image.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/app/material_surface.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

ge::assets::Image plain(int side, uint8_t r, uint8_t g, uint8_t b) {
  ge::assets::Image out;
  out.width = out.height = side;
  for (int i = 0; i < side * side; ++i) out.rgba.insert(out.rgba.end(), {r, g, b, 255});
  return out;
}

struct Made {
  ba::MaterialScene scene;
  uint32_t row = 0;
};

// The material of one stage with the words `more`, its picture 8 x 8.
Made made_of(const std::string& more) {
  const br::ScriptFile file{"own.shader", "own/thing\n{\n{\nmap own/thing.tga\n" + more + "}\n}\n"};
  const br::MaterialBook book = br::read_materials({&file, 1});
  const ba::PictureSource pictures = [](std::string_view, ge::assets::Image* out) {
    *out = plain(8, 200, 100, 50);
    return true;
  };
  Made m;
  m.scene = ba::things_scene(br::Map{}, {});
  m.row = ba::add_entity_material(m.scene, book, pictures, "own/thing");
  return m;
}

const ge::assets::Image kColour = plain(8, 200, 100, 50), kNormal = plain(8, 128, 128, 255),
                        kSurface = plain(8, 90, 120, 60);
const ge::render::MaterialPictures kPictures{
    .colour = &kColour, .normal = &kNormal, .surface = &kSurface};

}  // namespace

TEST(a_material_gets_its_surface_as_one_picture_and_its_occlusion_in_the_colours_alpha) {
  Made m = made_of("rgbGen lightingDiffuse\n");
  CHECK(!ba::wears_surfaces(m.scene));
  CHECK(ba::wear_surface(m.scene, m.row, kPictures));
  CHECK(ba::wears_surfaces(m.scene));
  const ba::SceneMaterial& mat = m.scene.materials[m.row];
  CHECK(mat.surface >= 0 && size_t(mat.surface) < m.scene.pictures.size());
  const ba::ScenePicture& made = m.scene.pictures[size_t(mat.surface)];
  CHECK(made.width == 8 && made.mipmaps && made.levels.size() == 4);
  for (size_t k = 0; k < made.levels.size(); ++k)
    CHECK(made.levels[k].size() == size_t(8 >> k) * size_t(8 >> k) * 4);
  // Flat, its roughness and its metal, by the file's green and blue.
  CHECK(made.levels[0][0] == 128 && made.levels[0][1] == 128);
  CHECK(made.levels[0][2] == 120 && made.levels[0][3] == 60);
  // The colour as it was, its alpha the occlusion.
  const ba::ScenePicture& shown = m.scene.pictures[mat.pictures[0][0][0]];
  for (const auto& level : shown.levels)
    CHECK(level[0] == 200 && level[1] == 100 && level[2] == 50 && level[3] == 90);
}

TEST(a_material_takes_a_surface_once) {
  Made m = made_of("rgbGen lightingDiffuse\n");
  CHECK(ba::wear_surface(m.scene, m.row, kPictures));
  const size_t held = m.scene.pictures.size();
  CHECK(ba::wear_surface(m.scene, m.row, kPictures));
  CHECK(m.scene.pictures.size() == held);
}

TEST(a_see_through_stage_and_one_with_no_picture_of_its_own_take_none) {
  for (const char* more : {"blendFunc GL_ONE GL_ONE\n", "alphaFunc GE128\n"}) {
    Made m = made_of(more);
    CHECK_MSG(!ba::wear_surface(m.scene, m.row, kPictures), more);
    CHECK_MSG(!ba::wears_surfaces(m.scene), more);
  }
  Made m = made_of("");
  CHECK(!ba::wear_surface(m.scene, uint32_t(m.scene.materials.size()), kPictures));
  const uint32_t stand_in = ba::add_entity_material(m.scene, {}, {}, "");
  CHECK(!ba::wear_surface(m.scene, stand_in, kPictures));
}
