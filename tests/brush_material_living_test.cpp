// kits/brush/app/material_living.hpp: a mesh whose material takes the light grid's light is one the
// living light may light, any other is not. And drawn (with an adapter): a folded card before the
// eye with a lamp at one side of it, told as a figure, is bright on the side turned to the lamp and
// dark on the other, whatever light its corners brought; not told as one, or told where its
// material holds its own colour, it is byte for byte what a draw without the living light gives.
//
// ge:summary Tests for a game's own meshes lit by the living light: which are, and by which side
// ge:keywords test brush material-living living-light takes_grid_light figure lamp side-lit
// ge:skill brush testing
#include "brush/app/material_living.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bake/trace.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "check.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "relight/body.hpp"
#include "relight/field.hpp"
#include "relight_two_rooms.hpp"
#include "render/relight.hpp"
#include "render/trace.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;
namespace r = ge::render;
namespace rl = ge::relight;

const char* kScript = R"(
models/test/lit
{
	cull none
	{
		map models/test/skin.tga
		rgbGen lightingDiffuse
	}
}
models/test/glow
{
	cull none
	{
		map models/test/skin.tga
		rgbGen vertex
	}
}
)";

bool grey_picture(std::string_view, ge::assets::Image* out) {
  out->width = out->height = 4;
  out->rgba.assign(size_t{4} * 4 * 4, 170);
  return true;
}

constexpr uint32_t kSide = 64;
constexpr double kUnit = br::kUnitM;

struct Sides {
  int left = 0, right = 0;
};

// Two rooms' living light and, in the lamp's room, the card: a ridge toward the eye with a face
// turned to either side. The lamp stands level with it at the picture's right.
struct Stage {
  ge::gpu::Device& device;
  ge::bake::Scene room = ge::test::two_rooms(false);
  rl::Field field;
  ge::gpu::PipelineSet pipelines;
  r::TraceScene trace;
  r::Relight relight;
  r::FrameRecorder rec;
  rl::BodyLight body;
  br::Map map;
  ba::MaterialScene scene;
  ba::MaterialDraw draw;
  ba::MaterialView view;
  std::vector<ba::SceneVertex> corners;
  std::vector<uint32_t> faces = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
  std::vector<ba::PlacedMesh> meshes;
  ge::gpu::Target white, picture;
  wgpu::Texture depth;
  float rows[4][4];

  Stage(ge::gpu::Device& d, std::string_view material) : device(d) {
    ge::bake::Light& lamp = room.lights[0];
    lamp.pos[0] = -3.6, lamp.pos[1] = 1.2, lamp.pos[2] = -0.6;
    std::fill_n(lamp.colour, 3, 1.5);
    rl::Spec spec;
    spec.mood = 0;
    spec.occlusion = 0;
    field = rl::build_field(room, spec);
    const double middle[3] = {-2.2, 1.2, -1};
    body = rl::light_body(field, room, ge::bake::build_bvh(room), middle, 0.5, {}, {});
    r::create_trace_scene(d, trace, r::build_trace(room.positions, room.indices));
    r::create_relight(d, pipelines, relight, trace.layout);

    map.family = br::Family::v46;
    map.version = 46;
    const br::ScriptFile file{"scripts/test.shader", kScript};
    const br::MaterialBook book = br::read_materials({&file, 1});
    // The card, in map units from its middle: the right half's face looks to the lamp.
    for (const float to : {-1.0f, 1.0f}) {
      const float places[4][3] = {
          {0, 10, -20}, {to * 20, -10, -20}, {to * 20, -10, 20}, {0, 10, 20}};
      for (const auto& at : places) {
        ba::SceneVertex c{};
        std::copy_n(at, 3, c.pos);
        c.nrm[0] = to * 0.7071f;
        c.nrm[1] = 0.7071f;
        std::fill_n(c.rgba, 3, uint8_t(90));
        c.rgba[3] = 255;
        corners.push_back(c);
      }
    }
    ba::PlacedMesh card;
    card.vertices = corners;
    card.indices = faces;
    card.material = ba::add_entity_material(scene, book, grey_picture, material);
    card.place.origin[0] = float(middle[0] / kUnit);
    card.place.origin[1] = float(middle[2] / kUnit);
    card.place.origin[2] = float(middle[1] / kUnit);
    meshes.push_back(card);
    view.eye[0] = card.place.origin[0];
    view.eye[1] = card.place.origin[1] + 60;
    view.eye[2] = card.place.origin[2];
    view.yaw = -90;
    view.fov_x = view.fov_y = 40;
    view.meshes = meshes;
    // The frame it is drawn over: its rows take a place from the eye, and nearer is greater.
    ba::MaterialView from_eye;
    from_eye.yaw = view.yaw;
    from_eye.fov_x = from_eye.fov_y = view.fov_x;
    ba::material_clip_rows(from_eye, 1000, rows);
    for (int k = 0; k < 4; ++k) rows[2][k] = rows[3][k] - rows[2][k];
    view.clip = rows;
  }

