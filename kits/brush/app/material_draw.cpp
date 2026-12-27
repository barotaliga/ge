// A 46 map drawn by its materials (material_draw.hpp): the scene's buffers and textures, a
// pipeline a state, the eye's clip rows, and a frame's draws encoded.
//
// ge:summary Draws a material scene on the GPU: textures, a pipeline a blend state, a draw a stage
// ge:keywords material draw material-draw quality-0 classic-picture pipeline blend-factor
// ge:keywords depth-bias cull sampler mip-nearest clip-rows display_frame
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_draw.hpp"

#include "brush/app/material_draw_internal.hpp"
#include "brush/app/material_surface.hpp"
#include "render/relight.hpp"

namespace ge::brush::app {

using namespace detail::material_draw;

namespace detail::material_draw {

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

uint32_t flat_fade(const MaterialDraw::State& state) {
  const auto src = Factor(std::get<0>(state)), dst = Factor(std::get<1>(state));
  const bool laid = src == Factor::unset || src == Factor::one || src == Factor::src_alpha;
  if (dst == Factor::one || (src == Factor::zero && dst == Factor::one_minus_src_colour)) return 3;
  if ((src == Factor::dst_colour && dst == Factor::zero) ||
      (src == Factor::zero && dst == Factor::src_colour))
    return 4;
  if (src == Factor::one && dst == Factor::one_minus_src_alpha) return 2;
  if (laid && (dst == Factor::unset || dst == Factor::zero || dst == Factor::one_minus_src_alpha))
    return 1;
  return 0;
}

// A moving light's draw over a material's surfaces: the blob times what is there added to it
// (or the blob alone added, or taken off what is there), where the stages drew.
MaterialDraw::State light_state(const Material& m, const MovingLight& light) {
  const LightBlend blend = light_blend(light);
  return {uint8_t(blend.src), uint8_t(blend.dst), false,
          uint8_t(2),         uint8_t(m.cull),    m.polygon_offset};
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
int stage_parts(bool over, const Material& m, const Stage& stage, StagePart out[kStageParts],
                bool mesh) {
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
  StagePart& last = out[count - 1];
  if (last.over == uint32_t(OverColour::light) && dimmed_after(m, int(&stage - &m.stages[0])))
    last.over = uint32_t(OverColour::light_to_dim);
  if (!held_after(m, int(&stage - &m.stages[0]))) return count;
  out[count].state = last.state;
  std::get<0>(out[count].state) = kLesser;
  std::get<1>(out[count].state) = kLesser;
  out[count].over = uint32_t(OverColour::hold);
  return count + 1;
}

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

}  // namespace detail::material_draw

namespace detail::material_draw {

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

MaterialDraw::State sky_state(MaterialDraw::State state) {
  std::get<2>(state) = false;
  return state;
}

MaterialDraw::State sun_state(MaterialDraw::State state) {
  std::get<2>(state) = false;
  std::get<3>(state) = 1;
  std::get<4>(state) = uint8_t(Cull::none);
  std::get<5>(state) = false;
  return state;
}

void stage_sun(MaterialDraw& d, const SceneMaterial& sky, const SunPlace& at) {
  const MaterialScene& scene = *d.scene;
  if (sky.sun < 0) return;
  const SceneMaterial& sm = scene.materials[size_t(sky.sun)];
  const Material& m = sm.material;
  if (d.staged.size() + records_of(sm, d.over) > d.record_room ||
      d.own_staged.size() + kSunVertices > d.own_vertex_room ||
      d.own_index_staged.size() + kSunIndices > d.own_index_room)
    return;
  double dir[3];
  sun_direction(sky.material.sun, dir);
  const auto base = uint32_t(d.own_staged.size());
  d.own_staged.resize(base + kSunVertices);
  sun_quad(at.eye, dir, at.away, &d.own_staged[base]);
  const auto first = uint32_t(d.own_index_staged.size());
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) d.own_index_staged.push_back(base + i);
  const SceneRun unlit;  // no lightmap page: a layer asking for one reads white
  const float seconds = material_seconds(m, at.seconds);
  for (int s = 0; s < m.drawn(); ++s) {
    const Stage& stage = m.stages[size_t(s)];
    MaterialDraw::Call call;
    call.first_picture = shown(scene, unlit, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
    call.second_picture = kWhitePicture;
    if (s == 0 && m.combine != Combine::none) {
      call.second_picture =
          shown(scene, unlit, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
    }
    call.first = first;
    call.count = kSunIndices;
    call.from = 1;
    StageRecord record = fill_stage(m, s, at.seconds, scene.look);
    record.at_far = 1;
    StagePart parts[kStageParts];
    const int count = stage_parts(d.over, m, stage, parts);
    for (int p = 0; p < count; ++p) {
      const MaterialDraw::State state = sun_state(parts[p].state);
      call.pipeline = d.pipelines.at(state);
      d.calls.push_back(call);
      record.over = parts[p].over;
      record.fog.flat = !stage_takes_fog(m, s) ? 0 : d.over ? flat_fade(state) : at.fog;
      place_record(at.eye, nullptr, &record);
      d.staged.push_back(record);
    }
  }
}

uint32_t add_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines, const MaterialDraw& draw,
                      const StageShader& shader, const MaterialDraw::State& state) {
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
  if (src == kLesser) {
    blend.color.operation = wgpu::BlendOperation::Min;
    blend.color.srcFactor = blend.color.dstFactor = wgpu::BlendFactor::One;
  }
  blend.alpha.srcFactor = wgpu::BlendFactor::Zero;
  blend.alpha.dstFactor = wgpu::BlendFactor::One;
  wgpu::ColorTargetState target{};
  target.format = draw.over ? draw.over_made.colour : draw.colour.format;
  target.blend = &blend;
  target.writeMask =
      wgpu::ColorWriteMask::Red | wgpu::ColorWriteMask::Green | wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = shader.module;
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
  const std::string label = std::string(!shader.label.empty() ? shader.label
                                        : draw.over           ? "material.over."
                                                              : "material.") +
                            std::to_string(src) + "." + std::to_string(dst) +
                            (depth_write ? ".w" : ".-") + std::to_string(depth_test) +
                            std::to_string(cull) + (offset ? ".o" : "");
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.layout = shader.layout ? shader.layout
                              : r::make_pipeline_layout(device, "material",
                                                        {draw.frame_layout, draw.pair_layout});
  desc.vertex.module = shader.module;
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

}  // namespace detail::material_draw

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
  if (view.shift_y != 0)
    for (int k = 0; k < 4; ++k) rows[1][k] += view.shift_y * rows[3][k];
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

namespace detail::material_draw {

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
  const size_t stages = size_t(m.material.drawn()) * (over ? 2 : 1) + (over ? 1 : 0);
  return (stages + 1) * (m.material.sky ? 5 : 1) + (m.sky_box ? 6 : 0);
}

size_t records_of_view(const MaterialScene& scene, const MeshRoom& meshes, bool over) {
  // A record a drawn stage of every run and one for its fog, and six more for a sky's box.
  size_t most = 1;
  for (const SceneMaterial& m : scene.materials)
    if (m.sun >= 0) most += records_of(scene.materials[size_t(m.sun)], over);
  for (const SceneRun& run : scene.runs) most += records_of(scene.materials[run.material], over);
  // And the meshes that are not the map, each drawn by any material the scene holds but a sky's,
  // which no mesh is drawn by (`stage_mesh`).
  size_t widest = 0;
  for (const SceneMaterial& m : scene.materials)
    if (!m.material.sky) widest = std::max(widest, records_of(m, over));
  most += size_t(meshes.meshes) * widest;
  // And the runs a swap draws by another material (`MaterialView::swaps`): the widest of those
  // added for the map's swaps, as many runs as the scene has.
  size_t widest_added = 0;
  for (const auto& [name, row] : scene.entity_materials)
    widest_added = std::max(widest_added, records_of(scene.materials[row], over));
  if (widest_added > 0)
    most += std::min<size_t>(scene.runs.size(), kSwappedRunsRoom) * widest_added;
  // The lights that move: a draw a light a run it reaches, some sixty runs a light (one laid
  // twice over takes the room of two).
  if (!over) most += size_t(std::min<uint32_t>(meshes.lights, uint32_t(kMostMovingLights))) * 64;
  if (over) most += scene.portals.size();  // their windows
  return most;
}

uint64_t records_held(uint64_t each, uint32_t views, uint64_t most_bytes) {
  // Every mesh by the widest material is far over what a frame comes to, so a device that binds
  // less than that much at once gets what it can bind; past it a frame leaves draws out.
  return std::max<uint64_t>(std::min(each * views, most_bytes / sizeof(StageRecord)), 1);
}

}  // namespace detail::material_draw

namespace detail::material_draw {

void make_view_room(gpu::Device& device, MaterialDraw& d, uint32_t views) {
  const auto room = [&](const char* name, uint64_t held, size_t stride, wgpu::BufferUsage use,
                        wgpu::Buffer& into) {
    into = r::make_buffer(device, name, held * stride, use);
    return held;
  };
  using enum wgpu::BufferUsage;
  d.views_room = views;
  const uint64_t held =
      records_held(d.view_records, views, device.limits.maxStorageBufferBindingSize);
  d.record_room = uint32_t(room("material.records", held, sizeof(StageRecord), Storage, d.records));
  d.own_vertex_room = room("material.own.vertices", d.view_vertices * views, sizeof(SceneVertex),
                           Vertex, d.own_vertices);
  d.own_index_room =
      room("material.own.indices", d.view_indices * views, sizeof(uint32_t), Index, d.own_indices);
}

// The frame's groups, a view each. The classic picture reads no white: the scene's own white
// picture stands there; nor any frame under it: the white again. Over another frame, the frame
// under it once read; the view through a portal reads none (the 1 x 1 white).
void make_frame_groups(gpu::Device& device, MaterialDraw& d) {
  const wgpu::TextureView white = d.over ? d.over_made.white : d.views[kWhitePicture];
  for (int v = 0; v < 3; ++v) {
    const bool reads = v != 1 && d.under_width != 0;
    d.frame_groups[v] =
        r::make_group(device, "material.frame", d.frame_layout,
                      {d.frames[v], d.records, white, reads ? d.under_view : white, d.morph.frames,
                       d.fog_view ? d.fog_view : d.fog_none_view, d.fog_sampler, d.noise});
  }
}

}  // namespace detail::material_draw

void material_fog_volume(gpu::Device& device, MaterialDraw& d, const wgpu::TextureView& volume) {
  if (d.fog_view.Get() == volume.Get()) return;
  d.fog_view = volume;
  make_frame_groups(device, d);
}

void material_living_fog(gpu::Device& device, MaterialDraw& d, const r::FrameUniforms& frame) {
  if (!d.over || !d.fog_view || !(frame.fog[3] > 0)) return;
  const float living[4] = {frame.fog[1], frame.fog[2], frame.fog[3] * float(kUnitM),
                           frame.flat_fog[1][3]};
  device.queue.WriteBuffer(d.frames[0], offsetof(GpuFrame, living), living, sizeof living);
}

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
  d.noise =
      r::make_buffer(device, "material.noise", sizeof(LatticeNoise), wgpu::BufferUsage::Uniform);
  device.queue.WriteBuffer(d.noise, 0, &lattice_noise(), sizeof(LatticeNoise));
  // A scene with a portal draws two views a frame: everything a frame stages has room for both.
  const uint32_t views = scene.portals.empty() ? 1 : 2;
  d.model_runs.clear();
  for (size_t r = 0; r < scene.runs.size(); ++r) {
    const SceneRun& run = scene.runs[r];
    if (d.model_runs.size() <= run.model) d.model_runs.resize(size_t(run.model) + 1);
    d.model_runs[run.model].push_back(uint32_t(r));
  }
  d.light_room = d.over ? 0 : std::min<uint32_t>(meshes.lights, uint32_t(kMostMovingLights));
  d.view_records = records_of_view(scene, meshes, d.over);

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
  d.frame_layout =
      r::make_layout(device, "material.frame",
                     {Slot::uniform, Slot::storage_read, Slot::texture, Slot::texture,
                      Slot::storage_read, Slot::texture_3d, Slot::sampler, Slot::uniform},
                     wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  {
    wgpu::TextureDescriptor none{};
    none.label = "material.fog_none";
    none.usage = wgpu::TextureUsage::TextureBinding;
    none.dimension = wgpu::TextureDimension::e3D;
    none.size = {1, 1, 1};
    none.format = wgpu::TextureFormat::RGBA8Unorm;
    d.fog_none = device.device.CreateTexture(&none);
    d.fog_none_view = d.fog_none.CreateView();
    wgpu::SamplerDescriptor s{};
    s.magFilter = s.minFilter = wgpu::FilterMode::Linear;
    s.addressModeU = s.addressModeV = s.addressModeW = wgpu::AddressMode::ClampToEdge;
    d.fog_sampler = device.device.CreateSampler(&s);
  }
  d.pair_layout = r::make_layout(device, "material.pair",
                                 {Slot::texture, Slot::sampler, Slot::texture, Slot::sampler},
                                 wgpu::ShaderStage::Fragment);
  send_morphs(device, scene.morphs, d.morph);

  std::vector<std::string_view> features;
  if (d.over && wears_surfaces(scene)) features.push_back("surface");
  // What these two reach alone: the living light's half needs a group this one does not bind.
  static constexpr std::array<std::string_view, 2> kEntries = {"vs_main", "fs_main"};
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material, {features, kEntries}, "material");
  const auto need = [&](const MaterialDraw::State& state) {
    // A mirror's view draws the same state with the other face culled.
    for (const MaterialDraw::State& one : {state, flipped(state)}) {
      if (d.pipelines.find(one) == d.pipelines.end() && (one == state || views == 2)) {
        d.pipelines.emplace(one, add_pipeline(device, pipelines, d, {module, {}, {}}, one));
      }
    }
  };
  for (const SceneMaterial& m : scene.materials) {
    for (int s = 0; s < m.material.drawn(); ++s) {
      StagePart parts[kStageParts];
      const Stage& stage = m.material.stages[size_t(s)];
      const int count = stage_parts(d.over, m.material, stage, parts);
      for (int p = 0; p < count; ++p)
        need(m.material.sky ? sky_state(parts[p].state) : parts[p].state);
      if (d.over) {  // and as a mesh's
        stage_parts(true, m.material, stage, parts, true);
        need(parts[0].state);
      }
    }
    if (m.sky_box) need(kSkyBoxState);
    if (m.sun >= 0) {
      const Material& sun = scene.materials[size_t(m.sun)].material;
      for (int s = 0; s < sun.drawn(); ++s) {
        StagePart parts[kStageParts];
        const int count = stage_parts(d.over, sun, sun.stages[size_t(s)], parts);
        for (int p = 0; p < count; ++p) need(sun_state(parts[p].state));
      }
    }
    if (d.light_room > 0 && takes_moving_lights(m.material)) {
      need(light_state(m.material, {}));
      need(light_state(m.material, {.additive = true}));
      need(light_state(m.material, {.darkens = true}));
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
  d.view_vertices = uint64_t(std::max(d.sky_room, 1u)) * kSkyRunVertices +
                    uint64_t(d.sprite_room) * 4 + kSunVertices + meshes.vertices;
  // Any run may be drawn by indices of its own: what of it is in sight, its patches thinned.
  uint64_t thinned_room = 0;
  for (const SceneRun& run : scene.runs) thinned_room += run.count;
  // And once more for the surfaces the moving lights are drawn over.
  const uint64_t lit_room = d.light_room > 0 ? thinned_room : 0;
  d.view_indices = uint64_t(std::max(d.sky_room, 1u)) * kSkyRunIndices +
                   uint64_t(d.sprite_room) * 6 + kSunIndices + thinned_room + lit_room +
                   meshes.indices;
  make_view_room(device, d, views);
  make_frame_groups(device, d);
  create_material_lines(device, pipelines, d.lines, d.over ? d.over_made.colour : d.colour.format,
                        d.over ? d.over_made.depth : kDepth);
  if (meshes.casts && !d.over)
    create_cast_shadows(device, pipelines, d.cast, d.colour.format, kDepth);
  create_material_sheet(device, pipelines, d.sheet, d.over ? d.over_made.colour : d.colour.format,
                        d.over ? d.over_made.depth : kDepth, d.pair_layout);
}

namespace detail::material_draw {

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
  if (d.living.light != nullptr) {  // read by the living light's pipelines alone
    pass.SetBindGroup(2, d.living.none_group);
    pass.SetBindGroup(3, d.living.light->group);
  }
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
      if (call.from == 3) {
        pass.SetVertexBuffer(0, d.morph.vertices);
        pass.SetIndexBuffer(d.morph.indices, wgpu::IndexFormat::Uint32);
      } else {
        pass.SetVertexBuffer(0, call.from == 1 ? d.own_vertices : d.vertices);
        pass.SetIndexBuffer(call.from == 0 ? d.indices : d.own_indices, wgpu::IndexFormat::Uint32);
      }
    }
    if (call.pipeline != bound) {
      pass.SetPipeline(pipelines.render(call.pipeline));
      bound = call.pipeline;
    }
    pass.SetBindGroup(1, pair_group(device, d, call.first_picture, call.second_picture));
    pass.DrawIndexed(call.count, 1, call.first, int32_t(call.base), uint32_t(i));
  }
  // The frame shown as it is made, over all of its own.
  if (frame != 0 || to != d.calls.size()) return;
  encode_material_lines(d.lines, pipelines, pass);
  // And every picture as a sheet in its place.
  if (d.sheet.count == 0) return;
  encode_material_sheet(d.sheet, pipelines, pass, [&](uint32_t picture) -> const wgpu::BindGroup& {
    return pair_group(device, d, picture, picture);
  });
}

}  // namespace detail::material_draw

