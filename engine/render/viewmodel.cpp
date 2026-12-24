// The view-model pass: the held models' upload (frames, attributes, triangles, the flash's flags,
// the skins' atlas), a draw packed for the shader (the placement, the lens, the light, the view's
// basis), the pipelines and the two encodes.
//
// ge:summary The view-model pass: the upload, the packed draw, the pipelines and the encodes
// ge:keywords render viewmodel upload atlas pack_held_draw held_depth_floor held_candela lamp_of
// ge:keywords pipelines encode viewport depth-range liquid wet cloak scene-copy
// ge:skill render
// ge:test tests/render_viewmodel_test.cpp
#include "render/viewmodel.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
#include "render/assemble.hpp"
#include "render/material_maps.hpp"
#include "render/room_probe.hpp"
#include "render/shadows.hpp"
#include "render/viewmodel.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
namespace libm = core::libm;

// viewmodel.wgsl's HeldModel.
struct GpuModel {
  uint32_t at[4];     // first vertex, vertex count, first index, first attribute
  uint32_t rect[4];   // the skin's place in the atlas (w 0: none)
  uint32_t more[4];   // the first triangle's flag; the bits of its own light's strength (rgb)
  uint32_t picks[4];  // its first flake's landing triangle
};
static_assert(sizeof(GpuModel) == 64, "match viewmodel.wgsl's HeldModel");

void rows_of(const viewmodel::Placement& p, float out[12]) {
  for (int i = 0; i < 12; ++i) out[i] = static_cast<float>(p.m[i]);
}

// How far a model reaches along the held frame's z in its first frame, its flash left out.
std::array<float, 2> reach_of(const viewmodel::HeldModel& m) {
  std::array<float, 2> r{0, 0};
  bool first = true;
  for (size_t i = 0; i < m.indices.size(); ++i) {
    if (i / 3 < m.flame.size() && m.flame[i / 3] != 0) continue;
    const float z = m.frames[0].positions[size_t{m.indices[i]} * 3 + 2];
    r = first ? std::array<float, 2>{z, z}
              : std::array<float, 2>{std::min(r[0], z), std::max(r[1], z)};
    first = false;
  }
  return r;
}

// Each model's material pictures and what a draw binds of them (none for a model without).
void upload_materials(gpu::Device& device, HeldModels& held,
                      std::span<const viewmodel::HeldModel> models) {
  held.material_maps.assign(models.size(), nullptr);
  held.material_views.assign(models.size(), nullptr);
  held.materials.assign(models.size(), nullptr);
  held.has_material = false;
  for (size_t m = 0; m < models.size(); ++m) {
    const viewmodel::Skin& s = models[m].skin;
    if (!s.has_material() || models[m].uv.empty()) continue;
    const MaterialMaps maps =
        pack_material_maps({&s.image, &s.normal, &s.surface, &s.emissive, s.rough, s.metal});
    if (maps.levels.empty()) continue;
    held.material_maps[m] =
        make_material_texture(device, "viewmodel.material", maps, held.material_views[m]);
    held.has_material = true;
  }
  if (!held.has_material) return;
  held.material_layout =
      make_layout(device, "viewmodel.material", {Slot::texture_array, Slot::sampler, Slot::cube},
                  wgpu::ShaderStage::Fragment);
  held.material_sampler = material_sampler(device);
  held.no_room = make_blank_cube(device, "viewmodel.no-room", held.no_room_view);
  set_viewmodel_probe(device, held, nullptr);
}

}  // namespace

double held_depth_floor(double near_m, double guard_m) {
  if (!(guard_m > 0) || !(near_m > 0)) return 0.9;
  const double f = near_m / guard_m;
  return f < 0.9 ? f : 0.9;
}

float held_candela(float intensity, double white_lux) {
  return static_cast<float>(intensity * white_lux);
}