  bool make(bool living) {
    white = ge::gpu::create_target(device, "test.white", 1, 1);
    picture = ge::gpu::create_target(device, "test.picture", kSide, kSide,
                                     wgpu::TextureFormat::RGBA16Float);
    wgpu::TextureDescriptor td{};
    td.size = {kSide, kSide, 1};
    td.format = wgpu::TextureFormat::Depth32Float;
    td.usage = wgpu::TextureUsage::RenderAttachment;
    depth = device.device.CreateTexture(&td);
    ba::MaterialOver over;
    over.white = white.view;
    const ba::MeshRoom most{.meshes = 1, .vertices = 8, .indices = 12};
    ba::create_material_draw(device, pipelines, draw, scene, kSide, kSide, most, &over);
    if (living) ba::add_material_living(device, pipelines, draw, relight);
    if (!pipelines.finish(device)) return false;
    ge::gpu::end_load(device);
    r::set_relight_field(device, relight, field, room.lights);
    rec.init(device, "material-living-test", 4);
    return true;
  }

  std::vector<uint8_t> frame(std::vector<int32_t> figures) {
    view.figures = figures;
    rec.begin_frame(device);
    r::RelightFigure figure;
    for (int k = 0; k < 3; ++k) figure.centre[k] = float(k == 0 ? -2.2 : k == 1 ? 1.2 : -1);
    figure.light = &body;
    r::prepare_relight(device, relight, {}, {&figure, 1}, nullptr, {});
    ba::prepare_material_draw(device, draw, view);
    wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
    r::encode_relight(relight, pipelines, trace, rec, e);
    fill(e, white.view, 1);
    wgpu::RenderPassColorAttachment into{};
    into.view = picture.view;
    into.loadOp = wgpu::LoadOp::Clear;
    into.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDepthStencilAttachment under{};
    under.view = depth.CreateView();
    under.depthLoadOp = wgpu::LoadOp::Clear;
    under.depthStoreOp = wgpu::StoreOp::Store;
    under.depthClearValue = 0;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &into;
    desc.depthStencilAttachment = &under;
    wgpu::RenderPassEncoder pass = e.BeginRenderPass(&desc);
    ba::encode_material_calls(device, draw, pipelines, pass, kSide, kSide);
    pass.End();
    rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    device.queue.Submit(1, &c);
    rec.after_submit(device);
    view.figures = {};
    return ge::gpu::read_now(device, picture).rgba;
  }

  static void fill(wgpu::CommandEncoder& e, const wgpu::TextureView& to, double level) {
    wgpu::RenderPassColorAttachment into{};
    into.view = to;
    into.loadOp = wgpu::LoadOp::Clear;
    into.storeOp = wgpu::StoreOp::Store;
    into.clearValue = {level, level, level, 1};
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &into;
    e.BeginRenderPass(&desc).End();
  }
};

// The green of a pixel in the middle of each half of the card.
Sides sides(const std::vector<uint8_t>& picture) {
  const auto at = [&](uint32_t x) { return int(picture[(kSide / 2 * kSide + x) * 4 + 1]); };
  return {at(kSide / 2 - 10), at(kSide / 2 + 10)};
}

TEST(a_material_lit_by_the_grid_is_one_the_living_light_takes) {
  const br::ScriptFile file{"scripts/test.shader", kScript};
  const br::MaterialBook book = br::read_materials({&file, 1});
  ba::MaterialScene scene;
  const uint32_t lit = ba::add_entity_material(scene, book, grey_picture, "models/test/lit");
  const uint32_t glow = ba::add_entity_material(scene, book, grey_picture, "models/test/glow");
  CHECK(ba::takes_grid_light(scene.materials[lit]));
  CHECK(!ba::takes_grid_light(scene.materials[glow]));
}

TEST(a_figure_is_lit_from_its_lamps_side) {
  const std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  if (!device) return;
  Stage plain(*device, "models/test/lit"), living(*device, "models/test/lit");
  CHECK(plain.make(false) && living.make(true));
  const std::vector<uint8_t> own = plain.frame({});
  const Sides even = sides(own);
  CHECK_MSG(even.left > 20 && even.left == even.right,
            "its own light: " + std::to_string(even.left) + " " + std::to_string(even.right));
  CHECK(living.frame({}) == own);
  CHECK(living.frame({-1}) == own);
  const Sides lit = sides(living.frame({0}));
  CHECK_MSG(lit.right > lit.left + 40 && lit.right < 255 && lit.left > 0,
            "lamp's side " + std::to_string(lit.right) + ", the other " + std::to_string(lit.left));
  CHECK(living.frame({}) == own);
  // Charred all over, the skin itself is dark, under the same lamp.
  living.meshes[0].burn.charred = 1;
  const Sides charred = sides(living.frame({0}));
  CHECK_MSG(charred.right < lit.right / 2, "charred " + std::to_string(charred.right));
  CHECK(device->errors.load() == 0u);
}

TEST(a_mesh_of_its_own_colour_keeps_it) {
  const std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  if (!device) return;
  Stage plain(*device, "models/test/glow"), living(*device, "models/test/glow");
  CHECK(plain.make(false) && living.make(true));
  const std::vector<uint8_t> own = plain.frame({});
  CHECK(sides(own).left > 20);
  CHECK(living.draw.living.pipelines.empty());
  CHECK(living.frame({0}) == own);
  CHECK(device->errors.load() == 0u);
}

}  // namespace
