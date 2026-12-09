// The BSP renderer (bsp_draw.hpp): the map's buffers and atlases, its pipelines (a set a look), the
// lights picked each frame and the shadow cameras over them.
//
// ge:summary The BSP renderer: buffers, atlases, pipelines, the lights a frame and their shadows
// ge:keywords bsp brush render renderer classic v2 point-light cube-shadow sun-shadow lava-light
// ge:skill brush render
#include "brush/app/bsp_draw.hpp"
#include "brush/app/sky_box.hpp"
#include "brush/srgb.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/bsp.wgsl.hpp"
#include "brush/app/bsp_fix.wgsl.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/bsp_shadow.wgsl.hpp"
#include "render/room_probe.hpp"
#include "render/sky.hpp"
#include "render/view.hpp"
#include "water/glow.hpp"

namespace ge::brush::app {

namespace r = ge::render;

namespace {

// How far round a point's way from a light the soft shadow's taps reach, radians: bsp.wgsl's
// soft_shadow keeps its search and its penumbra within 0.15 of the way's tangent (atan 0.149), and
// a tap reads the nearest texel of a face 384 a side (half a texel's diagonal, 0.004); kept wide.
constexpr double kSearchWiden = 0.16;

// Whether this renderer draws kind `k`'s faces (v2 leaves the liquids to the engine's passes
// unless their warped faces are asked for).
bool drawn_here(const Options& o, Kind k) {
  if (o.mode != Mode::v2) return true;
  return !((k == kWater && !o.warped_water) || (k == kSlime && !o.warped_slime) ||
           (k == kLava && !o.warped_lava));
}

// How opaque kind `k`'s faces are (1: not a liquid).
double alpha_of(const Options& o, Kind k) {
  switch (k) {
    case kWater:
    case kWarp:
      return o.liquid_alpha[0];
    case kSlime:
      return o.liquid_alpha[1];
    case kLava:
      return o.liquid_alpha[2];
    case kTele:
      return o.liquid_alpha[3];
    case kGlass:  // a window, as its map marks it (Texture::alpha)
    case kWarpGlass:
      return 2.0 / 3;
    case kGlassThin:
    case kWarpGlassThin:
      return 1.0 / 3;
    default:
      return 1;
  }
}

// Whether kind `k` is drawn see-through (or not at all, at 0 and under) rather than with the world.
bool see_through(const Options& o, Kind k) { return alpha_of(o, k) < 1; }

// Whether kind `k`'s faces are each at its own opacity (Options::face_alpha): drawn in both
// passes, each face in the one its opacity picks.
bool own_alpha(const Options& o, Kind k) {
  return o.face_alpha && o.mode == Mode::classic && k != kGlass && k != kGlassThin &&
         alpha_of(o, k) == 1;
}

// Whether any liquid drawn here is see-through (the visibility then cannot hide what lies past it).
bool see_through_any(const Options& o) {
  for (Kind k : {kWarp, kTele, kWater, kSlime, kLava})
    if (drawn_here(o, k) && (see_through(o, k) || own_alpha(o, k))) return true;
  return false;
}

// Whether the see-through pass runs: a see-through liquid, or a map with windows (kGlass) or
// see-through warped faces (kWarpGlass).
bool see_through_pass(const BspDraw& d);

// Whether the see-through faces blend in the display's values over a copy of the frame (the
// classic mode, as the originals' renderers blended), not by the target's blend in linear light.
bool display_blend(const BspDraw& d) {
  return d.options.mode == Mode::classic && d.scene_group && see_through_pass(d);
}

bool see_through_pass(const BspDraw& d) {
  if (see_through_any(d.options)) return true;
  for (Kind k : {kGlass, kGlassThin, kWarpGlass, kWarpGlassThin})
    if (d.range[k][1] > 0) return true;
  return false;
}

wgpu::Texture depth_array(gpu::Device& device, std::string_view label, uint32_t size,
                          uint32_t layers, wgpu::TextureFormat format = r::kDepthFormat) {
  wgpu::TextureDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.size = {size, size, layers};
  desc.format = format;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  return device.device.CreateTexture(&desc);
}

wgpu::TextureView layer_view(const wgpu::Texture& t, uint32_t k) {
  wgpu::TextureViewDescriptor desc{};
  desc.dimension = wgpu::TextureViewDimension::e2D;
  desc.baseArrayLayer = k;
  desc.arrayLayerCount = 1;
  return t.CreateView(&desc);
}

// All the layers to sample: the depth alone (a depth and stencil map's stencil is the drawing's).
wgpu::TextureView array_view(const wgpu::Texture& t, uint32_t layers) {
  wgpu::TextureViewDescriptor desc{};
  desc.dimension = wgpu::TextureViewDimension::e2DArray;
  desc.arrayLayerCount = layers;
  desc.aspect = wgpu::TextureAspect::DepthOnly;
  return t.CreateView(&desc);
}

void upload(gpu::Device& device, const wgpu::Texture& t, const Atlas& a) {
  for (uint32_t k = 0; k < a.mips; ++k) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = t;
    dst.mipLevel = k;
    wgpu::TexelCopyBufferLayout layout{};
    const uint32_t w = a.width >> k, h = a.height >> k;
    layout.bytesPerRow = uint32_t(a.levels[k].size() / std::max(h, 1u));  // 4 bytes a texel, or 1
    layout.rowsPerImage = h;
    const wgpu::Extent3D size{w, h, 1};
    device.queue.WriteTexture(&dst, a.levels[k].data(), a.levels[k].size(), &layout, &size);
  }
}

void set4(float out[4], double a, double b, double c, double d) {
  out[0] = float(a);
  out[1] = float(b);
  out[2] = float(c);
  out[3] = float(d);
}

// An orthographic camera looking along `dir` (unit) at `centre`, `half` m across, `depth` m deep.
GpuJob ortho_job(const double dir[3], const double centre[3], double half, double depth) {
  const double ref[3] = {0, std::fabs(dir[1]) < 0.99 ? 1.0 : 0.0,
                         std::fabs(dir[1]) < 0.99 ? 0.0 : 1.0};
  double x[3] = {ref[1] * dir[2] - ref[2] * dir[1], ref[2] * dir[0] - ref[0] * dir[2],
                 ref[0] * dir[1] - ref[1] * dir[0]};
  const double l = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
  for (double& c : x) c /= l;
  const double y[3] = {dir[1] * x[2] - dir[2] * x[1], dir[2] * x[0] - dir[0] * x[2],
                       dir[0] * x[1] - dir[1] * x[0]};
  GpuJob j{};
  set4(j.o, centre[0], centre[1], centre[2], half);
  set4(j.x, x[0], x[1], x[2], 0);
  set4(j.y, y[0], y[1], y[2], 0);
  set4(j.z, dir[0], dir[1], dir[2], 0);
  set4(j.info, 1, depth, 0, 0);
  return j;
}

}  // namespace

std::string_view world_shader() { return wgsl::bsp; }

std::span<const WorldEntry> world_entries() {
  static constexpr WorldEntry kEntries[] = {
      {"bsp.draw.lit", "vs_modern", "fs_lit", WorldLook::lit, false},
      {"bsp.draw", "vs_modern", "fs_modern", WorldLook::modern, false},
      {"bsp.draw.liquids", "vs_modern", "fs_over_modern", WorldLook::modern, true},
      {"bsp.draw.gl", "vs_gl", "fs_gl", WorldLook::gl, false},
      {"bsp.draw.liquids.gl", "vs_gl", "fs_over_gl", WorldLook::gl, true},
      {"bsp.draw.soft", "vs_soft", "fs_soft", WorldLook::soft, false},
      {"bsp.draw.liquids.soft", "vs_soft", "fs_over_soft", WorldLook::soft, true},
  };
  return kEntries;
}

bool soft_scene(const Scene& scene) {
  return !scene.palette_indices.levels.empty() && !scene.colormap.levels.empty();
}

WorldLook world_look(const BspDraw& d) {
  const GpuBsp& u = d.staged;
  if (u.info[0] > 0.5f) {
    // Lit in real time (`info.y` 1 exactly: neither the lightmaps nor the rebake) with no weather.
    return u.info[1] == 1.0f && u.weather[0] < 0.5f ? WorldLook::lit : WorldLook::modern;
  }
  return u.soft[0] > 0.5f ? WorldLook::soft : WorldLook::gl;
}

namespace {

// The sets a scene's load can make of the ones asked for: the software look's only where the
// scene holds its data, the GL look's in its place where not.
uint32_t sets_of(uint32_t looks, const Scene& scene) {
  if ((looks & kLooksSoft) != 0 && !soft_scene(scene)) looks = (looks & ~kLooksSoft) | kLooksGl;
  return looks & kLooksAll;
}

struct LookSet {
  uint32_t bit;
  const char* module;  // the label of the set's cut of the shader
  const char* name;    // in a line an agent reads
};
constexpr LookSet kLookSets[] = {
    {kLooksModern, "bsp.modern", "modern"},
    {kLooksGl, "bsp.gl", "GL"},
    {kLooksSoft, "bsp.soft", "software"},
};
// The software look's face numbers (bsp.wgsl's fs_ids and fs_ids_over), its set's other two.
constexpr const char* kIdsEntry = "fs_ids";
constexpr const char* kIdsOverEntry = "fs_ids_over";

}  // namespace

uint32_t looks_of(WorldLook look) {
  if (look == WorldLook::gl) return kLooksGl;
  return look == WorldLook::soft ? kLooksSoft : kLooksModern;
}

uint32_t looks_for(const Options& options, const Scene& scene) {
  if (options.mode == Mode::v2) return kLooksModern;
  return options.software && soft_scene(scene) ? kLooksSoft : kLooksGl;
}

bool world_looks_made(const BspDraw& d, uint32_t looks) {
  const uint32_t asked = d.scene != nullptr ? sets_of(looks, *d.scene) : looks & kLooksAll;
  return (asked & ~d.looks_made) == 0;
}

bool world_look_made(const BspDraw& d) {
  const uint32_t set = looks_of(world_look(d));
  if ((d.looks_made & set) != 0) return true;
  if ((d.looks_missed & set) == 0) {
    d.looks_missed |= set;
    std::string name;
    for (const LookSet& k : kLookSets)
      if (k.bit == set) name = k.name;
    core::output::error(
        "bsp: a frame is staged for the " + name +
        " look, whose pipelines this load did not make, so the world is not drawn; next: "
        "ask create_bsp for the look in force (looks_for), or add it as a load step "
        "(add_world_looks between gpu::begin_load and gpu::end_load); skill: brush.");
  }
  return false;
}

