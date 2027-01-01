// The BSP renderer (bsp_draw.hpp): the movers, the texture rate, dynamic lights, areas and the
// light styles set from the game.
//
// ge:summary The BSP renderer: movers, dynamic lights, areas and light styles set from the game
// ge:keywords bsp brush render renderer classic movers dynamic-lights light-style lava-light
// ge:skill bsp render
// ge:test tests/bsp_bsp_draw_test.cpp
#include "bsp/app/bsp_draw.hpp"

#include "bsp/app/bsp_draw_internal.hpp"
#include "bsp/app/bsp_living.hpp"
#include "bsp/srgb.hpp"

namespace ge::bsp::app {

using namespace detail::bsp_draw;

namespace {

// The world's motion target and mask, when nothing after the world reads them (Options::
// motion_read, the classic mode): cleared and never stored, so a tiled GPU keeps them in its own
// memory and the frame's memory sees no write of them (a later pass loading one reads the clear).
void unread_targets(const BspDraw& d, wgpu::RenderPassColorAttachment (&colours)[3]) {
  const auto drop = [](wgpu::RenderPassColorAttachment& c) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Discard;
    c.clearValue = {0, 0, 0, 0};
  };
  if (!d.options.motion_read) drop(colours[1]);
  if (d.options.mode != Mode::v2) drop(colours[2]);
}

// After a face numbers' pass: each number beside where its face's run on the row starts
// (bsp_runs.wgsl), a workgroup a row of the box `box` of BspDraw::runs_boxes (0: the whole screen).
void encode_runs(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                 wgpu::CommandEncoder& encoder, uint32_t box, uint32_t rows) {
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "bsp.ids.runs");
  pass.SetPipeline(pipelines.compute(d.p_runs));
  const uint32_t at = box * kRunsBox;
  pass.SetBindGroup(0, d.runs_group, 1, &at);
  pass.DispatchWorkgroups(rows);
  ++rec.current().dispatches;
  pass.End();
}
}  // namespace

void face_light(const Options& o, const float albedo[3], const float e[3], float out[3]) {
  constexpr double kLuma[3] = {0.2126, 0.7152, 0.0722};
  constexpr double kColourLift = 1.8;  // bsp.wgsl's
  double l[3], brightest = 0, luma = 0;
  for (int k = 0; k < 3; ++k) {
    l[k] = std::max(e[k], 0.0f);
    if (o.painted_light) l[k] *= std::max(o.painted_gain, 0.01);
    brightest = std::max(brightest, l[k]);
    luma += l[k] * kLuma[k];
  }
  if (!o.painted_light) {
    for (int k = 0; k < 3; ++k) out[k] = static_cast<float>(l[k] * o.brightness);
    return;
  }
  const double lift =
      o.software_brightest ? std::min(brightest / std::max(luma, 1e-4), kColourLift) : 1;
  double own[3], shown[3], most = 1;
  for (int k = 0; k < 3; ++k) {
    own[k] = std::max(double(albedo[k]), 1e-4);
    shown[k] = srgb_encode(own[k]) * l[k] * lift;
    most = std::max(most, shown[k]);
  }
  for (int k = 0; k < 3; ++k) {
    const double s = o.software_brightest ? shown[k] / most : shown[k];
    out[k] = static_cast<float>(srgb_decode(s) / own[k] * o.brightness);
  }
}

