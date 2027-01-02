// The world's frame (world_draw.hpp): the sky and fog dressed, the players' x-ray, the classic
// picture, and the whole frame drawn pass by pass.
//
// ge:summary The world's frame: sky, fog, x-ray, the classic picture, every pass drawn
// ge:keywords world-draw draw_world dress_world_sky players-xray classic-picture
// ge:keywords world_sun
// ge:skill render bsp shooter
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/tv/xray.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/bsp_living.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/bsp_sky_wall.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/app/material_over.hpp"
#include "bsp/app/sky_behind.hpp"
#include "bsp/app/sky_box.hpp"
#include "bsp/app/world_rays.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/srgb.hpp"
#include "bsp/survey.hpp"
#include "camera/pose.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"
#include "render/ao.hpp"
#include "render/beams.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/explosions.hpp"
#include "render/far_land.hpp"
#include "render/frame.hpp"
#include "render/haze.hpp"
#include "render/mirror.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/taa.hpp"
#include "render/ui_pass.hpp"
#include "render/viewmodel.hpp"
#include "render/xray.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/client/content/picture_files.hpp"
#include "shooters_edge/client/effects/burning.hpp"
#include "shooters_edge/client/effects/speck_size.hpp"
#include "shooters_edge/client/held/glass_edges.hpp"
#include "shooters_edge/client/held/held_light.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/gpu_busy.hpp"
#include "shooters_edge/client/world/hung_lamps.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"
#include "shooters_edge/client/world/world_extras.hpp"
#include "shooters_edge/client/world/world_materials.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace sv = shooters_edge::server;
namespace gr = ge::render;

using namespace detail::world_draw;

namespace {

// The open sky's light on smoke, in whites, by day and by night (the eye stays on the lit rooms).
constexpr float kDayWhites = 0.8f, kNightWhites = 0.05f;

// Whether a game's frame says where a 46 map's doors and lifts are: Quake III Arena's or its
// kin's own, or another game playing the map, whose entities hold every one still there (a piece
// its rules left out is not to be drawn at rest, where nothing stands).
bool games_frame(const FxFrame& fx) {
  return fx.q3 != nullptr || fx.scene != nullptr || !fx.models.empty();
}

}  // namespace

// THE LOOK THE WORLD IS DRAWN IN. A 46 map is read for one look. One read for the modern look has
// no classic picture to show (its materials' stages were never made): it stays in the modern look
// until the window has made it again (`world_reload_due`). One another game plays has no classic
// picture to wait for, and is drawn in either look.
look::Look detail::world_draw::world_look(const WorldDraw& f) {
  const bool waits = f.materials && materials_map(*f.materials) &&
                     !materials_classic(*f.materials) &&
                     look::look_of(f.made) != look::Look::classic;
  return waits ? look::Look::modern : look::look_of(*f.picture);
}

namespace {

// The map's own sky (its pick) at the picture's sv_hour (the map's own at -1), its clouds on
// sv_wind and sv_wind_dir when they are set, dressed on `view`; with r_skies off the light is the
// one the map's own sky picture always had. The title dresses its own.
ba::SkyPick dress_world_sky(const WorldDraw& f, gr::FrameView& view) {
  const bool own_hour = f.picture->air.hour < 0;
  const bool classic = world_look(f) == look::Look::classic || !f.picture->ce.skies;
  ba::SkyPick sky = !own_hour ? f.sky : classic ? f.classic : f.own;
  if (!own_hour) ba::at_hour(sky, f.night, f.picture->air.hour);
  ba::air_over_sky(f.picture->air, sky);  // sv_wind and sv_wind_dir aloft, when set
  if (f.own_sky) return sky;
  ba::dress_sky(view, sky, f.top_y, view.time_s);
  // A painted sky is lit so that the frame's own tone curve gives its colours back.
  view.toe = look::post_settings(world_look(f), *f.picture).toe;
  if (sky.type != "void") view.traffic.flights = f.picture->airliners;
  return sky;
}

// A LOOK SET INSIDE THE MAP (r_quality across 0, vid_ref): the pipelines of the look this frame
// is drawn in, when the load did not make them, as a load step: the frame waits for them once,
// and none is made mid-run.
// The extras of a world made in the classic look, at the first frame that draws one (the modern
// look's, or the hot marks' flames), behind a load as a look's pipelines are.
void make_extras_late(ge::gpu::Device& d, WorldDraw& f) {
  GE_ZONE("load.extras");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  f.extras = new_extras(f.scene, f.on, f.picture->air, f.stops, f.water_lit);
  for (int part = 0; part < kExtrasParts; ++part)
    create_extras_part(d, f.pipelines, f.layout, f.skypass, *f.extras, part);
  bind_extras_targets(d, *f.extras, f.targets);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  f.extras_later = false;
}

// The modern frame's own passes, left by a world made in the classic look to the first frame that
// asks for one (the modern look, r_ao, a cloud), made in a load of their own; then the targets
// bound to them.
void make_modern_late(ge::gpu::Device& d, WorldDraw& f) {
  GE_ZONE("load.modern");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  create_modern(d, f);
  gr::create_sky_faces(d, f.skypass);  // the stars and moons the classic load left out
  if (f.has_map) create_modern_map(d, f);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  f.modern_later = false;
  make_targets(d, f);
}

// The fireballs' march a classic load left unmade, made for the first frame that draws one.
void make_explosions_late(ge::gpu::Device& d, WorldDraw& f) {
  GE_ZONE("load.explosions");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  gr::create_explosions(d, f.pipelines, f.explosions, f.layout);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  f.explosions_later = false;
  gr::bind_explosion_targets(d, f.explosions, f.targets);
}

void world_look_step(ge::gpu::Device& d, WorldDraw& f, uint32_t looks) {
  const bool living = f.models.has_morph && !f.models.living_made &&
                      (looks & ba::kLooksLiving) != 0;  // the models' pipelines of the living light
  const bool shades = (looks & ba::kLooksLiving) != 0 && living_shades_due(f);
  if (ba::world_looks_made(f.bsp, looks) && !living && !shades) return;
  GE_ZONE("load.look");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  ba::add_world_looks(d, f.pipelines, f.bsp, looks);
  if (living) add_living_models(d, f.pipelines, f.models, f.bsp, f.layout);
  if ((looks & ba::kLooksLiving) != 0) add_living_shades(d, f);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set; the world is then not drawn
  if (!in_load) ge::gpu::end_load(d);
}

// The players seen through walls this frame (demo_xray, only while the window watches: `fx.xray`):
// the figures among `drawn` and the game's own things' figures, tested against `depth` and drawn
// into `rect` of the output after post.
void prepare_players_xray(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                          const FxFrame& fx, std::span<const Placed> drawn,
                          const gr::XrayDepth& depth, gr::XrayRect rect) {
  GE_ZONE("world.xray");
  f.xray_soup.clear();
  f.xray_bodies.clear();
  gr::XrayLook look;
  if (fx.xray != nullptr) {
    const XrayRead r = xray_read(*fx.xray);
    look.mode = r.mode;
    for (int k = 0; k < 4; ++k) look.colour[k] = r.colour[k];
    look.range_m = r.range_m;
  }
  if (look.mode != 0) {
    player_bodies(f.models, drawn, view.time_s, f.xray_soup, f.xray_bodies);
    if (f.materials) materials_bodies(*f.materials, view.eye, f.xray_soup, f.xray_bodies);
  }
  gr::prepare_xray(d, f.xray, f.xray_soup, f.xray_bodies, view, look, depth, f.out_w, f.out_h,
                   rect);
}

// A 46 MAP'S CLASSIC PICTURE as the frame: its materials' own draw at the surface's size, shown
// as the display showed it, the weapon in hand (when it is ours to draw) and the overlay over it.
// The player's `gamma` (under 1 brightens) is the display's turned over.
void draw_classic_picture(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                          const FxFrame& fx, const shooters_edge::view::HandFrame* held,
                          const ge::ui::DrawList& overlay, const wgpu::TextureView& target) {
  GE_ZONE("world.classic_picture");
  f.rec.begin_frame(d);
  const double gamma = f.picture->gamma > 0 ? 1.0 / f.picture->gamma : 1.0;
  // A frame of the game's own stands the map's doors and lifts where it has them; before the
  // first one (the map just loaded, a picture of the map alone) they rest where the map has them.
  ba::MaterialView eye = materials_view(view, uint32_t(f.seen.w), uint32_t(f.seen.h));
  const bool placed = games_frame(fx);
  if (placed) {
    place_brush_models(f.models, fx.models, materials_rest(*f.materials), f.placed_brushes);
    eye.models = f.placed_brushes;
  }
  eye.swaps = materials_swaps(*f.materials, fx.material_swaps);
  if (fx.distance_fog != nullptr) eye.distance = *fx.distance_fog;
  eye.unlit = fx.unlit;
  classic_view_switches(f, eye);
  prepare_materials_classic(d, *f.materials, f.scene.map, eye, gamma, &fx, placed);
  say_overdraw(f, view.time_s);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  const ba::ShowBox box{uint32_t(f.seen.x), uint32_t(f.seen.y), uint32_t(f.seen.w),
                        uint32_t(f.seen.h)};
  encode_materials_classic(d, *f.materials, f.pipelines, f.rec, e, target, box);
  if (gr::XrayDepth depth; fx.xray != nullptr && materials_classic_depth(*f.materials, depth)) {
    prepare_players_xray(d, f, view, fx, {}, depth, {box.x, box.y, box.w, box.h});
    gr::encode_xray(f.xray, f.pipelines, f.rec, e, target);
  }
  encode_held_classic(d, f, view, fx, held, g_hdr_white, e, target);
  if (overlay.size() > 0) {
    f.ui.hdr_white = static_cast<float>(g_hdr_white);
    gr::prepare_ui(d, f.ui, overlay, f.out_w, f.out_h);
    gr::encode_ui(f.ui, f.pipelines, f.rec, e, target);
  }
  f.rec.end_frame(e);
  const wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
}

// Whether this frame reads the air's shafts only near the eye (render/sky.hpp's kShaftNearM), once
// the map is prepared: no sky face in view, no portal, mirror or teleporter showing another view,
// and the level's farthest corner from the eye nearer than that.
bool air_ends_near(const WorldDraw& f, const gr::FrameView& view) {
  if (!f.has_map || f.bsp.sky_shown || f.tele.panel >= 0 || f.scene.map.models.empty())
    return false;
  if (f.materials && materials_stats(*f.materials).looked_through) return false;
  const ge::bsp::Model& world = f.scene.map.models[0];
  const double at[3] = {view.eye[0], view.eye[2], view.eye[1]};  // x and y of the file across, z up
  double squares = 0;
  for (int k = 0; k < 3; ++k) {
    const double away = std::max(std::fabs(world.mins[k] * ge::bsp::kUnitM - at[k]),
                                 std::fabs(world.maxs[k] * ge::bsp::kUnitM - at[k]));
    squares += away * away;
  }
  return squares <= gr::kShaftNearM * gr::kShaftNearM;
}

// HOW MUCH OF THE SCENE THE NEXT FRAME'S REFLECTIONS GET (render/mirror.hpp's MirrorKeep): half its
// width and height, since a smooth floor shows a twentieth of the room at most and a wet pool of
// blood its own rim and colour over it; all of it where traced reflections polish the hard floors
// (r_raytrace 2) into mirrors one looks into.
gr::MirrorKeep mirror_size(const ba::Options& o) {
  if (o.reflections <= 0) return gr::MirrorKeep::none;
  return o.raytrace >= 2 ? gr::MirrorKeep::full : gr::MirrorKeep::half;
}

// `models` but those the lent things draw, in `kept` where there are any.
std::span<const Placed> own_models(const WorldMaterials& w, std::span<const Placed> models,
                                   std::vector<Placed>& kept) {
  const auto lent = [&w](const Placed& p) { return materials_draw_model(w, p.modelindex); };
  if (std::none_of(models.begin(), models.end(), lent)) return models;
  kept.clear();
  std::remove_copy_if(models.begin(), models.end(), std::back_inserter(kept), lent);
  return kept;
}

}  // namespace