LocalLight lamp_of(const viewmodel::PointLight& light, double white_lux) {
  LocalLight l;
  for (int k = 0; k < 3; ++k) {
    l.position[k] = light.position[k];
    l.colour[k] = light.colour[k];
  }
  l.candela = held_candela(light.intensity, white_lux);
  l.range_m = light.range_m;
  l.radius_m = light.radius_m;
  return l;
}

GpuHeldDraw pack_held_draw(const HeldDraw& d, const FrameView& view, uint32_t width,
                           uint32_t height, double guard_m) {
  GpuHeldDraw g{};
  rows_of(d.now, g.now);
  rows_of(d.last, g.last);
  for (int k = 0; k < 3; ++k) {
    g.moved[k] = static_cast<float>(d.now.moved_m[k]);
    g.last_moved[k] = static_cast<float>(d.last.moved_m[k]);
  }
  const double aspect = static_cast<double>(width) / static_cast<double>(height);
  const double gun = d.fov_y > 0 ? d.fov_y : d.now.fov_y > 0 ? d.now.fov_y : view.fov_y;
  const double tan_y = libm::tan(gun * 0.5);
  // A mirrored gun's lens flips x (the shader swaps each triangle's corners to keep its front).
  g.lens[0] = static_cast<float>((d.now.mirror ? -1.0 : 1.0) / (tan_y * aspect));
  g.lens[1] = static_cast<float>(1.0 / tan_y);
  g.lens[2] = static_cast<float>(kHeldNearM);
  g.lens[3] = static_cast<float>(held_depth_floor(view.near_m, guard_m));
  g.info[0] = static_cast<uint32_t>(std::max(d.frame_a, 0));
  g.info[1] = static_cast<uint32_t>(std::max(d.frame_b, 0));
  g.info[2] = d.model;
  g.info[3] = (d.lamps ? 1u : 0u) | (d.hide_flame ? 2u : 0u) | (d.hide_hands ? 4u : 0u) |
              (d.liquid.on ? 8u : 0u) | (d.smooth ? 16u : 0u);
  g.mix[0] = d.blend;
  g.mix[1] = d.outdoor;
  g.mix[2] = static_cast<float>(d.white_lux);
  g.mix[3] = d.light.floor;
  const viewmodel::Lighting& l = d.light;
  for (int k = 0; k < 3; ++k) {
    g.ambient[k] = l.ambient[k];
    g.direct[k] = l.direct[k];
    g.toward[k] = l.toward[k];
  }
  g.tone[0] = l.knee;
  g.tone[1] = l.most;
  g.tone[2] = std::clamp(d.cloak, 0.0f, 1.0f);
  g.tone[3] = std::clamp(d.cloak_falter, 0.0f, 1.0f);
  g.ambient[3] = l.gloss;
  g.direct[3] = static_cast<float>(l.shininess);
  const int count = std::clamp(l.count, 0, viewmodel::kHeldLights);
  g.toward[3] = static_cast<float>(count);
  for (int i = 0; i < count; ++i) {
    const viewmodel::HeldLight& h = l.lights[i];
    float* o = g.lights[i];
    o[0] = h.at[0];
    o[1] = h.at[1];
    o[2] = h.at[2];
    o[3] = h.range_m;
    o[4] = h.rgb[0];
    o[5] = h.rgb[1];
    o[6] = h.rgb[2];
    o[7] = h.radius_m;
  }
  pack_warp(d.warp, g.warp);
  // The view's basis in the world, as the frame's camera has it: the view matrix's rows are the
  // right, the up and the backward. A mirrored gun's right is the view's left, so its points,
  // seen in the world (the sun's shadow, the lamps), are where the flipped picture shows them.
  const CameraMatrices cam = camera_matrices(view, aspect);
  const float side = d.now.mirror ? -1.0f : 1.0f;
  for (int i = 0; i < 3; ++i) {
    g.right[i] = side * cam.view.m[i * 4 + 0];
    g.up[i] = cam.view.m[i * 4 + 1];
    g.forward[i] = -cam.view.m[i * 4 + 2];
  }
  g.right[3] = static_cast<float>(libm::tan(view.fov_y * 0.5) / tan_y);
  g.up[3] = static_cast<float>(view.shift_y);  // the gun rides the view's shift
  g.forward[3] = 1 - std::clamp(d.opacity, 0.0f, 1.0f);
  if (d.liquid.on) {
    const HeldLiquid& q = d.liquid;
    g.liquid[0] = static_cast<float>(q.level - view.eye[1]);
    g.liquid[1] = static_cast<float>(std::max(q.rise_m, 0.0));
    g.liquid[2] = q.ripple_m;
    g.liquid[3] = static_cast<float>(view.near_m);
    for (int k = 0; k < 3; ++k) {
      g.liquid_c[k] = std::max(q.c[k], 0.0f);
      g.liquid_kd[k] = std::max(q.kd[k], 0.0f);
      g.liquid_veil[k] = q.veil[k];
      g.liquid_through[k] = q.through[k];
    }
    g.liquid_through[3] = q.shimmer;
    g.liquid_c[3] = std::clamp(q.surface, 0.0f, 1.0f);
    g.liquid_at[0] = static_cast<float>(view.eye[0] - std::floor(view.eye[0]));
    g.liquid_at[1] = static_cast<float>(view.eye[2] - std::floor(view.eye[2]));
    g.liquid_kd[3] = q.line;
    g.liquid_veil[3] = q.bend;
  }
  return g;
}