void add_world_looks(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& d, uint32_t looks) {
  if (d.scene == nullptr) return;
  const uint32_t add = sets_of(looks, *d.scene) & ~d.looks_made;
  if (add == 0) return;
  // What every one of the world's pipelines shares: the vertex's nine fields, the frame's group
  // and the map's, the depth written nearer-wins.
  constexpr struct {
    uint64_t offset;
    wgpu::VertexFormat format;
  } kFields[] = {
      {0, wgpu::VertexFormat::Float32x3},  {12, wgpu::VertexFormat::Float32x2},
      {20, wgpu::VertexFormat::Float32x2}, {28, wgpu::VertexFormat::Float32x3},
      {40, wgpu::VertexFormat::Float32x4}, {56, wgpu::VertexFormat::Uint32},
      {64, wgpu::VertexFormat::Float32x2}, {72, wgpu::VertexFormat::Uint32},
      {76, wgpu::VertexFormat::Uint32},
  };
  wgpu::VertexAttribute attrs[std::size(kFields)] = {};
  for (uint32_t i = 0; i < std::size(kFields); ++i) {
    attrs[i].shaderLocation = i;
    attrs[i].offset = kFields[i].offset;
    attrs[i].format = kFields[i].format;
  }
  wgpu::VertexBufferLayout vbl{};
  vbl.arrayStride = sizeof(DrawVertex);
  vbl.attributeCount = std::size(kFields);
  vbl.attributes = attrs;
  const wgpu::PipelineLayout layout = r::make_pipeline_layout(
      device, "bsp.draw", {r::frame_layout(device, r::kFrameGround), d.layout});
  wgpu::DepthStencilState depth{};
  depth.format = r::kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;

  for (const LookSet& set : kLookSets) {
    if ((add & set.bit) == 0) continue;
    // The set's module: the shader's text pruned to what the set's entries reach, so the GPU's
    // compiler is handed this look's code and no other's.
    std::vector<std::string_view> entries;
    const auto reach = [&entries](std::string_view entry) {
      if (std::find(entries.begin(), entries.end(), entry) == entries.end())
        entries.push_back(entry);
    };
    for (const WorldEntry& e : world_entries()) {
      if (looks_of(e.look) != set.bit) continue;
      reach(e.vertex);
      reach(e.fragment);
    }
    if (set.bit == kLooksSoft) {
      reach(kIdsEntry);
      reach(kIdsOverEntry);
    }
    const wgpu::ShaderModule module =
        gpu::create_shader(device, wgsl::bsp, gpu::ShaderCut{{}, entries}, set.module);
    wgpu::RenderPipelineDescriptor desc{};
    desc.layout = layout;
    desc.vertex.module = module;
    desc.vertex.bufferCount = 1;
    desc.vertex.buffers = &vbl;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    // One pipeline: the one another world on this set made under the label, else made now.
    const auto pipeline = [&](const char* label, const char* vertex, const char* fragment,
                              std::span<const wgpu::ColorTargetState> targets,
                              const wgpu::DepthStencilState& pass_depth) {
      const uint32_t have = pipelines.find(label);
      if (have != gpu::PipelineSet::kNone) return have;
      wgpu::FragmentState stage{};
      stage.module = module;
      stage.entryPoint = fragment;
      stage.targetCount = targets.size();
      stage.targets = targets.data();
      wgpu::RenderPipelineDescriptor one = desc;
      one.label = label;
      one.vertex.entryPoint = vertex;
      one.depthStencil = &pass_depth;
      one.fragment = &stage;
      return pipelines.add_render(device, one);
    };
    // The look's pass, and its see-through pass (`over`: blended over the world by the faces'
    // alpha, the depth tested and kept, the motion and the mask left as the world wrote them).
    for (const WorldEntry& e : world_entries()) {
      if (looks_of(e.look) != set.bit) continue;
      wgpu::ColorTargetState colours[3] = {};
      colours[0].format = r::kHdrFormat;
      colours[1].format = r::kMotionFormat;
      colours[2].format = wgpu::TextureFormat::R8Unorm;
      wgpu::BlendState blend{};
      blend.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
      blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
      blend.alpha.srcFactor = wgpu::BlendFactor::Zero;
      blend.alpha.dstFactor = wgpu::BlendFactor::One;
      wgpu::DepthStencilState pass_depth = depth;
      if (e.over) {
        colours[0].blend = &blend;
        colours[1].writeMask = wgpu::ColorWriteMask::None;
        colours[2].writeMask = wgpu::ColorWriteMask::None;
        pass_depth.depthWriteEnabled = false;
      }
      (e.over ? d.p_liquid : d.p_draw)[size_t(e.look)] =
          pipeline(e.label, e.vertex, e.fragment, colours, pass_depth);
    }
    if (set.bit != kLooksSoft) continue;
    // The software look's face numbers: the same faces, a number a pixel; then the see-through
    // faces' numbers with no depth test, the depth left as it is.
    wgpu::ColorTargetState id_target{};
    id_target.format = kFaceIdFormat;
    d.p_ids = pipeline("bsp.ids", "vs_soft", kIdsEntry, {&id_target, 1}, depth);
    wgpu::DepthStencilState over_depth = depth;
    over_depth.depthWriteEnabled = wgpu::OptionalBool::False;
    over_depth.depthCompare = wgpu::CompareFunction::Always;
    d.p_ids_over = pipeline("bsp.ids.over", "vs_soft", kIdsOverEntry, {&id_target, 1}, over_depth);
  }
  d.looks_made |= add;
  // A lit frame's see-through faces are drawn as painted: the modern look's pass. A scene with
  // no software look is never staged for it; its slots are the GL look's.
  d.p_liquid[size_t(WorldLook::lit)] = d.p_liquid[size_t(WorldLook::modern)];
  if (!soft_scene(*d.scene)) {
    d.p_draw[size_t(WorldLook::soft)] = d.p_draw[size_t(WorldLook::gl)];
    d.p_liquid[size_t(WorldLook::soft)] = d.p_liquid[size_t(WorldLook::gl)];
  }
}

bool parse_mode(std::string_view word, Mode* out) {
  if (word == "classic")
    *out = Mode::classic;
  else if (word == "v2")
    *out = Mode::v2;
  else
    return false;
  return true;
}

namespace {

// A grid of lights over each pool of `kind`'s top, each its share of a glow of `rgb` cd/m^2.
std::vector<PointLight> pool_lights(const Scene& scene, Kind kind, const double rgb[3]) {
  std::vector<PointLight> out;
  for (const LiquidPatch& p : scene.liquids) {
    if (p.kind != kind) continue;
    const double w = p.box[2] - p.box[0], d = p.box[3] - p.box[1];
    // A light every 2.5 m or so, at most 64 a pool.
    double step = 2.5;
    while ((std::floor(w / step) + 1) * (std::floor(d / step) + 1) > 64) step *= 1.25;
    const int nx = std::max(1, int(w / step)), nz = std::max(1, int(d / step));
    const double cell = (w / nx) * (d / nz) * std::min(1.0, p.area / std::max(w * d, 1e-6));
    for (int i = 0; i < nx; ++i) {
      for (int j = 0; j < nz; ++j) {
        PointLight l;
        l.pos[0] = p.box[0] + (i + 0.5) * w / nx;
        l.pos[1] = p.level + 0.25;
        l.pos[2] = p.box[1] + (j + 0.5) * d / nz;
        l.physical = true;
        // A flat glowing patch seen from the side: half its normal intensity, on average.
        l.value = 0.5 * cell;
        l.reach = 14;
        for (int k = 0; k < 3; ++k) l.colour[k] = rgb[k];
        l.flicker = Flicker::steady;
        out.push_back(l);
      }
    }
  }
  return out;
}

}  // namespace

std::vector<PointLight> lava_lights(const Scene& scene, double core_c, double cover) {
  // The pool's mean glow: the open melt's share at the core, the crust's at a dull red.
  const water::Glow melt = water::glow_of(core_c + 273.15, 0.9);
  const water::Glow crust = water::glow_of(core_c - 380 + 273.15, 0.9);
  const double m[3] = {melt.colour.r, melt.colour.g, melt.colour.b};
  const double c[3] = {crust.colour.r, crust.colour.g, crust.colour.b};
  double rgb[3];
  for (int k = 0; k < 3; ++k) {
    rgb[k] = (1 - cover) * melt.luminance * m[k] + cover * crust.luminance * c[k];
  }
  return pool_lights(scene, kLava, rgb);
}

std::vector<PointLight> slime_lights(const Scene& scene, double luminance) {
  // A sickly green, its luminance carried by the green.
  const double rgb[3] = {0.35 * luminance, 1.2 * luminance, 0.25 * luminance};
  return pool_lights(scene, kSlime, rgb);
}

std::vector<PointLight> portal_lights(const Scene& scene) {
  std::vector<PointLight> out;
  uint32_t seed = 0x5eed7e1eu;
  for (const Portal& p : scene.portals) {
    PointLight l;
    for (int k = 0; k < 3; ++k) l.pos[k] = p.centre[k] + 0.8 * p.normal[k];
    // A classic light's value by the panel's size: a bright lamp's for a doorway's teleporter.
    l.value = std::clamp(100 * p.area, 200.0, 450.0);
    l.reach = 9;
    l.colour[0] = 0.8;
    l.colour[1] = 0.82;
    l.colour[2] = 1.0;
    l.flicker = Flicker::pulse;
    // Its source is the panel glowing in plain sight: a figure in its way throws a shadow.
    l.seen = true;
    l.seed = seed;
    seed = seed * 1664525u + 1013904223u;
    out.push_back(l);
  }
  return out;
}

namespace {

// `v` turned by the quaternion `q` (x y z w).
void turn_by(const float q[4], double v[3]) {
  const double x = q[0], y = q[1], z = q[2], w = q[3];
  const double tx = 2 * (y * v[2] - z * v[1]), ty = 2 * (z * v[0] - x * v[2]),
               tz = 2 * (x * v[1] - y * v[0]);
  const double r[3] = {v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz),
                       v[2] + w * tz + (x * ty - y * tx)};
  for (int k = 0; k < 3; ++k) v[k] = r[k];
}

}  // namespace

void soft_face_mips(BspDraw& d, const r::FrameView& view, const Options& o) {
  const Scene& s = *d.scene;
  const double w = o.software_view[0], h = o.software_view[1];
  const r::CameraMatrices cm = r::camera_matrices(view, w / h);
  double fwd[3];
  r::look_dir(view.heading, view.pitch, fwd);
  // The pixels a map unit spans at a depth of one unit (the view's vertical scale; its pixels are
  // square).
  const double scale_px = 0.5 * h / std::tan(0.5 * view.fov_y);
  for (uint32_t& word : d.soft_mip_words) word &= ~3u;  // the face's number stays
  std::vector<std::array<double, 3>> poly, next;
  for (const auto& [first, end, face] : d.soft_faces) {
    // The face where it stands now (a door's or a lift's moved), from the eye.
    const GpuMover* mover = nullptr;
    for (size_t i = 1; i < d.mover_rows.size(); ++i)
      if (first >= d.mover_rows[i].range[0] && first < d.mover_rows[i].range[1])
        mover = &d.mover_rows[i];
    poly.clear();
    for (uint32_t v = first; v < end; ++v) {
      double p[3] = {s.vertices[v].pos[0], s.vertices[v].pos[1], s.vertices[v].pos[2]};
      if (mover != nullptr) {
        turn_by(mover->rotation, p);
        for (int k = 0; k < 3; ++k) p[k] += mover->offset[k];
      }
      poly.push_back({p[0] - view.eye[0], p[1] - view.eye[1], p[2] - view.eye[2]});
    }
    // Clipped to the view's sides and its near plane.
    for (const float* pl : cm.planes) {
      next.clear();
      for (size_t i = 0; i < poly.size(); ++i) {
        const auto& a = poly[i];
        const auto& b = poly[(i + 1) % poly.size()];
        const double da = pl[0] * a[0] + pl[1] * a[1] + pl[2] * a[2] + pl[3];
        const double db = pl[0] * b[0] + pl[1] * b[1] + pl[2] * b[2] + pl[3];
        if (da >= 0) next.push_back(a);
        if ((da >= 0) != (db >= 0)) {
          const double t = da / (da - db);
          next.push_back(
              {a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), a[2] + t * (b[2] - a[2])});
        }
      }
      poly.swap(next);
      if (poly.empty()) break;
    }
    if (poly.empty()) continue;
    double near_zi = 0;  // 1 / the nearest depth, in map units
    for (const auto& p : poly) {
      const double z = std::max(p[0] * fwd[0] + p[1] * fwd[1] + p[2] * fwd[2], view.near_m);
      near_zi = std::max(near_zi, kUnitM / z);
    }
    // The texture's axes' mean length as the map stores them, in the renderers' steps.
    const double len = face < s.map.surfaces.size() ? s.map.surfaces[face].axes : 1;
    const double adjust = len < 0.32 ? 4 : len < 0.49 ? 3 : len < 0.99 ? 2 : 1;
    const double scale = near_zi * scale_px * adjust;
    const uint32_t mip = scale >= 1 ? 0 : scale >= 0.4 ? 1 : scale >= 0.2 ? 2 : 3;
    for (uint32_t v = first; v < end; ++v) d.soft_mip_words[v] |= mip;
  }
}

namespace {

// Group 1 over the draw's inputs and its room probe (set_bsp_probe makes it again).
void make_bsp_group(gpu::Device& device, BspDraw& d) {
  // `bounce`: binding 13's texture; `faces`: the software look's face numbers (binding 22).
  const auto make = [&](std::string_view label, const wgpu::TextureView& bounce,
                        const wgpu::TextureView& faces) {
    return r::make_group(device, label, d.layout,
                         {d.uniform,
                          d.atlas.CreateView(),
                          d.light.CreateView(),
                          d.light_sampler,
                          d.lights,
                          d.cubes_view,
                          d.compare,
                          d.orthos_view,
                          d.rebake_rgb.CreateView(),
                          d.rebake_dir.CreateView(),
                          d.frames,
                          d.movers,
                          d.surface.CreateView(),
                          bounce,
                          d.cover.CreateView(),
                          d.grid,
                          d.caster_cubes_view,
                          d.sky_box.CreateView(),
                          d.probe_view,
                          d.palette_indices.CreateView(),
                          d.colormap.CreateView(),
                          d.soft_mips,
                          faces});
  };
  const wgpu::TextureView blank = d.face_ids_blank.CreateView();
  const wgpu::TextureView faces = d.face_ids_view ? d.face_ids_view : blank;
  d.group = make("bsp", d.rebake_bounce.CreateView(), faces);
  d.ids_group = make("bsp.ids", d.rebake_bounce.CreateView(), blank);
  if (d.scene_copy_view) d.scene_group = make("bsp.scene", d.scene_copy_view, faces);
}

}  // namespace

