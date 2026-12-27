// A material's own stages played over the modern frame (material_over.hpp).
//
// ge:summary The frame's white in one texel, the frame's rows for map units, a portal's view's
// ge:summary block, the passes over the frame's targets
// ge:keywords material over material-over frame-white frame_clip_rows open_over encode_over
// ge:skill brush render
#include "brush/app/material_over.hpp"

#include <algorithm>

#include "brush/app/material_under.wgsl.hpp"
#include "brush/app/material_white.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::brush::app {

namespace r = ge::render;

void create_frame_white(gpu::Device& device, gpu::PipelineSet& pipelines, FrameWhite& white) {
  white.texture =
      r::make_texture(device, "material.white", 1, 1, 1, r::kHdrFormat,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  white.view = white.texture.CreateView();
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material_white, "material.white");
  wgpu::ColorTargetState target{};
  target.format = r::kHdrFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.white";
  desc.layout =
      r::make_pipeline_layout(device, "material.white", {r::frame_layout(device, r::kFrameBlock)});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  white.pipeline = pipelines.add_render(device, desc);
}

void encode_frame_white(const FrameWhite& white, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const render::FrameGroup& frame) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = white.view;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.clearValue = {1, 1, 1, 1};
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "material.white");
  pass.SetPipeline(pipelines.render(white.pipeline));
  pass.SetBindGroup(0, frame.block);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

void create_frame_under(gpu::Device& device, gpu::PipelineSet& pipelines, FrameUnder& under) {
  under.layout =
      r::make_layout(device, "material.under", {r::Slot::texture}, wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material_under, "material.under");
  wgpu::ColorTargetState target{};
  target.format = r::kHdrFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.under";
  desc.layout = r::make_pipeline_layout(device, "material.under", {under.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  under.pipeline = pipelines.add_render(device, desc);
}

void frame_clip_rows(const float view_proj[16], float rows[4][4]) {
  // The map's x, y and z are the frame's x, z and y, a unit kUnitM of its metres.
  const auto unit = float(kUnitM);
  for (int row = 0; row < 4; ++row) {
    rows[row][0] = view_proj[0 + row] * unit;
    rows[row][1] = view_proj[8 + row] * unit;
    rows[row][2] = view_proj[4 + row] * unit;
    rows[row][3] = view_proj[12 + row];
  }
}

bool open_over(gpu::Device& device, gpu::PipelineSet& pipelines, const Map& map,
               const MaterialBook& book, const PictureSource& pictures, const MaterialLook& look,
               std::span<const uint32_t> only, OverDraw& over, std::string* why,
               const wgpu::TextureView* window) {
  if (!build_material_scene(map, book, pictures, look, &over.scene, why, only)) return false;
  create_over(device, pipelines, only, over, window);
  return true;
}

void create_over(gpu::Device& device, gpu::PipelineSet& pipelines, std::span<const uint32_t> only,
                 OverDraw& over, const wgpu::TextureView* window, const MeshRoom& meshes) {
  over.textures = uint32_t(
      std::count_if(only.begin(), only.end(), [](uint32_t stages) { return stages != 0; }));
  over.runs = uint32_t(over.scene.runs.size());
  create_frame_white(device, pipelines, over.white);
  create_frame_under(device, pipelines, over.under);
  MaterialOver made;
  made.colour = r::kHdrFormat;
  made.depth = r::kDepthFormat;
  made.white = over.white.view;
  if (window != nullptr) made.window = *window;
  create_material_draw(device, pipelines, over.draw, over.scene, 0, 0, meshes, &made);
}

void set_over_window(OverDraw& over, const wgpu::TextureView& window) {
  MaterialDraw& d = over.draw;
  if (d.window_picture == ~0u) return;
  d.over_made.window = window;
  d.views[d.window_picture] = window;
  d.pairs.clear();  // the groups that bound the old picture
}

bool over_portal(OverDraw& over, const MaterialView& eye, PortalView* through) {
  if (over.draw.window_picture == ~0u) return false;
  MaterialView view = eye;
  view.models = {};
  view.meshes = {};
  return material_portal(over.draw, view, through);
}

void portal_frame(const render::FrameUniforms& frame, const MaterialView& eye,
                  const PortalView& through, float view_proj[16], float inverse[16], float eye_m[3],
                  float plane[4]) {
  portal_frame(frame, eye_of(eye), through, view_proj, inverse, eye_m, plane);
}

void portal_frame(const render::FrameUniforms& frame, const SceneEye& own,
                  const PortalView& through, float view_proj[16], float inverse[16], float eye_m[3],
                  float plane[4]) {
  // A point seen from the view's eye lies, measured along the view's axes, where the frame's
  // eye is to see it along its own: the turn takes each of the view's axes onto the eye's.
  // The frame's x, y and z are the map's x, z and y (kToMap), so the turn is written there.
  constexpr int kToMap[3] = {0, 2, 1};
  const float* mine[3] = {own.ahead, own.left, own.up};
  const float* theirs[3] = {through.eye.ahead, through.eye.left, through.eye.up};
  float turn[3][3];  // [row][column], in the frame's axes
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      float sum = 0;
      for (int axis = 0; axis < 3; ++axis)
        sum += mine[axis][kToMap[row]] * theirs[axis][kToMap[col]];
      turn[row][col] = sum;
    }
  }
  // The frame's matrix after the turn (column by column), and the turn's transpose before the
  // frame's inverse; a point's fourth part passes through both.
  for (int col = 0; col < 3; ++col) {
    for (int row = 0; row < 4; ++row) {
      float sum = 0;
      for (int k = 0; k < 3; ++k) sum += frame.view_proj[k * 4 + row] * turn[k][col];
      view_proj[col * 4 + row] = sum;
    }
  }
  for (int col = 0; col < 4; ++col) {
    for (int row = 0; row < 3; ++row) {
      float sum = 0;
      for (int k = 0; k < 3; ++k) sum += turn[k][row] * frame.inv_view_proj[col * 4 + k];
      inverse[col * 4 + row] = sum;
    }
    inverse[col * 4 + 3] = frame.inv_view_proj[col * 4 + 3];
  }
  for (int row = 0; row < 4; ++row) view_proj[12 + row] = frame.view_proj[12 + row];
  const auto unit = float(kUnitM);
  for (int k = 0; k < 3; ++k) {
    eye_m[k] = through.eye.at[kToMap[k]] * unit;
    plane[k] = through.keep[kToMap[k]];
  }
  plane[3] = -through.keep[3] * unit;
}

