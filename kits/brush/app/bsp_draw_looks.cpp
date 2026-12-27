// The BSP renderer's looks (bsp_draw.hpp): the world's shader entries, the pipelines made a set
// a look, the lights of lava, slime and portals, the soft faces' mips and the map's bind group.
//
// ge:summary The BSP renderer's looks: pipelines a look, the pools' lights, soft mips, the group
// ge:keywords bsp renderer world-look pipelines lava-light slime-light portal-light soft-mips
// ge:skill brush render
// ge:test tests/brush_bsp_draw_test.cpp
#include "brush/app/bsp_draw.hpp"

#include "brush/app/bsp_draw_internal.hpp"
#include "brush/app/bsp_living.hpp"

namespace ge::brush::app {

using namespace detail::bsp_draw;

std::string_view world_shader() { return wgsl::bsp; }

std::span<const WorldEntry> world_entries() {
  static constexpr WorldEntry kEntries[] = {
      {"bsp.draw.lit", "vs_modern", "fs_lit", WorldLook::lit, false},
      {"bsp.draw", "vs_baked", "fs_modern", WorldLook::modern, false},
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
    // Lit in real time (`info.y` 1 exactly: neither the lightmaps nor the rebake).
    return u.info[1] == 1.0f ? WorldLook::lit : WorldLook::modern;
  }
  return u.soft[0] > 0.5f ? WorldLook::soft : WorldLook::gl;
}

namespace detail::bsp_draw {

// The sets a scene's load can make of the ones asked for: the software look's only where the
// scene holds its data, the GL look's in its place where not.
uint32_t sets_of(uint32_t looks, const BspDraw& d) {
  const Scene& scene = *d.scene;
  if ((looks & kLooksSoft) != 0 && !soft_scene(scene)) looks = (looks & ~kLooksSoft) | kLooksGl;
  if (d.narrow) {
    if ((looks & kLooksRays) != 0) looks |= kLooksModern;
    looks &= d.layout_reads == kNarrowModern ? kLooksModern | kLooksLiving : kLooksGl | kLooksSoft;
  }
  return looks & (kLooksAll | kLooksLiving);
}

std::array<wgpu::VertexAttribute, kVertexFields> vertex_fields() {
  constexpr struct {
    uint64_t offset;
    wgpu::VertexFormat format;
  } kFields[kVertexFields] = {
      {0, wgpu::VertexFormat::Float32x3},  {12, wgpu::VertexFormat::Float32x2},
      {20, wgpu::VertexFormat::Float32x2}, {28, wgpu::VertexFormat::Float32x3},
      {40, wgpu::VertexFormat::Float32x4}, {56, wgpu::VertexFormat::Uint32},
      {64, wgpu::VertexFormat::Float32x2}, {72, wgpu::VertexFormat::Uint32},
      {76, wgpu::VertexFormat::Uint32},
  };
  std::array<wgpu::VertexAttribute, kVertexFields> attrs{};
  for (uint32_t i = 0; i < kVertexFields; ++i) {
    attrs[i].shaderLocation = i;
    attrs[i].offset = kFields[i].offset;
    attrs[i].format = kFields[i].format;
  }
  return attrs;
}

wgpu::BindGroupLayout make_bsp_layout(gpu::Device& device, std::string_view label, uint32_t only) {
  using r::Slot;
  return r::make_layout(
      device, label,
      {Slot::uniform,      Slot::texture,      Slot::texture,      Slot::sampler,
       Slot::storage_read, Slot::depth_array,  Slot::compare,      Slot::depth_array,
       Slot::texture,      Slot::texture,      Slot::storage_read, Slot::storage_read,
       Slot::texture,      Slot::texture,      Slot::texture,      Slot::storage_read,
       Slot::depth_array,  Slot::texture,      Slot::cube,         Slot::texture,
       Slot::texture,      Slot::storage_read, Slot::texture_raw,  Slot::texture_raw,
       Slot::texture_raw,  Slot::texture_raw},
      wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment, only);
}

struct LookSet {
  uint32_t bit;
  const char* module;  // the label of the set's cut of the shader
  const char* name;    // in a line an agent reads
};
constexpr LookSet kLookSets[] = {
    {kLooksModern, "bsp.modern", "modern"},
    {kLooksRays, "bsp.rays", "ray-traced modern"},
    {kLooksGl, "bsp.gl", "GL"},
    {kLooksSoft, "bsp.soft", "software"},
};
// The software look's face numbers (bsp.wgsl's fs_ids and fs_ids_over), its set's other two.
constexpr const char* kIdsEntry = "fs_ids";
constexpr const char* kIdsOverEntry = "fs_ids_over";
// The figures' own pass (bsp.wgsl's fs_figure_at, vs_figures, fs_figures), in the modern sets.
constexpr const char* kFigureAtEntry = "fs_figure_at";
// The faces' depth alone, before them (fs_view_depth: a second view's, a frame's with no figures).
constexpr const char* kViewDepthEntry = "fs_view_depth";
constexpr const char* kFiguresVertex = "vs_figures";
constexpr const char* kFiguresEntry = "fs_figures";
constexpr const char* kFiguresDryEntry = "fs_figures_dry";
constexpr const char* kFiguresHalfEntry = "fs_figures_half";
constexpr const char* kFiguresHalfDryEntry = "fs_figures_half_dry";
// The faces the rebake never reached, lit in real time (`vs_live`).
constexpr const char* kLiveVertex = "vs_live";
constexpr const char* kLiveEntry = "fs_lit";
// The modern look's solid faces, an entry a FaceClass, in two modules of their own (bsp.wgsl's
// `solid`, `clear` and `dull`); its other kinds by the plain one's, in the look's own.
constexpr const char* kPlainEntry = "fs_modern_plain";
constexpr const char* kClassEntries[kFaceClasses] = {kPlainEntry, "fs_modern_sky", "fs_modern"};
constexpr const char* kClassNames[kFaceClasses] = {".plain", ".sky", ".moment"};
// R_raytrace's shadows at half resolution (fs_rays, BspDraw::rays), over the same triangle.
constexpr const char* kRaysEntry = "fs_rays";

}  // namespace detail::bsp_draw

uint32_t looks_of(WorldLook look) {
  if (look == WorldLook::gl) return kLooksGl;
  return look == WorldLook::soft ? kLooksSoft : kLooksModern;
}

uint32_t looks_for(const Options& options, const Scene& scene) {
  if (options.mode == Mode::v2) {
    if (options.raytrace > 0) return kLooksRays;
    return options.living ? kLooksModern | kLooksLiving : kLooksModern;
  }
  return options.software && soft_scene(scene) ? kLooksSoft : kLooksGl;
}

bool world_looks_made(const BspDraw& d, uint32_t looks) {
  const uint32_t asked =
      d.scene != nullptr ? sets_of(looks, d) : looks & (kLooksAll | kLooksLiving);
  return (asked & ~d.looks_made) == 0;
}

uint32_t looks_staged(const BspDraw& d) {
  const uint32_t set = looks_of(world_look(d));
  return set == kLooksModern && !d.narrow && d.staged.glow[1] > 0.5f ? kLooksRays : set;
}

uint32_t world_draw(const BspDraw& d) {
  const size_t look = size_t(world_look(d));
  return looks_staged(d) == kLooksRays ? d.p_traced[look] : d.p_draw[look];
}

uint32_t world_live(const BspDraw& d) {
  const GpuBsp& u = d.staged;
  if (!d.live_faces || living_now(d, d.options) || world_look(d) != WorldLook::modern ||
      u.info[1] < 1.5f || u.bounce_info[1] > 0.5f)
    return gpu::PipelineSet::kNone;
  return looks_staged(d) == kLooksRays ? d.p_live_traced : d.p_live;
}

bool world_classed(const BspDraw& d) {
  return !d.narrow && d.options.cull && looks_staged(d) == kLooksModern &&
         world_look(d) == WorldLook::modern;
}

uint32_t world_solid(const BspDraw& d, FaceClass c) {
  if (looks_staged(d) != kLooksModern || world_look(d) != WorldLook::modern)
    return gpu::PipelineSet::kNone;
  return d.p_solid[d.options.clear_air ? 1 : 0][size_t(c)];
}

bool air_is_clear(const render::FrameUniforms& frame) {
  return !(frame.fog[0] > 0) && !(frame.flat_fog[0][3] > 0);
}

bool world_look_made(const BspDraw& d) {
  const uint32_t set = looks_staged(d);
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
  const uint32_t add = sets_of(looks, d) & ~d.looks_made;
  if (add == 0) return;
  // What every one of the world's pipelines shares: the vertex's nine fields, the frame's group
  // and the map's, the depth written nearer-wins.
  const std::array<wgpu::VertexAttribute, kVertexFields> attrs = vertex_fields();
  wgpu::VertexBufferLayout vbl{};
  vbl.arrayStride = sizeof(DrawVertex);
  vbl.attributeCount = attrs.size();
  vbl.attributes = attrs.data();
  // r_virtual_textures: the streamed atlas's group (3) beside the map's, its reads in the text (the
  // shader's `vt` feature) and its pipelines under labels of their own.
  const bool vt = static_cast<bool>(d.pages);
  const wgpu::BindGroupLayout frame =
      r::frame_layout(device, d.narrow ? r::kFrameWalls : r::kFrameGround);
  const wgpu::PipelineLayout layout =
      vt ? r::make_pipeline_layout(device, "bsp.draw.vt",
                                   {frame, d.trace.layout, d.layout, d.pages->layout()})
         : r::make_pipeline_layout(device, "bsp.draw", {frame, d.trace.layout, d.layout});
  std::string text(wgsl::bsp);
  if (vt) text += "\n" + d.pages->wgsl(3);
  wgpu::DepthStencilState depth{};
  depth.format = r::kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;

  for (const LookSet& set : kLookSets) {
    if ((add & set.bit) == 0) continue;
    // The modern look twice: with the code of r_raytrace's walks and without (bsp.wgsl's `rays`).
    const bool traced = set.bit == kLooksRays;
    const uint32_t looks_bit = traced ? uint32_t(kLooksModern) : set.bit;
    const bool modern = looks_bit == kLooksModern;
    std::vector<std::string_view> features;
    if (vt) features.push_back("vt");
    if (traced) features.push_back("rays");
    // The set's module: the shader's text pruned to what the set's entries reach, so the GPU's
    // compiler is handed this look's code and no other's.
    std::vector<std::string_view> entries;
    const auto reach = [&entries](std::string_view entry) {
      if (std::find(entries.begin(), entries.end(), entry) == entries.end())
        entries.push_back(entry);
    };
    for (const WorldEntry& e : world_entries()) {
      if (looks_of(e.look) != looks_bit || (d.narrow && modern && !e.over)) continue;
      reach(e.vertex);
      reach(e.fragment);
    }
    if (set.bit == kLooksSoft) {
      reach(kIdsEntry);
      reach(kIdsOverEntry);
    }
    if (modern && d.narrow) {
      reach("vs_baked");
      reach(kViewDepthEntry);
      reach(kPlainEntry);
    } else if (modern) {
      reach(kFigureAtEntry);
      reach(kViewDepthEntry);
      reach(kFiguresVertex);
      reach(kFiguresEntry);
      reach(kFiguresDryEntry);
      reach(kFiguresHalfEntry);
      reach(kFiguresHalfDryEntry);
      reach(kLiveVertex);
      reach(kLiveEntry);
      if (traced) {
        reach(kRaysEntry);
      } else {
        reach(kPlainEntry);
      }
    }
    const wgpu::ShaderModule module =
        gpu::create_shader(device, text, gpu::ShaderCut{features, entries}, set.module);
    wgpu::RenderPipelineDescriptor desc{};
    desc.layout = layout;
    desc.vertex.module = module;
    desc.vertex.bufferCount = 1;
    desc.vertex.buffers = &vbl;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    // One pipeline: the one another world on this set made under the label, else made now.
    const auto pipeline = [&](const char* plain, const char* vertex, const char* fragment,
                              std::span<const wgpu::ColorTargetState> targets,
                              const wgpu::DepthStencilState& pass_depth, bool own_set = false,
                              const wgpu::ShaderModule* fragments = nullptr) {
      // `own_set`: another pipeline with r_raytrace's code than without it. `fragments`: the module
      // its fragment stage comes from, not the set's (the vertices stay the set's: one depth).
      std::string named = vt ? std::string(plain) + "+vt" : std::string(plain);
      if (own_set && traced) named += "+rays";
      const char* label = named.c_str();
      const uint32_t have = pipelines.find(label);
      if (have != gpu::PipelineSet::kNone) return have;
      wgpu::FragmentState stage{};
      stage.module = fragments != nullptr ? *fragments : module;
      stage.entryPoint = fragment;
      stage.targetCount = targets.size();
      stage.targets = targets.data();
      wgpu::RenderPipelineDescriptor one = desc;
      one.label = label;
      one.vertex.entryPoint = vertex;
      one.depthStencil =
          pass_depth.format == wgpu::TextureFormat::Undefined ? nullptr : &pass_depth;
      one.fragment = &stage;
      if (std::string_view(vertex) == kFiguresVertex) one.vertex.bufferCount = 0;
      return pipelines.add_render(device, one);
    };
    // Over a depth already drawn: only the nearest face's fragments run.
    wgpu::DepthStencilState equal = depth;
    equal.depthWriteEnabled = wgpu::OptionalBool::False;
    equal.depthCompare = wgpu::CompareFunction::Equal;
    // The faces' depth alone, and the sky's faces, of any modern set.
    const auto add_depth = [&](const wgpu::ColorTargetState(&colours)[3]) {
      wgpu::ColorTargetState none[3] = {colours[0], colours[1], colours[2]};
      for (auto& c : none) c.writeMask = wgpu::ColorWriteMask::None;
      d.p_depth = pipeline("bsp.draw.depth", "vs_modern", kViewDepthEntry, none, depth);
      // The sky's faces as walls (bsp_sky_wall.hpp): marked where they are the nearest thing, and
      // their depth alone, put back over the sky.
      wgpu::ColorTargetState mask_target{};
      mask_target.format = wgpu::TextureFormat::R8Unorm;
      const wgpu::ShaderModule mark = gpu::create_shader(device, wgsl::bsp_fix, "bsp.sky.mask");
      d.p_sky_mask =
          pipeline("bsp.sky.mask", "vs_modern", "fs_mark", {&mask_target, 1}, equal, false, &mark);
      d.p_sky_wall = pipeline("bsp.sky.wall", "vs_modern", kViewDepthEntry, {}, depth);
    };
    // The look's pass, and its see-through pass (`over`: blended over the world by the faces'
    // alpha, the depth tested and kept, the motion and the mask left as the world wrote them).
    for (const WorldEntry& e : world_entries()) {
      if (looks_of(e.look) != looks_bit || (d.narrow && modern && !e.over)) continue;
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
      if (!e.over && e.look == WorldLook::modern) pass_depth = equal;
      auto& made = e.over ? d.p_liquid : traced ? d.p_traced : d.p_draw;
      made[size_t(e.look)] = pipeline(e.label, e.vertex, e.fragment, colours, pass_depth, !e.over);
    }
    if (modern && d.narrow) {
      wgpu::ColorTargetState colours[3] = {};
      colours[0].format = r::kHdrFormat;
      colours[1].format = r::kMotionFormat;
      colours[2].format = wgpu::TextureFormat::R8Unorm;
      d.p_others = pipeline("bsp.draw.plain", "vs_baked", kPlainEntry, colours, equal);
      d.p_draw[size_t(WorldLook::modern)] = d.p_draw[size_t(WorldLook::lit)] = d.p_others;
      add_depth(colours);
    } else if (modern) {
      // The figures' own pass (BspDraw::figure_at): the faces' depth and points, the light the
      // figures hide at each (one triangle over the screen, no depth).
      wgpu::ColorTargetState at_target{};
      at_target.format = kFigureAtFormat;
      d.p_figure_at =
          pipeline("bsp.figures.at", "vs_modern", kFigureAtEntry, {&at_target, 1}, depth);
      wgpu::ColorTargetState hidden_target{};
      hidden_target.format = kFigureHiddenFormat;
      d.p_figures = pipeline("bsp.figures", kFiguresVertex, kFiguresEntry, {&hidden_target, 1},
                             wgpu::DepthStencilState{});
      d.p_figures_dry = pipeline("bsp.figures.dry", kFiguresVertex, kFiguresDryEntry,
                                 {&hidden_target, 1}, wgpu::DepthStencilState{});
      wgpu::ColorTargetState half_target{};
      half_target.format = kFigureHalfFormat;
      d.p_figures_half = pipeline("bsp.figures.half", kFiguresVertex, kFiguresHalfEntry,
                                  {&half_target, 1}, wgpu::DepthStencilState{});
      d.p_figures_half_dry = pipeline("bsp.figures.half.dry", kFiguresVertex, kFiguresHalfDryEntry,
                                      {&half_target, 1}, wgpu::DepthStencilState{});
      wgpu::ColorTargetState colours[3] = {};
      colours[0].format = r::kHdrFormat;
      colours[1].format = r::kMotionFormat;
      colours[2].format = wgpu::TextureFormat::R8Unorm;
      (traced ? d.p_live_traced : d.p_live) =
          pipeline("bsp.draw.live", kLiveVertex, kLiveEntry, colours, equal, true);
      if (!traced) {
        d.p_others = pipeline("bsp.draw.plain", "vs_baked", kPlainEntry, colours, equal);
        const bool dull =
            std::none_of(d.scene->marks.begin(), d.scene->marks.end(),
                         [](uint32_t mark) { return (mark & (kKindFinish | kKindBlends)) != 0; });
        const std::string name = dull ? "bsp.solid.dull" : "bsp.solid";
        for (size_t clear = 0; clear < d.p_solid.size(); ++clear) {
          std::vector<std::string_view> cut = features;
          cut.push_back("solid");
          if (dull) cut.push_back("dull");
          if (clear != 0) cut.push_back("clear");
          const std::vector<std::string_view> classes(std::begin(kClassEntries),
                                                      std::end(kClassEntries));
          const std::string set_name = clear != 0 ? name + ".clear" : name;
          const wgpu::ShaderModule solid =
              gpu::create_shader(device, text, gpu::ShaderCut{cut, classes}, set_name.c_str());
          for (size_t c = 0; c < size_t(kFaceClasses); ++c)
            d.p_solid[clear][c] = pipeline((set_name + kClassNames[c]).c_str(), "vs_baked",
                                           kClassEntries[c], colours, equal, false, &solid);
        }
      }
      add_depth(colours);
      wgpu::ColorTargetState rays_target{};
      rays_target.format = kRaysFormat;
      if (traced)
        d.p_rays = pipeline("bsp.rays", kFiguresVertex, kRaysEntry, {&rays_target, 1},
                            wgpu::DepthStencilState{});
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
    // The look's faces over the numbers' depth: only the nearest face's fragments run.
    wgpu::ColorTargetState colours[3] = {};
    colours[0].format = r::kHdrFormat;
    colours[1].format = r::kMotionFormat;
    colours[2].format = wgpu::TextureFormat::R8Unorm;
    d.p_soft_equal = pipeline("bsp.draw.soft.equal", "vs_soft", "fs_soft", colours, equal);
  }
  if ((add & kLooksLiving) != 0) add_living_look(device, pipelines, d);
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

namespace detail::bsp_draw {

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
        l.model = p.model;
        out.push_back(l);
      }
    }
  }
  return out;
}

}  // namespace detail::bsp_draw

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