bool create_viewmodel(gpu::Device& device, gpu::PipelineSet& pipelines, HeldModels& held,
                      const wgpu::BindGroupLayout& frame,
                      std::span<const viewmodel::HeldModel> models, const HeldSettings& settings) {
  if (models.empty()) return false;
  held.settings = settings;
  // The skins' places, packed as the morph meshes' are (their sizes alone).
  std::vector<MorphModel> sizes(models.size());
  for (size_t m = 0; m < models.size(); ++m) {
    const assets::Image& img = models[m].skin.image;
    if (!img.rgba.empty()) {
      sizes[m].skin.width = static_cast<uint32_t>(img.width);
      sizes[m].skin.height = static_cast<uint32_t>(img.height);
    }
  }
  std::vector<AtlasRect> rects;
  if (!pack_morph_atlas(sizes, rects)) return false;

  std::vector<GpuModel> table(models.size());
  std::vector<uint32_t> vertices;  // four words a vertex a frame (pack_morph_vertex)
  std::vector<float> attrs;
  std::vector<uint32_t> indices, tri_flags;
  uint32_t atlas_h = 1;
  held.index_counts.clear();
  held.landable.clear();
  held.frame_counts.clear();
  held.reach.clear();
  for (size_t m = 0; m < models.size(); ++m) {
    const viewmodel::HeldModel& hm = models[m];
    const uint32_t n = hm.vertex_count();
    const bool skinned = !hm.skin.image.rgba.empty() && hm.uv.size() >= size_t{n} * 2;
    table[m].at[0] = static_cast<uint32_t>(vertices.size() / 4);
    table[m].at[1] = n;
    table[m].at[2] = static_cast<uint32_t>(indices.size());
    table[m].at[3] = static_cast<uint32_t>(attrs.size() / 4);
    if (skinned) {
      table[m].rect[0] = rects[m].x;
      table[m].rect[1] = rects[m].y;
      table[m].rect[2] = rects[m].w;
      table[m].rect[3] = rects[m].h;
      atlas_h = std::max(atlas_h, rects[m].y + rects[m].h);
    }
    table[m].more[0] = static_cast<uint32_t>(tri_flags.size());
    std::memcpy(&table[m].more[1], hm.skin.emissive_rgb, sizeof hm.skin.emissive_rgb);
    for (const viewmodel::HeldFrame& f : hm.frames) {
      for (uint32_t v = 0; v < n; ++v) {
        uint32_t w[4];
        pack_morph_vertex(&f.positions[size_t{v} * 3], &f.normals[size_t{v} * 3], w);
        vertices.insert(vertices.end(), w, w + 4);
      }
    }
    for (uint32_t v = 0; v < n; ++v) {
      const float anchor = v < hm.anchor.size() ? hm.anchor[v] : 0;
      if (skinned) {
        attrs.insert(attrs.end(), {hm.uv[size_t{v} * 2], hm.uv[size_t{v} * 2 + 1], 0, anchor});
      } else if (hm.colour.size() >= size_t{v} * 3 + 3) {
        const float* c = &hm.colour[size_t{v} * 3];
        attrs.insert(attrs.end(), {c[0], c[1], c[2], anchor});
      } else {
        attrs.insert(attrs.end(), {0.6f, 0.6f, 0.6f, anchor});  // the reference's grey
      }
    }
    indices.insert(indices.end(), hm.indices.begin(), hm.indices.end());
    const size_t tris = hm.indices.size() / 3;
    held.reach.push_back(reach_of(hm));
    for (size_t t = 0; t < tris; ++t) {
      const bool flame = t < hm.flame.size() && hm.flame[t] != 0;
      const bool hand = t < hm.hand.size() && hm.hand[t] != 0;
      tri_flags.push_back((flame ? 1u : 0u) | (hand ? 2u : 0u));
    }
    held.index_counts.push_back(static_cast<uint32_t>(tris * 3));
    held.frame_counts.push_back(static_cast<uint32_t>(hm.frames.size()));
  }
  // The triangles flakes land on, after every model's own.
  for (size_t m = 0; m < models.size(); ++m) {
    table[m].picks[0] = static_cast<uint32_t>(indices.size());
    held.landable.push_back(!models[m].frames.empty() &&
                            flake_picks(models[m].frames[0].positions, models[m].indices, indices));
  }
  // The atlas: each skin's colour, in alpha its glow (255) or its shine (0..127: Skin::shine
  // halved, 127 where the skin has none).
  std::vector<uint8_t> atlas(size_t{kMorphAtlasSize} * atlas_h * 4, 0);
  for (size_t m = 0; m < models.size(); ++m) {
    if (table[m].rect[2] == 0) continue;
    const viewmodel::Skin& s = models[m].skin;
    const uint32_t w = rects[m].w, h = rects[m].h;
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        const size_t src = size_t{y} * w + x;
        const size_t dst = (size_t{rects[m].y + y} * kMorphAtlasSize + rects[m].x + x) * 4;
        std::memcpy(&atlas[dst], &s.image.rgba[src * 4], 3);
        const bool lit_self = src < s.glow.size() && s.glow[src] != 0;
        const uint8_t shine = src < s.shine.size() ? s.shine[src] : 255;
        atlas[dst + 3] = lit_self ? 255 : static_cast<uint8_t>(shine >> 1);
      }
    }
  }

  auto upload = [&](const char* label, const void* data, size_t bytes) {
    wgpu::Buffer b = make_buffer(device, label, bytes < 16 ? 16 : bytes, BU::Storage);
    if (bytes > 0) device.queue.WriteBuffer(b, 0, data, bytes);
    return b;
  };
  held.models = upload("viewmodel.models", table.data(), table.size() * sizeof(GpuModel));
  held.vertices = upload("viewmodel.vertices", vertices.data(), vertices.size() * sizeof(uint32_t));
  held.attrs = upload("viewmodel.attrs", attrs.data(), attrs.size() * sizeof(float));
  held.indices = upload("viewmodel.indices", indices.data(), indices.size() * sizeof(uint32_t));
  held.flags = upload("viewmodel.flags", tri_flags.data(), tri_flags.size() * sizeof(uint32_t));
  held.draws =
      make_buffer(device, "viewmodel.draws", kMaxHeldDraws * sizeof(GpuHeldDraw), BU::Storage);
  held.atlas = make_texture(device, "viewmodel.atlas", kMorphAtlasSize, atlas_h, 1,
                            wgpu::TextureFormat::RGBA8Unorm,
                            wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = held.atlas;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kMorphAtlasSize * 4;
  layout.rowsPerImage = atlas_h;
  wgpu::Extent3D size{kMorphAtlasSize, atlas_h, 1};
  device.queue.WriteTexture(&dst, atlas.data(), atlas.size(), &layout, &size);
  held.staged.assign(kMaxHeldDraws, GpuHeldDraw{});
  held.staged_models.assign(kMaxHeldDraws, 0);
  held.staged_flakes.assign(kMaxHeldDraws, 0);
  held.staged_wet.assign(kMaxHeldDraws, 0);
  held.staged_material.assign(kMaxHeldDraws, 0);
  held.staged_cloak.assign(kMaxHeldDraws, 0);
  upload_materials(device, held, models);

  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  held.layout =
      make_layout(device, "viewmodel",
                  {Slot::storage_read, Slot::storage_read, Slot::storage_read, Slot::storage_read,
                   Slot::storage_read, Slot::storage_read, Slot::texture},
                  vf);
  held.group = make_group(device, "viewmodel", held.layout,
                          {held.models, held.vertices, held.attrs, held.indices, held.flags,
                           held.draws, held.atlas.CreateView()});
  held.cloak_layout =
      make_layout(device, "viewmodel.cloak",
                  {Slot::storage_read, Slot::storage_read, Slot::storage_read, Slot::storage_read,
                   Slot::storage_read, Slot::storage_read, Slot::texture, Slot::texture},
                  vf);
  held.behind = nullptr;
  held.cloak_group = nullptr;
  held.shadows = no_sun_shadows(device);
  wgpu::ShaderModule module = gpu::create_shader(device, wgsl::viewmodel, "viewmodel");
  wgpu::PipelineLayout pipeline_layout =
      make_pipeline_layout(device, "viewmodel", {frame, held.layout, sun_shadow_layout(device)});

  // `over`: the colour laid over the target by its alpha (a wet draw leaves a share of the
  // surface's picture over what is under it); the motion is written whole either way.
  auto build = [&](const char* label, const char* entry, std::span<wgpu::ColorTargetState> out,
                   const char* vertex = "vs_main", bool over = false) {
    wgpu::BlendState blend{};
    blend.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
    blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    blend.alpha.srcFactor = wgpu::BlendFactor::One;
    blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    if (over) out[0].blend = &blend;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = entry;
    fragment.targetCount = out.size();
    fragment.targets = out.data();
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed z
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = label;
    desc.layout = pipeline_layout;
    desc.vertex.module = module;
    desc.vertex.entryPoint = vertex;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.frontFace = wgpu::FrontFace::CW;
    desc.primitive.cullMode = wgpu::CullMode::Back;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    return pipelines.add_render(device, desc);
  };
  wgpu::ColorTargetState hdr[2]{};
  hdr[0].format = kHdrFormat;
  hdr[1].format = kMotionFormat;
  wgpu::ColorTargetState bytes[1]{};
  bytes[0].format = wgpu::TextureFormat::RGBA8Unorm;
  held.has_resolved = settings.resolved;
  held.plain.draw = build("viewmodel.draw", "fs_main", hdr);
  held.plain.wet = build("viewmodel.wet", "fs_wet", hdr, "vs_wet", true);
  pipeline_layout = make_pipeline_layout(device, "viewmodel.cloak",
                                         {frame, held.cloak_layout, sun_shadow_layout(device)});
  held.plain.cloak_wet = build("viewmodel.cloak-wet", "fs_cloak_wet", hdr, "vs_wet", true);
  hdr[0].blend = nullptr;
  held.plain.cloak = build("viewmodel.cloak", "fs_cloak", hdr);
  pipeline_layout =
      make_pipeline_layout(device, "viewmodel", {frame, held.layout, sun_shadow_layout(device)});
  held.plain.flakes = add_flakes(device, pipelines, "viewmodel.flakes", module, pipeline_layout);
  if (settings.resolved) held.plain.resolved = build("viewmodel.resolved", "fs_resolved", bytes);
  held.material = held.plain;
  if (held.has_material) {
    // The same three with the material look cut in: a module of its own, so a model without one
    // is drawn by the shader it always was.
    const std::string_view features[] = {"material"};
    module = gpu::create_shader(device, wgsl::viewmodel, {features, {}}, "viewmodel");
    pipeline_layout =
        make_pipeline_layout(device, "viewmodel.material",
                             {frame, held.layout, sun_shadow_layout(device), held.material_layout});
    held.material.draw = build("viewmodel.draw[material]", "fs_main", hdr);
    held.material.wet = build("viewmodel.wet[material]", "fs_wet", hdr, "vs_wet", true);
    if (settings.resolved) {
      held.material.resolved = build("viewmodel.resolved[material]", "fs_resolved", bytes);
    }
    pipeline_layout = make_pipeline_layout(
        device, "viewmodel.cloak[material]",
        {frame, held.cloak_layout, sun_shadow_layout(device), held.material_layout});
    held.material.cloak_wet =
        build("viewmodel.cloak-wet[material]", "fs_cloak_wet", hdr, "vs_wet", true);
    hdr[0].blend = nullptr;
    held.material.cloak = build("viewmodel.cloak[material]", "fs_cloak", hdr);
  }
  return true;
}