namespace {

// The view of the meshes in `mirror`'s pane, from `view`'s own eye.
void mirror_meshes(OverDraw& over, const OverMirror& mirror, MaterialView* view) {
  const SceneEye own = eye_of(*view);
  const double n[3] = {mirror.normal[0], mirror.normal[2], mirror.normal[1]};  // the map's axes
  const double from = mirror.from / kUnitM;
  double before = -from;
  for (int k = 0; k < 3; ++k) before += n[k] * double(own.at[k]);
  const auto turned = [&](const float v[3], double sign, float out[3]) {
    const double along = n[0] * double(v[0]) + n[1] * double(v[1]) + n[2] * double(v[2]);
    for (int k = 0; k < 3; ++k) out[k] = float(sign * (double(v[k]) - 2 * along * n[k]));
  };
  // The eye's image behind the pane; its left turned back, as the picture's sides are swapped.
  SceneEye& eye = view->mirror_eye;
  turned(own.ahead, 1, eye.ahead);
  turned(own.left, -1, eye.left);
  turned(own.up, 1, eye.up);
  for (int k = 0; k < 3; ++k) {
    eye.at[k] = float(double(own.at[k]) - 2 * before * n[k]);
    view->mirror_keep[k] = float(n[k]);
  }
  view->mirror_keep[3] = float(from);
  // The block's places are from the frame's eye, a stage's from its own.
  frame_clip_rows(mirror.view->view_proj, over.mirror_rows);
  for (float(&row)[4] : over.mirror_rows)
    for (int k = 0; k < 3; ++k) row[3] += row[k] * (eye.at[k] - own.at[k]);
  view->mirror_clip = over.mirror_rows;
}

}  // namespace

void prepare_over(gpu::Device& device, OverDraw& over, const MaterialView& eye,
                  const render::FrameUniforms& frame, double white_share,
                  const render::FrameUniforms* portal, const render::FrameUniforms* scene,
                  const OverMirror* mirror) {
  frame_clip_rows(frame.view_proj, over.rows);
  MaterialView view = eye;
  view.models = {};
  view.lights = {};
  view.clip = over.rows;
  view.white_share = float(white_share);
  for (int row = 0; row < 2; ++row) std::copy_n(frame.flat_fog[row], 4, view.flat_fog[row]);
  std::copy_n(frame.fog, 3, view.area_fog);
  std::copy_n(frame.size + 2, 2, view.area_screen);
  if (portal != nullptr) {
    frame_clip_rows(portal->view_proj, over.portal_rows);
    view.portal_clip = over.portal_rows;
  }
  view.distance.scene.on = scene != nullptr && eye.distance.scene.on;
  if (view.distance.scene.on) {
    frame_clip_rows(scene->view_proj, over.scene_rows);
    view.scene_clip = over.scene_rows;
    for (int row = 0; row < 2; ++row) std::copy_n(scene->flat_fog[row], 4, view.scene_fog[row]);
    if (!(frame.flat_fog[0][3] > 0)) view.distance.air = view.distance.sky = {};  // r_fog 0
  }
  if (mirror != nullptr && mirror->view != nullptr) mirror_meshes(over, *mirror, &view);
  over.white_written = false;
  prepare_material_draw(device, over.draw, view);
}

namespace {

// A second view's calls over its own colour and depth, the white's texel written first.
template <typename Encode>
void encode_view_over(OverDraw& over, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const wgpu::TextureView& colour,
                      const wgpu::TextureView& depth, const r::FrameGroup& frame, const char* name,
                      uint32_t draws, const Encode& encode) {
  if (!over.white_written) encode_frame_white(over.white, pipelines, rec, encoder, frame);
  over.white_written = true;
  wgpu::RenderPassColorAttachment into{};
  into.view = colour;
  into.loadOp = wgpu::LoadOp::Load;
  into.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDepthStencilAttachment under{};
  under.view = depth;
  under.depthLoadOp = wgpu::LoadOp::Load;
  under.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &into;
  desc.depthStencilAttachment = &under;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
  encode(pass);
  rec.current().draws += draws;
  pass.End();
}

}  // namespace

