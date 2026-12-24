// Behind a map's own sky (sky_behind.hpp).
//
// ge:summary The far land's view prepared and drawn, and put with the fog behind the map's sky
// ge:keywords sky-behind sky-scene far-land skybox-view flat-fog own-sky modern-look
// ge:skill brush render
#include "brush/app/sky_behind.hpp"

#include <algorithm>

#include "brush/app/sky_behind.wgsl.hpp"

namespace ge::brush::app {

namespace r = ge::render;

namespace {

wgpu::Texture one_texel(gpu::Device& device, wgpu::TextureFormat format) {
  return r::make_texture(device, "sky.behind.none", 1, 1, 1, format,
                         wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
}

// A fill's uniform: the fog's colour times its share over the sky, and whether the scene's shown.
void write_fill(gpu::Device& device, const wgpu::Buffer& uniform, const r::FrameUniforms& of,
                bool scene) {
  float fill[4] = {0, 0, 0, scene ? 1.0f : 0.0f};
  if (of.flat_fog[0][3] > 0)
    for (size_t k = 0; k < 3; ++k) fill[k] = of.flat_fog[0][k] * of.flat_fog[1][0];
  device.queue.WriteBuffer(uniform, 0, fill, sizeof fill);
}

// The most of the engine's sky a map's fog hides behind its far land.
constexpr double kMostOverEngineSky = 0.55;

// A view's empty pixels filled; with `motion`, the sky's written there too.
void encode_fill(const SkyBehind& behind, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                 wgpu::CommandEncoder& encoder, const wgpu::TextureView& colour,
                 const wgpu::TextureView& depth, const wgpu::BindGroup& block,
                 const wgpu::BindGroup& fill, const wgpu::TextureView* motion = nullptr) {
  wgpu::RenderPassColorAttachment into[2]{};
  into[0].view = colour;
  if (motion != nullptr) into[1].view = *motion;
  for (auto& a : into) {
    a.loadOp = wgpu::LoadOp::Load;
    a.storeOp = wgpu::StoreOp::Store;
  }
  wgpu::RenderPassDepthStencilAttachment under{};
  under.view = depth;
  under.depthLoadOp = wgpu::LoadOp::Load;
  under.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = motion != nullptr ? 2 : 1;
  desc.colorAttachments = into;
  desc.depthStencilAttachment = &under;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "sky.behind");
  pass.SetPipeline(pipelines.render(motion != nullptr ? behind.moving : behind.pipeline));
  pass.SetBindGroup(0, block);
  pass.SetBindGroup(1, fill);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

}  // namespace

void create_sky_behind(gpu::Device& device, gpu::PipelineSet& pipelines, SkyBehind& behind) {
  behind.layout =
      r::make_layout(device, "sky.behind", {r::Slot::uniform, r::Slot::texture, r::Slot::depth},
                     wgpu::ShaderStage::Fragment);
  behind.uniform =
      r::make_buffer(device, "sky.behind", 4 * sizeof(float), wgpu::BufferUsage::Uniform);
  behind.scene_uniform =
      r::make_buffer(device, "sky.behind.scene", 4 * sizeof(float), wgpu::BufferUsage::Uniform);
  behind.no_colour = one_texel(device, r::kHdrFormat);
  behind.no_depth = one_texel(device, r::kDepthFormat);
  const auto filled_by = [&](const wgpu::Buffer& uniform) {
    return r::make_group(device, "sky.behind", behind.layout,
                         {uniform, behind.no_colour.CreateView(), behind.no_depth.CreateView()});
  };
  behind.empty = filled_by(behind.uniform);
  behind.scene_empty = filled_by(behind.scene_uniform);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::sky_behind, "sky.behind");
  wgpu::ColorTargetState targets[2]{};
  targets[0].format = r::kHdrFormat;
  targets[1].format = r::kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = targets;
  wgpu::DepthStencilState depth{};
  depth.format = r::kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::GreaterEqual;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "sky.behind";
  desc.layout = r::make_pipeline_layout(device, "sky.behind",
                                        {r::frame_layout(device, r::kFrameBlock), behind.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  desc.depthStencil = &depth;
  behind.pipeline = pipelines.add_render(device, desc);
  fragment.entryPoint = "fs_moving";
  fragment.targetCount = 2;
  desc.label = "sky.behind.moving";
  behind.moving = pipelines.add_render(device, desc);
}

void prepare_sky_behind(gpu::Device& device, SkyBehind& behind, const SkyBehindRoom& room,
                        const r::FrameUniforms& frame, const FrameFog* fog, float brightening,
                        bool sky_shown, float clouds_away) {
  behind.shows = sky_shown && fog != nullptr && fog->scene.on;
  const float share = frame.flat_fog[0][3] > 0 ? frame.flat_fog[1][0] : 0.0f;
  behind.draws = sky_shown && (behind.shows || share > 0);
  behind.engine_sky = room.engine_sky;
  if (!behind.draws) return;
  if (behind.shows) {
    if (behind.scene == nullptr) {
      behind.scene = std::make_unique<BspPortal>();
      create_bsp_portal(device, *behind.scene, room.layout, room.sky);
    }
    BspPortal& scene = *behind.scene;
    if (scene.view.width != room.width || scene.view.height != room.height) {
      create_bsp_portal_targets(device, room.bsp, scene, room.width, room.height);
      behind.group = r::make_group(device, "sky.behind", behind.layout,
                                   {behind.uniform, scene.view.colour_view, scene.view.depth_view});
    }
    // The frame's own turn from the scene's eye, in the scene's fog and none of the areas'.
    r::FrameUniforms from = frame;
    FrameFog own;
    own.air = fog->scene.fog;
    r::FlatFog flat = flat_distance_fog(own, brightening);
    // Its sky is the frame's to hide: linear air does whole, else the sky's own fog by its share.
    // The engine's is tinted at most: a fog made to hide a sky picture would leave nothing of it.
    flat.sky = double(sky_share(view_fog(*fog, true), clouds_away));
    if (room.engine_sky) flat.sky = std::min(flat.sky, kMostOverEngineSky);
    for (size_t k = 0; k < 3; ++k) from.flat_fog[0][k] = float(flat.colour[k]);
    from.flat_fog[0][3] = float(flat.density);
    from.flat_fog[1][0] = float(flat.sky);
    from.flat_fog[1][1] = float(flat.alpha);
    from.flat_fog[1][2] = float(flat.bias);
    from.fog[0] = 0;
    // The engine's sky takes the fog as it is drawn.
    behind.scene_fogged = !room.engine_sky && flat.density > 0 && flat.sky > 0;
    if (behind.scene_fogged) write_fill(device, behind.scene_uniform, from, false);
    const float* at = fog->scene.eye;
    const auto unit = float(kUnitM);
    const float eye[3] = {at[0] * unit, at[2] * unit, at[1] * unit};
    const double from_eye[3] = {eye[0], eye[1], eye[2]};
    share_of_view(room.bsp, behind.share, from_eye, frame.planes);
    const float everything[4] = {0, 0, 0, 1};
    prepare_bsp_portal(device, scene, from, frame.view_proj, frame.inv_view_proj, eye, everything);
  }
  write_fill(device, behind.uniform, frame, behind.shows);
}

bool sky_in_scene(const SkyBehind& behind) { return behind.shows && behind.engine_sky; }

const r::FrameUniforms* sky_scene_frame(const SkyBehind& behind) {
  return behind.shows ? &behind.scene->view.staged : nullptr;
}

void encode_sky_scene(const BspDraw& draw, const SkyBehind& behind, const r::Sky& sky,
                      const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const r::FrameGroup& frame) {
  if (!behind.shows) return;
  encode_bsp_portal(draw, *behind.scene, pipelines, rec, encoder, &behind.share);
  const BspView& view = behind.scene->view;
  if (behind.engine_sky) {
    r::FrameTargets into;
    into.width = view.width;
    into.height = view.height;
    into.hdr_view = view.colour_view;
    into.depth_view = view.depth_view;
    into.motion_view = view.motion_view;
    r::encode_sky(sky, pipelines, rec, encoder, into, view.frame);
  }
  if (behind.scene_fogged)
    encode_fill(behind, pipelines, rec, encoder, view.colour_view, view.depth_view, frame.block,
                behind.scene_empty);
}

void encode_sky_behind(const SkyBehind& behind, const gpu::PipelineSet& pipelines,
                       r::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const r::FrameTargets& targets, const r::FrameGroup& frame) {
  if (!behind.draws) return;
  encode_fill(behind, pipelines, rec, encoder, targets.hdr_view, targets.depth_view, frame.block,
              behind.shows ? behind.group : behind.empty,
              sky_in_scene(behind) ? &targets.motion_view : nullptr);
}

}  // namespace ge::brush::app
