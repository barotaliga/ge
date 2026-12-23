// kits/brush/app/material_scene.hpp, THE SUN: which row a sky keeps for the material its sun is
// drawn with, the way to a sun, and the square its picture stands on.
//
// ge:summary Test: a sky's sun or moon found by its name, and its square facing the eye
// ge:keywords test brush sun moon sunshader sun_direction sun_quad sky material-scene
// ge:skill brush testing
#include <cmath>
#include <string>
#include <string_view>

#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

bool near(float a, float b, float within = 1e-5f) { return std::fabs(a - b) <= within; }

// A picture source that has every file: a 4 x 4 picture of one colour.
bool any_picture(std::string_view, ge::assets::Image* out) {
  out->width = out->height = 4;
  out->rgba.assign(size_t{4} * 4 * 4, 200);
  return true;
}

// A 46 map of one sky face overhead.
br::Map sky_map() {
  br::Map m;
  m.family = br::Family::v46;
  m.version = 46;
  m.textures.emplace_back().name = "textures/test/sky";
  constexpr float kCorners[4][2] = {{-64, -64}, {64, -64}, {64, 64}, {-64, 64}};
  for (const auto& at : kCorners) {
    br::Vertex v;
    v.pos[0] = at[0], v.pos[1] = at[1], v.pos[2] = 128;
    v.nrm[2] = -1;
    m.vertices.push_back(v);
    m.vertex_rgba.insert(m.vertex_rgba.end(), 4, uint8_t(255));
  }
  m.indices = {0, 1, 2, 0, 2, 3};
  br::Surface s;
  s.count = 6;
  s.kind = br::SurfaceKind::planar;
  s.lightmap = -1;
  s.fog = -1;
  m.surfaces.push_back(s);
  br::Model world;
  world.surface_count = 1;
  for (int k = 0; k < 3; ++k) world.mins[k] = -64, world.maxs[k] = 128;
  m.models.push_back(world);
  return m;
}

// The hand-made map's scene with its sky's sun named `sun`. The moon's own material comes first: by
// these rules a name's first word in the scripts is where it is read, a sky's mention of it too.
ba::MaterialScene scene_with_sun(const std::string& sun) {
  const br::ScriptFile file{"scripts/test.shader",
                            "textures/test/moon\n{\nnofog\n{\nmap textures/test/moon.tga\n"
                            "blendFunc blend\n}\n}\ntextures/test/sky\n{\nsurfaceparm sky\n"
                            "q3map_sun 1 1 1 90 180 30\nsunshader " +
                                sun +
                                "\nskyparms - 512 -\n{\nmap textures/test/clouds.tga\n}\n}\n"};
  br::MaterialOptions options;
  options.rules = br::MaterialRules::rtcw_single;
  const br::MaterialBook book = br::read_materials({&file, 1}, {}, options);
  ba::MaterialScene scene;
  CHECK(ba::build_material_scene(sky_map(), book, any_picture, {}, &scene));
  return scene;
}

TEST(a_sky_that_names_a_sun_keeps_its_materials_row) {
  const auto sky_of = [](const ba::MaterialScene& scene) {
    for (const ba::SceneMaterial& m : scene.materials) {
      if (m.material.sky) return m.sun;
    }
    return int32_t(-2);
  };
  const ba::MaterialScene scene = scene_with_sun("textures/test/moon");
  const int32_t row = sky_of(scene);
  CHECK(row >= 0 && scene.materials[size_t(row)].material.no_fog);
  // A name nothing defines is left out, and so is no name at all.
  CHECK(sky_of(scene_with_sun("textures/test/lost")) == -1);
  CHECK(sky_of(scene_with_sun("")) == -1);
}

TEST(a_suns_square_faces_the_eye_and_stands_by_the_map) {
  br::Sun sun;
  sun.degrees = 90;
  double way[3];
  float dir[3];
  const auto turn = [&] {
    ba::sun_direction(sun, way);
    for (int k = 0; k < 3; ++k) dir[k] = float(way[k]);
  };
  turn();
  CHECK(near(dir[0], 0) && near(dir[1], 1) && near(dir[2], 0));
  sun.degrees = 180, sun.elevation = 30;
  turn();
  CHECK(near(dir[0], -std::sqrt(0.75f)) && near(dir[1], 0) && near(dir[2], 0.5f));
  // The way leans least toward y, so the picture runs against y, its top the lower edge.
  const float eye[3] = {10, 20, 30};
  ba::SceneVertex v[4];
  ba::sun_quad(eye, way, 100, v);
  float middle[3] = {};
  for (const ba::SceneVertex& c : v) {
    for (int k = 0; k < 3; ++k) middle[k] += c.pos[k] / 4;
  }
  for (int k = 0; k < 3; ++k) CHECK(near(middle[k], eye[k] + 100 * dir[k], 1e-3f));
  CHECK(near(v[0].pos[1] - v[1].pos[1], 2 * 100 * ba::kSunHalf, 1e-3f));  // two fifths across
  CHECK(v[0].st[0] == 0 && v[1].st[0] == 1 && v[2].st[1] == 1);
  CHECK(v[0].pos[2] < v[3].pos[2]);
  // Midway between two axes the last bits choose: y at 225 degrees, x at 315.
  sun.elevation = 45;
  sun.degrees = 225;
  turn();
  ba::sun_quad(eye, way, 100, v);
  CHECK(std::fabs(v[0].pos[1] - v[1].pos[1]) > std::fabs(v[0].pos[0] - v[1].pos[0]));
  sun.degrees = 315;
  turn();
  ba::sun_quad(eye, way, 100, v);
  CHECK(std::fabs(v[0].pos[0] - v[1].pos[0]) > std::fabs(v[0].pos[1] - v[1].pos[1]));
}

}  // namespace