void encode_material_draw(gpu::Device& device, MaterialDraw& d, const gpu::PipelineSet& pipelines,
                          wgpu::CommandEncoder& encoder) {
  // Three views at most: the sky scene's, the one through a portal, then the frame's own over
  // them, each with the depth started again (the sky's place shows the first, only the portal's
  // surface, blended, the second).
  struct Part {
    const char* label;
    int frame;
    size_t from, to;
  };
  const Part parts[3] = {{"material.sky_scene", 2, 0, d.scene_calls},
                         {"material.portal", 1, d.scene_calls, d.portal_calls},
                         {"material", 0, d.portal_calls, d.calls.size()}};
  bool over = false;  // a view is drawn already
  for (const Part& part : parts) {
    if (part.from == part.to && part.frame != 0) continue;
    wgpu::RenderPassColorAttachment colour{};
    colour.view = d.colour.view;
    colour.loadOp = over ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
    colour.storeOp = wgpu::StoreOp::Store;
    colour.clearValue = {d.clear[0], d.clear[1], d.clear[2], 1};
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = d.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 1.0f;
    wgpu::RenderPassDescriptor desc{};
    desc.label = part.label;
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &colour;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = gpu::begin_render_pass(encoder, desc);
    encode_calls(device, d, pipelines, pass, part.frame, part.from, part.to, d.width, d.height);
    pass.End();
    if (part.frame != 2)
      encode_cast_shadows(device, d.cast, pipelines, encoder, uint32_t(part.frame), d.colour,
                          d.depth_view);
    over = true;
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

size_t first_under_call(const MaterialDraw& d, size_t from, size_t to) {
  for (size_t i = from; i < to; ++i)
    if (d.calls[i].under) return i;
  return to;
}

void encode_material_portal_calls(gpu::Device& device, MaterialDraw& d,
                                  const gpu::PipelineSet& pipelines,
                                  wgpu::RenderPassEncoder& pass) {
  // Nothing the eye holds is seen through a portal: the pass keeps its whole depth.
  if (d.portal_calls > d.scene_calls)
    encode_calls(device, d, pipelines, pass, 1, d.scene_calls, d.portal_calls, 0, 0);
}

void encode_material_scene_calls(gpu::Device& device, MaterialDraw& d,
                                 const gpu::PipelineSet& pipelines, wgpu::RenderPassEncoder& pass,
                                 size_t from, size_t to) {
  if (from < to) encode_calls(device, d, pipelines, pass, 2, from, to, 0, 0);
}

}  // namespace ge::brush::app
