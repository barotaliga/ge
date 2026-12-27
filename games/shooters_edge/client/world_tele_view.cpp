// The window's view through a teleporter (world_tele_view.hpp).
//
// ge:summary The window's view through a teleporter to the place it sends a player to
// ge:keywords teleporter teleport-view other-side r_teleports_view tele_ways
// ge:skill render brush classic
// ge:test tests/brush_material_portal_test.cpp
#include "shooters_edge/client/world_tele_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "brush/app/bsp_sky_wall.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_over.hpp"
#include "brush/map.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/classic/teleporters.hpp"
#include "shooters_edge/client/world_materials.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace gr = ge::render;

namespace {

constexpr double kDegrees = 3.14159265358979323846 / 180.0;
// The eye over where a player is put: Quake's and Quake II's 22 units, Quake III Arena's 26.
constexpr float kEyeHeight = 22;
constexpr float kQ3EyeHeight = 26;
constexpr double kWidestFov = 89;  // degrees off ahead a panel is still looked for at most

void words(const std::string& text, float out[3]) {
  const char* p = text.c_str();
  for (int k = 0; k < 3; ++k) {
    char* end = nullptr;
    out[k] = std::strtof(p, &end);
    if (end == p) return;
    p = end;
  }
}

// The way a yaw (degrees, from +x toward +y) faces, level.
void facing(float yaw, float out[3]) {
  out[0] = float(std::cos(double(yaw) * kDegrees));
  out[1] = float(std::sin(double(yaw) * kDegrees));
  out[2] = 0;
}

float yaw_of(const br::Entity& e) {
  if (!e.get("angles").empty()) {
    float a[3] = {0, 0, 0};
    words(e.get("angles"), a);
    return a[1];
  }
  return std::strtof(e.get("angle").c_str(), nullptr);
}

// The third family's: a `trigger_teleport`'s brush and the entity its `target` names.
std::vector<ba::TeleWay> target_ways(const br::Map& map) {
  std::vector<ba::TeleWay> out;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "trigger_teleport") continue;
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    const int k = std::atoi(model.c_str() + 1);
    const std::string& target = e.get("target");
    if (k <= 0 || size_t(k) >= map.models.size() || target.empty()) continue;
    const auto dest =
        std::find_if(map.entities.begin(), map.entities.end(),
                     [&](const br::Entity& d) { return d.get("targetname") == target; });
    if (dest == map.entities.end()) continue;
    const br::Model& m = map.models[size_t(k)];
    ba::TeleWay w;
    float at[3] = {0, 0, 0};
    words(dest->get("origin"), at);
    for (int a = 0; a < 3; ++a) {
      w.lo[a] = m.mins[a];
      w.hi[a] = m.maxs[a];
      w.eye[a] = at[a];
    }
    w.eye[2] += kQ3EyeHeight;
    facing(yaw_of(*dest), w.look);
    out.push_back(w);
  }
  return out;
}

}  // namespace

std::vector<ba::TeleWay> tele_ways(const br::Map& map) {
  if (ge::classic::map_look(map).teleports_by_target) return target_ways(map);
  std::vector<ba::TeleWay> out;
  for (const ge::shooter::Teleporter& t : ge::classic::level_teleporters(map)) {
    ba::TeleWay w;
    const float lo[3] = {t.lo.x, t.lo.y, t.lo.z}, hi[3] = {t.hi.x, t.hi.y, t.hi.z};
    const float dest[3] = {t.dest.x, t.dest.y, t.dest.z};
    for (int a = 0; a < 3; ++a) {
      w.lo[a] = lo[a];
      w.hi[a] = hi[a];
      w.eye[a] = dest[a];
    }
    w.eye[2] += kEyeHeight;
    facing(t.angles.y, w.look);
    out.push_back(w);
  }
  return out;
}