void set_bsp_probe(gpu::Device& device, BspDraw& d, const wgpu::TextureView* cube) {
  const wgpu::TextureView& v = cube != nullptr ? *cube : d.probe_blank_view;
  if (v.Get() == d.probe_view.Get()) return;
  d.probe_view = v;
  make_bsp_group(device, d);
}

void create_bsp(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& d, const Scene& scene,
                const wgpu::BindGroupLayout& frame, uint32_t looks) {
  d.scene = &scene;
  // The indices by kind, so a mode draws the ranges it wants, each kind's faces in the map's
  // order; a face is a chunk of the cull (bsp_cull.hpp).
  std::vector<uint32_t> sorted;
  sorted.reserve(scene.indices.size());
  d.face_draws.assign(scene.face_runs.size(), {0, 0});
  std::vector<std::array<uint32_t, 4>> chunk_of;  // first, count, kind, surface
  for (int k = 0; k < kKinds; ++k) {
    d.range[k][0] = uint32_t(sorted.size());
    for (size_t f = 0; f < scene.face_runs.size(); ++f) {
      const auto [first, count] = scene.face_runs[f];
      if (count < 3 || scene.vertices[scene.indices[first]].kind != uint32_t(k)) continue;
      chunk_of.push_back({uint32_t(sorted.size()), count, uint32_t(k), uint32_t(f)});
      d.face_draws[f] = {uint32_t(sorted.size()), count};
      sorted.insert(sorted.end(), scene.indices.begin() + first,
                    scene.indices.begin() + first + count);
    }
    d.range[k][1] = uint32_t(sorted.size()) - d.range[k][0];
  }
  d.vertices = r::make_buffer(device, "bsp.vertices", scene.vertices.size() * sizeof(DrawVertex),
                              wgpu::BufferUsage::Vertex);
  // A face that shines or reflects carries it in its vertices' kind (draw_data.hpp's kKindFinish).
  std::vector<DrawVertex> marked = scene.vertices;
  for (size_t i = 0; i < marked.size() && i < scene.marks.size(); ++i)
    marked[i].kind |= scene.marks[i];
  device.queue.WriteBuffer(d.vertices, 0, marked.data(), marked.size() * sizeof(DrawVertex));
  d.indices = r::make_buffer(device, "bsp.indices", std::max<size_t>(sorted.size(), 3) * 4,
                             wgpu::BufferUsage::Index | wgpu::BufferUsage::Storage);
  if (!sorted.empty()) device.queue.WriteBuffer(d.indices, 0, sorted.data(), sorted.size() * 4);

  const auto sampled = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  d.atlas = r::make_texture(device, "bsp.atlas", scene.textures.width, scene.textures.height, 1,
                            wgpu::TextureFormat::RGBA8UnormSrgb, sampled, scene.textures.mips);
  upload(device, d.atlas, scene.textures);
  d.boxed = scene.box_row > 0;
  d.warp_grid = scene.warp_grid;
  d.warp_reach = scene.warp_reach;
  {
    // The relief (draw_data.hpp's Scene::surface), or a 1 x 1 flat stand-in nothing reads.
    const bool has = !scene.surface.levels.empty();
    const uint32_t w = has ? scene.surface.width : 1, h = has ? scene.surface.height : 1;
    d.surface = r::make_texture(device, "bsp.surface", w, h, 1, wgpu::TextureFormat::RGBA8Unorm,
                                sampled, has ? scene.surface.mips : 1);
    if (has) {
      upload(device, d.surface, scene.surface);
    } else {
      Atlas flat;
      flat.width = flat.height = 1;
      flat.levels.push_back({kFlatSurface[0], kFlatSurface[1], kFlatSurface[2], kFlatSurface[3]});
      upload(device, d.surface, flat);
    }
  }
  {
    // The cover (draw_data.hpp's Scene::cover), or a 1 x 1 solid stand-in the shader skips.
    const bool has = !scene.cover.levels.empty();
    const uint32_t w = has ? scene.cover.width : 1, h = has ? scene.cover.height : 1;
    d.cover = r::make_texture(device, "bsp.cover", w, h, 1, wgpu::TextureFormat::R8Unorm, sampled,
                              has ? scene.cover.mips : 1);
    if (has) {
      upload(device, d.cover, scene.cover);
    } else {
      Atlas solid;
      solid.width = solid.height = 1;
      solid.levels.push_back({255});
      upload(device, d.cover, solid);
    }
  }
  {
    // The map's sky box (draw_data.hpp's Scene::sky_box), or a 1 x 1 stand-in the shader skips.
    const bool has = !scene.sky_box.levels.empty();
    const uint32_t w = has ? scene.sky_box.width : 1, h = has ? scene.sky_box.height : 1;
    d.sky_box = r::make_texture(device, "bsp.sky_box", w, h, 1, wgpu::TextureFormat::RGBA8UnormSrgb,
                                sampled, 1);
    if (has) {
      upload(device, d.sky_box, scene.sky_box);
    } else {
      Atlas none;
      none.width = none.height = 1;
      none.levels.push_back({0, 0, 0, 255});
      upload(device, d.sky_box, none);
    }
  }
  {
    // The software look's palette indices and colourmap, or 1 x 1 stand-ins it never reads.
    const bool has = soft_scene(scene);
    d.palette_indices =
        r::make_texture(device, "bsp.palette_indices", has ? scene.palette_indices.width : 1,
                        has ? scene.palette_indices.height : 1, 1, wgpu::TextureFormat::R8Unorm,
                        sampled, has ? scene.palette_indices.mips : 1);
    d.colormap = r::make_texture(device, "bsp.colormap", has ? scene.colormap.width : 1,
                                 has ? scene.colormap.height : 1, 1,
                                 wgpu::TextureFormat::RGBA8UnormSrgb, sampled, 1);
    if (has) {
      upload(device, d.palette_indices, scene.palette_indices);
      upload(device, d.colormap, scene.colormap);
    } else {
      Atlas one;
      one.width = one.height = 1;
      one.levels.push_back({0});
      upload(device, d.palette_indices, one);
      one.levels[0] = {0, 0, 0, 255};
      upload(device, d.colormap, one);
    }
  }
  {
    // Each face's run of vertices (a face's vertices are its own, in a row), for the software
    // look's mip a face; the levels' words start at 0, the finest.
    d.soft_faces.clear();
    for (size_t si = 0; si < scene.face_runs.size(); ++si) {
      const auto [first, count] = scene.face_runs[si];
      if (count < 3) continue;
      uint32_t lo = UINT32_MAX, hi = 0;
      for (uint32_t i = first; i < first + count; ++i) {
        lo = std::min(lo, scene.indices[i]);
        hi = std::max(hi, scene.indices[i]);
      }
      d.soft_faces.push_back({lo, hi + 1, uint32_t(si)});
    }
    // A vertex's word: its face's level in the low two bits, its face's number (from 1) above.
    d.soft_mip_words.assign(std::max<size_t>(scene.vertices.size(), 1), 0);
    for (size_t f = 0; f < d.soft_faces.size(); ++f)
      for (uint32_t v = d.soft_faces[f][0]; v < d.soft_faces[f][1]; ++v)
        d.soft_mip_words[v] = uint32_t(f + 1) << 2;
    d.soft_mips = r::make_buffer(device, "bsp.soft_mips", d.soft_mip_words.size() * 4,
                                 wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst);
    device.queue.WriteBuffer(d.soft_mips, 0, d.soft_mip_words.data(), d.soft_mip_words.size() * 4);
  }
  d.light = r::make_texture(device, "bsp.lightmaps", scene.light.width, scene.light.height, 1,
                            wgpu::TextureFormat::RGBA8Unorm, sampled);
  upload(device, d.light, scene.light);
  {
    // The rebaked light (rebake.hpp), or 1 x 1 stand-ins that no vertex reads (lm2 is -1).
    const Rebaked& rb = scene.rebaked;
    const bool has = rb.width > 0 && rb.height > 0;
    const uint32_t w = has ? rb.width : 1, h = has ? rb.height : 1;
    d.rebake_rgb =
        r::make_texture(device, "bsp.rebake", w, h, 1, wgpu::TextureFormat::RGB9E5Ufloat, sampled);
    d.rebake_dir = r::make_texture(device, "bsp.rebake.dir", w, h, 1,
                                   wgpu::TextureFormat::RGBA8Unorm, sampled);
    const bool bounced = has && rb.bounce.size() == rb.rgb9e5.size();
    d.rebake_bounce = r::make_texture(device, "bsp.rebake.bounce", bounced ? w : 1, bounced ? h : 1,
                                      1, wgpu::TextureFormat::RGB9E5Ufloat, sampled);
    const uint32_t zero = 0;
    const uint8_t flat[4] = {128, 128, 128, 0};
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = w * 4;
    layout.rowsPerImage = h;
    const wgpu::Extent3D size{w, h, 1};
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = d.rebake_rgb;
    device.queue.WriteTexture(&dst, has ? static_cast<const void*>(rb.rgb9e5.data()) : &zero,
                              size_t(w) * h * 4, &layout, &size);
    dst.texture = d.rebake_dir;
    device.queue.WriteTexture(&dst, has ? static_cast<const void*>(rb.dir.data()) : flat,
                              size_t(w) * h * 4, &layout, &size);
    dst.texture = d.rebake_bounce;
    if (bounced) {
      device.queue.WriteTexture(&dst, rb.bounce.data(), size_t(w) * h * 4, &layout, &size);
    } else {
      wgpu::TexelCopyBufferLayout one{};
      one.bytesPerRow = 4;
      one.rowsPerImage = 1;
      const wgpu::Extent3D px{1, 1, 1};
      device.queue.WriteTexture(&dst, &zero, 4, &one, &px);
    }
  }

  d.cube_slots = std::min(kMaxShadowed, int(device.limits.maxTextureArrayLayers / 6));
  const uint32_t cube_layers = uint32_t(d.cube_slots) * 6;
  d.cubes = depth_array(device, "bsp.cubes", kCubeSize, cube_layers);
  for (uint32_t k = 0; k < cube_layers; ++k) d.cube_layers.push_back(layer_view(d.cubes, k));
  d.cubes_view = array_view(d.cubes, cube_layers);
  {
    // One atlas, a row a light and a column a face, so a frame draws them all in one pass.
    wgpu::TextureDescriptor desc{};
    desc.label = "bsp.casters";
    desc.size = {kCasterSize * 6, kCasterSize * uint32_t(kCasterLights + 1), 1};
    desc.format = r::kDepthFormat;
    desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    d.caster_cubes = device.device.CreateTexture(&desc);
    d.caster_target = layer_view(d.caster_cubes, 0);
    d.caster_cubes_view = array_view(d.caster_cubes, 1);
  }
  d.caster_vertices = r::make_buffer(device, "bsp.casters", sizeof(float) * 3 * kMaxCasterVerts,
                                     wgpu::BufferUsage::Vertex);
  d.orthos = depth_array(device, "bsp.orthos", kOrthoSize, kOrthos, kOrthoFormat);
  for (uint32_t k = 0; k < kOrthos; ++k) d.ortho_layers[k] = layer_view(d.orthos, k);
  d.orthos_view = array_view(d.orthos, kOrthos);
  {
    wgpu::SamplerDescriptor s{};
    s.magFilter = s.minFilter = wgpu::FilterMode::Linear;
    s.addressModeU = s.addressModeV = wgpu::AddressMode::ClampToEdge;
    d.light_sampler = device.device.CreateSampler(&s);
    s.compare = wgpu::CompareFunction::LessEqual;
    d.compare = device.device.CreateSampler(&s);
  }
  d.uniform = r::make_buffer(device, "bsp.uniform", sizeof(GpuBsp), wgpu::BufferUsage::Uniform);
  // The animated textures' frames, or one unread stand-in.
  d.frames = r::make_buffer(device, "bsp.frames", std::max<size_t>(scene.frames.size(), 1) * 16,
                            wgpu::BufferUsage::Storage);
  if (!scene.frames.empty())
    device.queue.WriteBuffer(d.frames, 0, scene.frames.data(), scene.frames.size() * 16);
  // The brush models' runs, all at the map's place.
  d.mover_rows.assign(std::max<size_t>(scene.model_vertices.size(), 1), GpuMover{});
  for (size_t k = 0; k < scene.model_vertices.size(); ++k) {
    d.mover_rows[k].range[0] = scene.model_vertices[k][0];
    d.mover_rows[k].range[1] = scene.model_vertices[k][1];
  }
  d.movers = r::make_buffer(device, "bsp.movers", d.mover_rows.size() * sizeof(GpuMover),
                            wgpu::BufferUsage::Storage);
  device.queue.WriteBuffer(d.movers, 0, d.mover_rows.data(),
                           d.mover_rows.size() * sizeof(GpuMover));
  d.lights = r::make_buffer(device, "bsp.lights", sizeof(GpuLight) * kMaxFrameLights,
                            wgpu::BufferUsage::Storage);
  d.grid = r::make_buffer(device, "bsp.grid", sizeof(uint32_t) * (kGridCells + 1 + kMaxGridRefs),
                          wgpu::BufferUsage::Storage);
  d.grid_rows.assign(kGridCells + 1 + kMaxGridRefs, 0);
  d.jobs = r::make_buffer(device, "bsp.jobs",
                          sizeof(GpuJob) * (kMaxShadowed * 6 + kOrthos + kCasterLights * 6 + 1),
                          wgpu::BufferUsage::Storage);

  using r::Slot;
  const auto both = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  d.layout = r::make_layout(
      device, "bsp",
      {Slot::uniform,      Slot::texture,      Slot::texture,     Slot::sampler, Slot::storage_read,
       Slot::depth_array,  Slot::compare,      Slot::depth_array, Slot::texture, Slot::texture,
       Slot::storage_read, Slot::storage_read, Slot::texture,     Slot::texture, Slot::texture,
       Slot::storage_read, Slot::depth_array,  Slot::texture,     Slot::cube,    Slot::texture,
       Slot::texture,      Slot::storage_read, Slot::texture_raw},
      both);
  d.face_ids_blank = r::make_texture(device, "bsp.ids.blank", 1, 1, 1, kFaceIdFormat,
                                     wgpu::TextureUsage::TextureBinding);
  d.probe_blank = r::make_blank_cube(device, "bsp.probe.blank", d.probe_blank_view);
  d.probe_view = d.probe_blank_view;
  make_bsp_group(device, d);
  d.fix_layout = r::make_layout(device, "bsp.sky", {Slot::texture, Slot::uniform},
                                wgpu::ShaderStage::Fragment);
  d.shadow_layout = r::make_layout(device, "bsp.shadows", {Slot::storage_read}, both);
  d.shadow_group = r::make_group(device, "bsp.shadows", d.shadow_layout, {d.jobs});

  d.p_draw.fill(gpu::PipelineSet::kNone);
  d.p_liquid.fill(gpu::PipelineSet::kNone);
  d.p_ids = d.p_ids_over = gpu::PipelineSet::kNone;
  d.looks_made = d.looks_missed = 0;
  add_world_looks(device, pipelines, d, looks);
  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::bsp_fix, "bsp.sky");
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 0;
    wgpu::DepthStencilState depth{};
    depth.format = r::kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "bsp.sky";
    desc.layout = r::make_pipeline_layout(device, "bsp.sky", {d.fix_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    d.p_fix = pipelines.add_render(device, desc);
  }
  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::bsp_fix, "bsp.veil");
    // The sky's pixels times the veil the fragment writes: dst * src (unclamped, so over 1 lifts).
    wgpu::BlendState blend{};
    blend.color.srcFactor = wgpu::BlendFactor::Zero;
    blend.color.dstFactor = wgpu::BlendFactor::Src;
    blend.alpha.srcFactor = wgpu::BlendFactor::Zero;
    blend.alpha.dstFactor = wgpu::BlendFactor::One;
    wgpu::ColorTargetState target{};
    target.format = r::kHdrFormat;
    target.blend = &blend;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_veil";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "bsp.veil";
    desc.layout = r::make_pipeline_layout(device, "bsp.veil", {d.fix_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.fragment = &fragment;
    d.p_veil = pipelines.add_render(device, desc);
  }
  {
    // The frame copied as it is (bsp_fix.wgsl's fs_copy): what the see-through faces blend over.
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::bsp_fix, "bsp.copy");
    wgpu::ColorTargetState target{};
    target.format = r::kHdrFormat;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_copy";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "bsp.copy";
    desc.layout = r::make_pipeline_layout(device, "bsp.copy", {d.fix_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.fragment = &fragment;
    d.p_copy = pipelines.add_render(device, desc);
  }

  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::bsp_shadow, "bsp.shadows");
    wgpu::VertexAttribute place{};  // a vertex's first field alone
    place.shaderLocation = 0;
    place.offset = 0;
    place.format = wgpu::VertexFormat::Float32x3;
    wgpu::VertexBufferLayout pos{};
    pos.arrayStride = sizeof(DrawVertex);
    pos.attributeCount = 1;
    pos.attributes = &place;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 0;
    wgpu::DepthStencilState depth{};
    depth.format = r::kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Less;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "bsp.shadows";
    desc.layout = r::make_pipeline_layout(device, "bsp.shadows", {d.shadow_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.vertex.bufferCount = 1;
    desc.vertex.buffers = &pos;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    d.p_shadow = pipelines.add_render(device, desc);
    // The moving casters: the same shader over their bare positions.
    wgpu::VertexAttribute at{};
    at.format = wgpu::VertexFormat::Float32x3;
    at.offset = 0;
    at.shaderLocation = 0;
    wgpu::VertexBufferLayout bare{};
    bare.arrayStride = sizeof(float) * 3;
    bare.attributeCount = 1;
    bare.attributes = &at;
    desc.label = "bsp.casters";
    desc.vertex.buffers = &bare;
    d.p_caster = pipelines.add_render(device, desc);
    // THE ORTHOGRAPHIC MAPS' THREE STEPS (encode_bsp_shadows): the solid faces as a cube face's,
    // into the depth and stencil format; the sky faces nearer the sky than them marking the
    // stencil (no depth written); and every texel left unmarked filled at the near plane, so
    // whatever no sky face stands over along the camera's way is covered at any depth.
    depth.format = kOrthoFormat;
    desc.label = "bsp.ortho";
    desc.vertex.buffers = &pos;
    d.p_ortho = pipelines.add_render(device, desc);
    depth.depthWriteEnabled = false;
    depth.stencilFront.passOp = wgpu::StencilOperation::Replace;
    depth.stencilBack = depth.stencilFront;
    desc.label = "bsp.ortho_sky";
    d.p_ortho_sky = pipelines.add_render(device, desc);
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Always;
    depth.stencilFront.compare = wgpu::CompareFunction::Equal;  // unmarked: the reference 0
    depth.stencilFront.passOp = wgpu::StencilOperation::Keep;
    depth.stencilBack = depth.stencilFront;
    desc.label = "bsp.ortho_shut";
    desc.vertex.entryPoint = "vs_shut";
    desc.vertex.bufferCount = 0;
    desc.vertex.buffers = nullptr;
    desc.fragment = nullptr;  // the near plane's depth, straight from the triangle
    d.p_ortho_shut = pipelines.add_render(device, desc);
  }
  create_bsp_cull(device, pipelines, d.cull, scene, chunk_of, d.indices, frame);
  d.lava = lava_lights(scene, 1150, 0.3);
  d.slime = slime_lights(scene);
  d.portals = portal_lights(scene);
  d.reach = light_reach(scene.map, scene.lights);
}

void create_bsp_targets(gpu::Device& device, BspDraw& d, const r::FrameTargets& targets) {
  d.mask = r::make_texture(
      device, "bsp.mask", targets.width, targets.height, 1, wgpu::TextureFormat::R8Unorm,
      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  d.mask_view = d.mask.CreateView();
  d.face_ids =
      r::make_texture(device, "bsp.ids", targets.width, targets.height, 1, kFaceIdFormat,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  d.face_ids_view = d.face_ids.CreateView();
  d.fix_group = r::make_group(device, "bsp.sky", d.fix_layout, {d.mask_view, d.uniform});
  d.scene_copy =
      r::make_texture(device, "bsp.scene", targets.width, targets.height, 1, r::kHdrFormat,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  d.scene_copy_view = d.scene_copy.CreateView();
  d.copy_group = r::make_group(device, "bsp.copy", d.fix_layout, {targets.hdr_view, d.uniform});
  make_bsp_group(device, d);
  create_bsp_cull_targets(device, d.cull, targets);
  d.culled_frames = 0;  // the new pyramid holds no frame yet
}

// The lights the figures' shadows on the lightmaps pick round the eye (Options::lightmap_shadows):
// enough for the casters' kCasterLights cubes to find the ones that light them most.
constexpr int kOverlayLights = 16;

// Whether the figures' shadows dim the lightmaps (or the rebake) this frame: v2 lit by them, the
// option on.
static bool lightmap_overlay(const Options& o) {
  return o.mode == Mode::v2 && o.lighting != Lighting::lights && o.lightmap_shadows;
}

// Whether two shadow cameras are the same to the bit (the floats as the GPU gets them).
static bool same_job(const GpuJob& a, const GpuJob& b) {
  const auto eq = [](const float(&x)[4], const float(&y)[4]) {
    return std::equal(std::begin(x), std::end(x), std::begin(y));
  };
  return eq(a.o, b.o) && eq(a.x, b.x) && eq(a.y, b.y) && eq(a.z, b.z) && eq(a.info, b.info);
}

// THE SOFTWARE LOOK'S SEE-THROUGH LAYERS (BspDraw::over_layers): the see-through faces that face
// the eye, in the order Quake II's software renderer blended them: the brush models' faces first
// (the last model's before the others', each one's from its last face to its first, whatever lies
// behind what), then the world's from the farthest to the nearest (its tree walked back to front).
// Cut into layers: a face joins the first layer it can, never before a face it may cover on the
// screen (their boxes there meet): it goes in the layer after the last such one. Faces off the
// screen are left out. Past kOverLayers layers the rest share the last.
constexpr size_t kOverLayers = 24;
void over_layers(BspDraw& d, const Scene& s, const r::FrameView& view) {
  d.over_layers.clear();
  if (d.staged.soft[3] < 0.5f) return;
  bool any = false;
  for (Kind k : {kGlass, kGlassThin, kWarpGlass, kWarpGlassThin})
    any = any || (drawn_here(d.options, k) && d.range[k][1] > 0);
  const brush::Map& m = s.map;
  if (!any || m.models.empty() || m.node_surfaces.size() != m.nodes.size()) return;
  // The view's own axes (heading 0 along +z, clockwise from above; pitch up; the roll left out:
  // boxes on a turned screen overlap as they do on the level one, a little more).
  const double fwd[3] = {std::sin(view.heading) * std::cos(view.pitch), std::sin(view.pitch),
                         std::cos(view.heading) * std::cos(view.pitch)};
  const double right[3] = {std::cos(view.heading), 0, -std::sin(view.heading)};
  const double up[3] = {fwd[1] * right[2] - fwd[2] * right[1],
                        fwd[2] * right[0] - fwd[0] * right[2],
                        fwd[0] * right[1] - fwd[1] * right[0]};
  // The screen's half size at a metre ahead, for a picture up to 2.4 wide a unit tall.
  const double tall = std::tan(0.5 * view.fov_y), wide = tall * 2.4;
  struct Box {
    double lo[2], hi[2];
  };
  std::vector<std::vector<Box>> boxes;  // each layer's faces on the screen
  // The face's box on the screen when it is a see-through one facing the eye and in the view.
  const auto facing = [&](size_t si, Box* box) {
    if (si >= s.face_runs.size() || si >= d.face_draws.size() || s.face_runs[si][1] < 3)
      return false;
    const auto [first, count] = s.face_runs[si];
    const DrawVertex& v = s.vertices[s.indices[first]];
    if (v.kind != kGlass && v.kind != kGlassThin && v.kind != kWarpGlass &&
        v.kind != kWarpGlassThin)
      return false;
    double side = 0;
    for (int a = 0; a < 3; ++a) side += double(v.nrm[a]) * (view.eye[a] - double(v.pos[a]));
    if (side <= 0) return false;
    // Its corners in the view's frame, its edges cut at the near plane.
    *box = {{1e30, 1e30}, {-1e30, -1e30}};
    const double near = std::max(view.near_m, 1e-3);
    const auto seen = [&](const double p[3]) {
      const double at[2] = {p[0] / p[2], p[1] / p[2]};
      for (int a = 0; a < 2; ++a)
        box->lo[a] = std::min(box->lo[a], at[a]), box->hi[a] = std::max(box->hi[a], at[a]);
    };
    for (uint32_t i = first; i + 2 < first + count; i += 3) {
      double c[3][3];
      for (int k = 0; k < 3; ++k) {
        const DrawVertex& p = s.vertices[s.indices[i + uint32_t(k)]];
        double to[3];
        for (int a = 0; a < 3; ++a) to[a] = double(p.pos[a]) - view.eye[a];
        c[k][0] = to[0] * right[0] + to[1] * right[1] + to[2] * right[2];
        c[k][1] = to[0] * up[0] + to[1] * up[1] + to[2] * up[2];
        c[k][2] = to[0] * fwd[0] + to[1] * fwd[1] + to[2] * fwd[2];
      }
      for (int k = 0; k < 3; ++k) {
        const double* a = c[k];
        const double* b = c[(k + 1) % 3];
        if (a[2] >= near) seen(a);
        if ((a[2] >= near) != (b[2] >= near)) {
          const double t = (near - a[2]) / (b[2] - a[2]);
          const double cut[3] = {a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), near};
          seen(cut);
        }
      }
    }
    return box->lo[0] < wide && box->hi[0] > -wide && box->lo[1] < tall && box->hi[1] > -tall;
  };
  // A face goes in the layer after the last one holding a face it may cover.
  const auto add = [&](size_t si) {
    Box box{};
    if (!facing(si, &box)) return;
    size_t at = 0;
    for (size_t l = boxes.size(); l-- > 0 && at == 0;) {
      for (const Box& b : boxes[l]) {
        if (b.lo[0] < box.hi[0] && box.lo[0] < b.hi[0] && b.lo[1] < box.hi[1] &&
            box.lo[1] < b.hi[1]) {
          at = l + 1;
          break;
        }
      }
    }
    at = std::min(at, kOverLayers - 1);
    if (at >= boxes.size()) {
      boxes.resize(at + 1);
      d.over_layers.resize(at + 1);
    }
    d.over_layers[at].push_back(d.face_draws[si]);
    boxes[at].push_back(box);
  };
  // The eye in the map's frame (map.hpp's to_engine, back).
  const double eye[3] = {view.eye[0] / brush::kUnitM, view.eye[2] / brush::kUnitM,
                         view.eye[1] / brush::kUnitM};
  // The brush models' first, the last model's before the others', each one's faces from its last
  // to its first.
  for (size_t mi = m.models.size(); mi-- > 1;) {
    const brush::Model& model = m.models[mi];
    for (uint32_t k = model.surface_count; k-- > 0;) add(model.first_surface + k);
  }
  // Then the world's, back to front: a node's far child, its own faces from the last to the first,
  // its near child.
  std::vector<std::pair<int32_t, bool>> stack;  // a node, and whether its far side is done
  stack.push_back({m.models[0].head_node, false});
  while (!stack.empty()) {
    const auto [node, done] = stack.back();
    stack.pop_back();
    if (node < 0 || size_t(node) >= m.nodes.size()) continue;
    const brush::Node& n = m.nodes[size_t(node)];
    const brush::Plane& p = m.planes[n.plane];
    const int near = eye[0] * p.n[0] + eye[1] * p.n[1] + eye[2] * p.n[2] - p.d >= 0 ? 0 : 1;
    if (!done) {
      stack.push_back({node, true});
      stack.push_back({n.child[1 - near], false});
      continue;
    }
    const auto [first, count] = m.node_surfaces[size_t(node)];
    for (uint32_t k = count; k-- > 0;) add(first + k);
    stack.push_back({n.child[near], false});
  }
}

void prepare_bsp(gpu::Device& device, BspDraw& d, const r::FrameView& view, const Options& o) {
  const Scene& s = *d.scene;
  d.options = o;
  d.options.shadowed = std::clamp(o.shadowed, 0, d.cube_slots);
  const bool lights = o.mode == Mode::v2 && o.lighting == Lighting::lights;
  // The figures' shadows on the lightmaps (Options::lightmap_shadows): the map's own lights picked
  // for their cubes alone; the pools', the teleporters' and the moment's lights stay off.
  const bool overlay = lightmap_overlay(o);
  const bool picked = lights || overlay;
  // The lights offered: the map's own first (light_pick.hpp's reach lists follow their order),
  // then the pools', the teleporters' and the moment's.
  d.dynamic_points.clear();
  d.dynamic_cubes.assign(d.dynamic.size(), {-1.0f, 0.0f});
  if (lights || overlay) {
    // The pools' lights at the options' strengths, copied before any is offered.
    const auto scaled = [](const std::vector<PointLight>& from, double k,
                           std::vector<PointLight>& to) {
      to.clear();
      if (k <= 0) return;
      for (PointLight l : from) {
        for (double& c : l.colour) c *= k;
        to.push_back(l);
      }
    };
    scaled(d.lava, o.lava_lights ? o.lava_glow : 0, d.lava_points);
    scaled(d.slime, o.slime_glow, d.slime_points);
    // The dynamic lights as point lights of the classic's brightness: the radius its reach.
    for (const DynamicLight& dl : d.dynamic) {
      PointLight l;
      for (int k = 0; k < 3; ++k) l.pos[k] = dl.pos[k];
      // A light entity of this value reaches the radius; its colour scaled so that half way out
      // it gives half its middle's light, as the classic's straight fall-off does.
      l.value = std::max(dl.radius, 0.01) / kUnitM;
      l.reach = dl.radius / 1.5;
      for (int k = 0; k < 3; ++k)
        l.colour[k] = 0.5 * dl.colour[k] * 256 / l.value * o.dynamic_strength * dl.boost;
      d.dynamic_points.push_back(l);
    }
  }
  std::vector<LightOffer>& offers = d.offers;
  offers.clear();
  if (picked) {
    for (const PointLight& l : s.lights) offers.push_back({&l, false});
  }
  if (overlay && o.moving_casters > 0) {
    // Over the lightmaps the dynamic lights add to the map's own light in the shader; the ones
    // that ask, `casts`, are offered for a cube alone, so the walls keep their light in its room.
    for (size_t i = 0; i < d.dynamic_points.size(); ++i)
      if (d.dynamic[i].casts) offers.push_back({&d.dynamic_points[i], true, true});
  }
  if (lights) {
    for (const PointLight& l : d.lava_points) offers.push_back({&l, false});
    for (const PointLight& l : d.slime_points) offers.push_back({&l, false});
    if (o.portal_lights) {
      for (const PointLight& l : d.portals) offers.push_back({&l, false});
    }
    for (size_t i = 0; i < d.dynamic_points.size(); ++i)
      offers.push_back({&d.dynamic_points[i], true, d.dynamic[i].casts});
  }
  PickRules rules;
  rules.most = o.most;
  rules.shadowed = d.options.shadowed;
  rules.moving = std::max(o.moving_casters, 0);
  rules.overlay = overlay;
  rules.overlay_most = kOverlayLights;
  rules.bonfires = o.bonfires;
  rules.widest = kWidestAspect;
  LightChoice& choice = d.choice;
  if (picked) {
    GE_ZONE("bsp.pick");
    choose_lights(s.map, offers, &d.reach, view, rules, choice);
  } else {
    choice.drawn.clear();
    choice.casters.clear();
  }
  d.frame_lights.clear();
  // The fires' lights swell and dim with their flames' puffs (bsp_flames.hpp's fire_flicker).
  FireLook look;
  look.bonfires = o.bonfires;
  look.pace = o.fire_pace;
  d.frame_jobs.assign(size_t(kMaxShadowed) * 6 + kOrthos + size_t(kCasterLights) * 6 + 1, GpuJob{});
  // The cube slots (light_pick.hpp's deal_cubes): each caster keeps the slot that already holds
  // its cube; the rest take the slot left unused longest, at most `fresh_cubes` a frame, and fade
  // in from dark as their cube arrives: a light waiting for its cube lights nothing, never through
  // the walls. The map's first frame that shadows draws every cube whole: it is the load's, not
  // play's (unless the caller warms the map up over frames of its own: `first_all` off).
  d.slots.slots = d.cube_slots;
  const bool any_held = std::any_of(d.slots.held.begin(), d.slots.held.begin() + d.cube_slots,
                                    [](bool held) { return held; });
  const size_t budget = fresh_cube_budget(o, any_held, d.cube_slots);
  std::vector<std::array<float, 4>>& keys = d.caster_keys;
  keys.clear();
  std::vector<uint8_t>& moving = d.caster_moving;
  moving.clear();
  for (const size_t c : choice.casters) {
    moving.push_back(choice.drawn[c].dynamic ? 1 : 0);
    double sphere[4];
    light_sphere(*choice.drawn[c].light, o.bonfires, sphere);
    keys.push_back({float(sphere[0]), float(sphere[1]), float(sphere[2]), float(sphere[3])});
  }
  // The time since the last frame (a still clock, a lab's, counts a frame at 60 Hz).
  const double dt = view.time_s > d.last_time_s && view.time_s - d.last_time_s < 0.25
                        ? view.time_s - d.last_time_s
                        : 1.0 / 60;
  d.last_time_s = view.time_s;
  deal_cubes(d.slots, keys, budget, dt, o.light_fade_s, d.deal, moving);
  d.fresh_slots = d.deal.fresh;
  d.shadows_waiting = d.deal.waiting;
  // Each drawn light's caster row (-1: not a caster).
  std::vector<int>& row_of = d.caster_row;
  row_of.assign(choice.drawn.size(), -1);
  for (size_t k = 0; k < choice.casters.size(); ++k) row_of[choice.casters[k]] = int(k);
  // The casters with their cube, by priority, as indices into frame_lights.
  std::vector<size_t>& casters = d.frame_casters;
  casters.clear();
  for (size_t at = 0; at < choice.drawn.size(); ++at) {
    const LightOffer& offer = choice.drawn[at];
    const PointLight& l = *offer.light;
    const int row = row_of[at];
    const int slot = row >= 0 ? d.deal.slot[size_t(row)] : -1;
    const double fade = row >= 0 ? d.deal.fade[size_t(row)] : 1.0;
    if (overlay && offer.dynamic) {
      // A dynamic light over the lightmaps: not one of the overlay's lights (the lightmaps never
      // held its light), only its cube, read by the dynamic lights' own path (below).
      const size_t i = size_t(offer.light - d.dynamic_points.data());
      if (slot >= 0 && fade > 0 && i < d.dynamic_cubes.size()) {
        double sphere[4];
        light_sphere(*offer.light, o.bonfires, sphere);
        d.dynamic_cubes[i] = {float(slot * 6), float(sphere[3])};
      }
      continue;
    }
    if (fade <= 0) continue;  // waiting for its cube: dark this frame
    GpuLight g{};
    double near = 0;  // m: what its light is softened over near it (`near_soft`)
    double sphere[4];
    light_sphere(l, o.bonfires, sphere);
    if (l.physical) {
      set4(g.colour, l.colour[0] * l.value, l.colour[1] * l.value, l.colour[2] * l.value, 1);
    } else {
      // The classic's light at half its reach, value / 2 of 128, matched by an inverse square:
      // the strength a metre off is that times the half reach squared.
      const double half = l.value * kUnitM / 2;
      const double at1 =
          l.value / 256.0 * half * half * l.gain * o.strength *
          (o.flicker || l.flicker != Flicker::candle ? fire_flicker(l, view.time_s, look)
                                                     : kFireFlickerMean) *
          fire_light_gain(l, o.bonfires) * fade;
      set4(g.colour, l.colour[0] * at1, l.colour[1] * at1, l.colour[2] * at1, 0);
      near = o.near_soft * half;
    }
    set4(g.pos, sphere[0], sphere[1], sphere[2], sphere[3]);
    // A fire lights the wall behind it from its whole flame: its light softened over its height.
    const double soft = std::max(fire_light_size(l, o.bonfires), l.soft_m);
    const double spread = std::max(soft, near);
    // An aimed light: full inside info.w's cosine, none outside spot.w's; x its cube's first face
    // (-1: none).
    set4(g.info, slot >= 0 ? slot * 6 : -1, spread * spread, 0, l.spot ? l.cone_cos[0] : -1);
    // Whether it throws a figure's shadow (Options::fill_shadows): a source he can see.
    // Over the lightmaps every picked light throws one: a map lit by its lightmaps (Quake II's)
    // names few of its lights' sources.
    const bool figure = o.fill_shadows || overlay || offer.dynamic || (l.seen && !l.physical);
    // Its shadows as soft as its source is big: a flame's over its size, a bulb's sharp; z 1 when
    // it throws a figure's.
    set4(g.more, -1, std::max(soft * kFlameWidthShare, kPointSourceM), figure ? 1 : 0, 0);
    if (l.spot)
      set4(g.spot, l.dir[0], l.dir[1], l.dir[2], l.cone_cos[1]);
    else
      set4(g.spot, 0, -1, 0, -2);
    if (slot >= 0) casters.push_back(d.frame_lights.size());
    d.frame_lights.push_back(g);
  }
  // Every held slot's six faces, so the jobs buffer always says what its cubes hold.
  for (int k = 0; k < d.cube_slots; ++k) {
    if (!d.slots.held[size_t(k)]) continue;
    const std::array<float, 4>& key = d.slots.key[size_t(k)];
    for (int f = 0; f < 6; ++f) {
      const int i = f / 2;
      const double sign = f % 2 ? -1.0 : 1.0;
      GpuJob j{};
      set4(j.o, key[0], key[1], key[2], key[3]);
      double ax[3] = {0, 0, 0}, ay[3] = {0, 0, 0}, az[3] = {0, 0, 0};
      ax[(i + 1) % 3] = 1;
      ay[(i + 2) % 3] = 1;
      az[i] = sign;
      set4(j.x, ax[0], ax[1], ax[2], 0);
      set4(j.y, ay[0], ay[1], ay[2], 0);
      set4(j.z, az[0], az[1], az[2], 0);
      set4(j.info, 0, 0, 0, 0);
      d.frame_jobs[size_t(k) * 6 + size_t(f)] = j;
    }
  }
  const int shadowed = int(casters.size());
  d.shadowed = shadowed;
  // The moving casters as capsules: the nearest the eye, each its box's vertical capsule.
  {
    const std::vector<Capsule> caps =
        lights && o.capsules ? shadow_capsules(d.caster_boxes, view.eye) : std::vector<Capsule>{};
    // w: the share of the bounce a figure's shadow dims (Options::fill_shadows; bsp.wgsl).
    set4(d.staged.capsule_info, double(caps.size()), o.soft_casters ? 0 : 1,
         std::clamp(o.view_shadows, 0, 2), o.fill_shadows ? kIndirectShadow : 0);
    for (size_t c = 0; c < caps.size(); ++c) {
      set4(d.staged.capsules[c * 2], caps[c].a[0], caps[c].a[1], caps[c].a[2], caps[c].r);
      set4(d.staged.capsules[c * 2 + 1], caps[c].b[0], caps[c].b[1], caps[c].b[2], 0);
    }
  }
  // The classic's and v2's lightmaps: the dynamic lights added to the lightmaps' light. One with a
  // cube of the walls (a moving caster over the lightmaps) throws the figures' shadows too.
  const size_t dynamic_first = d.frame_lights.size();
  if (!lights) {
    for (size_t i = 0; i < d.dynamic.size() && i < size_t(kMaxDynamic); ++i) {
      const DynamicLight& dl = d.dynamic[i];
      GpuLight g{};
      set4(g.pos, dl.pos[0], dl.pos[1], dl.pos[2], std::max(dl.radius, 0.01));
      const double k = o.dynamic_strength * dl.boost;
      set4(g.colour, dl.colour[0] * k, dl.colour[1] * k, dl.colour[2] * k, 0);
      // x: its cube's first layer (-1 none), y: the cube's far, m.
      set4(g.info, d.dynamic_cubes[i][0], d.dynamic_cubes[i][1], 1, dl.of_wall ? 1 : 0);
      set4(g.spot, 0, -1, 0, -2);
      set4(g.more, -1, kPointSourceM, d.dynamic_cubes[i][0] >= 0 ? 1 : 0, 0);
      d.frame_lights.push_back(g);
    }
  }
  // The moving casters: the shadowed lights that light one of them most, each a cube of them
  // this frame (the options' count of them at most).
  d.caster_lights = 0;
  d.caster_count = 0;
  for (auto& c : d.staged.caster_cones) c[3] = 2;  // a row with no cube: no way inside
  d.caster_runs.clear();
  const int cast_by = std::clamp(o.caster_lights, 0, kCasterLights);
  const bool casting = picked && !d.casters.empty() && cast_by > 0;
  if (casting) {
    d.caster_count = uint32_t(std::min<size_t>(d.casters.size() / 3, kMaxCasterVerts) / 3 * 3);
    bool runs_known = true;
    for (const CasterBox& b : d.caster_boxes) runs_known = runs_known && b.count > 0;
    // Only the lights that throw a figure's shadow get a cube of the casters.
    // The moment's lights that ask for their shadows first (a fireball by a hanging body: its
    // light is a few times dimmer than a lamp's but moves, so its shadow is the one seen), then the
    // map's by how much they light a caster.
    std::vector<size_t> figure, asking;
    for (const size_t c : casters)
      if (d.frame_lights[c].more[2] > 0.5f) figure.push_back(c);
    for (size_t c = dynamic_first; c < d.frame_lights.size(); ++c)
      if (d.frame_lights[c].info[0] >= 0 && d.frame_lights[c].more[2] > 0.5f) asking.push_back(c);
    std::vector<size_t> order = caster_lights(d.frame_lights, asking, d.caster_boxes, view.eye);
    for (const size_t c : caster_lights(d.frame_lights, figure, d.caster_boxes, view.eye))
      order.push_back(c);
    for (const size_t c : order) {
      if (d.caster_lights >= cast_by) break;
      GpuLight& g = d.frame_lights[c];
      const int n = d.caster_lights++;
      g.more[0] = float(n);
      const CasterCones cones = caster_cones(g, d.caster_boxes, kSearchWiden);
      g.more[3] = cones.nearest;
      for (int k = 0; k < kCasterCones; ++k)
        for (int a = 0; a < 4; ++a)
          d.staged.caster_cones[n * kCasterCones + k][a] = cones.cone[k][a];
      // Each face draws only the casters that reach it (all of them when a box's run is unknown).
      for (int f = 0; f < 6; ++f) {
        d.caster_face_first[n * 6 + f] = uint32_t(d.caster_runs.size());
        if (!runs_known) {
          d.caster_runs.insert(d.caster_runs.end(), {0, d.caster_count});
          continue;
        }
        for (const CasterBox& b : d.caster_boxes) {
          const uint32_t end = std::min(b.first + b.count, d.caster_count);
          if (b.first >= end || !box_in_face(b, g.pos, g.pos[3], f)) continue;
          // A run that follows the last one joins it.
          const size_t r = d.caster_runs.size();
          if (r > d.caster_face_first[n * 6 + f] &&
              d.caster_runs[r - 2] + d.caster_runs[r - 1] == b.first) {
            d.caster_runs[r - 1] = end - d.caster_runs[r - 2];
          } else {
            d.caster_runs.insert(d.caster_runs.end(), {b.first, end - b.first});
          }
        }
      }
      d.caster_face_first[n * 6 + 6] = uint32_t(d.caster_runs.size());
      for (int f = 0; f < 6; ++f) {
        GpuJob j = d.frame_jobs[size_t(g.info[0]) + size_t(f)];  // the world cube's face
        set4(j.o, g.pos[0], g.pos[1], g.pos[2], g.pos[3]);
        d.frame_jobs[size_t(kMaxShadowed) * 6 + kOrthos + size_t(n) * 6 + size_t(f)] = j;
      }
    }
  }
  // The sun's map and the zenith's over the whole map.
  const double centre[3] = {(s.mins[0] + s.maxs[0]) / 2, (s.mins[1] + s.maxs[1]) / 2,
                            (s.mins[2] + s.maxs[2]) / 2};
  const double ext[3] = {s.maxs[0] - s.mins[0], s.maxs[1] - s.mins[1], s.maxs[2] - s.mins[2]};
  const double radius = 0.5 * std::sqrt(ext[0] * ext[0] + ext[1] * ext[1] + ext[2] * ext[2]) + 1;
  double sun[3];
  r::sun_direction(view, sun);
  const double toward[3] = {-sun[0], -sun[1], -sun[2]};
  const double down[3] = {0, -1, 0};
  d.staged.ortho[0] = ortho_job(toward, centre, radius, radius);
  // The moving casters along the sun, round the eye, the depth as deep as the map's.
  d.sun_caster = lights && casting && sun[1] > 0;
  d.staged.sun_caster = ortho_job(toward, view.eye, kSunCasterHalfM, 2 * radius);
  d.staged.sun_caster.info[2] = d.sun_caster ? 1.0f : 0.0f;
  d.frame_jobs.back() = d.staged.sun_caster;
  d.staged.ortho[1] = ortho_job(down, centre, radius, radius);
  // The fall's: along the way the rain and the snow come, kept off the level (a gale's snow
  // driven near flat still comes from the sky).
  double fall[3] = {o.fall[0], std::min(o.fall[1], -0.26), o.fall[2]};
  const double fl = std::sqrt(fall[0] * fall[0] + fall[1] * fall[1] + fall[2] * fall[2]);
  for (double& c : fall) c /= fl;
  d.staged.ortho[2] = ortho_job(fall, centre, radius, radius);
  for (uint32_t k = 0; k < kOrthos; ++k)
    d.frame_jobs[size_t(kMaxShadowed) * 6 + k] = d.staged.ortho[k];
  set4(d.staged.weather, o.weather && o.mode == Mode::v2 ? 1 : 0, std::clamp(o.raining, 0.0, 1.0),
       std::clamp(o.spread, 0.0, 1.0), std::max(o.glow, 0.0));
  // The orthographic maps this frame reads (the sun's and the zenith's lit in real time, the
  // zenith's and the fall's under weather), drawn only when their camera moved.
  {
    const bool v2_lights = o.mode == Mode::v2 && o.lighting == Lighting::lights;
    const bool weather_on = o.mode == Mode::v2 && o.weather;
    const bool fog_sun = o.mode == Mode::v2 && o.fog_sun;
    const bool need[kOrthos] = {v2_lights || fog_sun, v2_lights || weather_on, weather_on};
    for (uint32_t k = 0; k < kOrthos; ++k) {
      const bool same = d.ortho_held[k] && same_job(d.ortho_drawn[k], d.staged.ortho[k]);
      d.ortho_fresh[k] = need[k] && !same;
      if (d.ortho_fresh[k]) {
        d.ortho_drawn[k] = d.staged.ortho[k];
        d.ortho_held[k] = true;
      }
    }
  }

  set4(d.staged.info, o.mode == Mode::v2 ? 1 : 0,
       o.lighting == Lighting::lights    ? 1
       : o.lighting == Lighting::rebaked ? 2
                                         : 0,
       double(d.frame_lights.size()), o.ambient);
  set4(d.staged.info2, view.time_s, kCubeSize, kOrthoSize, o.brightness);
  // The bounce's share; negative: the rebake's bounce in its place (this share where it has none).
  const bool rebounce = o.rebake_bounce && o.mode == Mode::v2 && !s.rebaked.bounce.empty();
  const double share = o.lighting == Lighting::lights ? o.bounce : 0;
  const bool filter = o.mode == Mode::v2 ? !o.crisp : o.classic_filtered;
  set4(d.staged.info3, o.minlight, rebounce && share > 0 ? -share : share, o.sky_light,
       filter ? 1 : 0);
  // The relief (v2, a scene with a surface atlas): on, the parallax's depth and reach.
  const bool relief = o.relief && o.mode == Mode::v2 && !s.surface.levels.empty();
  const double parallax = relief ? std::max(o.parallax, 0.0) : 0;
  // The map's sky box: on, and half a texel of the atlas (each face's edge is inset by it).
  const bool box = !s.sky_box.levels.empty() && s.sky_box_face > 0;
  const double inset = box ? 0.5 / double(s.sky_box_face) : 0;
  // w: how strongly a face reflects the room (r_reflections; v2 only).
  set4(d.staged.sky_box, box ? 1 : 0, inset, inset, o.mode == Mode::v2 ? o.reflections : 0);
  // Its turn by the level's clock (the map's skyaxis and skyrotate).
  double turn[3][3];
  sky_box_turn(s.sky_axis, s.sky_rotate, view.time_s, turn);
  for (int r = 0; r < 3; ++r)
    set4(d.staged.sky_turn[r], turn[r][0], turn[r][1], turn[r][2],
         r == 0   ? (o.wave_clock >= 0 ? o.wave_clock : view.time_s)
         : r == 1 ? d.warp_reach
                  : 0);
  // How opaque each liquid is (the see-through pass reads it).
  set4(d.staged.liquid_alpha, o.liquid_alpha[0], o.liquid_alpha[1], o.liquid_alpha[2],
       o.liquid_alpha[3]);
  // The flat colours, linear (the shader multiplies them as it does a texel).
  const auto lin = [](double c) { return srgb_decode(std::clamp(c, 0.0, 1.0)); };
  set4(d.staged.flat_wall, lin(o.wall_colour[0]), lin(o.wall_colour[1]), lin(o.wall_colour[2]),
       o.flat_walls ? 1 : 0);
  set4(d.staged.flat_floor, lin(o.floor_colour[0]), lin(o.floor_colour[1]), lin(o.floor_colour[2]),
       o.flat_floors ? 1 : 0);
  set4(d.staged.fast_sky, lin(o.sky_colour[0]), lin(o.sky_colour[1]), lin(o.sky_colour[2]),
       o.fast_sky ? 1 : 0);
  // w: 1 the figures' shadows over the lightmaps by the picked lights.
  set4(d.staged.detail, std::max(o.picmip, 0), o.fullbright ? 1 : 0, o.from_above ? 1 : 0,
       lightmap_overlay(o) && d.caster_lights > 0 ? 1 : 0);
  set4(d.staged.classic, o.classic_light, o.classic_lift, std::clamp(o.anisotropy, 1, 16),
       o.crisp_sky ? 1 : 0);
  const bool soft = o.software && o.mode == Mode::classic && soft_scene(s);
  const bool face_mips = soft && o.software_view[0] > 0 && o.software_view[1] > 0;
  if (face_mips) {
    GE_ZONE("bsp.soft_mips");
    soft_face_mips(d, view, o);
    device.queue.WriteBuffer(d.soft_mips, 0, d.soft_mip_words.data(), d.soft_mip_words.size() * 4);
  }
  set4(d.staged.soft, soft ? 1 : 0, std::max(o.software_step, 0), o.software_brightest ? 1 : 0,
       face_mips ? 1 : 0);
  // The GL look's rules, the classic mode's alone (the software look's are its own).
  const bool gl = o.mode == Mode::classic && !soft;
  set4(d.staged.gl, gl ? std::max(o.gl_gamma, 0.01) : 1, gl ? std::max(o.gl_light_gain, 0.0) : 1,
       gl ? std::max(o.gl_light_cap, 0.0) : 0,
       (gl && !o.gl_glow ? 1 : 0) + (gl && o.gl_mip_nearest ? 2 : 0) +
           (gl && o.gl_mip_nearest && d.boxed ? 4 : 0) + (gl && d.warp_grid ? 8 : 0));
  set4(d.staged.faces, o.face_alpha && o.mode == Mode::classic ? 1 : 0,
       gl && o.gl_intensity > 1 ? o.gl_intensity : 0, display_blend(d) ? 1 : 0,
       o.painted_light && o.mode == Mode::v2
           ? std::max(o.painted_gain, 0.01) * (o.software_brightest ? -1 : 1)
           : 0);
  set4(d.staged.paint, std::clamp(o.saturation, 0.0, 1.0), o.invert ? 1 : 0,
       std::clamp(o.lightmap_saturation, 0.0, 1.0), std::clamp(o.dlight_falloff, 0, 2));
  set4(d.staged.info4, o.bump, o.pack_sky ? 1 : 0, parallax > 0 ? o.parallax_reach : 0,
       relief ? o.specular : 0);
  set4(d.staged.info5, 1.0 / double(s.light_layers), s.light_layers,
       relief ? std::max(o.relief_strength, 1e-3) : 0, parallax);
  if (lights) {
    GE_ZONE("bsp.grid");
    d.grid_refs = bin_light_grid(d.frame_lights, view.eye, d.grid_rows, d.staged.grid);
  } else {
    d.grid_refs = 0;
    set4(d.staged.grid, 0, 0, 0, 0);
  }
  over_layers(d, s, view);
  if (o.cull) {
    GE_ZONE("bsp.cull");
    prepare_bsp_cull(device, d.cull, s, view.eye, d.culled_frames > 0, o.pvs && !see_through_any(o),
                     d.areas);
    ++d.culled_frames;
  } else {
    d.culled_frames = 0;
  }
  for (int k = 0; k < kLightStyles; ++k)
    d.staged.styles[k] =
        float(o.lerp_styles ? style_level_lerped(d.light_styles[size_t(k)], view.time_s)
              : o.flicker && o.mode == Mode::v2
                  ? style_level_glided(d.light_styles[size_t(k)], view.time_s)
                  : style_level(d.light_styles[size_t(k)], view.time_s));
  const double veil = o.sky_light * o.sky_seen;
  set4(d.staged.veil, veil * o.sky_tint[0], veil * o.sky_tint[1], veil * o.sky_tint[2],
       s.full_light);
  if (s.sky_texture < s.map.textures.size()) {
    // The sky texture's rectangle: any vertex of a sky face carries it.
    for (size_t k = 0; k < s.vertices.size(); ++k) {
      if (s.vertices[k].kind == kSky) {
        std::memcpy(d.staged.sky, s.vertices[k].rect, sizeof d.staged.sky);
        break;
      }
    }
  }
  GE_ZONE("bsp.upload");
  device.queue.WriteBuffer(d.uniform, 0, &d.staged, sizeof d.staged);
  if (!d.frame_lights.empty()) {
    device.queue.WriteBuffer(d.lights, 0, d.frame_lights.data(),
                             d.frame_lights.size() * sizeof(GpuLight));
  }
  if (d.staged.grid[3] > 0) {
    device.queue.WriteBuffer(d.grid, 0, d.grid_rows.data(),
                             (size_t(kGridCells) + 1 + d.grid_refs) * sizeof(uint32_t));
  }
  device.queue.WriteBuffer(d.jobs, 0, d.frame_jobs.data(), d.frame_jobs.size() * sizeof(GpuJob));
  if (d.caster_lights > 0 || d.sun_caster)  // the sun's tile draws them too
    device.queue.WriteBuffer(d.caster_vertices, 0, d.casters.data(),
                             size_t(d.caster_count) * 3 * sizeof(float));
  if (d.movers_dirty) {
    device.queue.WriteBuffer(d.movers, 0, d.mover_rows.data(),
                             d.mover_rows.size() * sizeof(GpuMover));
    d.movers_dirty = false;
  }
}

void set_movers(BspDraw& d, std::span<const Mover> movers) {
  for (const Mover& m : movers) {
    if (m.model == 0 || m.model >= d.mover_rows.size()) continue;
    GpuMover& g = d.mover_rows[m.model];
    const float o[3] = {float(m.offset[0]), float(m.offset[1]), float(m.offset[2])};
    const uint32_t hidden = m.hidden ? 1 : 0;
    const uint32_t frame = m.frame < 0 ? 0 : uint32_t(m.frame) + 1;
    const float* q = m.rotation;
    if (g.range[2] == hidden && g.range[3] == frame && g.offset[0] == o[0] && g.offset[1] == o[1] &&
        g.offset[2] == o[2] && g.rotation[0] == q[0] && g.rotation[1] == q[1] &&
        g.rotation[2] == q[2] && g.rotation[3] == q[3])
      continue;
    g.range[2] = hidden;
    g.range[3] = frame;
    for (int k = 0; k < 3; ++k) g.offset[k] = o[k];
    for (int k = 0; k < 4; ++k) g.rotation[k] = q[k];
    d.movers_dirty = true;
    if (m.model < d.cull.moves.size()) {
      d.cull.moves[m.model] = {o[0], o[1], o[2], float(hidden)};
      if (m.model < d.cull.turns.size()) d.cull.turns[m.model] = {q[0], q[1], q[2], q[3]};
      d.cull.moved = true;
    }
  }
}

void set_texture_rate(BspDraw& d, double frames_per_second) {
  if (d.mover_rows.empty() || d.mover_rows[0].offset[3] == float(frames_per_second)) return;
  d.mover_rows[0].offset[3] = float(frames_per_second);
  d.movers_dirty = true;
}

void set_dynamic_lights(BspDraw& d, std::span<const DynamicLight> lights) {
  d.dynamic.assign(lights.begin(), lights.end());
}

void set_areas(BspDraw& d, std::span<const uint8_t> areas) {
  d.areas.assign(areas.begin(), areas.end());
}

void set_shadow_casters(BspDraw& d, std::span<const float> triangles,
                        std::span<const CasterBox> boxes) {
  d.casters.assign(triangles.begin(), triangles.end());
  d.caster_boxes.assign(boxes.begin(), boxes.end());
}

void set_light_style(BspDraw& d, int style, std::string_view pattern) {
  if (style >= 0 && style < kLightStyles) d.light_styles[size_t(style)] = pattern;
}

void encode_bsp_shadows(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                        wgpu::CommandEncoder& encoder) {
  const bool v2 = d.options.mode == Mode::v2;
  const bool lights = (v2 && d.options.lighting == Lighting::lights) || lightmap_overlay(d.options);
  // The ranges the shadows see: the solid faces (the sky's do not stop the sun).
  const auto draw_solid = [&](wgpu::RenderPassEncoder& pass, uint32_t instance) {
    pass.DrawIndexed(d.range[kSolid][1], 1, d.range[kSolid][0], 0, instance);
  };
  // Only the maps prepare_bsp found stale: the lights new to a slot, the orthographic cameras
  // that moved (the zenith's also for the lightning, and the fall's, with the weather on); timed
  // together as "bsp.shadows".
  const int cube_passes = lights ? int(d.fresh_slots.size()) * 6 : 0;
  const int caster_passes = lights && (d.caster_lights > 0 || d.sun_caster) ? 1 : 0;
  int parts = cube_passes + caster_passes;
  for (uint32_t k = 0; k < kOrthos; ++k) parts += d.ortho_fresh[k] ? 1 : 0;
  if (parts == 0) rec.compute(encoder, "bsp.shadows").End();
  {
    int part = 0;
    const auto shadow_pass = [&](const wgpu::TextureView& view, uint32_t job, bool sky) {
      wgpu::RenderPassDepthStencilAttachment depth{};
      depth.view = view;
      depth.depthLoadOp = wgpu::LoadOp::Clear;
      depth.depthStoreOp = wgpu::StoreOp::Store;
      depth.depthClearValue = 1.0f;
      wgpu::RenderPassDescriptor desc{};
      desc.depthStencilAttachment = &depth;
      wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "bsp.shadows", part++, parts);
      rec.current().draws += sky ? 2 : 1;
      pass.SetPipeline(pipelines.render(d.p_shadow));
      pass.SetBindGroup(0, d.shadow_group);
      pass.SetVertexBuffer(0, d.vertices);
      pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
      draw_solid(pass, job);
      if (sky && d.range[kSky][1] > 0)
        pass.DrawIndexed(d.range[kSky][1], 1, d.range[kSky][0], 0, job);
      pass.End();
    };
    const uint32_t first_ortho = uint32_t(kMaxShadowed * 6);
    if (lights)
      for (const int slot : d.fresh_slots)
        for (int f = 0; f < 6; ++f)
          shadow_pass(d.cube_layers[size_t(slot) * 6 + size_t(f)], uint32_t(slot * 6 + f), true);
    // An orthographic map (the sun's, the zenith's, the fall's) sees its level's sky only through
    // the sky faces: the solid faces' depth, the sky faces that stand nearer marking the stencil,
    // and every texel left unmarked shut at the near plane (kOrthoFormat). A closed level has no
    // sky anywhere, so no light from it and no weather; its seams and cracks let none in.
    const auto ortho_pass = [&](const wgpu::TextureView& view, uint32_t job) {
      wgpu::RenderPassDepthStencilAttachment depth{};
      depth.view = view;
      depth.depthLoadOp = wgpu::LoadOp::Clear;
      depth.depthStoreOp = wgpu::StoreOp::Store;
      depth.depthClearValue = 1.0f;
      depth.stencilLoadOp = wgpu::LoadOp::Clear;
      depth.stencilStoreOp = wgpu::StoreOp::Discard;
      depth.stencilClearValue = 0;
      wgpu::RenderPassDescriptor desc{};
      desc.depthStencilAttachment = &depth;
      wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "bsp.shadows", part++, parts);
      rec.current().draws += 3;
      pass.SetPipeline(pipelines.render(d.p_ortho));
      pass.SetBindGroup(0, d.shadow_group);
      pass.SetVertexBuffer(0, d.vertices);
      pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
      draw_solid(pass, job);
      if (d.range[kSky][1] > 0) {
        pass.SetPipeline(pipelines.render(d.p_ortho_sky));
        pass.SetStencilReference(1);
        pass.DrawIndexed(d.range[kSky][1], 1, d.range[kSky][0], 0, job);
      }
      pass.SetPipeline(pipelines.render(d.p_ortho_shut));
      pass.SetStencilReference(0);
      pass.Draw(3);
      pass.End();
    };
    for (uint32_t k = 0; k < kOrthos; ++k)
      if (d.ortho_fresh[k]) ortho_pass(d.ortho_layers[k], first_ortho + k);
    // The moving casters, every frame: each lit cube's six faces of them alone, every face its
    // tile of the atlas in one pass (a pass a face cost 0.1 ms each on a tiled GPU, whatever it
    // drew).
    if (caster_passes > 0) {
      const uint32_t first_caster = first_ortho + kOrthos;
      wgpu::RenderPassDepthStencilAttachment depth{};
      depth.view = d.caster_target;
      depth.depthLoadOp = wgpu::LoadOp::Clear;
      depth.depthStoreOp = wgpu::StoreOp::Store;
      depth.depthClearValue = 1.0f;
      wgpu::RenderPassDescriptor desc{};
      desc.depthStencilAttachment = &depth;
      wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "bsp.shadows", part++, parts);
      pass.SetPipeline(pipelines.render(d.p_caster));
      pass.SetBindGroup(0, d.shadow_group);
      pass.SetVertexBuffer(0, d.caster_vertices);
      const float size = float(kCasterSize);
      for (int n = 0; n < d.caster_lights; ++n)
        for (int f = 0; f < 6; ++f) {
          const uint32_t from = d.caster_face_first[n * 6 + f],
                         to = d.caster_face_first[n * 6 + f + 1];
          if (from == to) continue;  // no caster reaches this face: left clear
          pass.SetViewport(float(f) * size, float(n) * size, size, size, 0, 1);
          for (uint32_t r = from; r < to; r += 2) {
            ++rec.current().draws;
            pass.Draw(d.caster_runs[r + 1], 1, d.caster_runs[r],
                      first_caster + uint32_t(n * 6 + f));
          }
        }
      if (d.sun_caster) {
        pass.SetViewport(0, float(kCasterLights) * size, size, size, 0, 1);
        ++rec.current().draws;
        pass.Draw(d.caster_count, 1, 0, first_caster + uint32_t(kCasterLights * 6));
      }
      pass.End();
    }
  }
}