void bind_viewmodel_shadows(HeldModels& held, const wgpu::BindGroup& shadows) {
  held.shadows = shadows;
}

void set_viewmodel_probe(gpu::Device& device, HeldModels& held, const wgpu::TextureView* cube) {
  for (size_t m = 0; m < held.materials.size(); ++m) {
    if (!held.material_views[m]) continue;
    held.materials[m] = make_group(
        device, "viewmodel.material", held.material_layout,
        {held.material_views[m], held.material_sampler, cube ? *cube : held.no_room_view});
  }
}

void prepare_viewmodel(gpu::Device& device, HeldModels& held, std::span<const HeldDraw> draws,
                       const FrameView& view, uint32_t width, uint32_t height) {
  held.drawn = 0;
  held.dropped = 0;
  held.cloaked = false;
  held.depth_floor = static_cast<float>(held_depth_floor(view.near_m, held.settings.guard_m));
  for (const HeldDraw& d : draws) {
    if (d.model >= held.index_counts.size()) continue;
    if (held.drawn == kMaxHeldDraws) {
      ++held.dropped;
      continue;
    }
    HeldDraw clamped = d;
    const int last = static_cast<int>(held.frame_counts[d.model]) - 1;
    clamped.frame_a = std::clamp(d.frame_a, 0, last);
    clamped.frame_b = std::clamp(d.frame_b, 0, last);
    held.staged[held.drawn] = pack_held_draw(clamped, view, width, height, held.settings.guard_m);
    std::copy(held.reach[d.model].begin(), held.reach[d.model].end(),
              &held.staged[held.drawn].liquid_at[2]);
    held.staged_models[held.drawn] = d.model;
    held.staged_cloak[held.drawn] = held.staged[held.drawn].tone[2] > 0 ? 1 : 0;
    held.cloaked = held.cloaked || held.staged_cloak[held.drawn] != 0;
    held.staged_wet[held.drawn] = d.liquid.on ? 1 : 0;
    // Always near: as many as it is short of whole for.
    held.staged_flakes[held.drawn] =
        d.liquid.on || held.staged_cloak[held.drawn] != 0 || !held.landable[d.model]
            ? 0
            : flake_count(d.warp, 0, 1, kHeldFlakes);
    held.staged_material[held.drawn] = d.material && held.materials[d.model] ? 1 : 0;
    ++held.drawn;
  }
  if (held.drawn > 0) {
    device.queue.WriteBuffer(held.draws, 0, held.staged.data(), held.drawn * sizeof(GpuHeldDraw));
  }
  if (held.cloaked &&
      (!held.behind || held.behind.GetWidth() != width || held.behind.GetHeight() != height)) {
    held.behind = make_texture(device, "viewmodel.behind", width, height, 1, kHdrFormat,
                               wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
    held.cloak_group = make_group(device, "viewmodel.cloak", held.cloak_layout,
                                  {held.models, held.vertices, held.attrs, held.indices, held.flags,
                                   held.draws, held.atlas.CreateView(), held.behind.CreateView()});
  }
}

namespace {

// `resolved`: the reference's twin, whose pipelines draw no liquid.
void draw_all(const HeldModels& held, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
              wgpu::RenderPassEncoder& pass, bool resolved, const wgpu::BindGroup& frame) {
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(2, held.shadows);
  for (uint32_t k = 0; k < held.drawn; ++k) {
    const bool material = held.staged_material[k] != 0;
    const HeldPipelines& look = material ? held.material : held.plain;
    const bool cloak = !resolved && held.staged_cloak[k] != 0;
    const bool wet = held.staged_wet[k] != 0;
    pass.SetPipeline(pipelines.render(resolved ? look.resolved
                                      : cloak  ? (wet ? look.cloak_wet : look.cloak)
                                      : wet    ? look.wet
                                               : look.draw));
    pass.SetBindGroup(1, cloak ? held.cloak_group : held.group);
    if (material) pass.SetBindGroup(3, held.materials[held.staged_models[k]]);
    pass.Draw(held.index_counts[held.staged_models[k]], 1, 0, k);
    ++rec.current().draws;
    if (resolved || held.staged_flakes[k] == 0) continue;
    pass.SetPipeline(pipelines.render(held.plain.flakes));
    pass.Draw(held.staged_flakes[k] * 6, 1, 0, k);
    ++rec.current().draws;
  }
}

}  // namespace

void encode_viewmodel(const HeldModels& held, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                      const wgpu::BindGroup& frame) {
  if (held.drawn == 0) return rec.idle(encoder, "viewmodel");
  if (held.cloaked) {
    wgpu::TexelCopyTextureInfo src{}, dst{};
    src.texture = targets.hdr;
    dst.texture = held.behind;
    const wgpu::Extent3D size{std::min(targets.width, held.behind.GetWidth()),
                              std::min(targets.height, held.behind.GetHeight()), 1};
    encoder.CopyTextureToTexture(&src, &dst, &size);
  }
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = targets.hdr_view;
  colours[1].view = targets.motion_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Load;
    c.storeOp = wgpu::StoreOp::Store;
  }
  motion_ops(colours[1], targets);
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "viewmodel");
  // The gun's own depth range: in front of the world past the guard.
  pass.SetViewport(0, 0, static_cast<float>(targets.width), static_cast<float>(targets.height),
                   held.depth_floor, 1);
  draw_all(held, pipelines, rec, pass, false, frame);
  pass.End();
}

void encode_viewmodel_resolved(const HeldModels& held, const gpu::PipelineSet& pipelines,
                               FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                               const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                               uint32_t width, uint32_t height, const wgpu::BindGroup& frame) {
  wgpu::RenderPassColorAttachment c{};
  c.view = colour;
  c.loadOp = wgpu::LoadOp::Clear;
  c.storeOp = wgpu::StoreOp::Store;
  c.clearValue = {0, 0, 0, 0};
  wgpu::RenderPassDepthStencilAttachment z{};
  z.view = depth;
  z.depthLoadOp = wgpu::LoadOp::Clear;
  z.depthStoreOp = wgpu::StoreOp::Store;
  z.depthClearValue = 0;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &c;
  desc.depthStencilAttachment = &z;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "viewmodel.resolved");
  if (held.has_resolved && held.drawn > 0) {
    pass.SetViewport(0, 0, static_cast<float>(width), static_cast<float>(height), held.depth_floor,
                     1);
    draw_all(held, pipelines, rec, pass, true, frame);
  }
  pass.End();
}

}  // namespace ge::render
