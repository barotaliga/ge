// THE FOG IN THE WORLD'S FRAME (world_draw_internal.hpp): the fog in all the air, whose it is this
// frame and how thick, the light in it (world_draw_fog.hpp), and the fog in areas.
//
// WHERE THE LIGHT STANDS IN A FRAME: the fog's own uniforms wait for the living light's, since the
// moment's lights (a rocket, a blast) light it too; so every view staged before then, and what is
// played over the frame, first has the fog's one colour. `prepare_air_fog` then sends the frame's
// block again and tells the materials over it, and only the frame's own view is lit.
//
// ge:summary The fog in the world's frame: the map's or the game's, its light, the fog in areas
// ge:keywords world_fog prepare_area_fog living-fog distance-fog r_fog r_fog_density
// ge:keywords light_air_fog prepare_air_fog encode_air_fog
// ge:skill brush shooter
// ge:test tests/shooters_edge_living_test.cpp
#include "shooters_edge/client/world_draw_fog.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "brush/app/bsp_fog.hpp"
#include "brush/app/bsp_living.hpp"
#include "brush/app/distance_fog.hpp"
#include "brush/living.hpp"
#include "brush/map_fog.hpp"
#include "core/output.hpp"
#include "gpu/pipeline.hpp"
#include "prof/zones.hpp"
#include "render/fog.hpp"
#include "render/living_fog.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"
#include "shooters_edge/client/world_living.hpp"
#include "shooters_edge/client/world_materials.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace ba = ge::brush::app;
namespace gb = ge::brush;
namespace gr = ge::render;

namespace {

constexpr uint32_t kAirSlices = 32;
constexpr double kNearS = 0.4;    // the light round the eye followed over
constexpr double kFadeInS = 0.6;  // the light coming into the fog once it is worked out

// The map's air worked out beside the frames, from the light it is drawn by.
void start_air(AirFog& a, std::shared_ptr<const gb::LivingLight> light) {
  a.stop = true;  // another light's air: ends at once, and is waited for here
  a.job = {};
  a.stop = false;
  a.light = std::move(light);
  try {
    a.job = std::async(std::launch::async, [&a, light = a.light] {
      GE_ZONE("load.air_fog");
      ge::relight::AirSpec spec;
      spec.stop = &a.stop;
      return ge::relight::build_air(light->field, light->world.scene, light->tree, spec);
    });
  } catch (const std::system_error& e) {
    ge::core::output::status(
        std::string("shooters_edge: the fog keeps its one colour: no thread to work its light out "
                    "on (") +
        e.what() + ")");
  }
}

}  // namespace

float frame_brightening(const WorldDraw& f) {
  return float(1 << std::clamp(f.picture->q3fx.bright_bits, 0, 2));
}

// The fog's own colour where its light is not worked out, yet or at all (FogLight::eye): the light
// round the eye, so no fog glows in a room that has no such light.
void near_fog(WorldDraw& f, gr::FrameView& view, double dt) {
  AirFog& a = f.air_fog;
  float light[3];
  ash_light_at(f, view.eye, light);
  const double take = a.near_read ? 1 - std::exp(-dt / kNearS) : 1;
  double now[3];
  for (int k = 0; k < 3; ++k) {
    a.near[k] += (light[k] - a.near[k]) * take;
    now[k] = a.near[k];
  }
  a.near_read = true;
  waiting_fog(now, view.flat_fog.tint, view.flat_fog.colour);
  for (int k = 0; k < 3; ++k) f.staged.flat_fog[0][k] = float(view.flat_fog.colour[k]);
}

// Seen from the scene behind the sky where there is one.
float sky_away(const WorldDraw& f, const gr::FrameView& view, const FxFrame& fx) {
  if (fx.distance_fog == nullptr || !fx.distance_fog->air_over_sky || !f.has_map) return 0;
  ba::MaterialView eye = materials_view(view, f.w, f.h);
  eye.sight = &f.scene.map;
  const ba::SkyScene& scene = fx.distance_fog->scene;
  return ba::clouds_away(eye, scene.on ? scene.eye : nullptr);
}

