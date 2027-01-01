// The map drawn again for its water (bsp_views.hpp).
//
// ge:summary The map drawn again for its water: the planar mirror in a pool's plane, the view up
// ge:keywords bsp water planar-mirror view-up bsp-views encode_bsp_views
// ge:keywords create_bsp_face prepare_bsp_face encode_bsp_face
// ge:keywords mirror-skirt mirror_skirt waterline clip-plane white-line
// ge:skill bsp render water
#include "bsp/app/bsp_views.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <span>

#include "bsp/app/bsp_draw_internal.hpp"
#include "bsp/app/bsp_living.hpp"
#include "bsp/app/face_reach.hpp"
#include "bsp/windows.hpp"

namespace ge::bsp::app {

using namespace detail::bsp_draw;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kUpSize = 512;     // the view up's texels a side, at most
constexpr float kMirrorSkirt = 0.1f;  // m past the level the mirror's cut lies (prepare_bsp_views)

void make_view(gpu::Device& device, BspView& v, const char* label, uint32_t w, uint32_t h) {
  v.width = w;
  v.height = h;
  const auto usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  v.colour = r::make_texture(device, label, w, h, 1, r::kHdrFormat, usage);
  v.motion = r::make_texture(device, label, w, h, 1, r::kMotionFormat, usage);
  v.mask = r::make_texture(device, label, w, h, 1, wgpu::TextureFormat::R8Unorm, usage);
  v.depth = r::make_texture(device, label, w, h, 1, r::kDepthFormat, usage);
  v.colour_view = v.colour.CreateView();
  v.motion_view = v.motion.CreateView();
  v.mask_view = v.mask.CreateView();
  v.depth_view = v.depth.CreateView();
}

// The view's block off the frame's: its own camera, its size, no motion, no cull, the clip plane;
// `coarse`: read small or rippled, so shaded for less (bsp.wgsl's `coarse_view`); `level`: a mirror
// of the level alone, with none of the moment's lights (Options::mirror_level).
void stage(BspView& v, const r::FrameUniforms& main, const float vp[16], const float inv[16],
           const float eye[3], const float plane[4], bool coarse, bool level) {
  v.staged = main;
  std::memcpy(v.staged.view_proj, vp, sizeof v.staged.view_proj);
  std::memcpy(v.staged.prev_view_proj, vp, sizeof v.staged.prev_view_proj);
  std::memcpy(v.staged.inv_view_proj, inv, sizeof v.staged.inv_view_proj);
  for (int k = 0; k < 3; ++k) v.staged.eye[k] = eye[k];
  v.staged.size[0] = static_cast<float>(v.width);
  v.staged.size[1] = static_cast<float>(v.height);
  v.staged.size[2] = 1.0f / static_cast<float>(v.width);
  v.staged.size[3] = 1.0f / static_cast<float>(v.height);
  std::memset(v.staged.planes, 0, sizeof v.staged.planes);
  for (int k = 0; k < 4; ++k) v.staged.planes[5][k] = plane[k];
  v.staged.planes[4][0] = coarse ? 1.0f : 0.0f;
  v.staged.planes[4][1] = level ? 1.0f : 0.0f;
  std::memset(v.staged.eye_delta, 0, sizeof v.staged.eye_delta);
  std::memset(v.staged.jitter, 0, sizeof v.staged.jitter);
}

// The sky's pixels of `view`, by its mask (in `fix`), set back to the cleared depth.
void fix_view_sky(const BspDraw& draw, const BspView& view, const wgpu::BindGroup& fix,
                  const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const char* label, int part, int parts) {
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = view.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, label, part, parts);
  pass.SetPipeline(pipelines.render(draw.p_fix));
  pass.SetBindGroup(0, fix);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

// The map into the view `v`. Its depth first, then (the modern look) only the nearest face's
// fragments shaded: the faces come in no order and drop fragments of their own, so a tiled GPU
// cannot leave the hidden ones out itself. `keep`: its motion and mask are read after it.
void draw_view(const BspDraw& d, const BspView& v, const gpu::PipelineSet& pipelines,
               r::FrameRecorder& rec, wgpu::CommandEncoder& encoder, int part, int parts,
               const char* label = "bsp.views", bool keep = false,
               const BspShare* share = nullptr) {
  if (!world_look_made(d)) return;  // no pipeline of the staged look in this load (said once)
  wgpu::RenderPassColorAttachment colours[3]{};
  colours[0].view = v.colour_view;
  colours[1].view = v.motion_view;
  colours[2].view = v.mask_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.clearValue = {0, 0, 0, 0};
  }
  // Past the last face, a map that plays its own sky has nothing, never the engine's sky (the
  // alpha of 0 the reader would fill): the row where its sky's foot meets the water.
  if (d.options.sky_played && v.staged.planes[4][0] > 0) colours[0].clearValue.a = 1;
  if (!keep) colours[1].storeOp = colours[2].storeOp = wgpu::StoreOp::Discard;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = v.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 0.0f;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 3;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, label, part, parts);
  pass.SetBindGroup(0, world_frame(d, v.frame));
  pass.SetBindGroup(1, d.trace.group);
  pass.SetBindGroup(2, d.group);
  if (d.pages) pass.SetBindGroup(3, d.pages->group());
  pass.SetVertexBuffer(0, d.vertices);
  pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
  const bool v2 = d.options.mode == Mode::v2;
  static constexpr Kind kDrawn[] = {kSolid, kSky,  kWarp,      kTele,      kWater,
                                    kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall};
  const auto draw_faces = [&](std::span<const Kind> drawn) {
    for (Kind k : drawn) {
      // A teleporter showing the other side is left out of a view: its picture is this one's.
      if (!drawn_here(d.options, k) || d.range[k][1] == 0 ||
          (k == kTele && v2 && d.options.teleport_view && d.tele_group))
        continue;
      if (share != nullptr) {
        for (const auto& [first, count] : share->runs[size_t(k)]) {
          pass.DrawIndexed(count, 1, first, 0, 0);
          ++rec.current().draws;
        }
        continue;
      }
      pass.DrawIndexed(d.range[k][1], 1, d.range[k][0], 0, 0);
      ++rec.current().draws;
    }
  };
  if (world_look(d) == WorldLook::modern) {
    pass.SetPipeline(pipelines.render(d.p_depth));
    draw_faces(kDrawn);
  }
  // The solid faces by their own shorter shader where the look has one: the whole one of them,
  // since no cull has parted a view's faces by the light that reaches them.
  if (living_now(d, d.options)) {
    draw_living_faces(d, pipelines, pass, v.frame, false, share, v.staged.planes[4][1] > 0);
    ++rec.current().draws;
    pass.SetPipeline(pipelines.render(d.p_others));
    draw_faces(std::span(kDrawn).subspan(1));
  } else if (const uint32_t solid = world_solid(d, FaceClass::moment);
             solid != gpu::PipelineSet::kNone) {
    pass.SetPipeline(pipelines.render(solid));
    draw_faces(std::span(kDrawn).first(1));
    pass.SetPipeline(pipelines.render(d.p_others));
    draw_faces(std::span(kDrawn).subspan(1));
  } else {
    pass.SetPipeline(pipelines.render(world_draw(d)));
    draw_faces(kDrawn);
  }
  if (const uint32_t live = world_live(d); live != gpu::PipelineSet::kNone) {
    pass.SetPipeline(pipelines.render(live));
    draw_faces(std::span(kDrawn).first(1));
  }
  pass.End();
}

}  // namespace

