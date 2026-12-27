// The BSP renderer's probe, targets and layers (bsp_draw.hpp): the room's probe set, the
// targets made for a frame's size, and the layers drawn over the world.
//
// ge:summary The BSP renderer: the room probe, the frame's targets and the layers over the world
// ge:keywords bsp renderer room-probe targets over-layers lightmap-overlay
// ge:skill brush render
// ge:test tests/brush_bsp_draw_test.cpp
#include "brush/app/bsp_draw.hpp"

#include "brush/app/atlas_pages.hpp"
#include "brush/app/bsp_draw_internal.hpp"
#include "brush/app/bsp_runs.wgsl.hpp"
#include "render/meshlets.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

namespace ge::brush::app {

using namespace detail::bsp_draw;

void set_bsp_probe(gpu::Device& device, BspDraw& d, const wgpu::TextureView* cube) {
  const wgpu::TextureView& v = cube != nullptr ? *cube : d.probe_blank_view;
  if (v.Get() == d.probe_view.Get()) return;
  d.probe_view = v;
  make_bsp_group(device, d);
}

void set_tele_window(gpu::Device& device, BspDraw& d, const wgpu::TextureView& window) {
  if (window.Get() == d.tele_window.Get()) return;
  d.tele_window = window;
  make_bsp_group(device, d);
}

namespace {

// A solid curved patch's run `first`..`first + count` of `scene`'s indices cut into meshlets
// (render/meshlets.hpp), each laid onto `sorted` as one chunk of the cull with its normal cone, so
// a piece of a column or an arch that faces away from the eye is left out whole. The meshlets are
// cut with each triangle turned round (the renderer winds a front clockwise; the cut's cone takes
// counter-clockwise as the front) and laid back in the renderer's winding.
// A patch piece's triangles at most: small enough that most pieces of a column or an arch bend
// little and so get a cone (q3dm1: 229 of 341 pieces, against 109 of 194 at the cut's own 124).
constexpr uint32_t kPatchPieceTriangles = 32;

void patch_pieces(const Scene& scene, uint32_t first, uint32_t count, uint32_t surface,
                  std::vector<uint32_t>& sorted, std::vector<std::array<uint32_t, 4>>& chunk_of,
                  std::vector<std::array<float, 4>>& cones) {
  std::vector<uint32_t> local;   // the patch's vertices, into scene.vertices
  std::vector<uint32_t> turned;  // its triangles over `local`, turned round
  std::vector<float> positions;
  std::unordered_map<uint32_t, uint32_t> slot;  // a scene vertex's place in `local`
  turned.reserve(count);
  const auto at = [&](uint32_t v) {
    const auto [it, added] = slot.try_emplace(v, uint32_t(local.size()));
    if (added) {
      local.push_back(v);
      for (int k = 0; k < 3; ++k) positions.push_back(scene.vertices[v].pos[k]);
    }
    return it->second;
  };
  for (uint32_t i = first; i + 2 < first + count; i += 3) {
    const uint32_t a = at(scene.indices[i]), b = at(scene.indices[i + 1]),
                   c = at(scene.indices[i + 2]);
    turned.insert(turned.end(), {a, c, b});
  }
  const r::Meshlets cut =
      r::build_meshlets(positions, turned, r::kMeshletMaxVertices, kPatchPieceTriangles);
  for (const r::Meshlet& m : cut.meshlets) {
    chunk_of.push_back({uint32_t(sorted.size()), m.triangle_count * 3, uint32_t(kSolid), surface});
    cones.push_back({m.cone_axis[0], m.cone_axis[1], m.cone_axis[2], m.cone_cutoff});
    for (uint32_t t = 0; t < m.triangle_count; ++t) {
      const uint8_t* tri = &cut.triangles[m.triangle_offset + t * 3];
      const auto vertex = [&](int k) { return local[cut.vertices[m.vertex_offset + tri[k]]]; };
      sorted.insert(sorted.end(), {vertex(0), vertex(2), vertex(1)});
    }
  }
}

// The surfaces whose picture has a hole in it (Scene::cover), 1 each.
std::vector<uint8_t> faces_with_holes(const Scene& s) {
  const Atlas& cover = s.cover;
  const Texels& texels = cover.levels[0];
  std::map<std::array<float, 4>, uint8_t> known;  // by a picture's place in the atlas
  std::vector<uint8_t> out(s.face_runs.size(), 0);
  for (size_t f = 0; f < out.size() && !texels.empty(); ++f) {
    if (s.face_runs[f][1] < 3) continue;
    const float* r = s.vertices[s.indices[s.face_runs[f][0]]].rect;
    const auto [at, fresh] = known.try_emplace({r[0], r[1], r[2], r[3]}, uint8_t{0});
    if (fresh) {
      const auto x0 = uint32_t(std::max(r[0], 0.0f)), y0 = uint32_t(std::max(r[1], 0.0f));
      const uint32_t x1 = std::min(x0 + uint32_t(r[2]), cover.width);
      const uint32_t y1 = std::min(y0 + uint32_t(r[3]), cover.height);
      for (uint32_t y = y0; y < y1 && x0 < x1 && at->second == 0; ++y) {
        const auto row = texels.begin() + ptrdiff_t(size_t(y) * cover.width);
        if (std::any_of(row + x0, row + x1, [](uint8_t c) { return c < 128; })) at->second = 1;
      }
    }
    out[f] = at->second;
  }
  return out;
}

}  // namespace

void create_bsp(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& d, const Scene& scene,
                const wgpu::BindGroupLayout& frame, uint32_t looks) {
  d.scene = &scene;
  d.narrow = device.limits.maxSampledTexturesPerShaderStage < kWideTextures;
  d.layout_reads = !d.narrow                                              ? ~0u
                   : (looks & (kLooksModern | kLooksRays | kLooksLiving)) ? kNarrowModern
                                                                          : kNarrowClassic;
  if (!d.trace.group) r::create_trace_scene(device, d.trace, r::build_trace({}, {}));
  // The indices by kind, so a mode draws the ranges it wants, each kind's faces in the map's
  // order; a face is a chunk of the cull (bsp_cull.hpp), and a solid curved patch one chunk a
  // meshlet (patch_pieces), so the cull can leave out the pieces turned away.
  std::vector<uint32_t> sorted;
  sorted.reserve(scene.indices.size());
  d.face_draws.assign(scene.face_runs.size(), {0, 0});
  std::vector<std::array<uint32_t, 4>> chunk_of;          // first, count, kind, surface
  std::vector<std::array<float, 4>> cones;                // each chunk's normal cone (axis, cutoff)
  std::vector<uint8_t> moves(scene.face_runs.size(), 0);  // a face of a model that moves
  for (size_t m = 1; m < scene.map.models.size(); ++m) {
    if (m < scene.model_pools.size() && scene.model_pools[m]) continue;  // drawn as a pool
    const Model& model = scene.map.models[m];
    for (uint32_t i = 0; i < model.surface_count; ++i)
      if (model.first_surface + i < moves.size()) moves[model.first_surface + i] = 1;
  }
  for (int k = 0; k < kKinds; ++k) {
    d.range[k][0] = uint32_t(sorted.size());
    for (size_t f = 0; f < scene.face_runs.size(); ++f) {
      const uint32_t first = scene.face_runs[f][0], count = scene.face_runs[f][1];
      if (count < 3 || !in_draw(scene.vertices[scene.indices[first]], moves[f] != 0, Kind(k)))
        continue;
      if (fall_of(Kind(k)) == Kind(k)) d.face_draws[f] = {uint32_t(sorted.size()), count};
      const bool curved = k == kSolid && f < scene.map.surfaces.size() &&
                          scene.map.surfaces[f].kind == SurfaceKind::patch;
      if (curved) {
        patch_pieces(scene, first, count, uint32_t(f), sorted, chunk_of, cones);
        continue;
      }
      chunk_of.push_back({uint32_t(sorted.size()), count, uint32_t(k), uint32_t(f)});
      cones.push_back({0, 0, 0, 1});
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
  if (!scene.column_indices.empty()) {
    const size_t vb = scene.column_vertices.size() * sizeof(DrawVertex);
    d.column_vertices = r::make_buffer(device, "bsp.columns", vb, wgpu::BufferUsage::Vertex);
    device.queue.WriteBuffer(d.column_vertices, 0, scene.column_vertices.data(), vb);
    const size_t ib = scene.column_indices.size() * 4;
    d.column_indices = r::make_buffer(device, "bsp.column_indices", ib, wgpu::BufferUsage::Index);
    device.queue.WriteBuffer(d.column_indices, 0, scene.column_indices.data(), ib);
    d.column_count = uint32_t(scene.column_indices.size());
  }

  const auto sampled = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  if (create_atlas_pages(device, d, scene)) {
    // Streamed (r_virtual_textures): the shader reads the pages; the atlas's binding keeps only
    // the count of its mips and its height (where the 3D-card mips' rows start: bsp.wgsl's
    // gl_filtered), so a stand-in as tall and that many levels, a few texels wide.
    const uint32_t side = 1u << (std::max(scene.textures.mips, 1u) - 1);
    d.atlas =
        r::make_texture(device, "bsp.atlas.stand_in", side, std::max(scene.textures.height, side),
                        1, wgpu::TextureFormat::RGBA8UnormSrgb, sampled, scene.textures.mips);
  } else {
    d.atlas = r::make_texture(device, "bsp.atlas", scene.textures.width, scene.textures.height, 1,
                              wgpu::TextureFormat::RGBA8UnormSrgb, sampled, scene.textures.mips);
    upload(device, d.atlas, scene.textures);
  }
  d.boxed = scene.box_row > 0;
  d.box_stretched = scene.box_stretched;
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
      d.face_holes = faces_with_holes(scene);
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
      const uint32_t first = scene.face_runs[si][0], count = scene.face_runs[si][1];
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

  // A layer a cube, its six sides three across and two down, so a cube is drawn in one pass.
  d.cube_slots = std::min(kMaxShadowed, int(device.limits.maxTextureArrayLayers));
  {
    wgpu::TextureDescriptor desc{};
    desc.label = "bsp.cubes";
    desc.size = {kCubeSize * 3, kCubeSize * 2, uint32_t(d.cube_slots)};
    desc.format = r::kDepthFormat;
    desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    d.cubes = device.device.CreateTexture(&desc);
  }
  for (uint32_t k = 0; k < uint32_t(d.cube_slots); ++k)
    d.cube_layers.push_back(layer_view(d.cubes, k));
  d.cubes_view = array_view(d.cubes, uint32_t(d.cube_slots));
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
  // The software look's faces' brush models and the world's faces' spheres (soft_face_mips).
  d.soft_level.assign(d.soft_faces.size(), 0);
  d.soft_model.assign(d.soft_faces.size(), 0);
  d.soft_bounds.assign(d.soft_faces.size(), {0, 0, 0, 0});
  d.soft_step.assign(d.soft_faces.size(), 1);
  for (size_t f = 0; f < d.soft_faces.size(); ++f) {
    const auto [first, end, face] = d.soft_faces[f];
    // The texture's axes' mean length as the map stores them, in the renderers' steps.
    const double len = face < scene.map.surfaces.size() ? scene.map.surfaces[face].axes : 1;
    d.soft_step[f] = len < 0.32 ? 4 : len < 0.49 ? 3 : len < 0.99 ? 2 : 1;
    for (size_t k = 1; k < d.mover_rows.size(); ++k)
      if (first >= d.mover_rows[k].range[0] && first < d.mover_rows[k].range[1])
        d.soft_model[f] = uint32_t(k);
    double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
    for (uint32_t v = first; v < end; ++v)
      for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], double(scene.vertices[v].pos[k]));
        hi[k] = std::max(hi[k], double(scene.vertices[v].pos[k]));
      }
    std::array<double, 4>& b = d.soft_bounds[f];
    for (int k = 0; k < 3; ++k) b[k] = 0.5 * (lo[k] + hi[k]);
    for (uint32_t v = first; v < end; ++v) {
      double r2 = 0;
      for (int k = 0; k < 3; ++k) {
        const double e = double(scene.vertices[v].pos[k]) - b[k];
        r2 += e * e;
      }
      b[3] = std::max(b[3], std::sqrt(r2));
    }
  }
  d.movers = r::make_buffer(device, "bsp.movers", d.mover_rows.size() * sizeof(GpuMover),
                            wgpu::BufferUsage::Storage);
  device.queue.WriteBuffer(d.movers, 0, d.mover_rows.data(),
                           d.mover_rows.size() * sizeof(GpuMover));
  d.lights = r::make_buffer(device, "bsp.lights", sizeof(GpuLight) * kMaxFrameLights,
                            wgpu::BufferUsage::Storage);
  d.figure_words.assign(kFigureCellWords + size_t(kCasterLights) * kWayWords, 0);
  d.grid = r::make_buffer(device, "bsp.grid",
                          sizeof(uint32_t) * (kFigureWordsAt + d.figure_words.size()),
                          wgpu::BufferUsage::Storage);
  d.grid_rows.assign(kGridCells + 1 + kMaxGridRefs, 0);
  d.jobs = r::make_buffer(device, "bsp.jobs",
                          sizeof(GpuJob) * (kMaxShadowed * 6 + kOrthos + kCasterLights * 6 + 1),
                          wgpu::BufferUsage::Storage);