namespace detail::bsp_draw {

// `v` turned by the quaternion `q` (x y z w).
void turn_by(const float q[4], double v[3]) {
  const double x = q[0], y = q[1], z = q[2], w = q[3];
  const double tx = 2 * (y * v[2] - z * v[1]), ty = 2 * (z * v[0] - x * v[2]),
               tz = 2 * (x * v[1] - y * v[0]);
  const double r[3] = {v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz),
                       v[2] + w * tz + (x * ty - y * tx)};
  for (int k = 0; k < 3; ++k) v[k] = r[k];
}

}  // namespace detail::bsp_draw

std::array<uint32_t, 2> soft_face_mips(BspDraw& d, const r::FrameView& view, const Options& o,
                                       std::span<const uint8_t> seen) {
  const Scene& s = *d.scene;
  const double w = o.software_view[0], h = o.software_view[1];
  const r::CameraMatrices cm = r::camera_matrices(view, w / h);
  double fwd[3];
  r::look_dir(view.heading, view.pitch, fwd);
  // The pixels a map unit spans at a depth of one unit (the view's vertical scale; its pixels are
  // square).
  const double scale_px = 0.5 * h / std::tan(0.5 * view.fov_y);
  // Only the faces whose level changed are written, and only their run of words is sent.
  std::array<uint32_t, 2> sent = {UINT32_MAX, 0};
  const auto set_level = [&](size_t f, uint32_t mip) {
    if (d.soft_level[f] == mip) return;
    d.soft_level[f] = uint8_t(mip);
    const auto [first, end, face] = d.soft_faces[f];
    for (uint32_t v = first; v < end; ++v) d.soft_mip_words[v] = (d.soft_mip_words[v] & ~3u) | mip;
    sent[0] = std::min(sent[0], first);
    sent[1] = std::max(sent[1], end);
  };
  // A face's level by 1 / its nearest depth (map units), as the clipped polygon's nearest corner
  // gives it.
  const auto level_at = [&](double near_zi, size_t f) {
    const double scale = near_zi * scale_px * d.soft_step[f];
    return uint32_t(scale >= 1 ? 0 : scale >= 0.4 ? 1 : scale >= 0.2 ? 2 : 3);
  };
  const auto zi_of = [&](double z) { return kUnitM / std::max(z, view.near_m); };
  std::vector<std::array<double, 3>> poly, next;
  for (size_t f = 0; f < d.soft_faces.size(); ++f) {
    const auto [first, end, face] = d.soft_faces[f];
    // The face where it stands now (a door's or a lift's moved), from the eye.
    const uint32_t model = d.soft_model[f];
    const GpuMover* mover = model > 0 ? &d.mover_rows[model] : nullptr;
    if (mover == nullptr && face < seen.size() && seen[face] == 0) {
      set_level(f, 0);  // outside the potentially visible set: never drawn this frame
      continue;
    }
    // The face's sphere where it stands now (a mover's turned and moved as its corners are).
    const std::array<double, 4>& ball = d.soft_bounds[f];
    double c[3] = {ball[0], ball[1], ball[2]};
    if (mover != nullptr) {
      turn_by(mover->rotation, c);
      for (int k = 0; k < 3; ++k) c[k] += mover->offset[k];
    }
    for (int k = 0; k < 3; ++k) c[k] -= view.eye[k];
    // A face wholly outside a side of the view clips to nothing: skip it (its sphere, with a
    // margin, so a face this test drops is one the clip would have emptied). The view's sides the
    // face may cross (a bit a side): a side it lies wholly inside keeps every corner, so the clip
    // skips it.
    const double margin = ball[3] * 1.001 + 1e-4;
    bool out = false;
    uint32_t crossed = 0;
    for (uint32_t k = 0; k < 5; ++k) {
      const float* pl = cm.planes[k];
      const double dist = pl[0] * c[0] + pl[1] * c[1] + pl[2] * c[2] + pl[3];
      out = out || dist < -margin;
      if (dist <= margin) crossed |= 1u << k;
    }
    if (out) {
      set_level(f, 0);
      continue;
    }
    // Every corner's depth lies within the sphere's (the view's axis is a unit vector), and the
    // level only grows with depth: when the sphere's nearest and farthest depths give one level,
    // every corner and every clipped corner gives it too, so no corner need be looked at.
    const double zc = c[0] * fwd[0] + c[1] * fwd[1] + c[2] * fwd[2];
    const uint32_t sure = level_at(zi_of(zc - margin), f);
    if (sure == level_at(zi_of(zc + margin), f)) {
      set_level(f, sure);
      continue;
    }
    if (mover == nullptr) {
      // The nearest corner's depth: the face's level when no side cuts it. A side that does cut
      // it leaves the clipped face's nearest depth between its corners' nearest and farthest,
      // so when both of those give one level, that is the face's level too.
      double z_lo = 1e300, z_hi = -1e300;
      for (uint32_t v = first; v < end; ++v) {
        const double p[3] = {s.vertices[v].pos[0] - view.eye[0], s.vertices[v].pos[1] - view.eye[1],
                             s.vertices[v].pos[2] - view.eye[2]};
        const double z = p[0] * fwd[0] + p[1] * fwd[1] + p[2] * fwd[2];
        z_lo = std::min(z_lo, z);
        z_hi = std::max(z_hi, z);
      }
      const uint32_t near = level_at(zi_of(z_lo), f);
      if (crossed == 0 || near == level_at(zi_of(z_hi), f)) {
        set_level(f, near);
        continue;
      }
    }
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
    for (uint32_t k = 0; k < 5; ++k) {
      if ((crossed >> k & 1u) == 0) continue;
      const float* pl = cm.planes[k];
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
    if (poly.empty()) {
      set_level(f, 0);
      continue;
    }
    double near_zi = 0;  // 1 / the nearest depth, in map units
    for (const auto& p : poly)
      near_zi = std::max(near_zi, zi_of(p[0] * fwd[0] + p[1] * fwd[1] + p[2] * fwd[2]));
    set_level(f, level_at(near_zi, f));
  }
  return sent;
}

namespace detail::bsp_draw {

// Group 1 over the draw's inputs and its room probe (set_bsp_probe makes it again).
void make_bsp_group(gpu::Device& device, BspDraw& d) {
  // `bounce`: binding 13's texture; `faces`: the software look's face numbers (binding 22);
  // `hidden`, `at`: the figures' own pass's (23, 24).
  // `rays`: "bsp.rays"'s target (25), read by the faces' pass.
  const auto make = [&](std::string_view label, const wgpu::TextureView& bounce,
                        const wgpu::TextureView& faces, const wgpu::TextureView& hidden,
                        const wgpu::TextureView& at, const wgpu::TextureView& rays,
                        const wgpu::BindGroupLayout& layout, uint32_t only = ~0u) {
    return r::make_group(device, label, layout,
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
                          faces,
                          hidden,
                          at,
                          rays},
                         only);
  };
  const wgpu::TextureView blank = d.face_ids_blank.CreateView();
  const wgpu::TextureView faces = d.face_ids_view ? d.face_ids_view : blank;
  const wgpu::TextureView hidden = d.figure_hidden_view ? d.figure_hidden_view : blank;
  const wgpu::TextureView rays = d.rays_out_view ? d.rays_out_view : blank;
  if (d.living && d.living->layout)
    d.living->group = make("bsp.living", d.rebake_bounce.CreateView(), blank, blank, blank, blank,
                           d.living->layout, d.living->reads);
  d.group = make("bsp", d.rebake_bounce.CreateView(), faces, hidden, blank, rays, d.layout,
                 d.layout_reads);
  d.ids_group = make("bsp.ids", d.rebake_bounce.CreateView(), blank, blank, blank, blank, d.layout,
                     d.layout_reads);
  d.figure_half_group = d.figure_group = {};
  if (d.figure_at_view) {
    d.figure_half_group = make("bsp.figures.half", d.rebake_bounce.CreateView(), blank, blank,
                               d.figure_at_view, blank, d.layout, d.layout_reads);
    d.figure_group = make("bsp.figures", d.rebake_bounce.CreateView(), blank, d.figure_half_view,
                          d.figure_at_view, blank, d.layout, d.layout_reads);
  }
  // "bsp.rays": the last frame's target where the face numbers stand (22), the points (24).
  d.rays_group = {};
  if (d.figure_at_view && d.rays_history_view)
    d.rays_group = make("bsp.rays", d.rebake_bounce.CreateView(), d.rays_history_view, blank,
                        d.figure_at_view, blank, d.layout, d.layout_reads);
  if (d.scene_copy_view)
    d.scene_group =
        make("bsp.scene", d.scene_copy_view, faces, hidden, blank, rays, d.layout, d.layout_reads);
  if (d.tele_window)
    d.tele_group =
        make("bsp.tele", d.tele_window, faces, hidden, blank, rays, d.layout, d.layout_reads);
}

}  // namespace detail::bsp_draw

}  // namespace ge::brush::app