void set_movers(BspDraw& d, std::span<const Mover> movers) {
  for (const Mover& m : movers) {
    if (m.model == 0 || m.model >= d.mover_rows.size()) continue;
    GpuMover& g = d.mover_rows[m.model];
    const float o[3] = {float(m.offset[0]), float(m.offset[1]), float(m.offset[2])};
    const uint32_t hidden = m.hidden ? 1 : 0;
    const uint32_t frame =
        (m.frame < 0 ? 0 : uint32_t(m.frame) + 1) | (m.alternate ? kMoverAlternate : 0u);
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
      d.cull.moved_models[m.model] = 1;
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

void set_dark_lights(BspDraw& d, std::span<const DarkLight> lights) {
  d.dark.assign(lights.begin(), lights.end());
}

std::vector<DarkLight> nearest_dark(std::span<const DarkLight> lights, const double eye[3]) {
  constexpr double kSeenM = 80;  // how far off a pool of shadow still shows
  const auto off = [&](const DarkLight& l) {
    double sum = 0;
    for (int k = 0; k < 3; ++k) sum += (l.pos[k] - eye[k]) * (l.pos[k] - eye[k]);
    return std::sqrt(sum) - l.radius;
  };
  std::vector<DarkLight> kept;
  for (const DarkLight& l : lights) {
    const double most = std::max({l.takes[0], l.takes[1], l.takes[2]});
    if (l.radius > 0 && most > 0 && off(l) < kSeenM) kept.push_back(l);
  }
  std::stable_sort(kept.begin(), kept.end(),
                   [&](const DarkLight& a, const DarkLight& b) { return off(a) < off(b); });
  if (kept.size() > size_t(kDarkLights)) kept.resize(size_t(kDarkLights));
  return kept;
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
  // that moved; timed together as "bsp.shadows".
  const int cube_passes = lights ? int(d.fresh_slots.size()) : 0;
  const int caster_passes = lights && (d.caster_lights > 0 || d.sun_caster) ? 1 : 0;
  int parts = cube_passes + caster_passes;
  for (uint32_t k = 0; k < kOrthos; ++k) parts += d.ortho_fresh[k] ? 1 : 0;
  if (parts == 0) rec.compute(encoder, "bsp.shadows").End();
  {
    int part = 0;
    // A fresh cube: its six sides in one pass, each its tile of the cube's layer (a pass a side
    // cost more than what it drew on a tiled GPU), each drawing the faces its light's reach comes
    // to (cube_faces.hpp).
    const auto cube_pass = [&](size_t slot, const std::array<uint32_t, 7>& first) {
      wgpu::RenderPassDepthStencilAttachment depth{};
      depth.view = d.cube_layers[slot];
      depth.depthLoadOp = wgpu::LoadOp::Clear;
      depth.depthStoreOp = wgpu::StoreOp::Store;
      depth.depthClearValue = 1.0f;
      wgpu::RenderPassDescriptor desc{};
      desc.depthStencilAttachment = &depth;
      wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "bsp.shadows", part++, parts);
      rec.current().draws += (first[6] - first[0]) / 2;
      pass.SetPipeline(pipelines.render(d.p_shadow));
      pass.SetBindGroup(0, d.shadow_group);
      pass.SetVertexBuffer(0, d.vertices);
      pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
      const float size = float(kCubeSize);
      for (uint32_t f = 0; f < 6; ++f) {
        if (first[f] == first[f + 1]) continue;
        const uint32_t across = f % 3, down = f / 3;
        pass.SetViewport(float(across) * size, float(down) * size, size, size, 0, 1);
        for (uint32_t r = first[f]; r < first[f + 1]; r += 2)
          pass.DrawIndexed(d.cube_draws[r + 1], 1, d.cube_draws[r], 0, uint32_t(slot * 6) + f);
      }
      pass.End();
    };
    const uint32_t first_ortho = uint32_t(kMaxShadowed * 6);
    if (lights)
      for (size_t k = 0; k < d.fresh_slots.size(); ++k)
        cube_pass(size_t(d.fresh_slots[k]), d.cube_first[k]);
    // An orthographic map (the sun's, the zenith's) sees its level's sky only through
    // the sky faces: the solid faces' depth, the sky faces that stand nearer marking the stencil,
    // and every texel left unmarked shut at the near plane (kOrthoFormat). A closed level has no
    // sky anywhere, so no light from it; its seams and cracks let none in.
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
                const r::FrameGroup& frame, bool with_over, bool open) {
  if (!world_look_made(d)) return;  // said once: no pipeline of this look in this load
  const bool v2 = d.options.mode == Mode::v2;
  encode_bsp_shadows(d, pipelines, rec, encoder);
  // The map: every kind's faces, or (culled) those the cull keeps, drawn into the targets.
  const bool culled = d.options.cull && d.cull.chunks > 0;
  const bool ids = d.staged.soft[3] > 0.5f && d.face_ids_view && d.runs_group;
  // The software look over the face numbers' depth (the same faces, the same vertex stage, so the
  // same depths): each pixel shaded once. Only where no fragment of the pass is left out (from
  // above, a face's own opacity): there the face behind must still be drawn.
  const bool equal = ids && world_look(d) == WorldLook::soft && (d.looks_made & kLooksSoft) != 0 &&
                     d.staged.detail[2] < 0.5f && d.staged.faces[0] < 0.5f;
  // THE FIGURES' SHADOWS IN THEIR OWN PASS (BspDraw::figure_at): the modern look with the
  // figures' shadows over the lightmaps, in the frame's own view.
  const bool modern = world_look(d) == WorldLook::modern;
  // The living light's solid faces (bsp_living.hpp) need none of it.
  const bool living = modern && living_now(d, d.options);
  const bool own_ready =
      !equal && !living && modern && d.figure_group && d.p_figures != gpu::PipelineSet::kNone;
  const bool figures = own_ready && d.staged.detail[3] > 0.5f;
  // R_RAYTRACE'S SHADOWS AT HALF RESOLUTION (BspDraw::rays): over the same points, before the
  // faces.
  const bool rays = own_ready && d.rays_now;
  const bool own = figures || rays;
  const auto draw_faces = [&](wgpu::RenderPassEncoder& pass, std::span<const Kind> drawn) {
    pass.SetVertexBuffer(0, d.vertices);
    pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
    for (Kind k : drawn) {
      if (!drawn_here(d.options, k) || see_through(d.options, k)) continue;
      if (d.range[k][1] == 0) continue;
      // A teleporter's faces showing the other side read its view's picture in the bounce's place.
      const bool window = k == kTele && tele_window_on(d);
      if (window) pass.SetBindGroup(2, d.tele_group);
      if (culled)
        pass.DrawIndexedIndirect(d.cull.args, cull_args_at(k));
      else
        pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
      ++rec.current().draws;
      if (window) pass.SetBindGroup(2, d.group);
    }
    // The pads' columns, standing only while a window shows (Scene::column_vertices).
    if (drawn.size() > 1 && d.column_count > 0 && tele_window_on(d) &&
        drawn_here(d.options, kTele) && !see_through(d.options, kTele)) {
      pass.SetBindGroup(2, d.tele_group);
      pass.SetVertexBuffer(0, d.column_vertices);
      pass.SetIndexBuffer(d.column_indices, wgpu::IndexFormat::Uint32);
      pass.DrawIndexed(d.column_count, 1, 0, 0, 0);
      ++rec.current().draws;
    }
  };
  const auto draw_pass = [&] {
    wgpu::RenderPassColorAttachment colours[3]{};
    colours[0].view = targets.hdr_view;
    colours[1].view = targets.motion_view;
    colours[2].view = d.mask_view;
    for (auto& c : colours) {
      c.loadOp = wgpu::LoadOp::Clear;
      c.storeOp = wgpu::StoreOp::Store;
      c.clearValue = {0, 0, 0, 0};
    }
    if (!open) colours[2].storeOp = wgpu::StoreOp::Discard;  // open_sky marks them anew
    unread_targets(d, colours);
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = equal || own ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0.0f;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 3;
    desc.colorAttachments = colours;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp");
    pass.SetBindGroup(0, world_frame(d, frame));
    pass.SetBindGroup(1, d.trace.group);
    pass.SetBindGroup(2, d.group);
    if (d.pages) pass.SetBindGroup(3, d.pages->group());
    static constexpr Kind kDrawn[] = {kSolid, kSky,  kWarp,      kTele,      kWater,
                                      kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall};
    // The modern faces with no pass of their own before them: their depth first, so each pixel is
    // shaded once.
    if (modern && !own) {
      pass.SetPipeline(pipelines.render(d.p_depth));
      draw_faces(pass, kDrawn);
    }
    if (living) {
      if (drawn_here(d.options, kSolid) && !see_through(d.options, kSolid)) {
        draw_living_faces(d, pipelines, pass, frame, culled);
        ++rec.current().draws;
      }
      pass.SetPipeline(pipelines.render(d.p_others));
      draw_faces(pass, std::span(kDrawn).subspan(1));
    } else if (culled && world_classed(d)) {
      // The solid faces a class at a time, the others (none lit by the moment's lights or the sky)
      // by the plain one's shader.
      if (d.range[kSolid][1] > 0 && drawn_here(d.options, kSolid) &&
          !see_through(d.options, kSolid)) {
        pass.SetVertexBuffer(0, d.vertices);
        pass.SetIndexBuffer(d.cull.dst, wgpu::IndexFormat::Uint32);
        for (FaceClass c : {FaceClass::moment, FaceClass::sky, FaceClass::plain}) {
          pass.SetPipeline(pipelines.render(world_solid(d, c)));
          pass.DrawIndexedIndirect(d.cull.args, cull_args_at(c));
          ++rec.current().draws;
        }
      }
      pass.SetPipeline(pipelines.render(d.p_others));
      draw_faces(pass, std::span(kDrawn).subspan(1));
    } else {
      pass.SetPipeline(pipelines.render(equal ? d.p_soft_equal : world_draw(d)));
      draw_faces(pass, kDrawn);
    }
    if (const uint32_t live = world_live(d); live != gpu::PipelineSet::kNone) {
      pass.SetPipeline(pipelines.render(live));
      draw_faces(pass, std::span(kDrawn).first(1));
    }
    pass.End();
  };
  if (culled) encode_bsp_cull(d.cull, pipelines, rec, encoder, frame);
  // THE SOFTWARE LOOK'S FACE NUMBERS, before the faces are drawn: every face the passes below
  // draw, whole (a face left out would break no run: the cull's faces are the drawn ones),
  // its number a pixel where it is the nearest; its depth is the draw's (`equal`), else cleared.
  // `soft_span` reads the runs from it.
  if (ids) {
    wgpu::RenderPassColorAttachment colour{};
    colour.view = d.face_raw_view;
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
    pass.SetBindGroup(0, world_frame(d, frame));
    pass.SetBindGroup(1, d.trace.group);
    pass.SetBindGroup(2, d.ids_group);
    if (d.pages) pass.SetBindGroup(3, d.pages->group());
    pass.SetVertexBuffer(0, d.vertices);
    pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
    for (Kind k :
         {kSolid, kSky, kWarp, kTele, kWater, kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall}) {
      if (!drawn_here(d.options, k) || see_through(d.options, k) || d.range[k][1] == 0) continue;
      if (culled)
        pass.DrawIndexedIndirect(d.cull.args, cull_args_at(k));
      else
        pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
      ++rec.current().draws;
    }
    pass.End();
    encode_runs(d, pipelines, rec, encoder, 0, d.face_ids.GetHeight());
  }
  if (own) {
    // The faces' depth and points, the figures' light over them, then the faces over that depth.
    {
      wgpu::RenderPassColorAttachment colour{};
      colour.view = d.figure_at_view;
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
      wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp.figures.at");
      pass.SetPipeline(pipelines.render(d.p_figure_at));
      pass.SetBindGroup(0, world_frame(d, frame));
      pass.SetBindGroup(1, d.trace.group);
      pass.SetBindGroup(2, d.ids_group);
      if (d.pages) pass.SetBindGroup(3, d.pages->group());
      pass.SetVertexBuffer(0, d.vertices);
      pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
      for (Kind k :
           {kSolid, kSky, kWarp, kTele, kWater, kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall}) {
        if (!drawn_here(d.options, k) || see_through(d.options, k) || d.range[k][1] == 0) continue;
        if (culled)
          pass.DrawIndexedIndirect(d.cull.args, cull_args_at(k));
        else
          pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
        ++rec.current().draws;
      }
      if (d.column_count > 0 && tele_window_on(d) && drawn_here(d.options, kTele) &&
          !see_through(d.options, kTele)) {
        pass.SetVertexBuffer(0, d.column_vertices);
        pass.SetIndexBuffer(d.column_indices, wgpu::IndexFormat::Uint32);
        pass.DrawIndexed(d.column_count, 1, 0, 0, 0);
        ++rec.current().draws;
      }
      pass.End();
    }
    // One triangle over `view`; with no pipeline it is cleared alone.
    const auto hidden_pass = [&](const char* name, const wgpu::TextureView& view,
                                 const wgpu::BindGroup& group, uint32_t pipeline) {
      wgpu::RenderPassColorAttachment hidden{};
      hidden.view = view;
      hidden.loadOp = wgpu::LoadOp::Clear;
      hidden.storeOp = wgpu::StoreOp::Store;
      hidden.clearValue = {0, 0, 0, 0};
      wgpu::RenderPassDescriptor desc{};
      desc.colorAttachmentCount = 1;
      desc.colorAttachments = &hidden;
      wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
      if (pipeline != gpu::PipelineSet::kNone) {
        pass.SetPipeline(pipelines.render(pipeline));
        pass.SetBindGroup(0, world_frame(d, frame));
        pass.SetBindGroup(1, d.trace.group);
        pass.SetBindGroup(2, group);
        if (d.pages) pass.SetBindGroup(3, d.pages->group());
        pass.Draw(3);
        ++rec.current().draws;
      }
      pass.End();
    };
    // With the rays alone the figures' light is cleared (none hidden): the faces read it all the
    // same.
    if (figures)
      hidden_pass("bsp.figures.half", d.figure_half_view, d.figure_half_group,
                  d.figures_dry ? d.p_figures_half_dry : d.p_figures_half);
    hidden_pass("bsp.figures", d.figure_hidden_view, d.figure_group,
                !figures        ? gpu::PipelineSet::kNone
                : d.figures_dry ? d.p_figures_dry
                                : d.p_figures);
    if (rays) {
      wgpu::RenderPassColorAttachment out{};
      out.view = d.rays_out_view;
      out.loadOp = wgpu::LoadOp::Clear;
      out.storeOp = wgpu::StoreOp::Store;
      out.clearValue = {0, 0, 0, 0};
      wgpu::RenderPassDescriptor rd{};
      rd.colorAttachmentCount = 1;
      rd.colorAttachments = &out;
      wgpu::RenderPassEncoder rp = rec.render(encoder, rd, "bsp.rays");
      rp.SetPipeline(pipelines.render(d.p_rays));
      rp.SetBindGroup(0, world_frame(d, frame));
      rp.SetBindGroup(1, d.trace.group);
      rp.SetBindGroup(2, d.rays_group);
      if (d.pages) rp.SetBindGroup(3, d.pages->group());
      rp.Draw(3);
      ++rec.current().draws;
      rp.End();
      // Next frame's history: the faces below read `rays_out`, never the copy.
      wgpu::TexelCopyTextureInfo from{};
      from.texture = d.rays_out;
      wgpu::TexelCopyTextureInfo to{};
      to.texture = d.rays_history;
      const wgpu::Extent3D size{d.rays_out.GetWidth(), d.rays_out.GetHeight(), 1};
      encoder.CopyTextureToTexture(&from, &to, &size);
    }
  }
  draw_pass();
  if (with_over) encode_bsp_over(d, pipelines, rec, encoder, targets, frame);
  if (!open) return;
  if (v2 && d.sky_shown) {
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

bool over_drawn(const BspDraw& d) {
  return world_look_made(d) && d.over_shown && see_through_pass(d);
}

void encode_bsp_over(const BspDraw& d, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, const r::FrameTargets& targets,
                     const r::FrameGroup& frame) {
  if (!over_drawn(d)) return;
  const bool culled = d.options.cull && d.cull.chunks > 0;
  // THE SEE-THROUGH LIQUIDS AND WINDOWS, over everything drawn before them (both cull phases'
  // world, and in a game that draws them last, its models and flames: what lies behind shows
  // through).
  if (see_through_pass(d)) {
    wgpu::RenderPassColorAttachment colours[3]{};
    colours[0].view = targets.hdr_view;
    colours[1].view = targets.motion_view;
    colours[2].view = d.mask_view;
    for (auto& c : colours) {
      c.loadOp = wgpu::LoadOp::Load;
      c.storeOp = wgpu::StoreOp::Store;
    }
    unread_targets(d, colours);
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
    const bool layered = display && d.staged.soft[3] > 0.5f && d.face_ids_view && d.runs_group &&
                         !d.over_layers.empty();
    // Nothing of a layer lies past its box (`over_boxes`), so no pass of it touches more.
    const auto blend = [&](const std::vector<std::array<uint32_t, 2>>* layer, size_t at,
                           bool rest) {
      const std::array<int32_t, 4> box = layer ? d.over_boxes[at] : std::array<int32_t, 4>{};
      const auto cut = [&](const wgpu::RenderPassEncoder& to) {
        if (layer)
          to.SetScissorRect(uint32_t(box[0]), uint32_t(box[1]), uint32_t(box[2] - box[0]),
                            uint32_t(box[3] - box[1]));
      };
      if (layer) {
        wgpu::RenderPassColorAttachment ids{};
        ids.view = d.face_raw_view;
        ids.loadOp = wgpu::LoadOp::Clear;
        ids.storeOp = wgpu::StoreOp::Store;
        ids.clearValue = {0, 0, 0, 0};
        wgpu::RenderPassDescriptor ids_desc{};
        ids_desc.colorAttachmentCount = 1;
        ids_desc.colorAttachments = &ids;
        ids_desc.depthStencilAttachment = &depth;
        wgpu::RenderPassEncoder ip = rec.render(encoder, ids_desc, "bsp.ids.over");
        cut(ip);
        ip.SetPipeline(pipelines.render(d.p_ids_over));
        ip.SetBindGroup(0, world_frame(d, frame));
        ip.SetBindGroup(1, d.trace.group);
        ip.SetBindGroup(2, d.ids_group);
        if (d.pages) ip.SetBindGroup(3, d.pages->group());
        ip.SetVertexBuffer(0, d.vertices);
        ip.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
        for (const auto& [first, count] : *layer) {
          ip.DrawIndexed(count, 1, first, 0, 0);
          ++rec.current().draws;
        }
        ip.End();
        encode_runs(d, pipelines, rec, encoder, uint32_t(at) + 1, uint32_t(box[3] - box[1]));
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
        cut(cp);
        cp.SetPipeline(pipelines.render(d.p_copy));
        cp.SetBindGroup(0, d.copy_group);
        cp.Draw(3);
        ++rec.current().draws;
        cp.End();
      }
      wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "bsp.liquids");
      cut(pass);
      pass.SetPipeline(pipelines.render(d.p_liquid[size_t(world_look(d))]));
      pass.SetBindGroup(0, world_frame(d, frame));
      pass.SetBindGroup(1, d.trace.group);
      pass.SetBindGroup(2, display ? d.scene_group : d.group);
      if (d.pages) pass.SetBindGroup(3, d.pages->group());
      pass.SetVertexBuffer(0, d.vertices);
      if (rest) {
        pass.SetIndexBuffer(culled ? d.cull.dst : d.indices, wgpu::IndexFormat::Uint32);
        for (Kind k : {kWarp, kTele, kWater, kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall,
                       kGlass, kGlassThin, kWarpGlass, kWarpGlassThin}) {
          const bool glass =
              k == kGlass || k == kGlassThin || k == kWarpGlass || k == kWarpGlassThin;
          if (!drawn_here(d.options, k) || d.range[k][1] == 0 || (glass && layered) ||
              (d.panes_taken && (k == kGlass || k == kGlassThin)) ||
              (!own_alpha(d.options, k) &&
               (!see_through(d.options, k) || alpha_of(d.options, k) <= 0)))
            continue;
          if (culled)
            pass.DrawIndexedIndirect(d.cull.args, cull_args_at(k));
          else
            pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
          ++rec.current().draws;
        }
        if (d.panes_taken && !layered && !d.panes_left.empty()) {
          pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
          for (const auto& [first, count] : d.panes_left) {
            pass.DrawIndexed(count, 1, first, 0, 0);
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
      for (size_t i = 0; i < d.over_layers.size(); ++i) blend(&d.over_layers[i], i, i == 0);
    } else {
      blend(nullptr, 0, true);
    }
  }
}

void encode_bsp_veil(const BspDraw& d, const gpu::PipelineSet& pipelines,
                     render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                     const render::FrameTargets& targets) {
  const Options& o = d.options;
  const float* k = d.staged.veil;
  if (o.mode != Mode::v2 || !d.sky_shown || (k[0] == 1 && k[1] == 1 && k[2] == 1)) {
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

}  // namespace ge::bsp::app