  using r::Slot;
  const auto both = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  d.layout = make_bsp_layout(device, "bsp", d.layout_reads);
  d.face_ids_blank = r::make_texture(device, "bsp.ids.blank", 1, 1, 1, kFaceIdFormat,
                                     wgpu::TextureUsage::TextureBinding);
  if (soft_scene(
          scene)) {  // the software look's runs (bsp_runs.wgsl): the numbers read, RG written
    wgpu::BindGroupLayoutEntry entries[3]{};
    entries[0].binding = 0;
    entries[0].visibility = wgpu::ShaderStage::Compute;
    entries[0].texture.sampleType = wgpu::TextureSampleType::UnfilterableFloat;
    entries[0].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    entries[1].binding = 1;
    entries[1].visibility = wgpu::ShaderStage::Compute;
    entries[1].storageTexture.access = wgpu::StorageTextureAccess::WriteOnly;
    entries[1].storageTexture.format = kFaceRunFormat;
    entries[1].storageTexture.viewDimension = wgpu::TextureViewDimension::e2D;
    entries[2].binding = 2;
    entries[2].visibility = wgpu::ShaderStage::Compute;
    entries[2].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[2].buffer.hasDynamicOffset = true;
    entries[2].buffer.minBindingSize = 4 * sizeof(int32_t);
    wgpu::BindGroupLayoutDescriptor ld{};
    ld.label = "bsp.ids.runs";
    ld.entryCount = 3;
    ld.entries = entries;
    d.runs_layout = device.device.CreateBindGroupLayout(&ld);
    wgpu::ComputePipelineDescriptor cd{};
    cd.label = "bsp.ids.runs";
    cd.layout = r::make_pipeline_layout(device, "bsp.ids.runs", {d.runs_layout});
    cd.compute.module = gpu::create_shader(device, wgsl::bsp_runs, "bsp.ids.runs");
    cd.compute.entryPoint = "cs_runs";
    d.p_runs = pipelines.add_compute(device, cd);
    d.runs_boxes = r::make_buffer(device, "bsp.ids.boxes", (kOverLayers + 1) * kRunsBox,
                                  wgpu::BufferUsage::Uniform);
  }
  d.probe_blank = r::make_blank_cube(device, "bsp.probe.blank", d.probe_blank_view);
  d.probe_view = d.probe_blank_view;
  make_bsp_group(device, d);
  d.fix_layout = r::make_layout(device, "bsp.sky", {Slot::texture, Slot::uniform},
                                wgpu::ShaderStage::Fragment);
  d.shadow_layout = r::make_layout(device, "bsp.shadows", {Slot::storage_read}, both);
  d.shadow_group = r::make_group(device, "bsp.shadows", d.shadow_layout, {d.jobs});

