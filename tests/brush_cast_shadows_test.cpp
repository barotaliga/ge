// kits/brush/app/cast_shadows.hpp: where a body's far side ends and how far its sides are swept,
// which meshes and batches cast in which view, and (with an adapter) a slab over a floor dimming
// the floor behind it once, a frame that asks for none left as it was; a light laid more than once
// on the world (material_light.hpp's `times`) the same picture as the light repeated.
//
// ge:summary Tests for cast shadows: the sides of a box, what casts, the floor dimmed once
// ge:keywords test brush cast-shadows stencil-shadow shadow-volume silhouette cg_shadows
// ge:keywords moving-light times light-strength
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/app/cast_shadows.hpp"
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

struct Box {
  std::vector<ba::SceneVertex> vertices;
  std::vector<uint32_t> indices;
};

// A box about its place, `half` to each side, its faces counter-clockwise from outside. Its eight
// corners are shared by all its faces.
Box box(float half_x, float half_y, float half_z) {
  Box b;
  for (int c = 0; c < 8; ++c) {
    ba::SceneVertex v{};
    v.pos[0] = (c & 1) != 0 ? half_x : -half_x;
    v.pos[1] = (c & 2) != 0 ? half_y : -half_y;
    v.pos[2] = (c & 4) != 0 ? half_z : -half_z;
    v.nrm[2] = 1;
    std::fill_n(v.rgba, 4, uint8_t(255));
    b.vertices.push_back(v);
  }
  b.indices = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4,
               2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5};
  return b;
}

ba::PlacedMesh mesh_of(const Box& b, uint32_t body) {
  ba::PlacedMesh m;
  m.vertices = b.vertices;
  m.indices = b.indices;
  m.cast = body;
  return m;
}

TEST(a_box_lit_from_above_casts_its_foot_down) {
  const Box b = box(8, 4, 2);
  ba::PlacedMesh m = mesh_of(b, 1);
  m.place.origin[0] = 100;
  std::vector<ba::CastSide> sides;
  ba::add_cast_edges(m, {.on = true}, &sides);
  // The foot's four edges; its diagonal runs both ways and ends nothing.
  CHECK(sides.size() == 4);
  for (const ba::CastSide& s : sides) {
    CHECK(s.from[2] == -2 && s.to[2] == -2);
    CHECK(std::abs(s.from[0] - 100) == 8 && std::abs(s.from[1]) == 4);
    CHECK(s.sweep[0] == 0 && s.sweep[1] == 0 && s.sweep[2] == -512);
  }
  // Turned on its side, the sweep turns with it: the light is given in its own axes.
  for (int k = 0; k < 3; ++k) {
    m.place.axis[0][k] = k == 2 ? 1.0f : 0.0f;
    m.place.axis[2][k] = k == 0 ? -1.0f : 0.0f;
  }
  sides.clear();
  ba::add_cast_edges(m, {.on = true, .reach = 10}, &sides);
  CHECK(sides.size() == 4);
  CHECK(sides[0].sweep[0] == 10 && sides[0].sweep[2] == 0);
}

struct Stage {
  ba::MaterialScene scene;
  Box b = box(8, 8, 2);
  std::vector<ba::PlacedMesh> meshes;
  Stage() {
    // Row 0: a wall's; row 1: what blends.
    scene.materials.resize(2);
    scene.materials[0].material.sort = ge::brush::sort_class::kOpaque;
    scene.materials[1].material.sort = ge::brush::sort_class::kBlend;
  }
  // How many batches view 0 casts.
  size_t runs(uint32_t batch = 1000) {
    ba::CastShadows cast;
    cast.made = true;
    float rows[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    const float keep[4] = {0, 0, 0, -1};
    ba::SceneSight sight;
    sight.plane_count = 1;
    sight.planes[0][0] = 1;  // the half of the map past x 0 is in the picture
    ba::stage_cast_view(cast, {.on = true, .batch = batch}, scene, meshes,
                        {0, rows, keep, false, &sight});
    return cast.runs[0].size();
  }
};

TEST(what_casts_is_opaque_out_of_fog_and_in_the_view) {
  Stage s;
  s.meshes = {mesh_of(s.b, 1)};
  CHECK(s.runs() == 1);
  s.meshes[0].cast = 0;
  CHECK(s.runs() == 0);
  s.meshes[0].cast = 1;
  s.meshes[0].material = 1;
  CHECK(s.runs() == 0);
  s.meshes[0].material = 0;
  s.meshes[0].fog = 0;
  CHECK(s.runs() == 0);
  s.meshes[0].fog = -1;
  s.meshes[0].shown = 2;  // a mirror's alone
  CHECK(s.runs() == 0);
  s.meshes[0].shown = 1;
  CHECK(s.runs() == 1);
  s.meshes[0].place.origin[0] = -20;  // off the picture
  CHECK(s.runs() == 0);
  // Two bodies, two batches; one body of two meshes, one.
  s.meshes = {mesh_of(s.b, 1), mesh_of(s.b, 2)};
  CHECK(s.runs() == 2);
  s.meshes[1].cast = 1;
  CHECK(s.runs() == 1);
  // Eight vertices each: together at the limit they are parted, and half of it is too many.
  CHECK(s.runs(17) == 0);
  CHECK(s.runs(18) == 0);
  CHECK(s.runs(16) == 0);
  CHECK(s.runs(34) == 1);
}

// ── With an adapter ──

const char* kScript = R"(
textures/test/floor
{
	{
		map textures/test/floor.tga
		rgbGen identity
	}
}
)";