void encode_bsp(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                wgpu::CommandEncoder& encoder, const r::FrameTargets& targets,
                const r::FrameGroup& frame) {
  if (!world_look_made(d)) return;  // said once: no pipeline of this look in this load
  const bool v2 = d.options.mode == Mode::v2;
  encode_bsp_shadows(d, pipelines, rec, encoder);
  // The map: every kind's faces, or (culled) a phase's, drawn into the targets; the late phase
  // over what the early one drew.
  const bool culled = d.options.cull && d.cull.chunks > 0;
  const auto draw_pass = [&](std::string_view name, int phase) {
    wgpu::RenderPassColorAttachment colours[3]{};
    colours[0].view = targets.hdr_view;
    colours[1].view = targets.motion_view;
    colours[2].view = d.mask_view;
    const auto load = phase == 1 ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
    for (auto& c : colours) {
      c.loadOp = load;
      c.storeOp = wgpu::StoreOp::Store;
      c.clearValue = {0, 0, 0, 0};
    }
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = load;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0.0f;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 3;
    desc.colorAttachments = colours;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
    pass.SetPipeline(pipelines.render(d.p_draw[size_t(world_look(d))]));
    pass.SetBindGroup(0, frame.ground);
    pass.SetBindGroup(1, d.group);
    pass.SetVertexBuffer(0, d.vertices);
    pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
    const Kind drawn[] = {kSolid, kSky, kWarp, kTele, kWater, kSlime, kLava};
    for (Kind k : drawn) {
      if (!drawn_here(d.options, k) || see_through(d.options, k)) continue;
      if (d.range[k][1] == 0) continue;
      if (culled)
        pass.DrawIndexedIndirect(d.cull.args, cull_args_at(phase, k));
      else
        pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
      ++rec.current().draws;
    }
    pass.End();
  };
  // THE SOFTWARE LOOK'S FACE NUMBERS, before the faces are drawn: every face the passes below
  // draw, whole (no culling: a face left out would break no run), its number a pixel where it is
  // the nearest; the depth is cleared again by the draw. `soft_span` reads the runs from it.
  if (d.staged.soft[3] > 0.5f && d.face_ids_view) {
    wgpu::RenderPassColorAttachment colour{};
    colour.view = d.face_ids_view;
    colour.loadOp = wgpu::LoadOp::Clear;
    colour.storeOp = wgpu::StoreOp::Store;
    colour.clearValue = {0, 0, 0, 0};
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0.0f;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &colour;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp.ids");
    pass.SetPipeline(pipelines.render(d.p_ids));
    pass.SetBindGroup(0, frame.ground);
    pass.SetBindGroup(1, d.ids_group);
    pass.SetVertexBuffer(0, d.vertices);
    pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
    for (Kind k : {kSolid, kSky, kWarp, kTele, kWater, kSlime, kLava}) {
      if (!drawn_here(d.options, k) || see_through(d.options, k) || d.range[k][1] == 0) continue;
      pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
      ++rec.current().draws;
    }
    pass.End();
  }
  if (culled) {
    encode_bsp_cull(d.cull, pipelines, rec, encoder, frame, 0);
    draw_pass("bsp", 0);
    r::encode_hiz(d.cull.hiz, pipelines, rec, encoder);
    encode_bsp_cull(d.cull, pipelines, rec, encoder, frame, 1);
    draw_pass("bsp.late", 1);
  } else {
    draw_pass("bsp", 0);
  }
  // THE SEE-THROUGH LIQUIDS AND WINDOWS, over everything the passes above drew (both phases').
  if (see_through_pass(d)) {
    wgpu::RenderPassColorAttachment colours[3]{};
    colours[0].view = targets.hdr_view;
    colours[1].view = targets.motion_view;
    colours[2].view = d.mask_view;
    for (auto& c : colours) {
      c.loadOp = wgpu::LoadOp::Load;
      c.storeOp = wgpu::StoreOp::Store;
    }
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Load;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 3;
    desc.colorAttachments = colours;
    desc.depthStencilAttachment = &depth;
    const bool display = display_blend(d);
    // One blend over the frame behind: the copy, then the faces. `layer` (the software look): only
    // that layer's see-through faces, their numbers drawn first (each face whole, whatever stands
    // before it: its texels step in spans from where the face's row starts); `rest`: the liquids
    // and, with no layers, every see-through face.
    const bool layered =
        display && d.staged.soft[3] > 0.5f && d.face_ids_view && !d.over_layers.empty();
    const auto blend = [&](const std::vector<std::array<uint32_t, 2>>* layer, bool rest) {
      if (layer) {
        wgpu::RenderPassColorAttachment ids{};
        ids.view = d.face_ids_view;
        ids.loadOp = wgpu::LoadOp::Clear;
        ids.storeOp = wgpu::StoreOp::Store;
        ids.clearValue = {0, 0, 0, 0};
        wgpu::RenderPassDescriptor ids_desc{};
        ids_desc.colorAttachmentCount = 1;
        ids_desc.colorAttachments = &ids;
        ids_desc.depthStencilAttachment = &depth;
        wgpu::RenderPassEncoder ip = rec.render(encoder, ids_desc, "bsp.ids.over");
        ip.SetPipeline(pipelines.render(d.p_ids_over));
        ip.SetBindGroup(0, frame.ground);
        ip.SetBindGroup(1, d.ids_group);
        ip.SetVertexBuffer(0, d.vertices);
        ip.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
        for (const auto& [first, count] : *layer) {
          ip.DrawIndexed(count, 1, first, 0, 0);
          ++rec.current().draws;
        }
        ip.End();
      }
      if (display) {  // the frame behind the see-through faces, for their blend
        wgpu::RenderPassColorAttachment copy{};
        copy.view = d.scene_copy_view;
        copy.loadOp = wgpu::LoadOp::Clear;
        copy.storeOp = wgpu::StoreOp::Store;
        copy.clearValue = {0, 0, 0, 0};
        wgpu::RenderPassDescriptor copy_desc{};
        copy_desc.colorAttachmentCount = 1;
        copy_desc.colorAttachments = &copy;
        wgpu::RenderPassEncoder cp = rec.render(encoder, copy_desc, "bsp.scene_copy");
        cp.SetPipeline(pipelines.render(d.p_copy));
        cp.SetBindGroup(0, d.copy_group);
        cp.Draw(3);
        ++rec.current().draws;
        cp.End();
      }
      wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp.liquids");
      pass.SetPipeline(pipelines.render(d.p_liquid[size_t(world_look(d))]));
      pass.SetBindGroup(0, frame.ground);
      pass.SetBindGroup(1, display ? d.scene_group : d.group);
      pass.SetVertexBuffer(0, d.vertices);
      if (rest) {
        pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
        for (Kind k : {kWarp, kTele, kWater, kSlime, kLava, kGlass, kGlassThin, kWarpGlass,
                       kWarpGlassThin}) {
          const bool glass =
              k == kGlass || k == kGlassThin || k == kWarpGlass || k == kWarpGlassThin;
          if (!drawn_here(d.options, k) || d.range[k][1] == 0 || (glass && layered) ||
              (!own_alpha(d.options, k) &&
               (!see_through(d.options, k) || alpha_of(d.options, k) <= 0)))
            continue;
          for (int phase = 0; phase < (culled ? 2 : 1); ++phase) {
            if (culled)
              pass.DrawIndexedIndirect(d.cull.args, cull_args_at(phase, k));
            else
              pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
            ++rec.current().draws;
          }
        }
      }
      if (layer) {
        pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
        for (const auto& [first, count] : *layer) {
          pass.DrawIndexed(count, 1, first, 0, 0);
          ++rec.current().draws;
        }
      }
      pass.End();
    };
    // The software look blends its see-through faces one layer over another, the farthest first
    // (`over_layers`), each over the frame as the layers before it left it.
    if (layered) {
      for (size_t i = 0; i < d.over_layers.size(); ++i) blend(&d.over_layers[i], i == 0);
    } else {
      blend(nullptr, true);
    }
  }
  if (v2) {
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Load;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp.sky");
    pass.SetPipeline(pipelines.render(d.p_fix));
    pass.SetBindGroup(0, d.fix_group);
    pass.Draw(3);
    ++rec.current().draws;
    pass.End();
  } else {
    rec.compute(encoder, "bsp.sky").End();
  }
}

void encode_bsp_veil(const BspDraw& d, const gpu::PipelineSet& pipelines,
                     render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                     const render::FrameTargets& targets) {
  const Options& o = d.options;
  const float* k = d.staged.veil;
  if (o.mode != Mode::v2 || (k[0] == 1 && k[1] == 1 && k[2] == 1)) {
    rec.compute(encoder, "bsp.veil").End();
    return;
  }
  wgpu::RenderPassColorAttachment colour{};
  colour.view = targets.hdr_view;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp.veil");
  pass.SetPipeline(pipelines.render(d.p_veil));
  pass.SetBindGroup(0, d.fix_group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

r::PrecipShelter bsp_shelter(const BspDraw& d) {
  r::PrecipShelter h;
  h.maps = d.orthos_view;
  h.layer = 2;
  const GpuJob& j = d.staged.ortho[2];
  for (int k = 0; k < 3; ++k) {
    h.o[k] = j.o[k];
    h.x[k] = j.x[k];
    h.y[k] = j.y[k];
    h.z[k] = j.z[k];
  }
  h.half = j.o[3];
  h.depth = j.info[1];
  h.size = kOrthoSize;
  h.spread = d.staged.weather[2];
  return h;
}

}  // namespace ge::brush::app
