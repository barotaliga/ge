// The q3-look lab's modern side (gpu_q3_modern_view.hpp).
//
// ge:summary A 46 map made the BSP renderer's scene and drawn in the engine's frame, for a lab
// ge:keywords lab q3-look modern-look bsp-renderer v2 load_scene map_textures frame post bloom
// ge:skill classic brush labs render
#include "shooters_edge/q3/labs/gpu_q3_modern_view.hpp"

#include <algorithm>
#include <vector>

#include "brush/map.hpp"
#include "brush/material_face.hpp"
#include "brush/pictures.hpp"
#include "brush/read.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace ge::classic::labs {
namespace {

namespace ba = brush::app;
namespace gr = render;

constexpr double kRadians = 3.14159265358979323846 / 180.0;

}  // namespace

bool open_modern_view(gpu::Device& device, const content::SearchPath& files,
                      const std::string& name, std::span<const uint8_t> file, uint32_t width,
                      uint32_t height, const look::Picture& picture, ModernView& out,
                      std::string& error, const ModernOver* over) {
  ModernView& v = out;
  v.picture = picture;
  v.width = width;
  v.height = height;
  // The map's materials, one picture a texture; a grey ramp stands for the palette a 46 map
  // never reads (only a texture with no picture, drawn as a check, takes its colours from it).
  std::vector<uint8_t> store;
  const bool plays = over != nullptr && over->pictures != nullptr;
  const std::vector<brush::MapPicture> pictures =
      content::map_textures(files, name, file, store, plays);
  // What is played over the frame, a texture's stages as bits: a material with no picture whole,
  // the sky when asked for, and a pictured face's later stages that add light (whose glow the
  // pictures above were made without, so it is lit once). Read from the book they were read from.
  std::vector<uint32_t> played;
  content::MaterialSet set;
  bool has_portal = false;  // some texture of the map is looked through
  if (plays) {
    brush::Map map;
    std::string why;
    if (brush::read_bsp(file, &map, &why) && map.family == brush::Family::v46) {
      set = content::open_materials(files);
      played = brush::textures_played_over(map, set.book, {}, over->sky);
      for (size_t i = 0; i < played.size() && i < pictures.size(); ++i) {
        const bool whole = played[i] == ~0u;
        const brush::Material* m = set.book.find(map.textures[i].name);
        const bool is_sky = m != nullptr && m->sky;
        if (whole && !is_sky && !pictures[i].hidden) played[i] = 0;
        if (!whole && (pictures[i].hidden || pictures[i].rgba.empty())) played[i] = 0;
        v.own_sky = v.own_sky || (played[i] != 0 && is_sky);
        has_portal = has_portal || (played[i] != 0 && m != nullptr && brush::looked_through(*m));
      }
    }
  }
  v.textures = int(pictures.size());
  for (const brush::MapPicture& p : pictures) {
    v.pictured += p.rgba.empty() ? 0 : 1;
    v.hidden += p.hidden ? 1 : 0;
    v.windows += p.opacity >= 0 ? 1 : 0;
    v.glowing += p.glow.empty() ? 0 : 1;
    v.by_vertices += p.light == brush::FaceLight::vertices ? 1 : 0;
    v.full += p.light == brush::FaceLight::full && !p.hidden ? 1 : 0;
  }
  std::vector<uint8_t> grey(768);
  for (size_t i = 0; i < grey.size(); ++i) grey[i] = uint8_t(i / 3);
  ba::Pack pack;
  pack.bytes.assign(file.begin(), file.end());
  pack.files.push_back({"maps/" + name + ".bsp", 0, uint32_t(file.size())});
  ba::TextureSource source;
  source.pictures = &pictures;
  if (!ba::load_scene(pack, pack.files[0].name, grey, &v.scene, &error, source)) return false;
  // The textures some face wears that came with no picture.
  std::vector<int> worn(pictures.size(), 0);
  for (const brush::Surface& face : v.scene.map.surfaces)
    if (face.texture < worn.size()) ++worn[face.texture];
  for (size_t i = 0; i < pictures.size(); ++i)
    if (worn[i] != 0 && pictures[i].rgba.empty() && !pictures[i].hidden)
      v.unpictured.push_back(pictures[i].name + " (" + std::to_string(worn[i]) + " faces)");
  v.sky = ba::pick_sky(v.scene.sky_colours, name);
  if (ba::dark_sky(v.sky)) ba::night_over(v.sky, name);
  // The sun where the map's own sky has it (the light its lightmaps were worked out under).
  if (plays && over->sky) {
    if (const brush::Sun* sun = brush::map_sun(v.scene.map, set.book)) {
      v.own_sun = ba::sun_at_maps(v.sky, double(sun->degrees), double(sun->elevation));
    }
  }

  v.targets = gr::create_targets(device, "q3-look.modern", width, height);
  v.uniforms = gr::make_buffer(device, "q3-look.modern.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  v.layout = gr::frame_layout(device);
  gr::create_sky(device, v.pipelines, v.sky_pass, v.uniforms, v.layout);
  gr::create_clouds(device, v.pipelines, v.clouds, v.layout);
  const gr::PostSettings post = look::post_settings(look::Look::modern, picture);
  gr::BloomSettings bloom;
  bloom.strength = post.bloom;
  gr::create_bloom_pipelines(device, v.pipelines, v.bloom, bloom);
  gr::create_post(device, v.pipelines, v.post, v.layout, wgpu::TextureFormat::RGBA8Unorm, post);
  ba::create_bsp(device, v.pipelines, v.bsp, v.scene, v.layout, ba::kLooksModern);
  // Something to play, or a fog some surface lies in (whose own pass is laid over the frame).
  const auto& faces = v.scene.map.surfaces;
  const bool fogged = !played.empty() && std::any_of(faces.begin(), faces.end(),
                                                     [](const auto& s) { return s.fog >= 0; });
  if (fogged || std::any_of(played.begin(), played.end(), [](uint32_t b) { return b != 0; })) {
    // A map with a portal or a mirror: that view's picture, made now for the draw to bind.
    if (has_portal && over->portals) {
      v.portal = std::make_unique<ba::BspPortal>();
      ba::create_bsp_portal(device, *v.portal, v.layout, v.sky_pass);
      ba::create_bsp_portal_targets(device, v.bsp, *v.portal, width, height);
    }
    v.over = std::make_unique<ba::OverDraw>();
    if (!ba::open_over(device, v.pipelines, v.scene.map, set.book, *over->pictures, over->look,
                       played, *v.over, &error,
                       v.portal != nullptr ? &v.portal->view.colour_view : nullptr)) {
      return false;
    }
  }
  if (!v.pipelines.finish(device)) {
    error = "the modern frame's pipelines did not build (read the gpu: lines above)";
    return false;
  }
  v.frame = gr::frame_group(device, v.layout, v.uniforms, v.sky_pass);
  gr::bind_cloud_targets(device, v.clouds, v.targets);
  const wgpu::TextureView inputs[2] = {v.targets.hdr_view, v.targets.hdr_view};
  gr::create_bloom_targets(device, v.bloom, width, height, inputs);
  v.post_group = gr::post_group(device, v.post, v.targets.hdr_view, v.bloom.view);
  v.rec.init(device, "q3-look.modern.timer", 24);
  v.out = gpu::create_target(device, "q3-look.modern.final", width, height);
  ba::create_bsp_targets(device, v.bsp, v.targets);
  return true;
}

lab::Picture draw_modern_view(gpu::Device& device, ModernView& view, const ba::MaterialView& eye,
                              int settle) {
  ModernView& v = view;
  gr::FrameView fv;
  brush::to_engine(eye.eye, fv.eye);
  // A map's yaw turns from +x toward +y and its pitch is positive down; the world's heading turns
  // from +z clockwise and its pitch is positive up.
  fv.heading = (90.0 - double(eye.yaw)) * kRadians;
  fv.pitch = -double(eye.pitch) * kRadians;
  fv.fov_y = double(eye.fov_y) * kRadians;
  fv.near_m = double(eye.near_units) * brush::kUnitM;
  fv.altitude_m = 100;
  fv.time_s = double(eye.seconds);
  ba::dress_sky(fv, v.sky, v.scene.maxs[1], fv.time_s);
  fv.toe = look::post_settings(look::Look::modern, v.picture).toe;
  ba::Options o = look::world_options(look::Look::modern, {}, v.picture);
  o.sky_light = v.sky.sky_light;
  o.sky_seen = v.sky.sky_seen;
  for (int k = 0; k < 3; ++k) o.sky_tint[k] = v.sky.tint[k];
  // The night lifted through the sky faces: the moon drawn so as to come out as the eye sees it.
  fv.sky_lift = std::max(o.sky_light * o.sky_seen, 1e-6);
  for (int frame = 0; frame <= settle; ++frame) {
    v.rec.begin_frame(device);
    gr::fill_uniforms(v.staged, fv, v.width, v.height);
    device.queue.WriteBuffer(v.uniforms, 0, &v.staged, sizeof v.staged);
    gr::prepare_sky(v.sky_pass, fv);
    o.clear_air = ba::air_is_clear(v.staged);
    ba::prepare_bsp(device, v.bsp, fv, o);
    if (v.over != nullptr) {
      ba::MaterialView from = eye;
      from.sight = &v.scene.map;
      // The view through a portal or a mirror in the picture, drawn by the frame's renderer
      // from the eye the portal gives, then played over as the frame is.
      ba::PortalView through;
      v.looks_through = v.portal != nullptr && ba::over_portal(*v.over, from, &through);
      if (v.looks_through) {
        float view_proj[16], inverse[16], at[3], plane[4];
        ba::portal_frame(v.staged, from, through, view_proj, inverse, at, plane);
        ba::prepare_bsp_portal(device, *v.portal, v.staged, view_proj, inverse, at, plane);
      } else if (v.portal != nullptr) {
        ba::prepare_bsp_portal(device, *v.portal, v.staged, nullptr, nullptr, nullptr, nullptr);
      }
      ba::prepare_over(device, *v.over, from, v.staged, o.brightness,
                       v.looks_through ? &v.portal->view.staged : nullptr);
    }
    wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
    gr::encode_sky_tables(v.sky_pass, v.pipelines, v.rec, e);
    if (v.portal != nullptr) {
      ba::encode_bsp_portal(v.bsp, *v.portal, v.pipelines, v.rec, e);
      ba::encode_over_portal(device, *v.over, v.pipelines, v.rec, e, v.portal->view.colour_view,
                             v.portal->view.depth_view, v.frame);
    }
    ba::encode_bsp(v.bsp, v.pipelines, v.rec, e, v.targets, v.frame);
    if (!v.own_sky) {
      gr::encode_sky(v.sky_pass, v.pipelines, v.rec, e, v.targets, v.frame);
      gr::encode_clouds(v.clouds, v.pipelines, v.rec, e, v.targets, v.frame, fv, v.staged);
      ba::encode_bsp_veil(v.bsp, v.pipelines, v.rec, e, v.targets);
    }
    if (v.over != nullptr) {
      ba::encode_over(device, *v.over, v.pipelines, v.rec, e, v.targets, v.frame);
    }
    gr::encode_bloom(v.bloom, v.pipelines, v.rec, e, 0);
    gr::encode_post(v.post, v.pipelines, v.rec, e, v.frame, v.post_group, v.out.view);
    v.rec.end_frame(e);
    wgpu::CommandBuffer commands = e.Finish();
    device.queue.Submit(1, &commands);
    v.rec.after_submit(device);
  }
  const gpu::Image img = gpu::read_now(device, v.out);
  return lab::Picture{int(img.width), int(img.height), img.rgba};
}

}  // namespace ge::classic::labs