void prepare_tele_view(ge::gpu::Device& device, TeleView& tv, ba::BspDraw& bsp,
                       const ba::Scene& scene, const wgpu::BindGroupLayout& layout,
                       const gr::Sky& sky, const gr::FrameUniforms& frame,
                       const gr::FrameView& view, uint32_t width, uint32_t height,
                       ba::Options& options) {
  tv.panel = -1;
  const bool asked = options.teleport_view && options.mode == ba::Mode::v2;
  options.teleport_view = false;
  if (!asked || (scene.portals.empty() && scene.column_portals.empty())) {
    if (tv.portal)
      ba::prepare_bsp_portal(device, *tv.portal, frame, nullptr, nullptr, nullptr, nullptr);
    return;
  }
  if (!tv.read) {
    tv.ways = tele_ways(scene.map);
    tv.panels = scene.portals;
    tv.panels.insert(tv.panels.end(), scene.column_portals.begin(), scene.column_portals.end());
    tv.read = true;
  }
  const ba::MaterialView eye_view = materials_view(view, width, height);
  const ba::SceneEye eye = ba::eye_of(eye_view);
  const double tx = std::tan(double(eye_view.fov_x) * 0.5 * kDegrees);
  const double ty = std::tan(double(eye_view.fov_y) * 0.5 * kDegrees);
  const double widest = std::min(std::atan(std::hypot(tx, ty)), kWidestFov * kDegrees);
  ba::TeleDoor door;
  if (!ba::tele_door(tv.panels, tv.ways, eye, kTeleViewReach, float(std::cos(widest)), &scene.map,
                     &door)) {
    if (tv.portal)
      ba::prepare_bsp_portal(device, *tv.portal, frame, nullptr, nullptr, nullptr, nullptr);
    return;
  }
  if (!tv.portal) {
    tv.portal = std::make_unique<ba::BspPortal>();
    ba::create_bsp_portal(device, *tv.portal, layout, sky);
    tv.model_uniforms = ge::render::make_buffer(
        device, "bsp.portal.models", sizeof(gr::FrameUniforms), wgpu::BufferUsage::Uniform);
    tv.model_frame = gr::frame_group(device, layout, tv.model_uniforms, sky);
  }
  if (tv.portal->view.width != width || tv.portal->view.height != height) {
    ba::create_bsp_portal_targets(device, bsp, *tv.portal, width, height);
    ba::set_tele_window(device, bsp, tv.portal->view.colour_view);
  }
  const ba::PortalView through = ba::tele_through(door, eye);
  float view_proj[16], inverse[16], at[3], plane[4];
  ba::portal_frame(frame, eye, through, view_proj, inverse, at, plane);
  ba::tele_oblique(plane, at, view_proj, inverse);
  ba::prepare_bsp_portal(device, *tv.portal, frame, view_proj, inverse, at, plane);
  if (tv.portal->view.on) {
    // The models' place is relative to the frame's eye: a point that far from it is the view's
    // matrix of that place plus (frame's eye - view's eye).
    gr::FrameUniforms models = tv.portal->view.staged;
    float delta[3];
    for (int k = 0; k < 3; ++k) delta[k] = frame.eye[k] - at[k];
    for (int row = 0; row < 4; ++row) {
      float sum = 0;
      for (int k = 0; k < 3; ++k) sum += models.view_proj[k * 4 + row] * delta[k];
      models.view_proj[12 + row] += sum;
    }
    for (int col = 0; col < 4; ++col)
      for (int k = 0; k < 3; ++k)
        models.inv_view_proj[col * 4 + k] -= delta[k] * models.inv_view_proj[col * 4 + 3];
    std::copy_n(frame.eye, 3, models.eye);
    device.queue.WriteBuffer(tv.model_uniforms, 0, &models, sizeof models);
  }
  tv.panel = door.panel;
  options.teleport_view = true;
}

const gr::FrameGroup* tele_view_targets(const TeleView& tv, gr::FrameTargets* into) {
  if (!tv.portal || !tv.portal->view.on) return nullptr;
  const ba::BspView& v = tv.portal->view;
  into->width = v.width;
  into->height = v.height;
  into->hdr_view = v.colour_view;
  into->depth_view = v.depth_view;
  into->motion_view = v.motion_view;
  return &v.frame;
}

const gr::FrameGroup* tele_view_model_targets(const TeleView& tv, gr::FrameTargets* into) {
  return tele_view_targets(tv, into) != nullptr && tv.model_frame ? &tv.model_frame : nullptr;
}

void encode_tele_view(const TeleView& tv, const ba::BspDraw& bsp,
                      const ge::gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const gr::Sky* sky) {
  if (!tv.portal) return;
  ba::encode_bsp_portal(bsp, *tv.portal, pipelines, rec, encoder);
  gr::FrameTargets into;
  const gr::FrameGroup* frame = tele_view_targets(tv, &into);
  if (sky != nullptr && frame != nullptr)
    gr::encode_sky(*sky, pipelines, rec, encoder, into, *frame);
  ba::close_sky_view(bsp, tv.portal->view, pipelines, rec, encoder);
}

}  // namespace shooters_edge::client