void world_sun(const WorldDraw& f, gr::FrameView view, double out[3]) {
  dress_world_sky(f, view);
  gr::sun_direction(view, out);
}

bool world_wants_figures(const WorldDraw& f) {
  return f.materials && materials_stood_in(*f.materials);
}

ThingsMuzzle world_own_muzzle(const WorldDraw* w) {
  return w != nullptr && w->materials ? materials_own_muzzle(*w->materials) : ThingsMuzzle{};
}

const WorldThings* world_lent(const WorldDraw* w) {
  return w != nullptr && w->materials ? materials_lent(*w->materials) : nullptr;
}

bool world_draws_hand(const WorldDraw* w, std::string_view model) {
  return w != nullptr && w->materials && materials_draw_hand(*w->materials, model);
}

void draw_world_into(ge::gpu::Device& d, WorldDraw& f, gr::FrameView view, const FxFrame& fx,
                     const shooters_edge::view::HandFrame* held, double dt,
                     const ge::ui::DrawList& overlay, const wgpu::TextureView& target) {
  GE_ZONE("world");
  const look::Look lk = world_look(f);
  const int p = lk == look::Look::classic ? 0 : 1;
  f.stops = look::custom_stops(*f.picture);
  f.on = look::liquids_drawn(*f.picture);
  // r_drawworld 0: the world's liquids are the world's too (none of the engine's water over them).
  if (!f.picture->q3fx.draw_world) f.on.water = f.on.slime = f.on.lava = false;
  // The classic look's pull to the palette is the software renderer's (vid_ref soft); the 3D-card
  // renderer's picture keeps every colour its filter and light make.
  if (!f.pictured && (f.picture->gamma != f.gamma || f.picture->software() != f.grade_software)) {
    f.gamma = f.picture->gamma;
    f.grade_software = f.picture->software();
    hand_grades(d, f);
  }
  // The room round the ear on the synth (s_acoustics), from the eye drawn.
  if (g_ear != nullptr)
    hear_room(f.ear, *g_ear, f.has_map ? &f.scene.map : nullptr, f.picture->ce.acoustics, view.eye,
              view.heading, view.time_s);
  if (g_ear != nullptr && g_under != nullptr)  // muffled under water (s_underwater)
    hear_under(f.ear, *g_ear, *g_under, fx.screen.medium != effects::Medium::air);
  // The 3D view's part of the window changed size (viewsize, a game's page with the game going on
  // in a part of the screen): the targets made again at it. Moved alone, only where it is shown.
  const ViewRect seen = picture_rect(*f.picture, int(f.out_w), int(f.out_h));
  if (seen.w != f.seen.w || seen.h != f.seen.h) make_targets(d, f);
  f.seen = seen;
  const int post = prepare_film_lens(d, f, fx, p);  // the modern look's, or a film camera's
  // A 46 map in the classic look: the whole frame is its materials' picture.
  if (f.materials && materials_classic(*f.materials)) {
    if (f.warm_cubes < 0) draw_classic_picture(d, f, view, fx, held, overlay, target);
    return;
  }
  // The map's own sky (its pick), keeping the eye and the look the caller set.
  const ba::SkyPick sky = dress_world_sky(f, view);
  f.open_sky = kDayWhites;
  if (lk == look::Look::modern)
    f.open_sky = sky.night ? kNightWhites : f.has_map && ba::no_air(f.sky) ? 0 : kDayWhites;
  view.altitude_m = 100;
  view.flat_fog = world_fog(f, view, fx, lk == look::Look::modern);
  ba::Options o = look::world_options(lk, {}, *f.picture, f.stops);
  o.pack_sky = o.pack_sky || f.players_sky;
  // A 46 map whose game keeps a table of skies stands under ours while r_skies is on.
  if (f.materials) materials_engine_sky(*f.materials, f.sky_rows && !o.pack_sky);
  // A 46 map's own sky is its materials', played over the frame where its surfaces left the depth
  // clear: its sky faces are left clear for it whatever r_skies says, never drawn as the sky's
  // bare picture with the layers played over that.
  if (f.materials && materials_own_sky(*f.materials) && !f.own_sky) {
    o.pack_sky = false;
    // What mirrors the sky mirrors that one: its picture's mean.
    if (const ba::SkyColours& c = f.scene.sky_colours; c.found && !o.fast_sky) {
      o.sky_played = true;
      for (int k = 0; k < 3; ++k)
        o.sky_colour[k] = ge::bsp::srgb_encode(c.back[k] * (1 - c.cover) + c.cloud[k] * c.cover);
    }
  }
  // What the map's own game says of it (classic/map_look.hpp).
  const ge::classic::MapLook& row = ge::classic::map_look(f.scene.map);
  // Quake II's renderers drew the sky last, behind all the map's visibility let through. So does
  // the engine's sky with a far land in it: a chimney of the map's rises past the sky's faces
  // whole.
  const bool sky_last = f.has_map && row.sky_last;
  const bool far_land = f.materials && f.sky_rows && !o.pack_sky && fx.distance_fog != nullptr &&
                        fx.distance_fog->scene.on;
  o.sky_behind = sky_last || far_land;
  // r_colored_lights: the light's colour, or every light grey (the lightmaps here, the moment's
  // lights below).
  const bool coloured = !f.has_map || look::lights_coloured(*f.picture, f.scene.map.family);
  if (!coloured) o.lightmap_saturation = 0;
  // The software look's light, as the map's game's renderer worked it out (a 46 map has no
  // software look: its classic picture is its materials').
  if (f.has_map && row.light_by_row) {
    const ge::classic::content::Profile* light = ge::classic::content::find_profile(row.game);
    if (light != nullptr) {
      o.software_step = light->light_step;
      o.software_brightest = light->light_brightest;
      // The modern look's light at the level the game's own renderer showed it: a style's normal
      // level there against Quake's (Quake II's is half again as bright).
      o.painted_gain *= light->light_step / static_cast<double>(ba::Options{}.software_step);
      o.wave_clock = f.wave_clock;
      o.gl_gamma = light->gl_gamma;  // the 3D-card renderer's look (vid_ref gl)
      if (f.speck_gamma != light->gl_gamma) f.speck_gl_palette.clear();
      f.speck_gamma = light->gl_gamma;  // its specks' palette too
      o.gl_light_gain = light->gl_light_gain;
      o.gl_light_cap = light->gl_light_cap;
      o.gl_intensity = light->gl_intensity;
      // Quake II's see-through water, face by face
      o.face_alpha = light->face_alpha && f.picture->water_clear != 0;
    }
    o.software_view[0] = f.w;  // the mip a face, by the picture's own pixels
    o.software_view[1] = f.h;
  }
  // The modern look lights a map by its lightmaps (look.cpp's world_options); with r_rebake on and
  // the cache's rebake of the map attached, that light is the rebake's in the file's place: its
  // bounce off the walls coloured by them, and its direction lighting the relief.
  if (o.mode == ba::Mode::v2 && f.has_map && o.lighting == ba::Lighting::lightmaps &&
      o.rebake_bounce && !f.scene.rebaked.rgb9e5.empty())
    o.lighting = ba::Lighting::rebaked;
  // r_light_sources 2: the sky's light in real time over the rebaked light, the sun (or the moon)
  // through the sky openings with its shadows, dimmed as the clouds pass.
  if (o.lighting == ba::Lighting::rebaked && f.picture->light_sources >= 2) o.sky_sun = 1;
  // r_living: the map's own lamps light it once their light is worked out.
  if (f.has_map) {
    o.living = living_wanted(lk, *f.picture);
    const LivingLook lit = living_look(f.scene.map, *f.picture);
    step_living(d, f.living, f.bsp, f.scene, lit, living_sky(f, o, lit), o);
  }
  if (f.warm_cubes >= 0) {  // warmed up over frames: the first frame's cubes under a budget too
    o.first_all = false;
    o.fresh_cubes = f.warm_cubes;
  }
  // See-through liquids: the map's, else the player's, solid where the server keeps them so.
  look::liquid_alphas(*f.picture, f.liquid_alpha, fx.see_through, o.liquid_alpha);
  // Teleporter fields that are a see-through glow, as their own materials draw them: never
  // a wall to look through, so not the server's to keep solid.
  if (row.field_glow > 0) o.liquid_alpha[3] = row.field_glow;
  o.sky_light = sky.sky_light;
  o.sky_seen = sky.sky_seen;
  o.own_light = ba::own_light_gain(sky, view);
  for (int k = 0; k < 3; ++k) o.sky_tint[k] = sky.tint[k];
  // The switches on the options, before the uniforms take the view.
  if (f.extras_later && (o.mode == ba::Mode::v2 || !fx.fires.empty())) make_extras_late(d, f);
  if (f.modern_later && (o.mode == ba::Mode::v2 || o.ao > 0 || f.picture->ce.clouds))
    make_modern_late(d, f);
  if (f.extras) {
    GE_ZONE("world.dress");
    if (f.picture) set_extras_flames(*f.extras, f.picture->draw_flame);
    if (f.picture)
      set_extras_mirrors(*f.extras, f.picture->mirrors, f.picture->water_clear,
                         f.picture->water_under != 0);
    dress_extras(*f.extras, view, o);
  } else {
    dress_switches(f.on, o);
  }
  // The contact shade (r_ao): its passes made the first frame it is on, off with no map.
  f.ground_shades.shades.clear();  // the living light's, in its place
  const bool ao = o.ao > 0 && f.has_map;
  if (ao) gr::set_ao(d, f.ao, {.strength = o.ao, .radius_m = o.ao_radius_m});
  f.ao.traced = o.raytrace > 0 && f.ao.p_traced != 0;
  // From above (the live map's dive): faces seen from behind left out, every leaf's faces drawn.
  o.from_above = f.from_above;
  if (f.from_above) o.pvs = false;
  if (f.picture != nullptr && f.picture->q3fx.no_vis) o.pvs = false;  // r_novis
  bsp_debug_views(f, o);                                              // r_drawworld 0, r_nocull
  f.rec.begin_frame(d);
  // The last frame's camera for the reflections' march (none with them off: nothing reads it).
  // The night lifted through the sky faces (the veil): the moon's disc drawn so as to come out as
  // the eye sees it, not lifted with the dark sky round it (a red moon clipped to flat pink).
  if (o.mode == ba::Mode::v2 && !o.pack_sky)
    view.sky_lift = std::max(o.sky_light * o.sky_seen, 1e-6);
  // r_scale changed, or r_scale_smooth to or from MetalFX: the targets made again (the history
  // starts over).
  if (look::render_step(*f.picture) != f.scale || look::resolves(*f.picture, lk) != f.resolved ||
      (wants_metalfx(f) != f.metalfx_on && (f.metalfx_on || !f.metalfx_said)))
    make_targets(d, f);
  const bool upscale = f.resolved;
  // The motion target is read only by a temporal resolve or an upscale and by the frames
  // vid_framegen makes: with none of them the world's passes leave it unwritten.
  o.motion_read = upscale || g_frame_gen != nullptr;
  // The engine's passes over the frame (the models, the sprites, the particles, the sky, the
  // weapon) leave it unwritten on the same frames.
  f.targets.motion_read = o.motion_read;
  // TAA-U: this frame's sub-pixel jitter, and a cut (a teleport, a respawn, a jump of the view)
  // starts its history over so nothing of the last place is smeared over the new.
  double jitter[2] = {0, 0};
  // r_scale_smooth 0: each drawn pixel a crisp square of the window's (no jitter, no history).
  // r_scale_smooth 2: each frame enlarged along its edges (FSR 1's upscale; no jitter, no history).
  const bool edge = upscale && f.picture->scale_smooth == 2;
  // r_scale_smooth 3: as 1, through the temporal FSR resolve; 4: through MetalFX's temporal
  // scaler, or as 3 where MetalFX cannot run.
  const bool metalfx = upscale && f.metalfx_on;
  const bool fsr = upscale && !metalfx && f.picture->scale_smooth >= 3;
  const bool smooth = upscale && (f.picture->scale_smooth == 1 || fsr || metalfx);
  if (upscale && (f.taa.settings.blocks != (!smooth && !edge) || f.taa.settings.edge != edge ||
                  f.taa.settings.temporal_fsr != fsr)) {
    f.taa.settings.blocks = !smooth && !edge;
    f.taa.settings.edge = edge;
    f.taa.settings.temporal_fsr = fsr;
    gr::reset_taa(f.taa);
  }
  if (smooth) {
    gr::taa_jitter(f.taa_frame++, gr::taa_phases(f.scale), jitter);
    double moved = 0;
    for (int k = 0; k < 3; ++k)
      moved += (view.eye[k] - f.history.eye[k]) * (view.eye[k] - f.history.eye[k]);
    if (!f.history.valid || moved > kCutM * kCutM) {
      f.history.valid = false;
      gr::reset_taa(f.taa);
      if (metalfx) gr::reset_metalfx(f.metalfx);
    }
  }
  gr::fill_uniforms(f.staged, view, f.w, f.h,
                    o.reflections > 0 || o.motion_read ? &f.history : nullptr,
                    smooth ? jitter : nullptr);
  o.unlit = fx.unlit && f.materials ? static_cast<double>(frame_brightening(f)) : 0;
  if (f.has_map) f.behind_sky.see(f.scene.map, sky_last && o.mode == ba::Mode::v2);
  const bool in_fog = o.mode == ba::Mode::v2 && o.unlit <= 0;
  // Air that ends in the very colour the map gives it takes no light.
  const bool own_air = f.has_map && row.own_air && games_air(f, fx);
  light_air_fog(d, f, view,
                !in_fog || own_air                              ? FogLight::none
                : o.living                                      ? FogLight::living
                : lk == look::Look::modern && !games_air(f, fx) ? FogLight::eye
                                                                : FogLight::none);
  prepare_area_fog(d, f, view, in_fog, o.own_light);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::prepare_sky(f.skypass, view);
  // The moment's lights: a gun's flash strong enough to light the room in the modern look, and
  // grey when the light's colour is off.
  const std::span<const effects::Light> lights =
      with_flashlight(f, view, fx,
                      drawn_lights(fx.lights, o.mode == ba::Mode::v2, coloured, f.moment_lit,
                                   f.picture == nullptr || f.picture->fx_lights_reach),
                      o.mode == ba::Mode::v2 && lk == look::Look::modern);
  // r_drawentities 0: no figure, item or missile drawn, nor its shadow; the doors stay. The gibs
  // and still bodies the player hides go too, and the flames under r_drawflame 0
  // (model_filters.hpp). The visible weapons are swapped in here too (r_drawvweps).
  if (f.picture) f.models.vweps.draw = f.picture->draw_vweps;
  // v_ragdoll: the dead first, bodies in the map's world now (fallen_figures.hpp).
  const FallenWorld fallen_world{.hull = fx.hull,
                                 .brushes = fx.brushes,
                                 .blows = fx.blows,
                                 .gravity_m = kGravityUnits * kFallenGravity * ge::bsp::kUnitM,
                                 .movers = {},  // fall_models lists this frame's
                                 .burst_damage = fx.burst_damage};
  const bool falls = f.has_map && f.picture && (f.picture->ce.ragdolls || fx.told_deaths);
  const std::span<const Placed> with_fallen = fall_models(&d, f.models, f.scene.map, fx.models,
                                                          {.world = falls ? &fallen_world : nullptr,
                                                           .gibbed = fx.burst_now,
                                                           .own = fx.has_own ? fx.own.entity : 0,
                                                           .t = view.time_s,
                                                           .eye = view.eye,
                                                           .jumps = fx.jumps,
                                                           .told = fx.told_deaths});
  // And the living who speak in a film, their faces in this picture (talking_draw.hpp).
  const std::span<const Placed> with_faces =
      face_models(&d, f.models, with_fallen, view.time_s, f.face_models);
  std::span<const Placed> drawn =
      f.picture ? filtered_models(
                      f.models,
                      {f.picture->gib_filter, f.picture->dead_body_filter, !f.picture->draw_flame},
                      look::drawn_models(*f.picture, with_faces), f.kept_models)
                : with_faces;
  // What another game lends the rules (`cr_items`) its own things draw.
  if (f.materials) drawn = own_models(*f.materials, drawn, f.rules_models);
  drawn = f.behind_sky.models(view, drawn);
  if (!f.picture || f.picture->draw_flame)  // another game's map's own torches
    drawn = with_torches(f.scene.map, f.torches, f.models.map_torch, view, double(f.w) / f.h, drawn,
                         f.torch_models);
  if (o.living)  // r_lamps: the lamps hung for the map's unseen lights
    drawn = with_lamps(f.scene.map, f.lamps, {f.models.lamp_kinds, f.models.game_torch},
                       f.models.alias_pitch_up, view, f.w, f.h, f.bsp.light_styles, drawn,
                       f.lamp_models);
  // The same with what the game's own things light (a Quake III Arena gun's flash), for the living
  // light's guests.
  std::span<const effects::Light> moving = lights;
  bool mirrored = false;  // a window's pane mirrors who stands before it
  ba::MaterialView over_eye;
  // What is played over the frame, with the game's own things: once the living light has its
  // figures, which those are among.
  const auto prepare_over = [&] {
    if (!f.materials) return;
    prepare_materials_over(d, *f.materials, f.scene.map, over_eye, f.staged, o.brightness,
                           f.area_fog_made ? &f.area_fog.volume_view : nullptr,
                           mirrored ? &f.glass->glass.mirror : nullptr);
  };
  if (f.has_map) {
    GE_ZONE("world.bsp");
    // gl_flashblend: the moment's lights glow as discs (prepare_models) and light no wall, door or
    // lift; the figures still take them.
    // The game's own things of the frame (world_things.hpp) are made first: what they light
    // joins the moment's lights.
    std::span<const effects::Light> lit = lights;
    // The stages played over the frame, with the materials the rules swap now.
    over_eye = materials_view(view, f.w, f.h);
    over_eye.surfaces = f.picture && f.picture->ce.relief;
    over_eye.no_sun = f.picture && !f.picture->q3fx.draw_sun;
    if (f.materials) over_eye.swaps = materials_swaps(*f.materials, fx.material_swaps);
    if (fx.distance_fog != nullptr) over_eye.distance = *fx.distance_fog;
    over_eye.unlit = fx.unlit;
    if (f.glass) over_eye.left_out = f.glass->left_out;
    if (f.materials) {
      materials_movers(*f.materials, f.models.fallen.movers);
      const std::span<const effects::Light> more =
          begin_materials_over(*f.materials, f.scene.map, over_eye, &fx);
      f.models.things_fallen = materials_fallen(*f.materials);
      if (!more.empty()) {
        f.lit.assign(lights.begin(), lights.end());
        f.lit.insert(f.lit.end(), more.begin(), more.end());
        lit = f.lit;
      }
    }
    if (const std::span<const effects::Light> glows = gather_world_powers(f, drawn, fx, view);
        !glows.empty()) {
      if (lit.data() != f.lit.data()) f.lit.assign(lit.begin(), lit.end());
      f.lit.insert(f.lit.end(), glows.begin(), glows.end());
      lit = f.lit;
    }
    const size_t moved = lit.size();
    // r_fx_lights_bold: bright enough that each throws the shadows of whom it passes.
    if (o.living && f.picture && f.picture->fx_lights_bold > 0 && !f.picture->flash_blend) {
      if (lit.data() != f.lit.data()) f.lit.assign(lit.begin(), lit.end());
      bolden_lights(f.lit, f.picture->fx_lights_bold);
      lit = f.lit;
    }
    // r_light_accents: the bright details nearest the eye glow in their colour (light_sources.hpp).
    if (!f.scene.accents.empty() && !(f.picture && f.picture->flash_blend)) {
      if (lit.data() != f.lit.data()) f.lit.assign(lit.begin(), lit.end());
      ba::add_accents(f.scene, view.eye, ba::kAccentsDrawn, f.lit);
      lit = f.lit;
    }
    if (!coloured && lit.data() == f.lit.data())  // the game's things' and the accents' grey too
      for (effects::Light& l : f.lit) {
        const double y = std::max({l.colour[0], l.colour[1], l.colour[2]});
        l.colour[0] = l.colour[1] = l.colour[2] = y;
      }
    moving = lit.first(moved);  // the accents after them are the walls' own
    // Before the effects: the smoke that hangs in the air takes them too.
    if (o.living)
      seat_guests(f.models.in_living.guests, moving, o.dynamic_strength, o.software_brightest,
                  view.eye);
    flashes_in_view(f, view);
    const bool no_moment = o.unlit > 0 || (f.picture && f.picture->flash_blend);
    f.dark.clear();
    if (o.mode == ba::Mode::v2 && !no_moment) {
      // What takes light away is no light of the modern look's: a hold on the picture of its own.
      if (f.materials) {
        const std::span<const ba::DarkLight> glooms = materials_dark(*f.materials);
        f.dark.assign(glooms.begin(), glooms.end());
      }
      lit = part_dark(lit, o.dynamic_strength, f.lit_left, f.dark);
    }
    ba::set_dark_lights(f.bsp, f.dark);
    ba::set_dynamic_lights(f.bsp, no_moment ? std::span<const effects::Light>() : lit);
    for (size_t k = 0; k < fx.light_styles.size();
         k++)  // the server's flicker, pulses and switches
      if (f.bsp.light_styles[k] != fx.light_styles[k])
        ba::set_light_style(f.bsp, static_cast<int>(k), fx.light_styles[k]);
    ba::set_areas(f.bsp,
                  f.from_above ? std::span<const uint8_t>() : std::span<const uint8_t>(fx.areas));
    // The moving models' shadows (M54): every model near the eye and the player himself. Only
    // the modern look (and its rays) reads them: the classic look casts no figure's shadow, so its
    // frame skips building every nearby figure's triangles, and so does the living light, whose
    // figures shade it themselves (prepare_models). With r_shadows_live 0 no light finds them, a
    // traced ray (r_raytrace) neither.
    f.casters.clear();
    f.caster_boxes.clear();
    if (f.stops.shadows != look::Stop::off && (o.mode != ba::Mode::classic || o.raytrace > 0)) {
      const bool self = fx.has_self && (!f.picture || f.picture->draw_entities);
      if (!o.living)
        shadow_casters(f.models, drawn, self ? &fx.self : nullptr, view, f.casters, f.caster_boxes);
      // A 46 map's game draws its own figures (world_things.hpp): theirs join.
      if (!o.living && f.materials && (!f.picture || f.picture->draw_entities))
        materials_casters(*f.materials, view.eye, kCasterReachM, f.casters, f.caster_boxes);
    }
    ba::set_shadow_casters(f.bsp, f.casters, f.caster_boxes);
    if (o.living) read_things_living(f, view.eye);
    // A 46 map's doors and lifts rest where it built them until a game's frame says otherwise.
    const bool running = games_frame(fx);
    place_brushes(f.models, fx.models,
                  f.materials ? materials_rest(*f.materials) : std::span<const ba::PlacedModel>{},
                  running, view.time_s, f.movers);
    f.behind_sky.movers(view, f.movers);
    ba::set_movers(f.bsp, f.movers);
    take_world_glass(d, f, o);
    if (f.glass) over_eye.left_out = f.glass->left_out;
    ba::set_texture_rate(f.bsp, row.texture_rate > 0 ? row.texture_rate : ba::kFrameRate);
    world_look_step(d, f,
                    ba::looks_for(o, f.scene) | (f.living.asked ? ba::kLooksLiving : uint32_t{0}));
    prepare_tele_view(d, f.tele, f.bsp, f.scene, f.layout, f.skypass, f.staged, view, f.w, f.h, o);
    o.clear_air = ba::air_is_clear(f.staged);
    ba::stage_bsp_living(f.bsp, view, o);
    ba::prepare_bsp(d, f.bsp, view, o);
    prepare_bsp_tris(d, f, view, o);  // r_showtris: the edges of the cull's set
    mirrored = prepare_world_glass(d, f, fx, view, o, drawn, moving);
    if (f.materials) {
      // The game's scene behind the sky, in the scene's own fog.
      prepare_materials_behind(
          d, *f.materials,
          {f.layout, f.skypass, f.bsp, f.w, f.h, !materials_own_sky(*f.materials) || f.own_sky},
          f.staged, fx.distance_fog, frame_brightening(f), f.bsp.sky_shown && !o.no_world,
          sky_away(f, view, fx));
    }
    // The far land shows through the sky faces where our sky does (the modern look's own sky), at
    // the skies' top stop, and never under a 46 map's own sky (encode_far_land is skipped there).
    const bool map_sky = f.materials && materials_own_sky(*f.materials) && !f.own_sky;
    const bool far = o.mode == ba::Mode::v2 && !o.pack_sky && !f.own_sky && !map_sky &&
                     look::far_land_at(f.stops.skies);
    if (far && f.far_later != nullptr) {
      gr::set_far_land(d, f.far, *f.far_later, f.far_later_site,
                       gr::build_far_land(*f.far_later, f.far_later_site));
      f.far_later = nullptr;
    }
    gr::prepare_far_land(d, f.far, view, f.picture->far_warm, far);
  }
  if (f.warm_cubes >= 0) {  // a warm-up (warm_world): the sky's tables and the new shadows alone
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    gr::encode_sky_tables(f.skypass, f.pipelines, f.rec, e);
    if (f.has_map) ba::encode_bsp_shadows(f.bsp, f.pipelines, f.rec, e);
    if (f.warm_water != nullptr) encode_warm_water(d, f, view, e);
    f.rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    f.rec.after_submit(d);
    return;
  }
  {
    // Who is burning in lava or fuming in slime (r_burning, the modern look's): their plumes over
    // the liquid go to the extras before they are prepared.
    GE_ZONE("world.burning");
    const bool on = f.has_map && o.mode == ba::Mode::v2 && f.on.burning;
    // A game's own figures (Quake III Arena's) burn beside the models of ours.
    thread_local std::vector<Placed> bodies;
    std::span<const Placed> burnt = drawn;
    if (!fx.game_bodies.empty()) {
      bodies.assign(drawn.begin(), drawn.end());
      bodies.insert(bodies.end(), fx.game_bodies.begin(), fx.game_bodies.end());
      burnt = bodies;
    }
    step_burning(f.burning, f.scene.map, burnt, view.time_s, on,
                 f.extras ? extras_level_at : nullptr, f.extras.get());
    if (f.extras) stir_extras(*f.extras, f.burning.stirs, f.burning.fell_in, view.time_s);
  }
  if (f.extras) {
    GE_ZONE("world.extras");
    // The players wading in lava or slime part its surface (r_wade).
    wade_extras(*f.extras, fx.models, fx.game_bodies, fx.has_self ? &fx.self : nullptr,
                view.time_s);
    // Every figure by the water (players, monsters, gibs, dead bodies) rings and splashes it; by
    // the slime, it and every item, shot and blast there is told to the acid.
    // And every one by a teleporter's water, or by a fire its wind may bend.
    const auto by_liquid = [](const void* w, const double at[3]) {
      const auto& of = *static_cast<const WorldDraw*>(w);
      return extras_liquid_near(of.extras.get(), at) || near_world_portal(of, at, kPortalBodyM) ||
             extras_fire_near(of.extras.get(), at);
    };
    const auto by_water = [](const void* w, const double at[3]) {
      const auto& of = *static_cast<const WorldDraw*>(w);
      return extras_water_near(of.extras.get(), at) || near_world_portal(of, at, kPortalBodyM) ||
             extras_fire_near(of.extras.get(), at);
    };
    figure_boxes(f.models, drawn, fx.has_self ? &fx.self : nullptr, view.time_s, by_liquid, &f,
                 f.figures);
    if (f.materials) materials_figures(*f.materials, by_liquid, &f, f.figures);
    own_figure(fx.has_self ? &fx.self : nullptr, fx.own_entity, view, f.from_above, by_water, &f,
               f.figures);
    prepare_world_portals(d, f, fx, view);
    // r_mirrors 2: nobody's ripples and no shot's, which run on past the corner they came round.
    const bool still = o.mirror_level;
    const std::span<const FigureBox> ringing =
        still ? std::span<const FigureBox>() : std::span<const FigureBox>(f.figures);
    step_extras(*f.extras, ringing, fx, view.time_s);  // before the swimmers: a wader is none
    swim_extras(*f.extras, ringing, view.time_s);
    const std::span<const LiquidStrike> own =
        f.materials ? materials_strikes(*f.materials) : std::span<const LiquidStrike>{};
    if (!still) acid_extras(*f.extras, f.figures, fx, own, view.time_s);  // what the liquids eat
    // r_mirrors 2: a flame that bent would tell of somebody round its corner.
    bend_extras(*f.extras, f.figures, fx, own,
                o.mode == ba::Mode::v2 && f.on.flames && f.on.wind && !still, view.time_s);
    if (!still) shot_extras(*f.extras, fx.liquid_hits, view.time_s);  // rounds into the liquids
    burn_extras(*f.extras, fx.fires);  // the hot marks' flames (r_decals)
    prepare_extras(d, *f.extras, f.bsp, view, o, f.staged, f.movers,
                   f.models.in_living.guests.lights);
    if (ge::audio::Synth* synth = f.liquid_synth != nullptr ? f.liquid_synth : g_ear)
      hear_extras(*f.extras, *synth, view, dt, o.mode == ba::Mode::v2 && f.on.sounds,
                  f.liquid_volume);
  }
  {
    // The room round the eye (r_reflections_probe, under r_reflections and the modern look): its
    // six faces drawn this frame before the map, and every reader bound to it, or to none. Drawn
    // too where water in view may mirror the level alone: only the water reads it then.
    const bool probe = f.has_map && o.mode == ba::Mode::v2 && o.reflections > 0 &&
                       f.picture != nullptr && f.picture->reflect_probe > 0.5;
    const bool lent =
        f.has_map && o.mode == ba::Mode::v2 && f.extras && extras_want_room(*f.extras, view.time_s);
    ba::prepare_bsp_probe(d, f.room, f.staged, probe || lent, o.mirror_level);
    const wgpu::TextureView* room = ba::probe_cube(f.room);
    const wgpu::TextureView* cube = probe ? room : nullptr;
    if (f.has_map) ba::set_bsp_probe(d, f.bsp, cube);
    gr::set_beam_probe(d, f.beams, cube);
    if (f.has_held && f.held_room != (cube != nullptr)) {
      gr::set_viewmodel_probe(d, f.held, cube);
      f.held_room = cube != nullptr;
    }
    if (f.models.has_morph && f.models.room_in_morph != (cube != nullptr)) {
      gr::set_morph_probe(d, f.models.morph, cube);
      f.models.room_in_morph = cube != nullptr;
    }
    if (f.extras) set_extras_probe(d, *f.extras, room);
  }
  {
    GE_ZONE("world.effects");
    let_go_of_specks(d, f, fx.jumps);
    // The smoke lit as the room round it is: a puff (a particle that spreads) shines the light
    // where it was born, the blasts' and the flames' smoke the light where they are.
    f.lit_births.assign(fx.births.begin(), fx.births.end());
    // Quake's classic look (not a 46 map's, nor Quake II's unless Quake's things are lent there):
    // the effects' specks stepped by the classic rules, each frame's handed to the pool as opaque
    // squares that live that frame alone (app/classic_particles.hpp); every other look flies them
    // as thrown.
    const bool quake_specks = lk == look::Look::classic &&
                              (f.picture->q2fx.part_shape < 0 || f.lent_specks) &&
                              f.speck_palette.size() >= 768;
    if (quake_specks) {
      // Under vid_ref gl in the palette the 3D-card renderer uploaded (raised to its gamma).
      const bool gl = !f.picture->software() && f.speck_gamma > 0;
      if (gl && f.speck_gl_palette.empty()) {
        f.speck_gl_palette.resize(f.speck_palette.size());
        for (size_t i = 0; i < f.speck_palette.size(); ++i)
          f.speck_gl_palette[i] = static_cast<uint8_t>(std::clamp(
              std::floor(std::pow((f.speck_palette[i] + 1) / 256.0, f.speck_gamma) * 255.0 + 0.5),
              0.0, 255.0));
      }
      effects::take_classic(f.classic_specks, f.lit_births);
      effects::step_classic(f.classic_specks, dt, gl ? f.speck_gl_palette : f.speck_palette,
                            f.lit_births);
    } else {
      f.classic_specks.live.clear();
      for (gr::Particle& q : f.lit_births) effects::unmark_classic(q);
    }
    const size_t burnt_from = f.lit_births.size();
    f.lit_births.insert(f.lit_births.end(), f.burning.births.begin(), f.burning.births.end());
    // r_particles_scale: the specks (not the smoke's puffs, which grow) as large as the player
    // asks.
    const auto speck = static_cast<float>(f.picture->particle_scale);
    if (speck != 1)
      for (gr::Particle& q : f.lit_births)
        if (q.grow <= 0) q.size *= speck;
    // Each speck sized by its depth in front of the eye in the classic look of Quake and Quake II
    // (not a 46 map's) as their renderers drew it (classic_specks.hpp: the software renderer's
    // square by `vid_ref`, the 3D card's dot times Quake II's gl_partscale / 2). The modern look
    // flies every game's specks at their own size: grown with depth, its sparks read as blobs.
    const bool classic_specks = lk == look::Look::classic;
    if (classic_specks) {
      const SpeckView sight{
          .eye = {view.eye[0], view.eye[1], view.eye[2]},
          .forward = {std::sin(view.heading) * std::cos(view.pitch), std::sin(view.pitch),
                      std::cos(view.heading) * std::cos(view.pitch)},
          .width_px = double(f.w),
          .focal_px = 0.5 * f.h / std::tan(0.5 * view.fov_y),
          .software = f.picture->software(),
          .quake = quake_specks,
          .gl_share = f.picture->q2fx.part_scale > 0 ? f.picture->q2fx.part_scale / 2 : 1};
      size_classic_specks(f.lit_births, sight);
    }
    // Quake's specks opaque: the pool's square and sharp dot are drawn at 60 % of a speck.
    if (quake_specks)
      for (gr::Particle& q : f.lit_births)
        if (q.grow <= 0) q.opacity = std::min(q.opacity, 1.0f) * effects::kClassicSquareOpacity;
    const auto shade = [&](gr::Particle& q) {
      const double at[3] = {q.p[0], q.p[1], q.p[2]};
      const gr::BlastLight l = light_at(f, at);
      for (int k = 0; k < 3; ++k)
        q.tint[k] *= q.albedo * (l.lit[k] + f.open_sky * static_cast<float>(l.sky));
      q.albedo = 0;
      q.kelvin = -1;
      q.cool_s = 0;
    };
    for (size_t i = 0; i < f.lit_births.size(); ++i) {
      gr::Particle& q = f.lit_births[i];
      if (q.kelvin > 0 && q.albedo > 0) {  // an ember: ash in the room's light once it is cold
        const double at[3] = {q.p[0], q.p[1], q.p[2]};
        float lit[3];
        ash_light_at(f, at, lit);
        q.albedo *= std::min((lit[0] + lit[1] + lit[2]) / 3, 1.0f);
      }
      if ((q.grow > 0 || i >= burnt_from) && q.kelvin == 0) shade(q);
    }
    f.lit_puffs.assign(fx.puffs.begin(), fx.puffs.end());
    // A gun's flash or another blast lights the smoke that hangs there, for as long as it shines.
    for (gr::Blast& b : f.lit_puffs) {
      b.light = light_at(f, b.at);
      flashes_on_smoke(f, b.at, view.time_s - b.born_s, b.light);
    }
    f.lit_flames.assign(fx.flames.begin(), fx.flames.end());
    for (gr::MuzzleFire& m : f.lit_flames) {
      m.light = light_at(f, m.pose.at);
      flashes_on_smoke(f, m.pose.at, 0, m.light);
    }
    // r_particles 0: nothing new is thrown (the specks in flight fade out as they would).
    if (f.picture->particles) gr::emit_particles(f.particles, f.lit_births);
    if (f.extras && f.picture->particles) {
      f.fire_births.clear();
      const size_t thick = extras_births(*f.extras, view.time_s, f.fire_births);
      for (size_t i = 0; i < thick; ++i)
        if (f.fire_births[i].kelvin == 0) shade(f.fire_births[i]);  // the slime's drops
      gr::emit_particles(f.particles, f.fire_births);
    }
    f.particles.settings.glow = static_cast<float>(look::effects_glow(lk, *f.picture));
    // Quake II's classic look: its own round dot (gl_partshape; -1 in another game: the engine's
    // own). Quake's classic look: the software renderer's square, the 3D card's round dot. The
    // modern look: the engine's capsule, streaked along each speck's flight, in every game.
    f.particles.settings.shape =
        quake_specks
            ? (f.picture->software() ? gr::ParticleShape::square : gr::ParticleShape::sharp_dot)
        : !classic_specks ? gr::ParticleShape::capsule
        : f.picture->q2fx.part_shape < 0  // Quake II's thrown in a game with none of its own
            ? gr::ParticleShape::soft_dot
            : static_cast<gr::ParticleShape>(f.picture->q2fx.part_shape + 1);
    gr::prepare_particles(d, f.particles, dt, view, f.w, f.h);
    // The cloud noise a classic load left to its bake: the fireballs and the modern look's passes
    // read it, so a frame with either waits for it (the same texels whenever it is filled).
    if (!f.skypass.cloud.filled && (p == 1 || !f.lit_puffs.empty() || !f.lit_flames.empty()))
      gr::fill_cloud_noise(f.skypass.cloud, true);
    if (f.explosions_later && (p == 1 || !f.lit_puffs.empty() || !f.lit_flames.empty()))
      make_explosions_late(d, f);
    // Unmade, nothing is staged: the pass below opens and closes with no draw.
    if (!f.explosions_later)
      gr::prepare_explosions(d, f.explosions, f.lit_puffs, view, f.w, f.h, f.lit_flames);
    f.beam_draws.clear();
    for (const HeldBeam& b : fx.beams) {
      if (f.beam_draws.size() >= f.beam_shapes.size()) break;
      gr::BeamShape& shape = f.beam_shapes[f.beam_draws.size()];
      if (b.laser) f.beam_looks[f.beam_draws.size()] = effects::laser_look(b.laser_m, b.laser_rgb);
      if (b.q2_trail)
        f.beam_looks[f.beam_draws.size()] =
            effects::q2_rail_trail_look(b.trail_m, b.trail_radius_m, b.trail_rgb, b.trail_fade_s);
      const gr::BeamLook* look = b.laser || b.q2_trail ? &f.beam_looks[f.beam_draws.size()]
                                 : b.bfg               ? &effects::bfg_laser_look()
                                 : b.across            ? &effects::prong_arc_look()
                                 : b.wet               ? &effects::wet_bolt_look()
                                                       : &effects::bolt_look();
      gr::BeamShot shot = b.shot;
      // A game that draws its own figures: the bolt leaves the gun where the frame drew it.
      if (float at[3]; look == &effects::wet_bolt_look() || look == &effects::bolt_look())
        if (f.materials && materials_beam_muzzle(*f.materials, b.entity, at)) {
          const ge::camera::Vec3 tip = engine_point({at[0], at[1], at[2]});
          shot.from[0] = tip.x, shot.from[1] = tip.y, shot.from[2] = tip.z;
        }
      gr::build_beam(*look, shot, view.time_s, shape);
      if (shape.count > 0) f.beam_draws.push_back({&shape, look, b.shot.seed});
    }
    // Wet blood on a floor mirrors the room with the faces (r_reflections, r_blood_reflect).
    const float paint_mirror = o.reflections > 0 && f.picture != nullptr
                                   ? static_cast<float>(f.picture->blood_reflect)
                                   : 0.0f;
    gr::prepare_beams(d, f.beams, f.beam_draws, fx.burns, view, gr::kHotEmberCd, paint_mirror);
    gr::prepare_haze(d, f.haze, fx.haze, view);
    prepare_world_strikes(d, f, fx, view);
    prepare_world_casings(d, f, fx, view);
    prepare_world_strands(d, f, fx, view);
    prepare_world_orbs(d, f, fx, view);
    prepare_world_powers(f, view);
    prepare_world_globes(d, f, fx, view);
    prepare_world_creatures(d, f, fx, view);
  }
  if (f.has_map) {
    GE_ZONE("world.models");
    const FxSwitches on = fx_switches(*f.picture);
    const bool cast = o.living || look::figures_cast(*f.picture);  // his own shadow: never both
    const InPlace in_place{.flames = o.mode == ba::Mode::v2 && f.picture->ce.flames,
                           .flares = on.flares,
                           .bubbles = on.bubbles,
                           .explosions = on.explosions,
                           .guns = on.monsters,
                           .bubbles_share = f.picture->bubbles_share,
                           .power_shells = f.picture->power_shells && !powers_shown(f),
                           .item_pulse = f.picture->item_pulse && !f.picture->no_glow,
                           .items_still = f.picture->items_still,
                           .light = look::model_light(*f.picture, lk),
                           .roll_hack = f.picture->q2fx.roll_hack,
                           .self = fx.has_self ? fx.self.entity : 0,
                           .view_px = f.h,
                           .shadows = cast ? 0 : f.picture->model_shadows,
                           .flash_blend = f.picture->flash_blend,
                           .full_lit_once = on.beams,
                           .soft_light = o.mode == ba::Mode::classic && f.picture->software(),
                           .grey_light = !coloured,
                           .own_light_items = o.mode == ba::Mode::classic,
                           .relief = o.mode != ba::Mode::classic && f.picture->ce.relief,
                           .signs = fx.signs};
    f.models.skin_choice = {.noskins = f.picture->noskins,
                            .stock = f.picture->stock_figures,
                            .base = f.picture->base_skin,
                            .all = f.picture->all_skins,
                            .figure = f.picture->all_figures,
                            .team = f.picture->team_skin,
                            .enemy = f.picture->enemy_skin,
                            .team_top = f.picture->team_top,
                            .team_bottom = f.picture->team_bottom,
                            .enemy_top = f.picture->enemy_top,
                            .enemy_bottom = f.picture->enemy_bottom};
    f.models.fullbright = std::min(f.picture->fullbright_skins, fx.fullbright_cap);
    // A see-through model (a fading explosion, a flash): the classic look runs no temporal resolve,
    // so it is blended as the games blended it (the software renderer in thirds, the 3D card by its
    // alpha), never by the modern look's moving dither.
    f.models.morph.see_through = o.mode != ba::Mode::classic ? gr::MorphSeeThrough::dither
                                 : f.picture->software()     ? gr::MorphSeeThrough::thirds
                                                             : gr::MorphSeeThrough::blend;
    // r_models_smooth: the models shaded smooth across their facets where the textures are
    // filtered.
    // The modern look's light on the figures: the other figures in its way, bent across the
    // pools' surfaces (the classic look's passes everything, as the games lit them).
    std::vector<ge::water::SurfacePool> pools;
    pools.reserve(o.pools.size());
    for (const ba::Options::Pool& w : o.pools)
      pools.push_back({{w.box[0], w.box[1], w.box[2], w.box[3]}, w.level, w.extinction});
    // r_figure_shadows: the other figures in the way, or none (nor with r_shadows_live 0).
    const bool shade =
        !f.picture || (f.picture->figure_shadows > 0.5 && f.stops.shadows != look::Stop::off);
    f.figure_rounds.take(shade ? std::span<const ba::CasterBox>(f.caster_boxes)
                               : std::span<const ba::CasterBox>());
    const effects::LightWay way{.figures = shade ? std::span<const ba::CasterBox>(f.caster_boxes)
                                                 : std::span<const ba::CasterBox>(),
                                .rounds = &f.figure_rounds,
                                .pools = pools,
                                .lamps = f.bsp.frame_lights,
                                .placed = f.scene.lights};
    const bool modern = o.mode != ba::Mode::classic;
    // The living light (r_living): the moment's lights its guests, every figure lit by its lamps,
    // and the player's own round the eye there for its shadow alone.
    // r_shadows_live 0: the level's own shadows alone, whatever light throws them.
    const bool throws = f.stops.shadows != look::Stop::off;
    begin_living_figures(f.models.in_living, o.living ? f.bsp.living.get() : nullptr, view.time_s,
                         throws);
    if (o.living) stand_held_living(f);
    std::span<const Placed> stood = drawn;
    // Nor does he see himself, but the living light throws his shadow, and a window and the water
    // mirror him.
    const bool in_water = f.extras && mirrors_figures(*f.extras);
    if ((o.living && throws) || mirrored || in_water) {
      if (fx.has_self && f.picture->draw_entities &&
          std::ranges::none_of(drawn,
                               [&](const Placed& it) { return it.entity == fx.self.entity; })) {
        f.stood.assign(drawn.begin(), drawn.end());
        f.stood.push_back(fx.self);
        f.stood.back().cut = true;
        f.stood.back().cut_y = kShadowAlone;
        stood = f.stood;
      }
    }
    // The classic look's models have no floor of light, as its walls have none (the games lit a
    // thing in a dark corner as dark as the floor under it).
    prepare_models(d, f.models, f.scene.map, stood, view, o.brightness, modern ? o.minlight : 0,
                   !o.crisp && f.picture->ce.smooth, in_place, lights, o.dynamic_strength,
                   &f.burning, fx.bloodied, modern && !o.living ? &way : nullptr);
    if (o.living) {
      stand_things_living(f, stood, view.eye);
      light_models_living(d, f.models, f.bsp,
                          f.tele.panel < 0 && !mirrored && !in_water ? &f.staged : nullptr);
      prepare_ground_living(d, f, o);
      prepare_models_living(d, f.models, f.bsp);
      prepare_things_living(d, f);
    }
    prepare_over();
  }
  prepare_air_fog(d, f, view);  // after the moment's lights, which light it
  // Under a lava's or a slime's level the modern look draws the liquid round the eye itself.
  const bool round = f.extras && liquid_round_eye(*f.extras);
  {
    // The screen's tint toned by the player (v_contentblend and kin, v_cshiftpercent,
    // v_blend; Quake II's the rules' own), a hit's flash round the edge at
    // v_damagecshift_frac.
    look::Tints tints = look::toned_tints(*f.picture, round ? fx.screen_dry : fx.screen,
                                          fx.rules_blend, fx.blend, fx.apart, fx.damage);
    // An eye inside one of gl_flashblend's glows: the screen tinted orange, as the other tints
    // (v_blend 0 none).
    if (f.has_map && f.picture->poly_blend)
      ge::classic::flash_tint(f.models.flash_tint, tints.flat);
    // The software renderers tinted the palette, so the bars and the letters with the view: there
    // the tint goes over the 2D, and the picture under it is left plain. (Not on an HDR output,
    // whose 2D is laid in light: the view alone is tinted there.)
    static constexpr double kPlain[4] = {0, 0, 0, 0};
    bool over = p == 0 && f.picture->software() && overlay.size() > 0 && g_hdr_white <= 0;
    if (over) {
      f.tinted_2d = overlay;
      over = tint_whole_screen(f.tinted_2d, tints.flat, int(f.out_w), int(f.out_h));
    }
    if (!over) f.tinted_2d.begin(int(f.out_w), int(f.out_h));
    gr::set_post_blend(d, f.post[post], over ? kPlain : tints.flat);
    gr::set_post_edge_blend(d, f.post[post], tints.edge, f.picture->damage_frac);
  }
  // The sharpen after the upscale or the smoothing (r_scale_sharpen), off with neither.
  if (const double sh = look::upscale_sharpen(*f.picture, lk); sh != f.sharpen) {
    for (int k = 0; k < (f.lens_made ? 3 : 2); ++k)
      gr::set_post_look(d, f.post[k], {.sharpen = sh});
    f.sharpen = sh;
  }
  // HDR output (set_world_hdr): the classic look under the white, the modern one up to the room.
  if (g_hdr_white != f.hdr_white || g_hdr_room != f.hdr_room) {
    gr::set_post_hdr(d, f.post[0], g_hdr_white, 1);
    gr::set_post_hdr(d, f.post[1], g_hdr_white, g_hdr_room);
    if (f.lens_made) gr::set_post_hdr(d, f.post[kPostLens], g_hdr_white, g_hdr_room);
    f.hdr_white = g_hdr_white, f.hdr_room = g_hdr_room;
  }
  if (post == kPostLens) gr::set_post_focus(d, f.post[post], fx.lens);  // the look wrote over it
  // The local player's own arrival opens the whole view out of a flash and a warp (r_arrival).
  gr::set_post_warp(
      d, f.post[post],
      gr::arrival_warp(fx.arrival_s, fx_switches(*f.picture).arrival, fx.arrival_tint));
  gr::set_post_ripple(d, f.post[post], {});
  const ViewRect vr = f.seen;  // the view in its part of the window
  if (vr.w == int(f.out_w) && vr.h == int(f.out_h)) {
    gr::set_post_view(d, f.post[post], {0, 0, vr.w, vr.h}, vr.w, vr.h);  // all of it
  } else {
    // Post takes the rectangle as shares of the picture it reads, which is the view's own size
    // here, and one as large as that is no rectangle to it: given a thousandth of a pixel less.
    constexpr int kFine = 1000;
    gr::set_post_view(d, f.post[post], {vr.x * kFine, vr.y * kFine, vr.w * kFine - 1, vr.h * kFine},
                      vr.w * kFine, vr.h * kFine);
  }
  prepare_players_xray(d, f, view, fx, drawn, {f.targets.depth_view, f.w, f.h, view.near_m, 0},
                       {uint32_t(vr.x), uint32_t(vr.y), uint32_t(vr.w), uint32_t(vr.h)});
  // The gun a game's own drawer left out for the glass (FxFrame::glass_guns), where it stood.
  shooters_edge::view::HandFrame glass;
  if (fx.glass_guns != 0 && held != nullptr && f.materials) {
    const ThingsGun gun = materials_glass_gun(*f.materials);
    if (gun.held && size_t(gun.weapon) < f.weapons.size()) {
      glass = *held;
      glass.drawn = true;
      glass.flashing = false;
      glass.lit = -1;
      glass.weapon = static_cast<shooters_edge::view::Weapon>(gun.weapon);
      const int last = int(f.weapons[size_t(gun.weapon)].frames.size()) - 1;
      glass.frame_a = std::min(gun.frame_a, last);
      glass.frame_b = std::min(gun.frame_b, last);
      glass.frame_t = gun.frame_t;
      glass.placement = gun.place;
      held = &glass;
    }
  }
  const bool lent = f.materials && !fx.lent_hand.model.empty() &&
                    materials_draw_hand(*f.materials, fx.lent_hand.model);
  const bool weapon = f.has_held && held != nullptr && held->drawn && !lent;
  if (weapon) {
    // The engine's fire burns in place of the file's flash, and its arc across a lightning gun's
    // prongs in place of the file's.
    const FxSwitches on = fx_switches(*f.picture);
    gr::HeldDraw draw =
        held_draw(f, *held, view, on.muzzles || (held->arc && on.beams), fx, lights);
    // Its skin filtered as the world's textures are (r_texturemode; vid_ref gl's look and the
    // modern one: between texels), crisp where they are (vid_ref soft).
    draw.smooth = !o.crisp;
    draw.material = lk != look::Look::classic;
    if (draw.material && f.weapons[draw.model].skin.has_material() && draw.light.most > 0) {
      draw.light.knee = std::min(draw.light.knee, kMaterialKnee);
      draw.light.most = std::min(
          draw.light.most, f.has_map && ba::living_now(f.bsp, o) ? kHeldLivingMost : kMaterialMost);
    }
    if (f.extras) {
      // Wading: the part of the gun under the water is seen through its surface, lit as the gun is.
      const float lit = std::clamp(std::max({draw.light.ambient[0], draw.light.ambient[1],
                                             draw.light.ambient[2], draw.light.floor}),
                                   0.0f, 1.0f);
      extras_held_liquid(*f.extras, view.eye, lit, draw.liquid);
    }
    // A classic gun as glass: its edges' lines are seen in the dark too (glass_edges.hpp).
    if (held == &glass || ends_in_glass_edge(f.weapons[draw.model]))
      draw.light.floor =
          std::max(draw.light.floor, glass_edge_light(held->cloak, held->cloak_falter));
    gr::prepare_viewmodel(d, f.held, std::span<const gr::HeldDraw>(&draw, 1), view, f.w, f.h);
    hold_world_powers(d, f, &draw, fx.own_powers, view);
  } else {
    f.held_fresh = true;
    hold_world_powers(d, f, nullptr, fx.own_powers, view);
  }
  // Reflections read what the last frame kept; then what this one keeps for the next.
  f.frame = f.frame_of[size_t(f.mirror_kept)];
  f.mirror_kept = mirror_size(o);
  wgpu::CommandBuffer c;
  {
    GE_ZONE("world.encode");
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    if (f.has_map) ba::begin_bsp_pages(f.bsp, e);
    gr::encode_particles_sim(f.particles, f.pipelines, f.rec, e);
    // The sky's tables each frame (the aerial volume and the shafts) are the modern look's: the
    // classic look reads only the sky's light (its exposure), which is built when the air or the
    // sun turns. So the classic look builds the tables only on a frame whose sky asks for a
    // build, and pays nothing for them on the others.
    const bool sky_built =
        !f.skypass.build_tables && !f.skypass.build_view && !f.skypass.build_moon;
    if (o.mode == ba::Mode::classic && sky_built)
      f.rec.compute(e, "sky.tables").End();
    else {
      f.skypass.near_shafts = air_ends_near(f, view);
      gr::encode_sky_tables(f.skypass, f.pipelines, f.rec, e);
    }
    // The areas' fog before the map: its faces, figures and liquids read the volume.
    if (f.area_fog_made) gr::encode_fog(f.area_fog, f.pipelines, f.rec, e, f.frame);
    if (f.has_map && o.living) {
      ba::encode_bsp_living(f.bsp, f.pipelines, f.rec, e);
      encode_models_living(f.models, f.pipelines, f.rec, e, f.frame);
      encode_things_living(f, e);
    }
    encode_air_fog(f, e);  // lit by the lamps' levels and the guests those two just sent
    if (f.has_map) ba::encode_bsp_probe(f.bsp, f.room, f.pipelines, f.rec, e);
    encode_world_glass(d, f, e);
    if (f.materials)
      encode_materials_portal(d, *f.materials, f.bsp, f.pipelines, f.rec, e, f.frame, f.skypass);
    if (f.has_map) {
      const bool engine_sky = !(f.materials && materials_own_sky(*f.materials) && !f.own_sky);
      encode_tele_view(f.tele, f.bsp, f.pipelines, f.rec, e, engine_sky ? &f.skypass : nullptr);
      // The figures and items at the other side, into the view (the window shows them too).
      gr::FrameTargets through;
      if (const gr::FrameGroup* tf = tele_view_model_targets(f.tele, &through)) {
        encode_models(f.models, f.pipelines, f.rec, e, through, *tf);
        encode_model_sprites(f.models, f.pipelines, f.rec, e, through, *tf);
      }
    }
    // The world without its see-through faces: they are blended in after the models and the
    // flames (encode_extras), which would otherwise be drawn over them from behind.
    // Its sky faces hide the figures behind them: opened for the sky once those are drawn.
    const bool sky_late = f.has_map && ba::sky_opens_late(f.bsp);
    if (f.has_map)
      ba::encode_bsp(f.bsp, f.pipelines, f.rec, e, f.targets, f.frame, false, !sky_late);
    // r_mirrors 2: what the next frame's floors and blood mirror is kept here, the level alone.
    const bool level_alone = o.reflections > 0 && o.mirror_level;
    if (level_alone) gr::encode_mirror(f.mirror, f.pipelines, f.rec, e, f.mirror_kept);
    encode_models(f.models, f.pipelines, f.rec, e, f.targets, f.frame);
    // A 46 map's own sky is its material's, played over the frame: no sky of the engine's under
    // it, nor its land, cloud or veil.
    const bool map_sky = f.materials && materials_own_sky(*f.materials) && !f.own_sky;
    // A game's own figures (its materials') are in before the contact shade too: the sky's faces
    // hide them as they do the models, but a map's own sky is one of their stages and needs its
    // faces open.
    const bool solids_first = ao && f.materials && materials_over_drawn(*f.materials);
    const auto draw_solids = [&] {
      encode_materials_over(d, *f.materials, f.pipelines, f.rec, e, f.targets, f.frame,
                            ba::OverTurn::solids);
    };
    if (solids_first && !map_sky) draw_solids();
    if (sky_late) ba::open_sky(f.bsp, f.pipelines, f.rec, e, f.targets, f.frame);
    if (solids_first && map_sky) draw_solids();
    // The contact shade over the map and its models as drawn, before the sky and what is
    // see-through.
    if (ao) {
      gr::encode_ao(f.ao, f.pipelines, f.rec, e);
      gr::encode_ao_apply(f.ao, f.pipelines, f.rec, e, f.targets.hdr_view);
    }
    // The marks (blood, scorches, a beam's burnt line) are part of the walls and floors: drawn on
    // them here, under the liquids, the particles and the smoke, which lie over them.
    // The rounds' holes, broken into the walls and floors in the same place: the same pass, since
    // each pass costs its loads and stores.
    // Where nothing see-through comes between (the sky fills other pixels), they open the pass
    // that all of that shares below, for the same reason.
    const bool struck = !f.strikes_later && f.strikes.live > 0;
    const auto draw_marks = [&](gr::OverPass& in) {
      // First the light each figure keeps off the floor he stands on; a game's own come later,
      // over it.
      if (f.bsp.living)
        ba::draw_ground_shades(f.ground_shades, f.bsp.living->relight, f.pipelines, in, f.frame);
      if (!fx.burns.empty())
        gr::draw_beams(f.beams, f.pipelines, in, f.frame, gr::BeamParts::burns);
      if (struck) gr::draw_strike_marks(f.strikes, f.pipelines, in, f.frame);
      draw_world_splats(f, in);
    };
    const bool marks_later = f.extras && nothing_between(*f.extras, f.has_map ? &f.bsp : nullptr) &&
                             !(f.materials && materials_over_drawn(*f.materials));
    {
      gr::OverPass marks{f.rec, e, f.targets, "marks"};
      if (!marks_later) draw_marks(marks);
      marks.end();
    }
    // Nor in a room that shows none of its sky faces: these passes would each cross the whole
    // picture to fill nothing.
    const bool sky_shown = !f.has_map || f.bsp.sky_shown;
    // The map's cloud from the skies' medium stop up, and none over the pack's own sky, which the
    // classic looks draw whatever the stop says: a low cloud hangs nearer than that sky does.
    const bool packs_sky = o.mode != ba::Mode::v2 || o.pack_sky;
    const bool clouds =
        f.picture->ce.clouds && (f.own_sky || (!packs_sky && look::cloud_at(f.stops.skies)));
    // Under the far land's own view: the engine's sky was drawn there, behind that land.
    const bool in_scene = f.materials && materials_sky_in_scene(*f.materials);
    // Looking down at a pool in a yard shows no sky, and the water mirrors it all the same: the
    // passes keep the square it reads (a painted sky's, or the cloud's), or it is black there.
    const bool in_water = f.extras && mirrors_sky(*f.extras, !sky_shown);
    const bool own_sky = !map_sky && !in_scene && !o.no_world;
    if (own_sky && in_water && !sky_shown) {
      f.rec.idle(e, "far_land");
      gr::encode_sky(f.skypass, f.pipelines, f.rec, e, f.targets, f.frame);
      if (clouds)
        gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, view, f.staged);
      f.rec.idle(e, "bsp.veil");
    } else if (!sky_shown || in_scene) {
      for (const char* pass : {"far_land", "sky", "clouds", "bsp.veil"})
        f.rec.compute(e, pass).End();
      // Its cloud is made ready in slices meanwhile, in a map with sky faces to show it: made whole
      // on the frame they come into view, it was a hitch of tens of milliseconds.
      if (clouds && own_sky && f.bsp.range[ba::kSky][1] > 0)
        gr::encode_clouds_ahead(f.clouds, f.pipelines, f.rec, e, f.frame, view, f.staged);
    } else if (!map_sky && !o.no_world) {  // r_drawworld 0: no sky
      gr::encode_far_land(f.far, f.pipelines, f.rec, e, f.targets, f.frame, false);
      gr::encode_sky(f.skypass, f.pipelines, f.rec, e, f.targets, f.frame);
      if (clouds)
        gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, view, f.staged);
      if (f.has_map) ba::encode_bsp_veil(f.bsp, f.pipelines, f.rec, e, f.targets);
    }
    encode_clouds_in_water(f, e, view, clouds && own_sky, in_water);
    if (f.materials)
      encode_materials_behind(*f.materials, f.pipelines, f.rec, e, f.targets, f.frame);
    // And closed again: the faces hide what is drawn from here on too. Not under a map's own sky,
    // which its stages play below where the frame has no surface.
    if (f.has_map && !map_sky) ba::close_sky(f.bsp, f.pipelines, f.rec, e, f.targets, f.frame);
    if (f.materials)
      encode_materials_over(d, *f.materials, f.pipelines, f.rec, e, f.targets, f.frame,
                            solids_first ? ba::OverTurn::rest : ba::OverTurn::all);
    const ba::BspDraw* over = f.has_map ? &f.bsp : nullptr;
    bool flames_later = false;
    if (f.extras)
      flames_later =
          encode_extras(*f.extras, f.pipelines, f.rec, e, f.targets, f.frame, over, f.models);
    else if (over)
      ba::encode_bsp_over(*over, f.pipelines, f.rec, e, f.targets, f.frame);
    encode_world_portals(f, e);
    encode_world_powers(f, e, false);
    gr::encode_explosion_march(f.explosions, f.pipelines, f.rec, e, f.frame);
    // What is see-through and writes no depth, in one pass: each pass costs its loads and stores.
    gr::OverPass smoke{f.rec, e, f.targets, "over"};
    // The windows first: the smoke, the sparks and the beams pass before them. The marks lie under
    // panes one sees through, and on a stained window, whose own light would drown them.
    const bool stained = f.glass && f.glass->on && f.glass->windows.all_painted();
    if (marks_later && !stained) draw_marks(smoke);
    if (f.glass && f.glass->on) gr::draw_glass(f.glass->glass, f.pipelines, smoke, f.frame);
    if (marks_later && stained) draw_marks(smoke);
    if (flames_later) draw_extras_flames(*f.extras, f.pipelines, smoke, f.frame);
    if (struck) gr::draw_strike_flying(f.strikes, f.pipelines, smoke, f.frame);
    draw_world_creatures(f, smoke);
    if (!f.cases_later && gr::casings_live(f.casings))
      gr::draw_casings(f.casings, f.pipelines, smoke, f.frame);
    if (!f.globes_later && gr::globes_live(f.globes))
      gr::draw_globes(f.globes, f.pipelines, smoke, f.frame);
    if (!f.strands_later && gr::strands_live(f.strands))
      gr::draw_strands(f.strands, f.pipelines, smoke, f.frame);
    if (!f.orbs_later && f.orbs.count > 0) gr::draw_orbs(f.orbs, f.pipelines, smoke, f.frame);
    gr::draw_particles(f.particles, f.pipelines, smoke, f.frame);
    gr::draw_explosions(f.explosions, f.pipelines, smoke, f.frame);
    // The beams' ribbons over the smoke they shine through.
    if (!f.beam_draws.empty())
      gr::draw_beams(f.beams, f.pipelines, smoke, f.frame, gr::BeamParts::ribbons);
    const bool sprites_drawn =
        f.haze.count == 0 && draw_model_sprites(f.models, f.pipelines, smoke, f.frame);
    smoke.end();
    // After everything the hot air is in front of: it bends the smoke and the fire behind it too.
    gr::encode_haze(f.haze, f.pipelines, f.rec, e, f.targets, f.frame);
    if (!sprites_drawn) encode_model_sprites(f.models, f.pipelines, f.rec, e, f.targets, f.frame);
    // The world as drawn kept for the next frame's reflections, before the weapon in front of it.
    if (o.reflections > 0 && !level_alone)
      gr::encode_mirror(f.mirror, f.pipelines, f.rec, e, f.mirror_kept);
    if (weapon) gr::encode_viewmodel(f.held, f.pipelines, f.rec, e, f.targets, f.frame);
    encode_world_powers(f, e, true);
    if (metalfx) {
      // MetalFX runs on its own device between two of Dawn's submits: the inputs handed over in
      // this encoder, then the scale, then the rest of the frame in a new one.
      gr::encode_metalfx_inputs(d, f.metalfx, f.pipelines, f.rec, e, f.targets);
      const wgpu::CommandBuffer inputs = e.Finish();
      d.queue.Submit(1, &inputs);
      std::string why;
      if (!gr::run_metalfx(d, f.metalfx, jitter, &why) && !f.metalfx_said) {
        f.metalfx_said = true;
        ge::core::output::warn("shooters_edge: MetalFX failed to upscale a frame (" + why +
                               "), so the last frame it scaled is shown; next: set "
                               "r_scale_smooth 3");
      }
      e = d.device.CreateCommandEncoder();
    } else if (upscale) {
      gr::encode_taa(d, f.taa, f.pipelines, f.rec, e, f.frame);
    }
    if (g_frame_gen != nullptr && !metalfx) {  // vid_framegen: the 3D passes submitted alone, so
      const wgpu::CommandBuffer world3d = e.Finish();  // never waiting on the last made frame
      d.queue.Submit(1, &world3d);
      e = d.device.CreateCommandEncoder();
    }
    const int input = upscale && !metalfx ? f.taa.written : 0;
    // The classic post, and the modern one at `r_bloom 0`, read no bloom (its share compiled out):
    // none is made for them.
    if (p == 0 || f.bloom.settings.strength <= 0)
      f.rec.compute(e, "bloom").End();
    else
      gr::encode_bloom(f.bloom, f.pipelines, f.rec, e, input);
    if (post == kPostLens) gr::encode_dof(f.lens, f.pipelines, f.rec, e, f.frame, input);
    // The 2D drawn inside post's own pass (one pass over the output fewer, which a tiled GPU pays
    // a load and a store of the whole picture for), unless bodies seen through walls go between.
    const bool ui = overlay.size() > 0;
    const bool xray = f.xray.mode != 0 && f.xray.triangles > 0;
    if (ui) {
      f.ui.hdr_white = static_cast<float>(g_hdr_white);
      gr::prepare_ui(d, f.ui, f.tinted_2d.size() > 0 ? f.tinted_2d : overlay, f.out_w, f.out_h);
    }
    const bool tris = f.tris.count >= 2;  // r_showtris: over the picture, under the 2D
    gr::encode_post(f.post[post], f.pipelines, f.rec, e, f.frame, f.post_group[post][input], target,
                    ui && !xray && !tris ? &f.ui : nullptr);
    if (xray) gr::encode_xray(f.xray, f.pipelines, f.rec, e, target);  // over the picture
    if (tris) encode_bsp_tris(f, e, target);
    if (ui && (xray || tris)) gr::encode_ui(f.ui, f.pipelines, f.rec, e, target);
    if (f.has_map) ba::end_bsp_pages(d, f.bsp, e);
    if (g_frame_gen != nullptr)
      frame_gen_pack(d, *g_frame_gen, f.targets, f.rec, e);  // vid_framegen
    f.rec.end_frame(e);
    c = e.Finish();
  }
  GE_ZONE("world.submit");
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
  if (f.has_map) ba::bsp_pages_submitted(d, f.bsp);
}

double take_upscaler_ms(WorldDraw& w) {
  double ms = 0;
  uint32_t buffers = 0;
  if (w.metalfx.side) w.metalfx.side->take_gpu_time(&ms, &buffers);
  return ms;
}

}  // namespace shooters_edge::client