  d.p_draw.fill(gpu::PipelineSet::kNone);
  d.p_liquid.fill(gpu::PipelineSet::kNone);
  d.p_traced.fill(gpu::PipelineSet::kNone);
  d.p_live = d.p_live_traced = gpu::PipelineSet::kNone;
  for (auto& classes : d.p_solid) classes.fill(gpu::PipelineSet::kNone);
  d.p_others = gpu::PipelineSet::kNone;
  d.live_faces = std::any_of(scene.vertices.begin(), scene.vertices.end(), [](const DrawVertex& v) {
    return (v.kind & 0xffu) == uint32_t(kSolid) && v.lm2[0] < 0;
  });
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
  d.sky_rect_found = false;
  create_bsp_cull(device, pipelines, d.cull, scene, chunk_of, sorted, cones, d.indices, frame);
  // The faces a shadow cube draws (cube_faces.hpp): the solid ones and the sky's, where they were
  // built.
  d.shadow_faces = {};
  for (const GpuChunk& c : d.cull.placed) {
    if (c.info[0] != uint32_t(kSolid) && c.info[0] != uint32_t(kSky)) continue;
    d.shadow_faces.add({{c.lo[0], c.lo[1], c.lo[2]},
                        {c.hi[0], c.hi[1], c.hi[2]},
                        c.first,
                        c.count,
                        c.info[0] == uint32_t(kSky)});
  }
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
  d.face_raw =
      r::make_texture(device, "bsp.ids.raw", targets.width, targets.height, 1, kFaceIdFormat,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  d.face_raw_view = d.face_raw.CreateView();
  d.face_ids =
      r::make_texture(device, "bsp.ids", targets.width, targets.height, 1, kFaceRunFormat,
                      wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding);
  d.face_ids_view = d.face_ids.CreateView();
  if (d.runs_layout) {
    const int32_t whole[4] = {0, 0, int32_t(targets.width), int32_t(targets.height)};
    device.queue.WriteBuffer(d.runs_boxes, 0, whole, sizeof whole);
    wgpu::BindGroupEntry runs[3]{};
    runs[0].binding = 0;
    runs[0].textureView = d.face_raw_view;
    runs[1].binding = 1;
    runs[1].textureView = d.face_ids_view;
    runs[2].binding = 2;
    runs[2].buffer = d.runs_boxes;
    runs[2].size = sizeof whole;
    wgpu::BindGroupDescriptor gd{};
    gd.label = "bsp.ids.runs";
    gd.layout = d.runs_layout;
    gd.entryCount = 3;
    gd.entries = runs;
    d.runs_group = device.device.CreateBindGroup(&gd);
  }
  d.fix_group = r::make_group(device, "bsp.sky", d.fix_layout, {d.mask_view, d.uniform});
  d.scene_copy =
      r::make_texture(device, "bsp.scene", targets.width, targets.height, 1, r::kHdrFormat,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  d.scene_copy_view = d.scene_copy.CreateView();
  d.copy_group = r::make_group(device, "bsp.copy", d.fix_layout, {targets.hdr_view, d.uniform});
  // The figures' own pass's two pictures (bsp.wgsl's figure_at, figure_hidden): the modern look's.
  d.figure_at_view = {};
  d.figure_half_view = d.figure_hidden_view = {};
  d.rays_out_view = {};
  d.rays_history_view = {};
  if (d.options.mode == Mode::v2) {
    const auto use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    d.figure_at = r::make_texture(device, "bsp.figures.at", targets.width, targets.height, 1,
                                  kFigureAtFormat, use);
    d.figure_at_view = d.figure_at.CreateView();
    d.figure_hidden = r::make_texture(device, "bsp.figures", targets.width, targets.height, 1,
                                      kFigureHiddenFormat, use);
    d.figure_hidden_view = d.figure_hidden.CreateView();
    // Half the size, rounded up: the figures' light at a pixel of each four, and "bsp.rays"
    // (BspDraw::rays) with its history, a copy of it.
    const uint32_t hw = (targets.width + 1) / 2, hh = (targets.height + 1) / 2;
    d.figure_half = r::make_texture(device, "bsp.figures.half", hw, hh, 1, kFigureHalfFormat, use);
    d.figure_half_view = d.figure_half.CreateView();
    d.rays_out = r::make_texture(device, "bsp.rays", hw, hh, 1, kRaysFormat,
                                 use | wgpu::TextureUsage::CopySrc);
    d.rays_out_view = d.rays_out.CreateView();
    d.rays_history =
        r::make_texture(device, "bsp.rays.history", hw, hh, 1, kRaysFormat,
                        wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
    d.rays_history_view = d.rays_history.CreateView();
  }
  d.rays_ran = false;
  make_bsp_group(device, d);
}

}  // namespace ge::brush::app
