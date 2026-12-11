// A 46 map drawn by its materials (material_draw.hpp): the scene's buffers and textures, a
// pipeline a state, and a frame's draws, a stage each.
//
// ge:summary Draws a material scene on the GPU: textures, a pipeline a blend state, a draw a stage
// ge:keywords material draw material-draw quality-0 classic-picture pipeline blend-factor
// ge:keywords depth-bias cull sampler mip-nearest clip-rows display_frame
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_draw.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "brush/app/material.wgsl.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

namespace r = ge::render;

namespace {

constexpr wgpu::TextureFormat kDepth = wgpu::TextureFormat::Depth24Plus;
// Over another frame (its depth 1 at the near plane): how much nearer a stage is drawn, and a
// decal, in the smallest steps the depth tells apart at the surface; and the share of a pixel's
// own slope added to a stage's, for a surface seen edge on, whose depth runs far across a pixel.
constexpr int32_t kOverBias = 96, kOverDecalBias = 512;
constexpr float kOverSlope = 1.0f / 64.0f;

struct GpuFrame {
  float clip[16];  // column by column
  float eye[4];
  float keep[4];  // drawn where a point's dot with it, less its fourth, is not negative
  float over[4];  // material.wgsl's Frame::over
};

// One draw of a stage: its pipeline's state and what its colour is to the frame.
struct StagePart {
  MaterialDraw::State state;
  uint32_t over = 0;
};

wgpu::BlendFactor factor(Factor f, bool source) {
  switch (f) {
    case Factor::unset:
      return source ? wgpu::BlendFactor::One : wgpu::BlendFactor::Zero;
    case Factor::zero:
      return wgpu::BlendFactor::Zero;
    case Factor::one:
      return wgpu::BlendFactor::One;
    case Factor::dst_colour:
      return wgpu::BlendFactor::Dst;
    case Factor::one_minus_dst_colour:
      return wgpu::BlendFactor::OneMinusDst;
    case Factor::src_colour:
      return wgpu::BlendFactor::Src;
    case Factor::one_minus_src_colour:
      return wgpu::BlendFactor::OneMinusSrc;
    case Factor::src_alpha:
      return wgpu::BlendFactor::SrcAlpha;
    case Factor::one_minus_src_alpha:
      return wgpu::BlendFactor::OneMinusSrcAlpha;
    case Factor::dst_alpha:
      return wgpu::BlendFactor::DstAlpha;
    case Factor::one_minus_dst_alpha:
      return wgpu::BlendFactor::OneMinusDstAlpha;
    case Factor::src_alpha_saturate:
      return wgpu::BlendFactor::SrcAlphaSaturated;
  }
  return wgpu::BlendFactor::One;
}

MaterialDraw::State state_of(const Material& m, const Stage& s) {
  const uint8_t depth = !s.depth_test ? 0 : s.depth == DepthTest::equal ? 2 : 1;
  // A sky's layers are seen from inside their box: neither side is culled.
  const Cull cull = m.sky ? Cull::none : m.cull;
  return {uint8_t(s.src), uint8_t(s.dst), s.depth_write, depth, uint8_t(cull), m.polygon_offset};
}

// The fog's own pass over a material's surfaces: blended by its cover, where the stages drew.
// Over another frame the surfaces reached their depth by another route: never an equal test.
MaterialDraw::State fog_state(const Material& m, bool over) {
  const uint8_t depth = m.fog_pass == FogPass::equal && !over ? 2 : 1;
  const Cull cull = m.sky ? Cull::none : m.cull;
  return {uint8_t(Factor::src_alpha),
          uint8_t(Factor::one_minus_src_alpha),
          false,
          depth,
          uint8_t(cull),
          m.polygon_offset};
}

// A moving light's draw over a material's surfaces: the blob times what is there added to it
// (or the blob alone added), where the stages drew.
MaterialDraw::State light_state(const Material& m, bool additive) {
  return {uint8_t(additive ? Factor::one : Factor::dst_colour),
          uint8_t(Factor::one),
          false,
          2,
          uint8_t(m.cull),
          m.polygon_offset};
}

// The same state seen in a mirror: the other face is the one turned away.
MaterialDraw::State flipped(MaterialDraw::State state) {
  uint8_t& cull = std::get<4>(state);
  cull = Cull(cull) == Cull::front  ? uint8_t(Cull::back)
         : Cull(cull) == Cull::back ? uint8_t(Cull::front)
                                    : cull;
  return state;
}

// A stage's draws: one as its material says, or over a frame that keeps light the one or two
// its blend comes to there (`over_parts`), the depth written by the last.
// `mesh`: a mesh's stage, whose blend over the frame reads what is there (OverColour's
// `under_*`) where a single draw cannot make it.
int stage_parts(bool over, const Material& m, const Stage& stage, StagePart out[2],
                bool mesh = false) {
  out[0] = {state_of(m, stage), 0};
  if (!over) return 1;
  OverPart parts[2];
  const int count = over_parts(stage, parts);
  if (mesh && count == 1 && parts[0].colour == OverColour::light &&
      parts[0].src == Factor::src_alpha && parts[0].dst == Factor::one_minus_src_alpha) {
    out[0].over = uint32_t(OverColour::under_blend);
    return 1;
  }
  if (mesh && count == 2 &&
      (parts[0].colour == OverColour::lift || parts[0].colour == OverColour::lift_alpha)) {
    // The added light comes weighed by its alpha already: one and one.
    std::get<0>(out[0].state) = uint8_t(Factor::one);
    std::get<1>(out[0].state) = uint8_t(Factor::one);
    out[0].over = uint32_t(parts[0].colour == OverColour::lift ? OverColour::under_add
                                                               : OverColour::under_add_alpha);
    return 1;
  }
  for (int i = 0; i < count; ++i) {
    out[i].state = out[0].state;
    std::get<0>(out[i].state) = uint8_t(parts[i].src);
    std::get<1>(out[i].state) = uint8_t(parts[i].dst);
    out[i].over = uint32_t(parts[i].colour);
  }
  if (count == 2) std::get<2>(out[0].state) = false;
  return count;
}

// The eye's axes from its angles.
struct Axes {
  float forward[3], left[3], up[3];
};
Axes axes_of(float pitch, float yaw, float roll) {
  constexpr double kDeg = 3.14159265358979323846 / 180.0;
  const double sp = std::sin(pitch * kDeg), cp = std::cos(pitch * kDeg);
  const double sy = std::sin(yaw * kDeg), cy = std::cos(yaw * kDeg);
  const double sr = std::sin(roll * kDeg), cr = std::cos(roll * kDeg);
  Axes a;
  const double forward[3] = {cp * cy, cp * sy, -sp};
  const double right[3] = {-sr * sp * cy + cr * sy, -sr * sp * sy - cr * cy, -sr * cp};
  const double up[3] = {cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp};
  for (int k = 0; k < 3; ++k) {
    a.forward[k] = float(forward[k]);
    a.left[k] = float(-right[k]);
    a.up[k] = float(up[k]);
  }
  return a;
}

// The far box's state: over whatever is there, no depth written.
constexpr MaterialDraw::State kSkyBoxState{
    uint8_t(Factor::unset), uint8_t(Factor::unset), false, 1, uint8_t(Cull::none), false};
// A portal's surface over another frame: what it shows in place of what is there, its depth
// taken.
constexpr MaterialDraw::State kWindowState{
    uint8_t(Factor::one), uint8_t(Factor::zero), true, 1, uint8_t(Cull::none), false};
// Grid points a box face has each way, and the most vertices and indices one sky run stages: six
// box faces and five cloud faces.
constexpr uint32_t kFacePoints = 9;
constexpr uint32_t kSkyRunVertices = 11 * kFacePoints * kFacePoints;
constexpr uint32_t kSkyRunIndices = 11 * 8 * 8 * 6;

// One box face's grid over `part`, its vertices `far_units` out from the eye: appended to the
// sky's staging, the indices' run returned.
std::pair<uint32_t, uint32_t> stage_sky_face(MaterialDraw& d, int face, const SkyFace& part,
                                             const float eye[3], float box_units, bool clouds,
                                             float cloud_height) {
  const auto base = uint32_t(d.own_staged.size());
  const int wide = part.hi[0] - part.lo[0] + 1, tall = part.hi[1] - part.lo[1] + 1;
  for (int t = part.lo[1]; t <= part.hi[1]; ++t) {
    for (int s = part.lo[0]; s <= part.hi[0]; ++s) {
      const float fs = float(s) / 4.0f, ft = float(t) / 4.0f;
      float dir[3];
      sky_direction(face, fs, ft, dir);
      SceneVertex v{};
      for (int k = 0; k < 3; ++k) v.pos[k] = eye[k] + dir[k] * box_units;
      if (clouds) {
        cloud_coords(dir, cloud_height, v.st);
      } else {
        v.st[0] = (fs + 1) * 0.5f;
        v.st[1] = 1.0f - (ft + 1) * 0.5f;
      }
      v.rgba[0] = v.rgba[1] = v.rgba[2] = v.rgba[3] = 255;
      d.own_staged.push_back(v);
    }
  }
  const auto first = uint32_t(d.own_index_staged.size());
  for (int t = 0; t + 1 < tall; ++t) {
    for (int s = 0; s + 1 < wide; ++s) {
      const uint32_t a = base + uint32_t(t * wide + s), b = a + 1;
      const uint32_t c = a + uint32_t(wide), e = c + 1;
      for (const uint32_t i : {a, c, b, c, e, b}) d.own_index_staged.push_back(i);
    }
  }
  return {first, uint32_t(d.own_index_staged.size()) - first};
}

uint32_t add_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines, const MaterialDraw& draw,
                      const wgpu::ShaderModule& module, const MaterialDraw::State& state) {
  const auto& [src, dst, depth_write, depth_test, cull, offset] = state;
  wgpu::VertexAttribute attrs[5] = {};
  const uint64_t offsets[5] = {offsetof(SceneVertex, pos), offsetof(SceneVertex, st),
                               offsetof(SceneVertex, lm), offsetof(SceneVertex, nrm),
                               offsetof(SceneVertex, rgba)};
  const wgpu::VertexFormat formats[5] = {
      wgpu::VertexFormat::Float32x3, wgpu::VertexFormat::Float32x2, wgpu::VertexFormat::Float32x2,
      wgpu::VertexFormat::Float32x3, wgpu::VertexFormat::Unorm8x4};
  for (uint32_t i = 0; i < 5; ++i) {
    attrs[i].shaderLocation = i;
    attrs[i].offset = offsets[i];
    attrs[i].format = formats[i];
  }
  wgpu::VertexBufferLayout layout{};
  layout.arrayStride = sizeof(SceneVertex);
  layout.attributeCount = 5;
  layout.attributes = attrs;

  // The frame keeps no alpha: only colour is written, and what a blend reads there is 1.
  wgpu::BlendState blend{};
  blend.color.srcFactor = factor(Factor(src), true);
  blend.color.dstFactor = factor(Factor(dst), false);
  blend.alpha.srcFactor = wgpu::BlendFactor::Zero;
  blend.alpha.dstFactor = wgpu::BlendFactor::One;
  wgpu::ColorTargetState target{};
  target.format = draw.over ? draw.over_made.colour : draw.colour.format;
  target.blend = &blend;
  target.writeMask =
      wgpu::ColorWriteMask::Red | wgpu::ColorWriteMask::Green | wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::DepthStencilState depth{};
  // Over another frame the depth runs the other way: nearer is greater.
  depth.format = draw.over ? draw.over_made.depth : kDepth;
  depth.depthWriteEnabled = depth_write;
  depth.depthCompare = depth_test == 0   ? wgpu::CompareFunction::Always
                       : depth_test == 2 ? wgpu::CompareFunction::Equal
                       : draw.over       ? wgpu::CompareFunction::GreaterEqual
                                         : wgpu::CompareFunction::LessEqual;
  if (draw.over) {
    // The frame's own surfaces reached their depth by another route: every stage a hair nearer
    // (in steps of the depth's own grain), a decal a little more.
    depth.depthBias = offset ? kOverDecalBias : kOverBias;
    depth.depthBiasSlopeScale = offset ? 1.0f : kOverSlope;
  } else if (offset) {
    // A decal drawn a little nearer than the wall it lies on.
    depth.depthBias = -2;
    depth.depthBiasSlopeScale = -1;
  }
  const std::string label = std::string(draw.over ? "material.over." : "material.") +
                            std::to_string(src) + "." + std::to_string(dst) +
                            (depth_write ? ".w" : ".-") + std::to_string(depth_test) +
                            std::to_string(cull) + (offset ? ".o" : "");
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.layout = r::make_pipeline_layout(device, "material", {draw.frame_layout, draw.pair_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &layout;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.frontFace = wgpu::FrontFace::CCW;
  desc.primitive.cullMode = Cull(cull) == Cull::front  ? wgpu::CullMode::Back
                            : Cull(cull) == Cull::back ? wgpu::CullMode::Front
                                                       : wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

void upload(gpu::Device& device, const ScenePicture& p, wgpu::Texture* texture,
            wgpu::TextureView* view) {
  const uint32_t w = std::max(p.width, 1u), h = std::max(p.height, 1u);
  const auto levels = uint32_t(std::max<size_t>(p.levels.size(), 1));
  *texture =
      r::make_texture(device, p.name.empty() ? "material.picture" : p.name, w, h, 1,
                      wgpu::TextureFormat::RGBA8Unorm,
                      wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst, levels);
  for (uint32_t level = 0; level < uint32_t(p.levels.size()); ++level) {
    const uint32_t lw = std::max(w >> level, 1u), lh = std::max(h >> level, 1u);
    wgpu::TexelCopyTextureInfo to{};
    to.texture = *texture;
    to.mipLevel = level;
    wgpu::TexelCopyBufferLayout rows{};
    rows.bytesPerRow = lw * 4;
    rows.rowsPerImage = lh;
    const wgpu::Extent3D size{lw, lh, 1};
    device.queue.WriteTexture(&to, p.levels[level].data(), p.levels[level].size(), &rows, &size);
  }
  *view = texture->CreateView();
}

const wgpu::BindGroup& pair_group(gpu::Device& device, MaterialDraw& d, uint32_t first,
                                  uint32_t second) {
  const auto key = std::make_pair(first, second);
  if (const auto it = d.pairs.find(key); it != d.pairs.end()) return it->second;
  // A picture past the scene's own (the window's) is read texel by texel: any sampler does.
  const auto sampler = [&](uint32_t picture) -> const wgpu::Sampler& {
    if (picture >= d.scene->pictures.size()) return d.samplers[1][0];
    const ScenePicture& p = d.scene->pictures[picture];
    return d.samplers[p.clamp][p.mipmaps];
  };
  wgpu::BindGroup made =
      r::make_group(device, "material.pair", d.pair_layout,
                    {d.views[first], sampler(first), d.views[second], sampler(second)});
  return d.pairs.emplace(key, std::move(made)).first->second;
}

// The picture a layer shows on a run at `seconds`.
uint32_t shown(const MaterialScene& scene, const SceneRun& run, const Layer& layer,
               const std::vector<uint32_t>& frames, float seconds) {
  if (frames.empty()) return kWhitePicture;
  const auto at = size_t(layer_frame(layer, seconds));
  const uint32_t picture = frames[std::min(at, frames.size() - 1)];
  if (picture != kRunLightmap) return picture;
  return run.lightmap >= 0 ? scene.first_lightmap + uint32_t(run.lightmap) : kWhitePicture;
}

}  // namespace

SceneEye eye_of(const MaterialView& view) {
  const Axes axes = axes_of(view.pitch, view.yaw, view.roll);
  SceneEye eye;
  for (int k = 0; k < 3; ++k) {
    eye.at[k] = view.eye[k];
    eye.ahead[k] = axes.forward[k];
    eye.left[k] = axes.left[k];
    eye.up[k] = axes.up[k];
  }
  return eye;
}

void eye_clip_rows(const SceneEye& eye, const MaterialView& view, float far_units,
                   float rows[4][4]) {
  constexpr double kDeg = 3.14159265358979323846 / 180.0;
  const double forward[3] = {eye.ahead[0], eye.ahead[1], eye.ahead[2]};
  const double right[3] = {-eye.left[0], -eye.left[1], -eye.left[2]};
  const double up[3] = {eye.up[0], eye.up[1], eye.up[2]};
  const double tx = std::tan(view.fov_x * kDeg / 2), ty = std::tan(view.fov_y * kDeg / 2);
  const double n = view.near_units, f = std::max<double>(far_units, n * 2);
  const double depth = f / (f - n);
  const auto along = [&](const double axis[3]) {
    return axis[0] * eye.at[0] + axis[1] * eye.at[1] + axis[2] * eye.at[2];
  };
  for (int k = 0; k < 3; ++k) {
    rows[0][k] = float(right[k] / tx);
    rows[1][k] = float(up[k] / ty);
    rows[2][k] = float(forward[k] * depth);
    rows[3][k] = float(forward[k]);
  }
  rows[0][3] = float(-along(right) / tx);
  rows[1][3] = float(-along(up) / ty);
  rows[2][3] = float(-along(forward) * depth - n * depth);
  rows[3][3] = float(-along(forward));
}

void material_clip_rows(const MaterialView& view, float far_units, float rows[4][4]) {
  eye_clip_rows(eye_of(view), view, far_units, rows);
}

void display_frame(std::span<uint8_t> rgba, int bits) {
  const int shift = std::clamp(bits, 0, 8);
  for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; ++c) {
      rgba[i + c] = uint8_t(std::min(int(rgba[i + c]) << shift, 255));
    }
  }
}