void mirror_matrices(const float vp[16], const float inv[16], float out[16], float inv_out[16]) {
  // view_proj times diag(1, -1, 1, 1): its second column turned over; the inverse's second row.
  std::memcpy(out, vp, 16 * sizeof(float));
  std::memcpy(inv_out, inv, 16 * sizeof(float));
  for (int k = 0; k < 4; ++k) {
    out[4 + k] = -out[4 + k];
    inv_out[k * 4 + 1] = -inv_out[k * 4 + 1];
  }
}

void up_matrices(double fov_deg, double near_m, float out[16], float inv_out[16]) {
  // clip = (f x, f z, near, y) for a camera-relative (x, y, z): looking along +y, the screen's
  // right +x and its up +z; the depth near / y, reversed, with no far plane.
  const double f = 1 / std::tan(fov_deg * kPi / 360);
  std::memset(out, 0, 16 * sizeof(float));
  std::memset(inv_out, 0, 16 * sizeof(float));
  out[0 * 4 + 0] = static_cast<float>(f);
  out[2 * 4 + 1] = static_cast<float>(f);
  out[3 * 4 + 2] = static_cast<float>(near_m);
  out[1 * 4 + 3] = 1;
  // (X, Y, Z) on the screen back to (X / f, 1, Y / f) over Z / near.
  inv_out[0 * 4 + 0] = static_cast<float>(1 / f);
  inv_out[3 * 4 + 1] = 1;
  inv_out[1 * 4 + 2] = static_cast<float>(1 / f);
  inv_out[2 * 4 + 3] = static_cast<float>(1 / near_m);
}