bool games_air(const WorldDraw& f, const FxFrame& fx) {
  const bool typed = f.picture->fog_serial != f.fog_level;
  return !typed && fx.distance_fog != nullptr && fx.distance_fog->air.on();
}

// THE MAP'S OWN FOG: the `fog` command's words when it was typed (or sent) since the world was
// made, else the map's own; its sky share the map's `skyfog`, else r_skyfog. A new map is its own
// fog again; the same one made again for another look keeps it (`keep_world_fog`). The fog is one
// of the air's enhancements: with r_fog off (r_quality 0, the games as they first shipped, which
// drew no fog in the air), the air is clear whatever the map asks.
//
// The game's own air (`FxFrame::distance_fog`) stands for the map's until a player types one, with
// r_fog off too: its map is made for it (what it hides, the colour of its sky), the classic
// picture draws it at quality 0, and the game has a setting of its own for it.
gr::FlatFog world_fog(const WorldDraw& f, const gr::FrameView& view, const FxFrame& fx,
                      bool modern) {
  const bool typed = f.picture->fog_serial != f.fog_level;
  gr::FlatFog out;
  if (games_air(f, fx)) {
    out = ba::flat_distance_fog(*fx.distance_fog, frame_brightening(f), sky_away(f, view, fx));
  } else if (f.picture->ce.fog) {
    gb::MapFog fog = f.fog;
    if (typed) gb::parse_fog(f.picture->fog, &fog);
    out = ba::map_flat_fog(fog, f.picture->sky_fog);
  }
  if (modern) ba::thicken_fog(out, f.picture->fog_density);
  return out;
}

bool brings_lit_fog(const WorldDraw& f) {
  return f.has_map && f.picture->ce.fog && f.fog.density > 0 &&
         living_wanted(look::look_of(*f.picture), f.scene.map, *f.picture);
}

void create_air_fog(ge::gpu::Device& d, WorldDraw& f) {
  f.area_fog = {};
  gr::create_fog(d, f.pipelines, f.area_fog, f.layout, nullptr, {.air_slices = kAirSlices});
  f.area_fog_made = f.area_fog_cut = true;
  gr::create_living_fog(d, f.pipelines, f.air_fog.fog, f.area_fog, f.bsp.trace.layout);
}