namespace {
// The most records one drawing of a run stages: one a drawn stage (two over a frame that keeps
// light) and one for its fog, each five times over for a sky's cloud faces, and six more for a
// sky's box.
// Runs a frame may draw by a swapped material, beyond their own records (`MaterialView::swaps`).
constexpr size_t kSwappedRunsRoom = 256;

// The swap that draws scene row `row` now, or null: none, a row past the scene, or a sky on
// either side.
const MaterialSwap* swap_of(const MaterialView& view, const MaterialScene& scene, uint32_t row) {
  // The last swap of a row is the one in force: a later swap replaces an earlier one.
  for (auto it = view.swaps.rbegin(); it != view.swaps.rend(); ++it) {
    const MaterialSwap& swap = *it;
    if (swap.from != row) continue;
    if (swap.to >= scene.materials.size() || swap.to == row) return nullptr;
    if (scene.materials[row].material.sky || scene.materials[swap.to].material.sky) return nullptr;
    return &swap;
  }
  return nullptr;
}

size_t records_of(const SceneMaterial& m, bool over) {
  const size_t stages = size_t(m.material.drawn()) * (over ? 2 : 1);
  return (stages + 1) * (m.material.sky ? 5 : 1) + (m.sky_box ? 6 : 0);
}
}  // namespace