bool grey_picture(std::string_view, ge::assets::Image* out) {
  out->width = out->height = 4;
  out->rgba.assign(size_t{4} * 4 * 4, 200);
  return true;
}

// A floor at z 0, 512 to a side, seen from straight above; and a slab hung over its middle.
struct Room {
  std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  br::Map map;
  ba::MaterialScene scene;
  ge::gpu::PipelineSet pipelines;
  ba::MaterialDraw draw;
  ba::MaterialView view;
  Box b = box(32, 32, 4);
  std::vector<ba::PlacedMesh> meshes;

  Room() {
    if (!device) return;
    map.family = br::Family::v46;
    map.version = 46;
    map.textures.emplace_back().name = "textures/test/floor";
    br::Surface s;
    s.kind = br::SurfaceKind::planar;
    s.normal[2] = 1;
    for (const auto& at : {std::pair{-256, -256}, {256, -256}, {256, 256}, {-256, 256}}) {
      br::Vertex v;
      v.pos[0] = float(at.first);
      v.pos[1] = float(at.second);
      v.nrm[2] = 1;
      map.vertices.push_back(v);
      map.vertex_rgba.insert(map.vertex_rgba.end(), {255, 255, 255, 255});
    }
    map.indices = {0, 1, 2, 0, 2, 3};
    s.count = 6;
    map.surfaces.push_back(s);
    // One leaf both sides of a plane holds it, as the moving lights look for it.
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
    const uint32_t row = ba::add_entity_material(scene, book, grey_picture, "textures/test/floor");
    for (uint32_t body = 1; body <= 2; ++body) {
      ba::PlacedMesh m = mesh_of(b, body);
      m.material = row;
      m.place.origin[2] = 64;
      meshes.push_back(m);
    }
    ba::MeshRoom room;
    room.meshes = 2;
    room.vertices = uint32_t(b.vertices.size()) * 2;
    room.indices = uint32_t(b.indices.size()) * 2;
    room.lights = 4;
    room.casts = true;
    ba::create_material_draw(*device, pipelines, draw, scene, 64, 64, room);
    CHECK(pipelines.finish(*device));
    // Off to the side and looking down, so the slab does not cover its own shadow.
    view.eye[0] = -150;
    view.eye[2] = 150;
    view.pitch = 45;
    view.fov_x = view.fov_y = 90;
    view.whole = true;
    view.sight = &map;
  }

  std::vector<uint8_t> frame() {
    ba::prepare_material_draw(*device, draw, view);
    wgpu::CommandEncoder e = device->device.CreateCommandEncoder();
    ba::encode_material_draw(*device, draw, pipelines, e);
    wgpu::CommandBuffer cb = e.Finish();
    device->queue.Submit(1, &cb);
    return ge::gpu::read_now(*device, draw.colour).rgba;
  }
};

TEST(a_slab_dims_the_floor_under_it_once) {
  Room room;
  if (!room.device) return;
  room.view.meshes = std::span(room.meshes).first(1);
  const std::vector<uint8_t> plain = room.frame();
  room.view.cast.on = true;
  const std::vector<uint8_t> one = room.frame();
  int dimmed = 0;
  for (size_t i = 0; i < one.size(); i += 4) {
    if (one[i] == plain[i]) continue;
    ++dimmed;
    CHECK(std::abs(one[i] - 0.6 * plain[i]) <= 1);
    CHECK(one[i + 3] == plain[i + 3]);
  }
  CHECK(dimmed > 40 && dimmed < 1000);
  // Two slabs in one place: their shadows meet and darken no further.
  room.view.meshes = room.meshes;
  CHECK(room.frame() == one);
  // A frame that asks for none is the plain one again.
  room.view.cast.on = false;
  CHECK(room.frame() == plain);
  CHECK(room.device->errors.load() == 0);
}

TEST(a_light_laid_more_than_once_is_the_light_repeated) {
  Room room;
  if (!room.device) return;
  const std::vector<uint8_t> dark = room.frame();
  ba::MovingLight light;
  light.origin[2] = 40;
  light.radius = 200;
  light.colour[0] = 0.3f;
  light.colour[1] = light.colour[2] = 0.1f;
  const std::vector<ba::MovingLight> twice = {light, light};
  room.view.lights = twice;
  const std::vector<uint8_t> repeated = room.frame();
  std::vector<ba::MovingLight> once = {light};
  room.view.lights = once;
  const std::vector<uint8_t> single = room.frame();
  once[0].times = 2;
  const std::vector<uint8_t> strong = room.frame();
  CHECK(single != dark);
  CHECK(repeated != single);
  CHECK(strong == repeated);
  CHECK(room.device->errors.load() == 0);
}

}  // namespace