void light_air_fog(ge::gpu::Device& d, WorldDraw& f, gr::FrameView& view, FogLight by) {
  AirFog& a = f.air_fog;
  const double dt = std::max(view.time_s - a.last_s, 0.0);
  a.last_s = view.time_s;
  gr::FlatFog& fog = view.flat_fog;
  if (by == FogLight::none || !(fog.density * fog.thick > 0) || !(fog.alpha > 0)) {
    a.shown = 0;
    a.near_read = false;
    return;
  }
  fog_tint(living_look(f.scene.map.family, *f.picture), fog.colour, fog.tint);
  if (by == FogLight::eye) a.shown = 0;
  if (a.shown < 1)
    near_fog(f, view, dt);
  else
    a.near_read = false;
  if (by == FogLight::eye) return;
  if (!f.bsp.living || !f.bsp.living->light || !f.area_fog_made) {
    a.shown = 0;
    return;
  }
  if (a.fog.slices == 0) {  // the first fog here: a load of its own, as a look set late is
    GE_ZONE("load.air_fog_passes");
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    create_air_fog(d, f);
    f.pipelines.finish(d);  // a pipeline that fails is said by the set
    if (!in_load) ge::gpu::end_load(d);
    make_targets(d, f);  // the frame's groups read the new volume
  }
  if (a.light != f.bsp.living->light) {
    // A map met for the first time has a rough light, then the whole one, from the same lamps: the
    // fog stays lit by the air it has until the new one is worked out.
    a.ready = a.ready &&
              a.light->world.scene.lights.size() == f.bsp.living->light->world.scene.lights.size();
    if (a.ready)
      gr::set_living_fog_air(d, a.fog, &f.bsp.living->relight, a.air);
    else
      a.shown = 0;
    start_air(a, f.bsp.living->light);
  }
  if (a.job.valid() &&
      (a.wait || a.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) {
    a.air = a.job.get();
    gr::set_living_fog_air(d, a.fog, &f.bsp.living->relight, a.air);
    a.ready = true;
  }
  if (!a.ready) return;
  a.shown = a.wait ? 1 : std::min(a.shown + dt / kFadeInS, 1.0);
  fog.live = a.shown;
}

void prepare_air_fog(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view) {
  AirFog& a = f.air_fog;
  if (a.fog.slices == 0) return;
  double moved = 0;
  for (int k = 0; k < 3; ++k) {
    moved += (view.eye[k] - a.eye[k]) * (view.eye[k] - a.eye[k]);
    a.eye[k] = view.eye[k];
  }
  const bool cut = !a.kept || moved > kCutM * kCutM;
  a.kept = view.flat_fog.live > 0;
  gr::prepare_living_fog(d, a.fog, view, a.kept ? &f.bsp.living->relight : nullptr, cut);
  if (!a.fog.on) return;
  gr::living_fog_uniforms(a.fog, f.area_fog, f.staged);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  if (f.materials) materials_living_fog(d, *f.materials, f.staged);
}

void encode_air_fog(WorldDraw& f, wgpu::CommandEncoder& encoder) {
  if (f.air_fog.fog.on)
    gr::encode_living_fog(f.air_fog.fog, f.pipelines, &f.bsp.trace, f.rec, encoder, f.frame);
}

// THE MAP'S AREAS OF FOG (brush/app/bsp_fog.hpp's `bsp_fog`): its placed volumes,
// its fog brushes (a 46 map's, read with its materials) and the haze over its slime, read
// on the first frame that draws them, then the volumes in reach of the eye each frame. The modern
// look's alone: elsewhere none is in reach and no pixel reads the volume.
void prepare_area_fog(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view, bool modern,
                      double gain) {
  if (!f.area_fog_made) return;
  const bool on = modern && f.has_map;
  // The haze over slime belongs to that liquid's look (r_slime): read again when it turns.
  const bool slime = f.picture->ce.slime;
  // Their own light goes by the hour, as the liquids' does (its day's, read again when it turns).
  const bool turned = std::abs(gain - f.area_fog_gain) > 0.05 * f.area_fog_gain;
  // Another sky over the map (r_skies turned) is a jump, not an hour's step: the fog as it stood
  // under the last one is forgotten, not faded out over the frames that follow.
  const bool jumped = f.area_fog_read && (gain > 2 * f.area_fog_gain || f.area_fog_gain > 2 * gain);
  if (on && (!f.area_fog_read || slime != f.area_fog_slime || turned)) {
    ba::FogRows rows;
    for (double& c : rows.slime_glow) c *= gain;
    f.area_fog_gain = gain;
    rows.slime = slime;
    f.area_fog_slime = slime;
    f.area_fogs = ba::bsp_fog(f.scene, rows);
    if (f.materials)
      for (gr::FogVolume v : materials_brush_fogs(*f.materials)) {
        for (double& c : v.glow) c *= gain;
        f.area_fogs.push_back(v);
      }
    f.area_fog_read = true;
    f.area_fog_lids = {};
  }
  // The doors and bridges over a haze where they stood last frame (place_brushes runs after).
  if (on) ba::lid_hazes(f.scene.map, f.movers, f.area_fogs, f.area_fog_lids);
  static const std::vector<gr::FogVolume> kNone;
  gr::prepare_fog(d, f.area_fog, view, on ? f.behind_sky.fogs(view, f.area_fog_lids.drawn) : kNone,
                  f.area_fog_cut || jumped);
  f.area_fog_cut = !on;  // its history starts again when it comes back on
  gr::fog_uniforms(f.area_fog, f.staged);
}

}  // namespace shooters_edge::client::detail::world_draw