namespace {
// The frame's two groups. The classic picture reads no white: the scene's own white picture
// stands there; nor any frame under it: the white again. Over another frame, the frame under
// it once read; the view through a portal reads none (the 1 x 1 white).
void make_frame_groups(gpu::Device& device, MaterialDraw& d) {
  const wgpu::TextureView white = d.over ? d.over_made.white : d.views[kWhitePicture];
  for (int v = 0; v < 2; ++v) {
    const bool reads = v == 0 && d.under_width != 0;
    d.frame_groups[v] =
        r::make_group(device, "material.frame", d.frame_layout,
                      {d.frames[v], d.records, white, reads ? d.under_view : white});
  }
}
}  // namespace

void size_material_under(gpu::Device& device, MaterialDraw& d, uint32_t width, uint32_t height) {
  if (d.under_width == width && d.under_height == height) return;
  d.under_width = width;
  d.under_height = height;
  d.under =
      r::make_texture(device, "material.under", width, height, 1, r::kHdrFormat,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  d.under_view = d.under.CreateView();
  make_frame_groups(device, d);
}

void size_material_draw(gpu::Device& device, MaterialDraw& d, uint32_t width, uint32_t height) {
  d.width = std::max(width, 1u);
  d.height = std::max(height, 1u);
  d.colour = gpu::create_target(device, "material.colour", d.width, d.height);
  d.depth = r::make_texture(device, "material.depth", d.width, d.height, 1, kDepth,
                            wgpu::TextureUsage::RenderAttachment);
  d.depth_view = d.depth.CreateView();
}

void create_material_draw(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialDraw& d,
                          const MaterialScene& scene, uint32_t width, uint32_t height,
                          const MeshRoom& meshes, const MaterialOver* over) {
  d.scene = &scene;
  d.mesh_room = meshes;
  d.over = over != nullptr;
  if (d.over) {
    d.width = width;
    d.height = height;
    d.over_made = *over;
  } else {
    size_material_draw(device, d, width, height);
  }

  const size_t vertex_bytes = std::max<size_t>(scene.vertices.size(), 1) * sizeof(SceneVertex);
  d.vertices = r::make_buffer(device, "material.vertices", vertex_bytes, wgpu::BufferUsage::Vertex);
  const size_t index_bytes = std::max<size_t>(scene.indices.size(), 3) * sizeof(uint32_t);
  d.indices = r::make_buffer(device, "material.indices", index_bytes, wgpu::BufferUsage::Index);
  if (!scene.vertices.empty()) {
    device.queue.WriteBuffer(d.vertices, 0, scene.vertices.data(),
                             scene.vertices.size() * sizeof(SceneVertex));
  }
  if (!scene.indices.empty()) {
    device.queue.WriteBuffer(d.indices, 0, scene.indices.data(),
                             scene.indices.size() * sizeof(uint32_t));
  }
  for (wgpu::Buffer& frame : d.frames) {
    frame = r::make_buffer(device, "material.frame", sizeof(GpuFrame), wgpu::BufferUsage::Uniform);
  }
  // A scene with a portal draws two views a frame: everything a frame stages has room for both.
  const size_t views = scene.portals.empty() ? 1 : 2;
  // A record a drawn stage of every run and one for its fog, and six more for a sky's box: the
  // most a frame stages.
  size_t most = 1;
  d.model_runs.clear();
  for (size_t r = 0; r < scene.runs.size(); ++r) {
    const SceneRun& run = scene.runs[r];
    const SceneMaterial& m = scene.materials[run.material];
    most += records_of(m, d.over);
    if (d.model_runs.size() <= run.model) d.model_runs.resize(size_t(run.model) + 1);
    d.model_runs[run.model].push_back(uint32_t(r));
  }
  // And the meshes that are not the map, each drawn by any material the scene holds.
  size_t widest = 0;
  for (const SceneMaterial& m : scene.materials) widest = std::max(widest, records_of(m, d.over));
  most += size_t(meshes.meshes) * widest;
  // And the runs a swap draws by another material (`MaterialView::swaps`): the widest of those
  // added for the map's swaps, as many runs as the scene has.
  size_t widest_added = 0;
  for (const auto& [name, row] : scene.entity_materials)
    widest_added = std::max(widest_added, records_of(scene.materials[row], d.over));
  if (widest_added > 0)
    most += std::min<size_t>(scene.runs.size(), kSwappedRunsRoom) * widest_added;
  // The lights that move: a draw a light a run it reaches, some sixty runs a light.
  d.light_room = d.over ? 0 : std::min<uint32_t>(meshes.lights, uint32_t(kMostMovingLights));
  most += size_t(d.light_room) * 64;
  if (d.over) most += scene.portals.size();  // their windows
  most *= views;
  d.record_room = uint32_t(most);
  d.records = r::make_buffer(device, "material.records", most * sizeof(StageRecord),
                             wgpu::BufferUsage::Storage);

  d.textures.resize(scene.pictures.size());
  d.views.resize(scene.pictures.size());
  for (size_t i = 0; i < scene.pictures.size(); ++i) {
    upload(device, scene.pictures[i], &d.textures[i], &d.views[i]);
  }
  d.window_picture = ~0u;
  if (d.over && d.over_made.window != nullptr) {
    d.window_picture = uint32_t(d.views.size());
    d.views.push_back(d.over_made.window);
  }
  d.light_view = ~0u;
  d.vertex_face.clear();
  d.light_surfaces.clear();
  d.light_memory.forget();
  if (d.light_room > 0) {
    wgpu::TextureView blob;
    upload(device, light_picture(), &d.light_texture, &blob);
    d.light_view = uint32_t(d.views.size());
    d.views.push_back(blob);
    d.vertex_face.assign(scene.vertices.size(), ~0u);
    for (size_t f = 0; f < scene.faces.size(); ++f) {
      const SceneFace& face = scene.faces[f];
      for (uint32_t i = face.first; i < face.first + face.count; ++i) {
        d.vertex_face[scene.indices[i]] = uint32_t(f);
      }
    }
  }
  for (int clamped = 0; clamped < 2; ++clamped) {
    for (int levels = 0; levels < 2; ++levels) {
      wgpu::SamplerDescriptor s{};
      s.magFilter = s.minFilter = wgpu::FilterMode::Linear;
      s.mipmapFilter = wgpu::MipmapFilterMode::Nearest;
      s.addressModeU = s.addressModeV =
          clamped != 0 ? wgpu::AddressMode::ClampToEdge : wgpu::AddressMode::Repeat;
      if (levels == 0) s.lodMaxClamp = 0;
      d.samplers[clamped][levels] = device.device.CreateSampler(&s);
    }
  }

  using r::Slot;
  d.frame_layout = r::make_layout(device, "material.frame",
                                  {Slot::uniform, Slot::storage_read, Slot::texture, Slot::texture},
                                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  d.pair_layout = r::make_layout(device, "material.pair",
                                 {Slot::texture, Slot::sampler, Slot::texture, Slot::sampler},
                                 wgpu::ShaderStage::Fragment);
  make_frame_groups(device, d);

  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::material, "material");
  const auto need = [&](const MaterialDraw::State& state) {
    // A mirror's view draws the same state with the other face culled.
    for (const MaterialDraw::State& one : {state, flipped(state)}) {
      if (d.pipelines.find(one) == d.pipelines.end() && (one == state || views == 2)) {
        d.pipelines.emplace(one, add_pipeline(device, pipelines, d, module, one));
      }
    }
  };
  for (const SceneMaterial& m : scene.materials) {
    for (int s = 0; s < m.material.drawn(); ++s) {
      StagePart parts[2];
      const Stage& stage = m.material.stages[size_t(s)];
      const int count = stage_parts(d.over, m.material, stage, parts);
      for (int p = 0; p < count; ++p) need(parts[p].state);
      if (d.over) {  // and as a mesh's
        stage_parts(true, m.material, stage, parts, true);
        need(parts[0].state);
      }
    }
    if (m.sky_box) need(kSkyBoxState);
    if (d.light_room > 0 && takes_moving_lights(m.material)) {
      need(light_state(m.material, false));
      need(light_state(m.material, true));
    }
  }
  if (d.over && !scene.portals.empty()) need(kWindowState);
  for (const SceneRun& run : scene.runs) {
    const Material& m = scene.materials[run.material].material;
    d.sky_room += m.sky ? 1 : 0;
    d.sprite_room += run.quad_count;
    if (run.fog >= 0 && m.fog_pass != FogPass::none) need(fog_state(m, d.over));
  }
  // A mesh may lie in any of the map's fog volumes.
  for (const auto& [name, row] : scene.entity_materials) {
    const Material& m = scene.materials[row].material;
    if (!scene.fogs.empty() && m.fog_pass != FogPass::none) need(fog_state(m, d.over));
  }
  const uint64_t vertex_room = (uint64_t(std::max(d.sky_room, 1u)) * kSkyRunVertices +
                                uint64_t(d.sprite_room) * 4 + meshes.vertices) *
                               views;
  d.own_vertex_room = vertex_room;
  // Any run may be drawn by indices of its own: what of it is in sight, its patches thinned.
  uint64_t thinned_room = 0;
  for (const SceneRun& run : scene.runs) thinned_room += run.count;
  // And once more for the surfaces the moving lights are drawn over.
  const uint64_t lit_room = d.light_room > 0 ? thinned_room : 0;
  const uint64_t index_room =
      (uint64_t(std::max(d.sky_room, 1u)) * kSkyRunIndices + uint64_t(d.sprite_room) * 6 +
       thinned_room + lit_room + meshes.indices) *
      views;
  d.own_index_room = index_room;
  d.own_vertices = r::make_buffer(device, "material.own.vertices",
                                  vertex_room * sizeof(SceneVertex), wgpu::BufferUsage::Vertex);
  d.own_indices = r::make_buffer(device, "material.own.indices", index_room * sizeof(uint32_t),
                                 wgpu::BufferUsage::Index);
}

namespace {

// One view of a frame: the eye it is drawn from, what of the map is kept, whether a mirror
// turned it round, and which of the draw's frame blocks it reads.
struct Pass {
  SceneEye eye;
  float keep[4] = {0, 0, 0, -1};
  bool mirrored = false;
  uint32_t frame = 0;
  std::span<const uint8_t> seen;  // the surfaces in sight; empty: every one
  // The portal (MaterialScene::portals) the view is through, or the frame's own looks through.
  int32_t through = -1;
};

// The planes a view's picture lies within: its four edges through the eye, half a unit out,
// and for a portal's view the plane nothing behind is drawn.
SceneSight sight_of(const Pass& pass, const MaterialView& view) {
  SceneSight sight;
  sight.seen = pass.seen;
  constexpr float kHalfDegree = 3.14159265358979323846f / 360.0f;
  const float half[2] = {view.fov_x * kHalfDegree, view.fov_y * kHalfDegree};
  const float* side[2] = {pass.eye.left, pass.eye.up};
  for (int edge = 0; edge < 4; ++edge) {
    const float lean = std::sin(half[edge / 2]);
    const float out = std::cos(half[edge / 2]) * (edge % 2 == 0 ? 1.0f : -1.0f);
    float* plane = sight.planes[sight.plane_count++];
    plane[3] = -0.5f;
    for (int k = 0; k < 3; ++k) {
      plane[k] = pass.eye.ahead[k] * lean + side[edge / 2][k] * out;
      plane[3] += plane[k] * pass.eye.at[k];
    }
  }
  if (pass.frame != 0) std::copy_n(pass.keep, 4, sight.planes[sight.plane_count++]);
  return sight;
}

// The farthest corner of the world's box from `at` bounds a view's depth.
float far_from(const MaterialScene& scene, const float at[3]) {
  double far_sq = 0;
  for (int corner = 0; corner < 8; ++corner) {
    double sq = 0;
    for (int k = 0; k < 3; ++k) {
      const double edge = (corner >> k & 1) != 0 ? scene.maxs[k] : scene.mins[k];
      sq += (edge - at[k]) * (edge - at[k]);
    }
    far_sq = std::max(far_sq, sq);
  }
  return float(std::sqrt(far_sq)) + 64.0f;
}

// Stages one mesh that is not the map for a view: its vertices and indices into the frame's
// own buffers, a draw a stage of its material, and the fog's pass where it lies in fog.
void stage_mesh(MaterialDraw& d, const MaterialView& view, const Pass& pass, const PlacedMesh& mesh,
                const float forward[3]) {
  const MaterialScene& scene = *d.scene;
  const SceneMaterial& sm = scene.materials[mesh.material];
  const Material& m = sm.material;
  const bool own_view = pass.frame == 0;
  if ((mesh.shown == 1 && !own_view) || (mesh.shown == 2 && own_view)) return;
  if (m.sky || mesh.indices.empty() || mesh.vertices.empty()) return;
  if (d.staged.size() + records_of(sm, d.over) > d.record_room ||
      d.own_staged.size() + mesh.vertices.size() > d.own_vertex_room ||
      d.own_index_staged.size() + mesh.indices.size() > d.own_index_room) {
    return;
  }
  const auto base = uint32_t(d.own_staged.size());
  const auto first = uint32_t(d.own_index_staged.size());
  d.own_staged.insert(d.own_staged.end(), mesh.vertices.begin(), mesh.vertices.end());
  for (const uint32_t i : mesh.indices) d.own_index_staged.push_back(base + i);
  ++d.meshes_drawn;

  const bool in_fog = mesh.fog >= 0 && size_t(mesh.fog) < scene.fogs.size();
  StageFog fog;
  if (in_fog) fog = fog_on_frame(scene.fogs[size_t(mesh.fog)], pass.eye.at, forward, &mesh.place);
  StageEntity entity;
  std::copy_n(mesh.colour, 4, entity.colour);
  const SceneRun unlit;  // a mesh has no lightmap page: a layer asking for one reads white
  const float clock = view.seconds - mesh.clock_from;
  const float seconds = material_seconds(m, clock);
  MaterialDraw::Call call;
  call.first = first;
  call.count = uint32_t(mesh.indices.size());
  call.from = 1;
  call.held = mesh.shown == 1;
  const auto keep = [&](StageRecord record) {
    place_record(pass.eye.at, &mesh.place, &record);
    d.staged.push_back(record);
    d.calls.push_back(call);
  };
  const auto pipe = [&](const MaterialDraw::State& state) {
    return d.pipelines.at(pass.mirrored ? flipped(state) : state);
  };
  const uint32_t own_light = d.over ? uint32_t(OverColour::light) : 0;
  for (int s = 0; s < m.drawn(); ++s) {
    const Stage& stage = m.stages[size_t(s)];
    call.first_picture = shown(scene, unlit, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
    call.second_picture = kWhitePicture;
    if (s == 0 && m.combine != Combine::none) {
      call.second_picture =
          shown(scene, unlit, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
    }
    StageRecord record = fill_stage(m, s, clock, scene.look, in_fog ? &fog : nullptr, &entity);
    StagePart parts[2];
    const int count = stage_parts(d.over, m, stage, parts, true);
    for (int p = 0; p < count; ++p) {
      call.pipeline = pipe(parts[p].state);
      record.over = parts[p].over;
      call.under = record.over >= uint32_t(OverColour::under_blend);
      keep(record);
    }
    call.under = false;
  }
  if (in_fog && m.fog_pass != FogPass::none && d.pipelines.count(fog_state(m, d.over)) != 0) {
    call.pipeline = pipe(fog_state(m, d.over));
    call.first_picture = kFogPicture;
    call.second_picture = kWhitePicture;
    StageRecord cover = fill_fog_pass(m, scene.fogs[size_t(mesh.fog)], fog, clock);
    cover.over = own_light;
    keep(cover);
    ++d.fog_passes;
  }
}

// The moving lights' draws over a run a view has just staged (`first`, `count` and `from` its
// draw's): for its surfaces in the view with no light given, and again for those given some,
// every light any of them holds, over those surfaces' triangles.
template <typename Keep, typename Pipe>
void stage_run_lights(MaterialDraw& d, const MaterialView& view, const Pass& pass,
                      const SceneRun& run, const Material& m, const ScenePlace* place,
                      uint32_t first, uint32_t count, uint8_t from, const Keep& keep,
                      const Pipe& pipe) {
  const MaterialScene& scene = *d.scene;
  const std::vector<LightTurn>& turns = d.light_turns[pass.frame];
  const std::vector<uint32_t>& memory = d.light_memory.held;
  if (turns.empty() || memory.size() != turns.size()) return;
  const uint32_t live =
      d.lights.size() >= 32 ? ~0u : (uint32_t(1) << uint32_t(d.lights.size())) - 1;
  uint32_t held[2] = {0, 0};  // by its plain surfaces, by its lit ones
  for (uint32_t f = run.first_face; f < run.first_face + run.face_count; ++f) {
    const uint32_t s = scene.faces[f].surface;
    if (s >= turns.size()) continue;
    if (turns[s] == LightTurn::plain) held[0] |= memory[s];
    if (turns[s] == LightTurn::lit) held[1] |= memory[s];
  }
  for (int group = 0; group < 2; ++group) {
    const uint32_t lights = held[group] & live;
    if (lights == 0 || d.own_index_staged.size() + count > d.own_index_room) continue;
    const LightTurn wanted = group == 0 ? LightTurn::plain : LightTurn::lit;
    const auto mark = uint32_t(d.own_index_staged.size());
    for (uint32_t i = 0; i + 2 < count; i += 3) {
      uint32_t corner[3];
      for (uint32_t c = 0; c < 3; ++c) {
        corner[c] = from == 0 ? scene.indices[first + i + c] : d.own_index_staged[first + i + c];
      }
      const uint32_t face = corner[0] < d.vertex_face.size() ? d.vertex_face[corner[0]] : ~0u;
      if (face >= scene.faces.size()) continue;
      const uint32_t s = scene.faces[face].surface;
      if (s < turns.size() && turns[s] == wanted) {
        d.own_index_staged.insert(d.own_index_staged.end(), corner, corner + 3);
      }
    }
    const uint32_t listed = uint32_t(d.own_index_staged.size()) - mark;
    if (listed == 0) continue;
    for (size_t l = 0; l < d.lights.size() && d.staged.size() < d.record_room; ++l) {
      if ((lights >> l & 1) == 0) continue;
      const MovingLight& light = d.lights[l];
      float at[3] = {light.origin[0], light.origin[1], light.origin[2]};
      if (place != nullptr) into_place(*place, light.origin, at);
      MaterialDraw::Call call;
      call.pipeline = pipe(light_state(m, light.additive));
      call.first_picture = d.light_view;
      call.first = mark;
      call.count = listed;
      call.from = 2;
      d.calls.push_back(call);
      keep(fill_light_pass(m, view.seconds, at, light.radius, light.colour));
      ++d.light_draws;
    }
  }
}

// A view's turn at the moving lights: the world's surfaces walked, then each placed model's.
void walk_lights(MaterialDraw& d, const MaterialView& view, const Pass& pass,
                 const float sight_from[3]) {
  LightView lit;
  lit.map = view.sight;
  lit.leaf = leaf_at(*view.sight, sight_from);
  lit.areas = view.areas;
  lit.whole = view.whole;
  std::copy_n(pass.eye.at, 3, lit.eye);
  view_edges(pass.eye, view.fov_x, view.fov_y, lit.edges);
  std::vector<LightTurn>& turns = d.light_turns[pass.frame];
  walk_world_lights(lit, d.light_surfaces, d.lights, &d.light_memory, &turns);
  for (size_t p = 0; p < view.models.size() && p < d.places.size(); ++p) {
    mark_model_lights(lit, view.models[p].model, d.places[p], d.light_surfaces, d.lights,
                      &d.light_memory, &turns);
  }
}

// Stages one view's draws and records after whatever the frame holds already.
void stage_pass(gpu::Device& device, MaterialDraw& d, const MaterialView& view, const Pass& pass) {
  const MaterialScene& scene = *d.scene;
  const float* eye = pass.eye.at;
  const float far_units = far_from(scene, eye);
  float rows[4][4];
  eye_clip_rows(pass.eye, view, far_units, rows);
  if (pass.frame == 0) d.far_units = far_units;
  // Over another frame, that frame's own rows: its depth is what the stages are tested against.
  const float(*given)[4] = pass.frame == 0 ? view.clip : view.portal_clip;
  const float(*clip)[4] = d.over && given != nullptr ? given : rows;
  GpuFrame frame{};
  for (size_t col = 0; col < 4; ++col) {
    for (size_t row = 0; row < 4; ++row) frame.clip[col * 4 + row] = clip[row][col];
  }
  for (size_t k = 0; k < 3; ++k) frame.eye[k] = eye[k];
  std::copy_n(pass.keep, 4, frame.keep);
  if (d.over) {
    frame.over[0] = 1;
    frame.over[1] = float(1 << std::clamp(scene.look.display_bits, 0, 8));
    frame.over[2] = view.white_share;
    frame.over[3] = kOverLift;
  }
  const uint32_t own_light = d.over ? uint32_t(OverColour::light) : 0;
  device.queue.WriteBuffer(d.frames[pass.frame], 0, &frame, sizeof frame);

  // A sprite's left is the picture's: a mirror's view has it the other way.
  Axes axes;
  for (int k = 0; k < 3; ++k) {
    axes.forward[k] = pass.eye.ahead[k];
    axes.left[k] = pass.mirrored ? -pass.eye.left[k] : pass.eye.left[k];
    axes.up[k] = pass.eye.up[k];
  }
  const auto pipe = [&](const MaterialDraw::State& state) {
    return d.pipelines.at(pass.mirrored ? flipped(state) : state);
  };
  const SceneSight sight = sight_of(pass, view);
  // Over another frame every portal's surface is a window first: the one the frame looks
  // through shows that view's picture, the others nothing (their material's stages are then
  // played over black, as over a frame that started cleared). The view's own portal is not in
  // its view: it lies on the plane the view is cut by.
  if (d.over && d.pipelines.count(kWindowState) != 0) {
    for (size_t i = 0; i < scene.portals.size() && d.staged.size() < d.record_room; ++i) {
      const bool through = int32_t(i) == pass.through;
      if (through && pass.frame != 0) continue;
      const bool shows = through && d.window_picture != ~0u;
      MaterialDraw::Call call;
      call.pipeline = d.pipelines.at(kWindowState);
      call.first_picture = shows ? d.window_picture : kWhitePicture;
      call.second_picture = kWhitePicture;
      call.first = scene.portals[i].first;
      call.count = scene.portals[i].count;
      d.calls.push_back(call);
      StageRecord window;
      window.over = uint32_t(shows ? OverColour::window : OverColour::unlit);
      place_record(eye, nullptr, &window);
      d.staged.push_back(window);
    }
  }
  uint32_t sky_runs = 0;
  for (const MaterialDraw::Item& item : d.items) {
    if (item.mesh >= 0) {
      stage_mesh(d, view, pass, view.meshes[size_t(item.mesh)], axes.forward);
      continue;
    }
    const SceneRun& run = scene.runs[item.run];
    // The material that draws it: its own, or the one a swap puts in its place.
    const MaterialSwap* swap = swap_of(view, scene, run.material);
    const SceneMaterial& sm = scene.materials[swap != nullptr ? swap->to : run.material];
    const Material& m = sm.material;
    const float clock = view.seconds - (swap != nullptr ? swap->clock_from : 0.0f);
    // Room for everything the run can stage, or the frame stops here.
    if (d.staged.size() + records_of(sm, d.over) > d.record_room) break;
    const ScenePlace* place = item.placed >= 0 ? &d.places[size_t(item.placed)] : nullptr;
    const auto keep = [&](StageRecord record) {
      place_record(eye, place, &record);
      d.staged.push_back(record);
    };
    const bool in_fog = run.fog >= 0 && size_t(run.fog) < scene.fogs.size();
    StageFog fog;
    if (in_fog) fog = fog_on_frame(scene.fogs[size_t(run.fog)], eye, axes.forward, place);
    const StageFog* fogged = in_fog ? &fog : nullptr;
    const bool fog_pass = in_fog && m.fog_pass != FogPass::none;
    if (m.sky) {
      if (place != nullptr || sky_runs++ >= d.sky_room) continue;
      SkyFace faces[6];
      sky_faces(scene, run, eye, faces);
      const float box_units = far_units / 1.75f;  // its corners inside the far plane
      if (sm.sky_box) {
        for (int f = 0; f < 6; ++f) {
          if (!faces[f].drawn) continue;
          ++d.sky_faces_drawn;
          const auto [first, count] = stage_sky_face(d, f, faces[f], eye, box_units, false, 0);
          MaterialDraw::Call call;
          call.pipeline = pipe(kSkyBoxState);
          call.first_picture = sm.sky_pictures[size_t(f)];
          call.first = first;
          call.count = count;
          call.from = 1;
          d.calls.push_back(call);
          StageRecord box;
          for (int c = 0; c < 3; ++c) box.add[c] = 255.0f * scene.look.light_scale;
          box.add[3] = 255;
          box.unfloored = 1;
          box.at_far = 1;
          box.over = own_light;
          box.layers[0].coords = 1;
          keep(box);
        }
      }
      // The cloud layers: every face but the one underfoot.
      for (int f = 0; f < 5 && m.cloud_height != 0 && m.drawn() > 0; ++f) {
        if (!faces[f].drawn) continue;
        const auto [first, count] =
            stage_sky_face(d, f, faces[f], eye, box_units, true, m.cloud_height);
        for (int s = 0; s < m.drawn(); ++s) {
          const Stage& stage = m.stages[size_t(s)];
          MaterialDraw::Call call;
          const float seconds = material_seconds(m, view.seconds);
          call.first_picture =
              shown(scene, run, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
          if (s == 0 && m.combine != Combine::none) {
            call.second_picture =
                shown(scene, run, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
          }
          call.first = first;
          call.count = count;
          call.from = 1;
          StageRecord layer = fill_stage(m, s, view.seconds, scene.look, fogged);
          layer.at_far = 1;
          StagePart parts[2];
          const int part_count = stage_parts(d.over, m, stage, parts);
          for (int p = 0; p < part_count; ++p) {
            call.pipeline = pipe(parts[p].state);
            d.calls.push_back(call);
            layer.over = parts[p].over;
            keep(layer);
          }
        }
        if (fog_pass) {
          MaterialDraw::Call call;
          call.pipeline = pipe(fog_state(m, d.over));
          call.first_picture = kFogPicture;
          call.first = first;
          call.count = count;
          call.from = 1;
          d.calls.push_back(call);
          StageRecord cover = fill_fog_pass(m, scene.fogs[size_t(run.fog)], fog, view.seconds);
          cover.at_far = 1;
          cover.over = own_light;
          keep(cover);
          ++d.fog_passes;
        }
      }
      continue;
    }
    // A sprite run's faces are built for this eye; any other run draws the map's own.
    uint32_t first = run.first, count = run.count;
    const bool sprites = run.sprites != 0 && run.quad_count != 0 &&
                         d.own_staged.size() + size_t(run.quad_count) * 4 <= d.own_vertex_room;
    if (sprites) {
      // The eye's axes as the model sees them.
      Axes seen = axes;
      if (place != nullptr) {
        for (int k = 0; k < 3; ++k) {
          const float* axis = place->axis[k];
          seen.forward[k] =
              axes.forward[0] * axis[0] + axes.forward[1] * axis[1] + axes.forward[2] * axis[2];
          seen.left[k] = axes.left[0] * axis[0] + axes.left[1] * axis[1] + axes.left[2] * axis[2];
          seen.up[k] = axes.up[0] * axis[0] + axes.up[1] * axis[1] + axes.up[2] * axis[2];
        }
      }
      first = uint32_t(d.own_index_staged.size());
      for (uint32_t q = 0; q < run.quad_count; ++q) {
        const SceneQuad& quad = scene.quads[run.first_quad + q];
        const auto base = uint32_t(d.own_staged.size());
        SceneVertex corners[4] = {};
        sprite_quad(scene, quad, run.sprites, seen.forward, seen.left, seen.up, corners);
        d.own_staged.insert(d.own_staged.end(), corners, corners + 4);
        if (run.sprites == 1) {
          for (const uint32_t i : {0u, 3u, 1u, 3u, 2u, 1u}) d.own_index_staged.push_back(base + i);
        } else {
          const uint32_t* own = &scene.indices[run.first + size_t(q) * 6];
          for (uint32_t i = 0; i < 6 && size_t(q) * 6 + i < run.count; ++i) {
            d.own_index_staged.push_back(base + (own[i] - quad.vertex));
          }
        }
        ++d.sprites_drawn;
      }
      count = uint32_t(d.own_index_staged.size()) - first;
    }
    uint8_t from = sprites ? 1 : 0;
    if (!sprites && d.own_index_staged.size() + run.count <= d.own_index_room) {
      // The eye as the run's model sees it.
      float at[3], ahead[3];
      for (int k = 0; k < 3; ++k) {
        const float* axis = place != nullptr ? place->axis[k] : nullptr;
        at[k] = place == nullptr ? eye[k]
                                 : (eye[0] - place->origin[0]) * axis[0] +
                                       (eye[1] - place->origin[1]) * axis[1] +
                                       (eye[2] - place->origin[2]) * axis[2];
        ahead[k] = place == nullptr ? axes.forward[k]
                                    : axes.forward[0] * axis[0] + axes.forward[1] * axis[1] +
                                          axes.forward[2] * axis[2];
      }
      const auto mark = uint32_t(d.own_index_staged.size());
      const SceneSight* within = place == nullptr && !view.whole ? &sight : nullptr;
      const RunDrawn drawn =
          run_drawn(scene, run, within, at, ahead, &d.own_index_staged, &d.faces_hidden, d.over);
      if (drawn == RunDrawn::none) {
        ++d.runs_hidden;
        continue;
      }
      if (drawn == RunDrawn::listed) {
        first = mark;
        count = uint32_t(d.own_index_staged.size()) - mark;
        from = 2;
        ++d.runs_listed;
      }
    }
    for (int s = 0; s < m.drawn() && d.staged.size() + 2 <= d.record_room; ++s) {
      const Stage& stage = m.stages[size_t(s)];
      const float seconds = material_seconds(m, clock);
      MaterialDraw::Call call;
      call.first_picture = shown(scene, run, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
      call.second_picture = kWhitePicture;
      if (s == 0 && m.combine != Combine::none) {
        call.second_picture =
            shown(scene, run, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
      }
      call.first = first;
      call.count = count;
      call.from = from;
      StageRecord record = fill_stage(m, s, clock, scene.look, fogged);
      StagePart parts[2];
      const int part_count = stage_parts(d.over, m, stage, parts);
      for (int p = 0; p < part_count; ++p) {
        call.pipeline = pipe(parts[p].state);
        d.calls.push_back(call);
        record.over = parts[p].over;
        keep(record);
      }
    }
    if (!d.lights.empty() && !sprites && takes_moving_lights(m)) {
      stage_run_lights(d, view, pass, run, m, place, first, count, from, keep, pipe);
    }
    if (fog_pass && d.staged.size() < d.record_room) {
      MaterialDraw::Call call;
      call.pipeline = pipe(fog_state(m, d.over));
      call.first_picture = kFogPicture;
      call.first = first;
      call.count = count;
      call.from = from;
      d.calls.push_back(call);
      StageRecord cover = fill_fog_pass(m, scene.fogs[size_t(run.fog)], fog, clock);
      cover.over = own_light;
      keep(cover);
      ++d.fog_passes;
    }
  }
}

}  // namespace

namespace {
// The surfaces of the view's map in sight from `at`, kept in `marks` (empty: every one).
std::span<const uint8_t> sight_of_map(const MaterialView& view, const float at[3],
                                      std::vector<uint8_t>* marks) {
  marks->clear();
  if (view.sight != nullptr && !view.whole) {
    potentially_visible(*view.sight, leaf_at(*view.sight, at), marks, view.areas);
  }
  return *marks;
}
}  // namespace

bool material_portal(MaterialDraw& d, const MaterialView& view, PortalView* out) {
  const MaterialScene& scene = *d.scene;
  const SceneEye eye = eye_of(view);
  const std::span<const uint8_t> seen = sight_of_map(view, eye.at, &d.seen[0]);
  if (scene.portals.empty()) return false;
  float rows[4][4];
  eye_clip_rows(eye, view, far_from(scene, eye.at), rows);
  return portal_view(scene, view.portals, eye, rows, view.seconds, out, seen);
}

void show_video_frame(gpu::Device& device, MaterialDraw& d, uint32_t picture,
                      const ScenePicture& frame) {
  if (d.scene == nullptr || picture >= d.scene->pictures.size() || picture >= d.textures.size())
    return;
  const ScenePicture& kept = d.scene->pictures[picture];
  if (frame.levels.empty() || frame.width != kept.width || frame.height != kept.height) return;
  wgpu::TexelCopyTextureInfo to{};
  to.texture = d.textures[picture];
  wgpu::TexelCopyBufferLayout rows{};
  rows.bytesPerRow = frame.width * 4;
  rows.rowsPerImage = frame.height;
  const wgpu::Extent3D size{frame.width, frame.height, 1};
  device.queue.WriteTexture(&to, frame.levels[0].data(), frame.levels[0].size(), &rows, &size);
}

void prepare_material_draw(gpu::Device& device, MaterialDraw& d, const MaterialView& view) {
  const MaterialScene& scene = *d.scene;
  d.calls.clear();
  d.staged.clear();
  d.own_staged.clear();
  d.own_index_staged.clear();
  d.sky_faces_drawn = 0;
  d.fog_passes = 0;
  d.sprites_drawn = 0;
  d.meshes_drawn = 0;
  d.light_draws = 0;
  d.runs_listed = d.runs_hidden = d.faces_hidden = 0;
  d.portal_calls = 0;
  d.portal_drawn = -1;
  // The world's runs and each placed model's, then in drawing order: by the material's place,
  // a placed model before the world, an earlier model before a later one, then by fog.
  d.items.clear();
  d.places.clear();
  if (!d.model_runs.empty()) {
    for (const uint32_t r : d.model_runs[0]) {
      d.items.push_back({scene.runs[r].order * 2 + 2, 0.0f, ~0u, scene.runs[r].fog, r, -1, -1});
    }
  }
  for (size_t p = 0; p < view.models.size(); ++p) {
    const PlacedModel& placed = view.models[p];
    const Axes turned = axes_of(placed.pitch, placed.yaw, placed.roll);
    ScenePlace place;
    for (int k = 0; k < 3; ++k) {
      place.origin[k] = placed.origin[k];
      place.axis[0][k] = turned.forward[k];
      place.axis[1][k] = turned.left[k];
      place.axis[2][k] = turned.up[k];
    }
    d.places.push_back(place);
    if (placed.model == 0 || placed.model >= d.model_runs.size()) continue;
    for (const uint32_t r : d.model_runs[placed.model]) {
      d.items.push_back(
          {scene.runs[r].order * 2 + 2, 0.0f, uint32_t(p), scene.runs[r].fog, r, int32_t(p), -1});
    }
  }
  // A mesh that is not the map: after the runs that sort no later than its material, among
  // meshes by the sort, then the material, then the game's order.
  for (size_t i = 0; i < view.meshes.size() && i < d.mesh_room.meshes; ++i) {
    const PlacedMesh& mesh = view.meshes[i];
    if (mesh.material >= scene.materials.size()) continue;
    const float sort = scene.materials[mesh.material].material.sort;
    d.items.push_back({orders_up_to(scene, sort) * 2 + 1, sort, mesh.material, mesh.fog,
                       uint32_t(i), -1, int32_t(i)});
  }
  std::sort(d.items.begin(), d.items.end(),
            [](const MaterialDraw::Item& a, const MaterialDraw::Item& b) {
              return std::tie(a.order, a.sort, a.rank, a.fog, a.run) <
                     std::tie(b.order, b.sort, b.rank, b.fog, b.run);
            });

  // The view through a portal or a mirror first, then the frame's own over it. Over another
  // frame a view is looked through only when that frame drew it too (its rows are given).
  Pass own;
  own.eye = eye_of(view);
  PortalView seen;
  const bool found = material_portal(d, view, &seen);  // and the eye's own sight of the map
  const bool looks = found && (!d.over || view.portal_clip != nullptr);
  own.seen = d.seen[0];
  Pass first;
  if (looks) {
    first.eye = seen.eye;
    std::copy_n(seen.keep, 4, first.keep);
    first.mirrored = seen.mirrored;
    first.frame = 1;
    first.seen = sight_of_map(view, seen.sight_from, &d.seen[1]);
    first.through = own.through = int32_t(seen.portal);
  }
  // The frame's moving lights: the eye's own view walks the map first, then the view looked
  // through; both are drawn by what the surfaces hold after the two.
  d.lights.clear();
  d.light_turns[0].clear();
  d.light_turns[1].clear();
  if (d.light_room > 0 && view.sight != nullptr) {
    for (const MovingLight& light : view.lights) {
      if (light.radius > 0 && d.lights.size() < d.light_room) d.lights.push_back(light);
    }
  }
  if (!d.lights.empty()) {
    if (d.light_surfaces.empty()) d.light_surfaces = light_surfaces(*view.sight, scene);
    walk_lights(d, view, own, own.eye.at);
    if (looks) walk_lights(d, view, first, seen.sight_from);
  }
  if (looks) {
    stage_pass(device, d, view, first);
    d.portal_calls = uint32_t(d.calls.size());
    d.portal_drawn = int32_t(seen.portal);
  }
  stage_pass(device, d, view, own);
  if (!d.staged.empty()) {
    device.queue.WriteBuffer(d.records, 0, d.staged.data(), d.staged.size() * sizeof(StageRecord));
  }
  if (!d.own_staged.empty()) {
    device.queue.WriteBuffer(d.own_vertices, 0, d.own_staged.data(),
                             d.own_staged.size() * sizeof(SceneVertex));
  }
  if (!d.own_index_staged.empty()) {
    device.queue.WriteBuffer(d.own_indices, 0, d.own_index_staged.data(),
                             d.own_index_staged.size() * sizeof(uint32_t));
  }
}

namespace {
// The share of the depth what the eye holds is drawn in, at the near end: the world behind it
// keeps the rest, so the held weapon is always in front of what it would reach into.
constexpr float kHeldDepth = 0.3f;

// The calls [from, to) into `pass` (`width` by `height`), reading the frame block `frame`.
void encode_calls(gpu::Device& device, MaterialDraw& d, const gpu::PipelineSet& pipelines,
                  wgpu::RenderPassEncoder& pass, int frame, size_t from, size_t to, uint32_t width,
                  uint32_t height) {
  pass.SetBindGroup(0, d.frame_groups[frame]);
  uint32_t bound = ~0u;
  int buffers = -1;  // 0 the map's, 1 the frame's own, 2 the map's by the frame's indices
  bool held = false;
  for (size_t i = from; i < to; ++i) {
    const MaterialDraw::Call& call = d.calls[i];
    if (call.held != held) {
      // Over another frame the depth runs from 1 near to 0 far; the classic picture's the other
      // way.
      held = call.held;
      const float lo = !held ? 0 : d.over ? 1 - kHeldDepth : 0;
      const float hi = !held ? 1 : d.over ? 1 : kHeldDepth;
      pass.SetViewport(0, 0, float(width), float(height), lo, hi);
    }
    if (buffers != int(call.from)) {
      buffers = int(call.from);
      pass.SetVertexBuffer(0, call.from == 1 ? d.own_vertices : d.vertices);
      pass.SetIndexBuffer(call.from == 0 ? d.indices : d.own_indices, wgpu::IndexFormat::Uint32);
    }
    if (call.pipeline != bound) {
      pass.SetPipeline(pipelines.render(call.pipeline));
      bound = call.pipeline;
    }
    pass.SetBindGroup(1, pair_group(device, d, call.first_picture, call.second_picture));
    pass.DrawIndexed(call.count, 1, call.first, 0, uint32_t(i));
  }
}
}  // namespace

void encode_material_draw(gpu::Device& device, MaterialDraw& d, const gpu::PipelineSet& pipelines,
                          wgpu::CommandEncoder& encoder) {
  // Two views at most: the one through a portal, then the frame's own over it with the depth
  // started again (only the portal's surface, blended, lets the first show through).
  const size_t parts[3] = {0, d.portal_calls, d.calls.size()};
  for (int part = d.portal_calls != 0 ? 0 : 1; part < 2; ++part) {
    const bool over = part == 1 && d.portal_calls != 0;
    wgpu::RenderPassColorAttachment colour{};
    colour.view = d.colour.view;
    colour.loadOp = over ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
    colour.storeOp = wgpu::StoreOp::Store;
    colour.clearValue = {0, 0, 0, 1};
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = d.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 1.0f;
    wgpu::RenderPassDescriptor desc{};
    desc.label = part == 0 ? "material.portal" : "material";
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &colour;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = gpu::begin_render_pass(encoder, desc);
    encode_calls(device, d, pipelines, pass, part == 0 ? 1 : 0, parts[part], parts[part + 1],
                 d.width, d.height);
    pass.End();
  }
}

void encode_material_calls(gpu::Device& device, MaterialDraw& d, const gpu::PipelineSet& pipelines,
                           wgpu::RenderPassEncoder& pass, uint32_t width, uint32_t height) {
  encode_calls(device, d, pipelines, pass, 0, d.portal_calls, d.calls.size(), width, height);
}

void encode_material_calls(gpu::Device& device, MaterialDraw& d, const gpu::PipelineSet& pipelines,
                           wgpu::RenderPassEncoder& pass, uint32_t width, uint32_t height,
                           size_t from, size_t to) {
  encode_calls(device, d, pipelines, pass, 0, std::max(from, size_t(d.portal_calls)),
               std::min(to, d.calls.size()), width, height);
}

size_t first_under_call(const MaterialDraw& d) {
  for (size_t i = d.portal_calls; i < d.calls.size(); ++i)
    if (d.calls[i].under) return i;
  return d.calls.size();
}

void encode_material_portal_calls(gpu::Device& device, MaterialDraw& d,
                                  const gpu::PipelineSet& pipelines,
                                  wgpu::RenderPassEncoder& pass) {
  // Nothing the eye holds is seen through a portal: the pass keeps its whole depth.
  if (d.portal_calls != 0) encode_calls(device, d, pipelines, pass, 1, 0, d.portal_calls, 0, 0);
}

}  // namespace ge::brush::app
