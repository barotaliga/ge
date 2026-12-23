// kits/brush/app/material_draw.hpp's `MaterialView::unlit` (with an adapter): a floor of two
// stages, its picture times its dark lightmap, under a moving light and in fog, with a box of its
// own light over it. Shown unlit it is the picture the same room gives with a white lightmap, no
// moving light and no fog, over the classic picture's draw and over another frame's; shown again
// without, it is the lit one byte for byte.
//
// ge:summary Tests for a map drawn without its laid-on light: white lightmaps, no lights, no fog
// ge:keywords test brush unlit material-view lightmap white-lightmap moving-light fog night-scope
// ge:skill brush testing
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "check.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

const char* kScript = R"(
textures/test/floor
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/test/floor.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/test/crate
{
	{
		map textures/test/floor.tga
		rgbGen vertex
	}
}
textures/test/mist
{
	surfaceparm fog
	fogparms ( 0.2 0.5 0.9 ) 300
}
)";

bool grey_picture(std::string_view, ge::assets::Image* out) {
  out->width = out->height = 4;
  out->rgba.assign(size_t{4} * 4 * 4, 200);
  return true;
}

// A floor at z 0, 512 to a side, its lightmap `luxel` all over, in fog when `misty`; and a small
// square of its own dim light above it, in the same fog.
struct Room {
  ge::gpu::Device& device;
  br::Map map;
  ba::MaterialScene scene;
  ge::gpu::PipelineSet pipelines;
  ba::MaterialDraw draw;
  ba::MaterialView view;
  std::vector<ba::SceneVertex> corners;
  std::vector<uint32_t> square = {0, 1, 2, 0, 2, 3};
  std::vector<ba::PlacedMesh> meshes;
  std::vector<ba::MovingLight> lights;

  Room(ge::gpu::Device& d, uint8_t luxel, bool misty) : device(d) {
    map.family = br::Family::v46;
    map.version = 46;
    map.textures.emplace_back().name = "textures/test/floor";
    br::Surface s;
    s.kind = br::SurfaceKind::planar;
    s.normal[2] = 1;
    s.lightmap = 0;
    s.fog = misty ? 0 : -1;
    const std::pair<int, int> places[4] = {{-256, -256}, {256, -256}, {256, 256}, {-256, 256}};
    for (const auto& at : places) {
      br::Vertex v;
      v.pos[0] = float(at.first);
      v.pos[1] = float(at.second);
      v.nrm[2] = 1;
      v.lm[0] = v.lm[1] = 0.5f;
      map.vertices.push_back(v);
      map.vertex_rgba.insert(map.vertex_rgba.end(), {255, 255, 255, 255});
      ba::SceneVertex c{};
      c.pos[0] = v.pos[0] / 8;
      c.pos[1] = v.pos[1] / 8;
      c.nrm[2] = 1;
      std::fill_n(c.rgba, 3, uint8_t(90));
      c.rgba[3] = 255;
      corners.push_back(c);
    }
    map.indices = square;
    s.count = 6;
    map.surfaces.push_back(s);
    map.lightmaps.push_back({128, 128, 0});
    map.light_rgb.assign(size_t{128} * 128 * 3, luxel);
    if (misty) {
      br::Fog f;
      f.material = "textures/test/mist";
      for (int k = 0; k < 3; ++k) f.mins[k] = -512, f.maxs[k] = 512;
      map.fogs.push_back(f);
    }
    // One leaf both sides of a plane holds the floor, as the moving lights look for it.
    map.planes.emplace_back().n[2] = 1;
    map.nodes.emplace_back();
    map.nodes[0].child[0] = map.nodes[0].child[1] = -1;
    br::Leaf leaf;
    for (int k = 0; k < 3; ++k) leaf.mins[k] = -256, leaf.maxs[k] = 256;
    leaf.marks = 1;
    map.marks.push_back(0);
    map.leaves.push_back(leaf);
    br::Model world;
    world.surface_count = 1;
    for (int k = 0; k < 3; ++k) world.mins[k] = -256, world.maxs[k] = 256;
    map.models.push_back(world);
    const br::ScriptFile file{"scripts/test.shader", kScript};
    const br::MaterialBook book = br::read_materials({&file, 1});
    std::string why;
    CHECK(ba::build_material_scene(map, book, grey_picture, {}, &scene, &why));
    ba::PlacedMesh m;
    m.vertices = corners;
    m.indices = square;
    m.material = ba::add_entity_material(scene, book, grey_picture, "textures/test/crate");
    m.fog = misty ? 0 : -1;
    m.place.origin[2] = 40;
    meshes.push_back(m);
    view.eye[2] = 200;
    view.pitch = 80;
    view.fov_x = view.fov_y = 90;
    view.whole = true;
    view.sight = &map;
    view.meshes = meshes;
  }

  void light_it() {
    ba::MovingLight& light = lights.emplace_back();
    light.origin[2] = 40;
    light.radius = 200;
    light.colour[0] = 0.5f;
    light.colour[1] = light.colour[2] = 0.2f;
    view.lights = lights;
  }

  void make(const ba::MaterialOver* over) {
    const ba::MeshRoom room{.meshes = 1, .vertices = 4, .indices = 6, .lights = 2};
    ba::create_material_draw(device, pipelines, draw, scene, 64, 64, room, over);
    CHECK(pipelines.finish(device));
  }

  std::vector<uint8_t> frame() {
    ba::prepare_material_draw(device, draw, view);
    wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
    ba::encode_material_draw(device, draw, pipelines, e);
    wgpu::CommandBuffer cb = e.Finish();
    device.queue.Submit(1, &cb);
    return ge::gpu::read_now(device, draw.colour).rgba;
  }
};

TEST(a_map_shown_unlit_is_the_map_under_white_light) {
  const std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  if (!device) return;
  Room room(*device, 40, true);
  room.light_it();
  room.make(nullptr);
  const std::vector<uint8_t> lit = room.frame();
  CHECK(room.draw.light_draws > 0);
  CHECK(room.draw.fog_passes == 2);

  room.view.unlit = true;
  const std::vector<uint8_t> bare = room.frame();
  CHECK(room.draw.light_draws == 0);
  CHECK(room.draw.fog_passes == 0);
  CHECK(bare != lit);

  Room white(*device, 255, false);
  white.make(nullptr);
  CHECK(bare == white.frame());

  room.view.unlit = false;
  CHECK(room.frame() == lit);
  CHECK(device->errors.load() == 0);
}

TEST(a_draw_over_another_frame_is_unlit_too) {
  const std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  if (!device) return;
  Room room(*device, 40, true);
  ge::gpu::Target white = ge::gpu::create_target(*device, "test.white", 1, 1);
  ba::MaterialOver over;
  over.white = white.view;
  room.make(&over);
  const auto pages = [&] {
    ba::prepare_material_draw(*device, room.draw, room.view);
    return std::count_if(room.draw.calls.begin(), room.draw.calls.end(),
                         [&](const ba::MaterialDraw::Call& c) {
                           return c.first_picture == room.scene.first_lightmap ||
                                  c.second_picture == room.scene.first_lightmap;
                         });
  };
  CHECK(pages() > 0);
  CHECK(room.draw.fog_passes > 0);
  room.view.unlit = true;
  CHECK(pages() == 0);
  CHECK(room.draw.fog_passes == 0);
  CHECK(device->errors.load() == 0);
}

}  // namespace