void up_place(const float box[4], float x, float z, float out[2]) {
  const float at[2] = {x, z};
  for (int k = 0; k < 2; ++k) {
    const float lo = box[k], hi = box[k + 2];
    const float in = std::min(0.25f, 0.5f * (hi - lo));
    out[k] = std::clamp(at[k], lo + in, hi - in);
  }
}

void create_bsp_views(gpu::Device& device, BspViews& views, const wgpu::BindGroupLayout& layout,
                      const r::Sky& sky) {
  for (BspView* v : {&views.mirror, &views.up}) {
    v->uniforms =
        r::make_buffer(device, "bsp.views", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
    v->frame = r::frame_group(device, layout, v->uniforms, sky);
  }
}

void size_bsp_views(BspViews& views, uint32_t width, uint32_t height) {
  views.width = width;
  views.height = height;
  for (BspView* v : {&views.mirror, &views.up}) {
    v->width = v->height = 0;
    v->colour = v->motion = v->mask = v->depth = nullptr;
    v->colour_view = v->motion_view = v->mask_view = v->depth_view = nullptr;
  }
}

void prepare_bsp_views(gpu::Device& device, BspViews& views, const r::FrameUniforms& main, int body,
                       double level, bool below, const float box[4], double up_level, bool alone,
                       bool window) {
  views.body = body;
  views.below = below;
  views.level = level;
  views.mirror.on = body >= 0 && views.width > 0;
  views.up.on = views.mirror.on && below && window;
  if (!views.mirror.on) return;
  if (views.mirror.width == 0)
    make_view(device, views.mirror, "bsp.views.mirror", std::max(1u, views.width / 2),
              std::max(1u, views.height / 2));
  if (views.up.on && views.up.width == 0) {
    const uint32_t side = std::clamp(views.height / 2, 64u, kUpSize);
    make_view(device, views.up, "bsp.views.up", side, side);
  }
  const auto h = static_cast<float>(level);
  {
    float vp[16], inv[16];
    mirror_matrices(main.view_proj, main.inv_view_proj, vp, inv);
    const float eye[3] = {main.eye[0], 2 * h - main.eye[1], main.eye[2]};
    // Over the surface the mirror shows what stands over the water; under it, what lies below.
    // The cut sits kMirrorSkirt past the level, so a wall's foot is in the mirror's picture down
    // to the waterline and a little past it: cut at the level itself, the half-size picture's last
    // row along the wall comes out empty and the water reads the room's flat light there, a thin
    // bright line where the water meets the wall.
    const float cut = h + (below ? kMirrorSkirt : -kMirrorSkirt);
    const float plane[4] = {0, below ? -1.0f : 1.0f, 0, below ? cut : -cut};
    stage(views.mirror, main, vp, inv, eye, plane, true, alone);
    device.queue.WriteBuffer(views.mirror.uniforms, 0, &views.mirror.staged,
                             sizeof views.mirror.staged);
  }
  if (views.up.on) {
    float vp[16], inv[16];
    up_matrices(kUpFov, r::kWaterUpNear, vp, inv);
    const auto top = static_cast<float>(up_level > -1e299 ? up_level : level);
    const float plane[4] = {0, 1, 0, -top};
    // From the surface straight over the eye, so the rays the surface bends out start about where
    // the view's do (a deep eye's own place would look through the pool's walls); from a flooded
    // passage, the nearest point of the pool's top.
    float at[2];
    up_place(box, main.eye[0], main.eye[2], at);
    views.up_shift[0] = main.eye[0] - at[0];
    views.up_shift[1] = main.eye[2] - at[1];
    const float eye[3] = {at[0], top, at[1]};
    stage(views.up, main, vp, inv, eye, plane, true, alone);
    device.queue.WriteBuffer(views.up.uniforms, 0, &views.up.staged, sizeof views.up.staged);
  }
}

void encode_bsp_views(const BspDraw& draw, std::span<const BspViews> sets,
                      const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder) {
  int parts = 0;
  for (const BspViews& views : sets) parts += (views.mirror.on ? 1 : 0) + (views.up.on ? 1 : 0);
  if (parts == 0) {
    rec.compute(encoder, "bsp.views").End();
    return;
  }
  int part = 0;
  for (const BspViews& views : sets) {
    if (views.mirror.on) draw_view(draw, views.mirror, pipelines, rec, encoder, part++, parts);
    if (views.up.on) draw_view(draw, views.up, pipelines, rec, encoder, part++, parts);
  }
}

void create_bsp_probe(gpu::Device& device, gpu::PipelineSet& pipelines, BspProbe& probe,
                      const wgpu::BindGroupLayout& layout, const render::Sky& sky) {
  r::create_room_probe(device, pipelines, probe.room, r::kRoomProbeSize, true);
  for (int f = 0; f < 6; ++f) {
    BspView& v = probe.faces[f];
    v.uniforms =
        r::make_buffer(device, "bsp.probe", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
    v.frame = r::frame_group(device, layout, v.uniforms, sky);
    make_view(device, v, "bsp.probe", probe.room.size, probe.room.size);
    r::bind_room_probe_face(device, probe.room, f, v.colour_view, v.depth_view, v.uniforms);
  }
}

void prepare_bsp_probe(gpu::Device& device, BspProbe& probe, const render::FrameUniforms& main,
                       bool on, bool alone) {
  probe.on = on && probe.room.size > 0;
  if (!probe.on) {
    probe.turn = 0;
    return;
  }
  // The first frame on draws every face (the cube held nothing, or a room left behind); then
  // kProbeFacesAFrame in turn, so a face is at most 6 / kProbeFacesAFrame - 1 frames old.
  probe.first = probe.turn == 0 ? 0 : static_cast<int>((probe.turn * kProbeFacesAFrame) % 6);
  probe.count = probe.turn == 0 ? 6 : kProbeFacesAFrame;
  ++probe.turn;
  // Each face from the frame's own eye; a plane that cuts nothing marks each a second view (no
  // mirror of the screen's, no room in the faces: bsp.wgsl's `second_view`).
  const float keep_all[4] = {0, 0, 0, 1};
  for (int k = 0; k < probe.count; ++k) {
    const int f = (probe.first + k) % 6;
    BspView& v = probe.faces[f];
    float vp[16], inv[16];
    r::cube_face_matrices(f, r::kRoomProbeNear, vp, inv);
    stage(v, main, vp, inv, main.eye, keep_all, true, alone);
    device.queue.WriteBuffer(v.uniforms, 0, &v.staged, sizeof v.staged);
  }
}

void encode_bsp_probe(const BspDraw& draw, const BspProbe& probe, const gpu::PipelineSet& pipelines,
                      render::FrameRecorder& rec, wgpu::CommandEncoder& encoder) {
  if (!probe.on) {
    rec.compute(encoder, "bsp.probe").End();
    return;
  }
  const int parts = 2 * probe.count;
  for (int k = 0; k < probe.count; ++k) {
    const int f = (probe.first + k) % 6;
    draw_view(draw, probe.faces[f], pipelines, rec, encoder, 2 * k, parts, "bsp.probe");
    r::encode_room_probe_keep(probe.room, pipelines, rec, encoder, f, "bsp.probe", 2 * k + 1,
                              parts);
  }
  r::encode_room_probe_soften(probe.room, pipelines, rec, encoder);  // a rough metal's look
}

void share_of_view(const BspDraw& draw, BspShare& share, const double eye[3],
                   const float planes[5][4]) {
  const BspCull& c = draw.cull;
  if (share.of != &draw || !std::equal(share.eye, share.eye + 3, eye)) {
    share.of = &draw;
    std::copy_n(eye, 3, share.eye);
    const Map& m = draw.scene->map;
    // The eye in the file's units (bsp/map.hpp's `to_engine`, undone).
    const float at[3] = {float(eye[0] / kUnitM), float(eye[2] / kUnitM), float(eye[1] / kUnitM)};
    std::vector<uint8_t> seen;
    stand_sees(m, at, &seen);
    share.faces.clear();
    for (uint32_t i = 0; i < c.chunks; ++i)
      if (c.world[i] == 0 ? share.models : c.surface[i] < seen.size() && seen[c.surface[i]] != 0)
        share.faces.push_back(i);
  }
  for (auto& runs : share.runs) runs.clear();
  share.in_view = 0;
  share.loose = false;
  for (const uint32_t i : share.faces) {
    const bool moves = c.world[i] == 0 && c.model[i] < c.moves.size();
    if (moves && c.moves[c.model[i]][3] != 0) continue;  // gone, or not standing
    const GpuChunk g = moves ? chunk_now(c, i) : c.placed[i];
    if (!box_may_show(planes, eye, g.lo, g.hi)) continue;
    ++share.in_view;
    if (draw.living && c.surface[i] < draw.living->loose.size())
      share.loose |= draw.living->loose[c.surface[i]] != 0;
    auto& runs = share.runs[g.info[0]];
    if (!runs.empty() && runs.back()[0] + runs.back()[1] == g.first)
      runs.back()[1] += g.count;
    else
      runs.push_back({g.first, g.count});
  }
}

void create_bsp_face(gpu::Device& device, BspView& v, const wgpu::BindGroupLayout& layout,
                     const r::Sky& sky, uint32_t size, const wgpu::Buffer& uniforms,
                     const wgpu::TextureView& colour, const wgpu::TextureView& depth) {
  if (!v.motion) make_view(device, v, "bsp.face", size, size);
  v.width = v.height = size;
  v.colour = v.depth = nullptr;  // the reader's own
  v.colour_view = colour;
  v.depth_view = depth;
  v.uniforms = uniforms;
  v.frame = r::frame_group(device, layout, v.uniforms, sky);
}

wgpu::BindGroup bsp_face_sky(gpu::Device& device, const BspDraw& draw, const BspView& v) {
  return r::make_group(device, "bsp.face.sky", draw.fix_layout, {v.mask_view, draw.uniform});
}

void prepare_bsp_face(gpu::Device& device, BspView& v, const r::FrameUniforms& main,
                      const float vp[16], const float inv[16], const float eye[3], bool alone) {
  const float keep_all[4] = {0, 0, 0, 1};
  stage(v, main, vp, inv, eye, keep_all, true, alone);
  v.staged.planes[4][0] = 2.0f;  // bsp.wgsl's kept_view
  device.queue.WriteBuffer(v.uniforms, 0, &v.staged, sizeof v.staged);
}

void encode_bsp_face(const BspDraw& draw, const BspView& view, const gpu::PipelineSet& pipelines,
                     r::FrameRecorder& rec, wgpu::CommandEncoder& encoder, const char* label,
                     int part, int parts, const BspShare* share, const BspFaceSky* open) {
  const bool shows = open != nullptr && open->sky != nullptr;
  draw_view(draw, view, pipelines, rec, encoder, part, parts, label, shows, share);
  if (!shows) return;
  fix_view_sky(draw, view, open->fix, pipelines, rec, encoder, "bsp.face.sky", part, parts);
  r::FrameTargets into;
  into.width = view.width;
  into.height = view.height;
  into.hdr_view = view.colour_view;
  into.motion_view = view.motion_view;
  into.depth_view = view.depth_view;
  r::encode_sky(*open->sky, pipelines, rec, encoder, into, view.frame);
}

void create_bsp_portal(gpu::Device& device, BspPortal& portal, const wgpu::BindGroupLayout& layout,
                       const r::Sky& sky) {
  portal.view.uniforms =
      r::make_buffer(device, "bsp.portal", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  portal.view.frame = r::frame_group(device, layout, portal.view.uniforms, sky);
}

void create_bsp_portal_targets(gpu::Device& device, const BspDraw& draw, BspPortal& portal,
                               uint32_t width, uint32_t height) {
  make_view(device, portal.view, "bsp.portal", std::max(1u, width), std::max(1u, height));
  portal.fix = r::make_group(device, "bsp.portal.sky", draw.fix_layout,
                             {portal.view.mask_view, draw.uniform});
}

void prepare_bsp_portal(gpu::Device& device, BspPortal& portal, const r::FrameUniforms& main,
                        const float view_proj[16], const float inverse[16], const float eye[3],
                        const float plane[4]) {
  portal.view.on = view_proj != nullptr && portal.view.width > 0;
  if (!portal.view.on) return;
  stage(portal.view, main, view_proj, inverse, eye, plane, false, false);
  device.queue.WriteBuffer(portal.view.uniforms, 0, &portal.view.staged, sizeof portal.view.staged);
}

void encode_bsp_portal(const BspDraw& draw, const BspPortal& portal,
                       const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const BspShare* share) {
  if (!portal.view.on) {
    rec.compute(encoder, "bsp.portal").End();
    return;
  }
  draw_view(draw, portal.view, pipelines, rec, encoder, 0, 2, "bsp.portal", true, share);
  fix_view_sky(draw, portal.view, portal.fix, pipelines, rec, encoder, "bsp.portal", 1, 2);
}

const wgpu::TextureView* probe_cube(const BspProbe& probe) {
  return probe.on ? &probe.room.cube_view : nullptr;
}

r::WaterViews water_views(const BspViews& views) {
  r::WaterViews w;
  if (!views.mirror.on) return w;
  w.body = views.body;
  w.below = views.below;
  w.level = views.level;
  w.has_mirror = true;
  w.mirror = views.mirror.colour_view;
  w.mirror_depth = views.mirror.depth_view;
  w.has_up = views.up.on;
  w.up = views.up.colour_view;
  w.up_depth = views.up.depth_view;
  float inv[16];
  up_matrices(kUpFov, r::kWaterUpNear, w.up_view_proj, inv);
  // The water reads it relative to the level straight over the eye: moved by the shift, the
  // translation column gains the x and z columns times it.
  for (int k = 0; k < 4; ++k)
    w.up_view_proj[12 + k] +=
        views.up_shift[0] * w.up_view_proj[0 + k] + views.up_shift[1] * w.up_view_proj[8 + k];
  return w;
}

}  // namespace ge::bsp::app