void encode_over_portal(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                        const render::FrameGroup& frame) {
  const uint32_t draws = over.draw.mirrors ? 0 : over.draw.portal_calls - over.draw.scene_calls;
  if (draws == 0) {
    rec.compute(encoder, "material.over.portal").End();
    return;
  }
  encode_view_over(over, pipelines, rec, encoder, colour, depth, frame, "material.over.portal",
                   draws, [&](wgpu::RenderPassEncoder& pass) {
                     encode_material_portal_calls(device, over.draw, pipelines, pass);
                   });
}

void encode_over_mirror(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                        const render::FrameGroup& frame) {
  const uint32_t draws = over.draw.portal_calls - over.draw.scene_calls;
  if (!over.draw.mirrors || draws == 0) return;
  encode_view_over(over, pipelines, rec, encoder, colour, depth, frame, "material.over.glass",
                   draws, [&](wgpu::RenderPassEncoder& pass) {
                     encode_material_portal_calls(device, over.draw, pipelines, pass);
                   });
}

namespace {

// The calls `from` up to `to` over `colour` and `depth`, by `encode(pass, from, to)`: up to the
// first that reads what is there, then the colour read (`read`), then the rest, timed and counted
// as the one pass `name`.
template <typename Encode>
void encode_calls_over(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                       r::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const wgpu::TextureView& target, const wgpu::TextureView& under_it,
                       uint32_t width, uint32_t height, FrameUnder::Read& read, const char* name,
                       size_t from, size_t to, const Encode& encode) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = under_it;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  desc.depthStencilAttachment = &depth;
  MaterialDraw& d = over.draw;
  const size_t split = first_under_call(d, from, to);
  const int parts = split == to ? 1 : 3;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, name, 0, parts);
  encode(pass, from, split);
  rec.current().draws += uint32_t(split - from);
  pass.End();
  if (split == to) return;
  size_material_under(device, d, width, height);
  if (read.colour != target.Get()) {
    read.colour = target.Get();
    read.group = r::make_group(device, "material.under", over.under.layout, {target});
  }
  wgpu::RenderPassColorAttachment copy{};
  copy.view = d.under_view;
  copy.loadOp = wgpu::LoadOp::Clear;
  copy.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor reading{};
  reading.colorAttachmentCount = 1;
  reading.colorAttachments = &copy;
  wgpu::RenderPassEncoder under = rec.render_part(encoder, reading, name, 1, parts);
  under.SetPipeline(pipelines.render(over.under.pipeline));
  under.SetBindGroup(0, read.group);
  under.Draw(3);
  ++rec.current().draws;
  under.End();
  wgpu::RenderPassEncoder rest = rec.render_part(encoder, desc, name, 2, parts);
  encode(rest, split, to);
  rec.current().draws += uint32_t(to - split);
  rest.End();
}

}  // namespace

void encode_over_scene(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                       render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                       uint32_t width, uint32_t height, const render::FrameGroup& frame) {
  if (over.draw.scene_calls == 0) return;
  if (!over.white_written) encode_frame_white(over.white, pipelines, rec, encoder, frame);
  over.white_written = true;
  encode_calls_over(device, over, pipelines, rec, encoder, colour, depth, width, height,
                    over.under.scene, "material.over.scene", 0, over.draw.scene_calls,
                    [&](wgpu::RenderPassEncoder& pass, size_t from, size_t to) {
                      encode_material_scene_calls(device, over.draw, pipelines, pass, from, to);
                    });
}

void encode_over(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                 render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                 const render::FrameTargets& targets, const render::FrameGroup& frame,
                 OverTurn turn) {
  if (!over.white_written) encode_frame_white(over.white, pipelines, rec, encoder, frame);
  over.white_written = turn == OverTurn::solids || over.white_written;
  MaterialDraw& d = over.draw;
  const auto draw = [&](const char* name, size_t from, size_t to) {
    encode_calls_over(device, over, pipelines, rec, encoder, targets.hdr_view, targets.depth_view,
                      targets.width, targets.height, over.under.frame, name, from, to,
                      [&](wgpu::RenderPassEncoder& pass, size_t first, size_t last) {
                        encode_material_calls(device, d, pipelines, pass, targets.width,
                                              targets.height, first, last);
                      });
  };
  const size_t from = std::min(size_t(d.portal_calls), d.calls.size());
  const size_t solid = std::clamp(size_t(d.solid_calls), from, d.calls.size());
  if (turn == OverTurn::all) draw("material.over", from, d.calls.size());
  if (turn == OverTurn::solids) draw("material.over", from, solid);
  if (turn == OverTurn::rest) draw("material.over.blend", solid, d.calls.size());
}

}  // namespace ge::brush::app
