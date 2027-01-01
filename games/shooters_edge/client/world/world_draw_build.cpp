// The world built and kept (world_draw.hpp): the room's ear and the HDR white, the targets and the
// build's steps, begun and finished, resized, read back, timed, and asked for again.
//
// ge:summary The world built and kept: build steps, targets, resize, time, reload, the accessors
// ge:keywords world-draw begin_world finish_world build_step resize_world time_refresh
// ge:keywords world_reload_due reload-watch
// ge:keywords hear_worlds_on set_world_hdr
// ge:skill render bsp shooter
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/tv/xray.hpp"
#include "shooters_edge/client/world/world_draw.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <sstream>
#include <utility>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/bsp_fog.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/app/sky_box.hpp"
#include "bsp/app/world_rays.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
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
#include "shooters_edge/classic/enhance/room.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/client/content/picture_files.hpp"
#include "shooters_edge/client/effects/burning.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/window/gpu_busy.hpp"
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

constexpr float kParticleSoftM = 0.06f;  // the particles' softening against what is behind them

// The build's steps, each a few to twenty ms (the shaders parsed, the textures uploaded): the
// frame's passes; the effects, the weapon and the 2D layer; the map; its models; then the extras'
// parts.
constexpr int kBuildSteps = 4 + kExtrasParts;

}  // namespace

// The modern frame's own passes: the cloud, the areas' fog and the contact shade
// (r_ao's, run only while it is on).
void detail::world_draw::create_modern(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_clouds(d, f.pipelines, f.clouds, f.layout);
  const bool lit = brings_lit_fog(f);  // its fog's light is made with the map (create_modern_map)
  if (!lit) gr::create_fog(d, f.pipelines, f.area_fog, f.layout, nullptr);
  f.area_fog_made = !lit;
  gr::create_ao_pipelines(d, f.pipelines, f.ao);
  gr::create_ao_apply(d, f.pipelines, f.ao);
}

// The modern frame's passes over the map: r_raytrace's contact shade (r_ao's search walks the
// same world's rays), the room probe (r_reflections_probe) and the far land.
void detail::world_draw::create_modern_map(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_ao_traced(d, f.pipelines, f.ao, f.bsp.trace.layout, f.bsp.trace.group);
  ba::create_bsp_probe(d, f.pipelines, f.room, f.layout, f.skypass);
  gr::create_far_land(d, f.pipelines, f.far, f.layout);
  make_world_glass(d, f);
  if (!f.area_fog_made) create_air_fog(d, f);
}

namespace {

void build_step(ge::gpu::Device& d, WorldDraw& f) {
  const look::Picture& made = f.made;
  WorldRead& read = *f.pending;
  const int step = f.built++;
  if (step == 0) {
    GE_ZONE("load.frame");  // the frame's own passes: sky, mirror, bloom, post, TAA-U
    f.uniforms = gr::make_buffer(d, "shooters_edge.uniforms", sizeof(gr::FrameUniforms),
                                 wgpu::BufferUsage::Uniform);
    f.layout = gr::frame_layout(d);
    f.classic_grade = read.classic_grade.get();
    f.speck_palette = std::move(read.speck_palette);
    f.lent_specks = read.lent_specks;
    f.gamma = f.picture->gamma;
    f.grade_software = f.picture->software();
    if (f.pictured) return;  // the materials' picture: none of the modern frame's passes
    // The classic look's world leaves the modern frame's own passes to a frame that asks.
    f.modern_later = look::look_of(made) == look::Look::classic;
    {
      GE_ZONE("load.frame.sky");
      // The classic look draws no cloud: its noise is filled once the bake thread has made it
      // (render/bakes.hpp), or on the first frame that reads it (draw_world), not waited for here.
      f.skypass.noise_later = f.modern_later;
      f.skypass.faces_later = f.modern_later;  // nor its stars and moons (create_sky_faces)
      gr::create_sky(d, f.pipelines, f.skypass, f.uniforms, f.layout);
    }
    {
      GE_ZONE("load.frame.mirror");
      gr::create_mirror(d, f.pipelines, f.mirror);
    }
    if (!f.modern_later) create_modern(d, f);
    {
      GE_ZONE("load.frame.bloom");
      gr::BloomSettings bs;
      bs.strength = made.ce.bloom ? look::post_settings(look::Look::modern, made).bloom : 0;
      gr::create_bloom_pipelines(d, f.pipelines, f.bloom, bs);
    }
    // The sharpen after the upscale compiled in, so r_scale turns it on live (its strength is set
    // every frame below: 0, off, at r_scale 1).
    for (int p = 0; p < 2; ++p) {
      GE_ZONE("load.frame.post");
      gr::PostSettings ps =
          look::post_settings(p == 0 ? look::Look::classic : look::Look::modern, made);
      ps.look.sharpen = 1;
      gr::create_post(d, f.pipelines, f.post[p], f.layout, f.format, ps);
    }
    f.sharpen = 1;  // the start strength above
    // TAA-U's resolve, made whether r_scale is under 1 or not, so the setting turns it on live.
    {
      GE_ZONE("load.frame.taa");
      gr::create_taa(d, f.pipelines, f.taa, f.layout, gr::TaaSettings{});
    }
    gr::set_grade(
        d, f.post[0],
        look::gamma_grade(f.grade_software ? f.classic_grade : gr::identity_grade(), f.gamma));
    gr::set_grade(d, f.post[1], look::gamma_grade(gr::identity_grade(), f.gamma));
  } else if (step == 1 && f.pictured) {
    // The materials' picture: only the 2D layer and the players seen through walls over it.
    if (f.has_map) f.probe = std::move(read.probe);
    gr::create_ui_pass(d, f.pipelines, f.ui, f.format);
    gr::create_xray(d, f.pipelines, f.xray, f.format);
  } else if (step == 1) {
    GE_ZONE("load.effects");  // particles, explosions, beams, haze, the held weapons, the 2D
    // Softened over a few centimetres only: a hit's dust and a scorch's smoke live a hand's width
    // off the wall, where a wider softening would fade them to nothing.
    gr::ParticleSettings ps;
    ps.soft_m = kParticleSoftM;
    ps.collide = true;  // sparks, chips and debris meet the map's brushes and its models
    {
      GE_ZONE("load.effects.particles");
      gr::create_particles(d, f.pipelines, f.particles, f.layout, ps);
    }
    f.explosions_later = f.modern_later;  // made by the first frame with a fireball to draw
    if (!f.explosions_later) {
      GE_ZONE("load.effects.explosions");
      gr::create_explosions(d, f.pipelines, f.explosions, f.layout);
    }
    f.strikes_later = f.modern_later;  // made by the first frame with a hit
    if (!f.strikes_later) {
      GE_ZONE("load.effects.strikes");
      gr::create_strikes(d, f.pipelines, f.strikes, f.layout);
    }
    f.strands_later = f.modern_later;  // made by the first frame with a trail
    if (!f.strands_later) {
      GE_ZONE("load.effects.strands");
      gr::create_strands(d, f.pipelines, f.strands, f.layout);
    }
    f.cases_later = f.modern_later;  // made by the first case thrown
    if (!f.cases_later) {
      GE_ZONE("load.effects.casings");
      gr::create_casings(d, f.pipelines, f.casings, f.layout, {.capacity = kCasesDrawn});
    }
    f.globes_later = f.modern_later;  // made by the first blast under water
    if (!f.globes_later) {
      GE_ZONE("load.effects.globes");
      gr::create_globes(d, f.pipelines, f.globes, f.layout);
    }
    f.orbs_later = f.modern_later;  // made by the first frame with a ball of light
    if (!f.orbs_later) {
      GE_ZONE("load.effects.orbs");
      gr::create_orbs(d, f.pipelines, f.orbs, f.layout);
    }
    f.powers.later = f.modern_later;  // made by the first power in sight
    if (!f.powers.later) {
      GE_ZONE("load.effects.powers");
      ge::shooter::app::create_powers(d, f.pipelines, f.powers.skins, f.layout);
    }
    if (!f.modern_later) {  // else each by the first creature that needs it
      GE_ZONE("load.effects.creatures");
      create_world_creatures(d, f);
    }
    {
      // The marks' burns too (world_fx.hpp's marks, render/marks.hpp); their atlas is filled once
      // the bake thread has made it, or on the first frame with a burn.
      GE_ZONE("load.effects.beams");
      gr::create_beams(d, f.pipelines, f.beams, f.layout, gr::mark_beam_settings(kMarks, true));
    }
    {
      GE_ZONE("load.effects.haze");
      gr::create_haze(d, f.pipelines, f.haze, f.layout);
    }
    f.beam_shapes.resize(gr::kMaxBeamDraws);
    f.beam_looks.resize(gr::kMaxBeamDraws);
    f.beam_draws.reserve(gr::kMaxBeamDraws);
    if (!f.weapons.empty()) {
      GE_ZONE("load.effects.held");
      if (gr::create_viewmodel(d, f.pipelines, f.held, f.layout, f.weapons))
        f.has_held = true;
      else
        f.build_error = "the weapons did not upload: their skins do not fit the atlas";
    }
    if (f.has_map) f.probe = std::move(read.probe);
    {
      GE_ZONE("load.effects.ui");
      gr::create_ui_pass(d, f.pipelines, f.ui, f.format);
    }
    {
      GE_ZONE("load.effects.xray");
      gr::create_xray(d, f.pipelines, f.xray, f.format);
    }
  } else if (!f.has_map || (f.pictured && step > 3)) {
    // No map, or the materials' picture past its models (it has no extras): nothing more to make.
    f.built = kBuildSteps;
  } else if (step == 2) {
    GE_ZONE("load.bsp");
    // The world's pipelines of the look the world is made in and no other look's (bsp_draw.hpp's
    // looks); a look set later is added before its first frame (`world_look_step`). A 46 map read
    // for the classic look is its materials' picture: no pipeline of the world's is made.
    const look::Look in = look::look_of(made);
    const bool pictured = read.materials && materials_read_classic(*read.materials);
    ba::set_bsp_trace(d, f.bsp, read.trace);          // r_raytrace's world, before the pipelines
    ba::set_bsp_pages(f.bsp, made.virtual_textures);  // r_virtual_textures, the same
    ba::Options first = look::world_options(in, {}, made);
    first.living = living_wanted(in, made);
    ba::create_bsp(d, f.pipelines, f.bsp, f.scene, f.layout,
                   pictured ? 0 : ba::looks_for(first, f.scene));
    ba::free_uploaded(f.scene);
    f.living.lights = std::move(read.lights);
    if (first.living) {
      const LivingLook lit = living_look(f.scene.map, *f.picture);
      start_living(f.living, f.scene, lit, living_sky(f, first, lit));
    }
    // The light's own work reads their colours beside this.
    if (!f.bsp.pages && !f.living.job.valid()) ba::free_finer_textures(f.scene);
    if (f.pictured && read.materials) {  // its materials' picture and nothing of the modern frame
      f.materials = create_materials(d, f.pipelines, std::move(read.materials), f.bsp, f.layout,
                                     f.skypass, f.format);
      materials_picture(*f.materials, f.picture, &f.burning);
      return;
    }
    if (!f.modern_later) create_modern_map(d, f);
    f.far_later = read.far_kind;
    f.far_later_site = read.far_site;
    f.far_build = std::move(read.far_build);  // started unless it is left to the first frame
    if (read.materials) {
      f.materials = create_materials(d, f.pipelines, std::move(read.materials), f.bsp, f.layout,
                                     f.skypass, f.format);
      materials_picture(*f.materials, f.picture, &f.burning);
    }
  } else if (step == 3) {
    GE_ZONE("load.models");
    create_models(d, f.pipelines, f.models, f.layout, std::move(read.models));
    add_living_models(d, f.pipelines, f.models, f.bsp, f.layout);
    add_living_shades(d, f);
  } else if (look::look_of(made) == look::Look::classic) {
    // The classic look hides every extra: they are made at the first frame that draws one.
    f.extras_later = true;
    f.built = kBuildSteps;
  } else {
    // The live switches and air (read every frame), not the snapshot the world was made in.
    if (!f.extras) f.extras = new_extras(f.scene, f.on, f.picture->air, f.stops, f.water_lit);
    create_extras_part(d, f.pipelines, f.layout, f.skypass, *f.extras, step - 4);
  }
  if (f.built >= kBuildSteps) f.pending.reset();
}

}  // namespace

void WorldDrawDeleter::operator()(WorldDraw* w) const { delete w; }

size_t world_listed_models(const WorldDraw& f) { return f.listed; }

std::span<const ge::viewmodel::HeldModel> world_held_set(const WorldDraw& f) { return f.held_set; }

bool remake_world_models(ge::gpu::Device& d, WorldDraw& f, const SearchPath& files,
                         const ModelLoad& models, std::string& error, const GameAdapter& game) {
  if (f.built < kBuildSteps || f.pictured) return false;  // not made yet, or no models of its own
  GE_ZONE("load.models");
  ModelLoad load = models;
  ge::classic::GameCaches caches(files, profiles::content_of(*game.game));
  if (f.models_enhanced) load.caches = &caches;
  load.own_figure = f.own_figure;
  load.own_items = f.own_items;
  load.lamps = f.lamp_set;
  load.game_torch = ge::classic::map_look(f.scene.map).lamps.own_torch;
  load.map_torches = !f.torches.empty();
  load.own_weapons = f.own_weapons;
  load.memo = f.models_memo.get();                        // only the list's new names are opened
  const std::vector<uint8_t> palette = f.models.palette;  // the read's own (create_models keeps it)
  ModelsRead read = [&] {
    GE_ZONE("load.models.read");
    return read_models(files, palette, f.scene.map, load, game);
  }();
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  {
    GE_ZONE("load.models.upload");
    create_models(d, f.pipelines, f.models, f.layout, std::move(read));
    add_living_models(d, f.pipelines, f.models, f.bsp, f.layout);
    add_living_shades(d, f);
  }
  const bool ok = f.pipelines.finish(d);
  if (!in_load) ge::gpu::end_load(d);
  if (!ok) error = "the models' passes did not compile";
  f.listed = models.names.size();
  return ok;
}

void set_world_hdr(double sdr_white, double headroom) {
  g_hdr_white = sdr_white;
  g_hdr_room = headroom;
}

double world_hdr_white() { return g_hdr_white; }

void set_world_frame_gen(WindowFrameGen* fg) { g_frame_gen = fg; }
WindowFrameGen* world_frame_gen() { return g_frame_gen; }

WorldDepth world_depth(const WorldDraw& w) {
  if (w.materials && materials_classic(*w.materials)) return {materials_depth(*w.materials), 1};
  return {w.targets.depth_view, 0};
}

void draw_world(ge::gpu::Device& d, WorldDraw& f, gr::FrameView view, const FxFrame& fx,
                const shooters_edge::view::HandFrame* held, double dt,
                const ge::ui::DrawList& overlay, const wgpu::TextureView& target) {
  if (!std::exchange(f.portals_warm, true)) warm_portals(d, f, view);
  // vid_framegen: the frame drawn into a shared image, then the frame made between it and the last
  // one (or it) shown in `target`. A warm-up frame (no target) shows nothing.
  if (g_frame_gen == nullptr || !target) {
    draw_world_into(d, f, view, fx, held, dt, overlay, target);
    return;
  }
  const wgpu::TextureView into = frame_gen_target(d, *g_frame_gen, f.targets, f.out_w, f.out_h);
  draw_world_into(d, f, view, fx, held, dt, overlay, into);
  frame_gen_show(d, *g_frame_gen, view, target);
}

void hear_liquids(WorldDraw& w, ge::audio::Synth& synth, float volume) {
  w.liquid_synth = &synth;
  w.liquid_volume = volume;
}

void hear_worlds_on(ge::audio::Synth* synth, const UnderEar* under) {
  g_ear = synth;
  g_under = under;
}

WorldDrawPtr begin_world(ge::gpu::Device& d, WorldReadPtr read, uint32_t width, uint32_t height,
                         wgpu::TextureFormat format, const look::Picture& picture,
                         std::span<const ge::viewmodel::HeldModel> weapons, std::string& error) {
  // A map's frame is made while the map loads, the first and every later one: its pipelines are
  // the load's, not a hitch mid-run.
  d.loading = true;
  WorldDrawPtr f(new WorldDraw);
  f->picture = &picture;
  f->made = read->picture;
  f->fog_level = f->made.fog_serial;
  f->w = std::max(1u, width);
  f->h = std::max(1u, height);
  f->has_map = read->has_map;
  f->scene = std::move(read->scene);
  f->models_enhanced = read->models_enhanced;
  f->own_figure = read->own_figure;
  // The marks' and the blood's colours were mixed under the lightmaps, which hold about this much
  // of the living light in a lit room: at all of it a pool shone pink on a dark floor.
  static constexpr float kMarkShare = 0.3f;
  f->models.room_light = [w = f.get()](const double at[3], const double* normal, float light[3]) {
    if (!lit_living(*w)) return false;
    living_light_at(*w, at, normal, light);
    for (int k = 0; k < 3; ++k) light[k] *= kMarkShare;
    return true;
  };
  f->own_items = read->own_items;
  f->lamp_set = read->lamp_set;
  f->lamps = std::move(read->lamps);
  f->torches = std::move(read->torches);
  f->own_weapons = read->own_weapons;
  f->models_memo = std::move(read->models_memo);
  f->listed = read->listed;
  f->fog = ge::bsp::map_fog(f->scene.map);
  look::map_liquid_alphas(f->scene.map, f->liquid_alpha);
  f->own = read->own;
  f->classic = read->classic;
  f->sky = read->sky;
  f->night = read->night;
  f->sky_rows = read->sky_rows;
  f->windows = std::move(read->windows);
  f->water_lit = read->water_lit;
  f->top_y = read->top_y;
  f->format = format;
  f->weapons = f->held_set = weapons;
  // The classic look under vid_ref gl: the held weapons' skins raised to the 3D-card renderer's
  // gamma, as the world's textures and its models' skins are (world_draw_read.cpp).
  {
    const ge::classic::MapLook& of = ge::classic::map_look(f->scene.map);
    const ge::classic::content::Profile* light = of.light_by_row
                                                     ? ge::classic::content::find_profile(of.game)
                                                     : &ge::classic::content::q1_profile();
    const double g = light != nullptr ? light->gl_gamma : 1;
    if (look::look_of(picture) == look::Look::classic && !picture.software() && g > 0 && g != 1 &&
        !weapons.empty()) {
      f->gl_weapons.assign(weapons.begin(), weapons.end());
      for (ge::viewmodel::HeldModel& w : f->gl_weapons) {
        std::vector<uint8_t>& px = w.skin.image.rgba;
        for (size_t i = 0; i < px.size(); ++i)
          if (i % 4 != 3)
            px[i] = static_cast<uint8_t>(
                std::clamp(std::floor(std::pow((px[i] + 1) / 256.0, g) * 255.0 + 0.5), 0.0, 255.0));
      }
      f->weapons = f->gl_weapons;
    }
  }
  f->pictured = read->materials && materials_read_classic(*read->materials);
  f->pending = std::move(read);
  build_step(d, *f);
  if (!f->build_error.empty()) {
    error = f->build_error;
    return nullptr;
  }
  return f;
}

bool world_compiled(ge::gpu::Device& d, WorldDraw& f) {
  if (!f.build_error.empty()) return true;  // finish_world says it
  if (f.built < kBuildSteps) {
    GE_ZONE("load.build_step");  // one step of the world's GPU half a frame
    build_step(d, f);
    return false;
  }
  GE_ZONE("load.pipelines");  // asking whether the pipelines compiled, and the far land's mesh
  return f.pipelines.ready(d) && (!f.far_build.started() || f.far_build.ready());
}

float world_built_share(const WorldDraw& f) {
  return std::min(1.0f, static_cast<float>(f.built) / static_cast<float>(kBuildSteps));
}

bool finish_world(ge::gpu::Device& d, WorldDraw& f, uint32_t width, uint32_t height,
                  std::string& error) {
  while (f.built < kBuildSteps && f.build_error.empty()) build_step(d, f);
  GE_ZONE("load.finish");  // the pipelines waited for, the targets made
  if (!f.build_error.empty()) {
    error = f.build_error;
    return false;
  }
  if (!f.pipelines.finish(d)) {
    error = "the world's pipelines did not build (the log's gpu: lines say why)";
    return false;
  }
  if (f.far_build.started() && f.far_later != nullptr) {
    GE_ZONE("load.far_land");  // what is left of its build, and its upload
    gr::set_far_land(d, f.far, *f.far_later, f.far_later_site, f.far_build.wait());
    f.far_build.reset();
    f.far_later = nullptr;
  }
  ge::gpu::end_load(d);
  f.rec.init(d, "shooters_edge.timer", gr::kMaxPasses);  // every pass timed
  f.out_w = std::max(1u, width);
  f.out_h = std::max(1u, height);
  make_targets(d, f);
  return true;
}

WorldDrawPtr create_world_draw(ge::gpu::Device& d, const SearchPath& files, const LoadedMap& map,
                               uint32_t width, uint32_t height, wgpu::TextureFormat format,
                               const look::Picture& picture,
                               std::span<const ge::viewmodel::HeldModel> weapons,
                               std::string& error, const ModelLoad& models,
                               const GameAdapter& game) {
  WorldReadPtr read;
  ge::classic::fresh_world_room();
  {
    GE_ZONE("load.read");  // the map's scene, pictures and models read on the CPU
    read = read_world(files, map, picture, models, error, game);
  }
  if (!read) return nullptr;
  WorldDrawPtr f = begin_world(d, std::move(read), width, height, format, picture, weapons, error);
  if (!f || !finish_world(d, *f, width, height, error)) return nullptr;
  settle_world(*f);  // a lab's first picture is lit as its last
  return f;
}

bool world_settled(const WorldDraw& w) {
  return !w.living.job.valid() ||
         w.living.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

void settle_world(WorldDraw& w) {
  wait_living(w.living);
  if (w.extras) wait_extras_living(*w.extras);
  w.air_fog.wait = true;  // and its fog
}

const WorldModels& world_models(const WorldDraw& w) { return w.models; }

void fall_told(WorldDraw& w, std::span<const Placed> placed, const FallenWorld& world, double t) {
  fall_told(w.models, w.scene.map, placed, world, t);
}

std::span<const BehindMover> behind_movers(const WorldDraw* w,
                                           const std::vector<ge::shooter::BrushModel>* models,
                                           std::vector<BehindMover>& scratch) {
  scratch.clear();
  if (w == nullptr || models == nullptr) return {};
  for (const ba::Mover& m : w->movers) {
    if (m.hidden || m.model >= models->size()) continue;
    BehindMover b{.model = &(*models)[m.model]};
    const double unit = ge::bsp::kUnitM;  // engine x, z, y to map x, y, z
    b.offset[0] = m.offset[0] / unit;
    b.offset[1] = m.offset[2] / unit;
    b.offset[2] = m.offset[1] / unit;
    scratch.push_back(b);
  }
  return scratch;
}

std::span<const ba::PointLight> world_lights(const WorldDraw& w) { return w.scene.lights; }

std::vector<gr::Particle> world_particles(ge::gpu::Device& d, const WorldDraw& w) {
  if (w.pictured) return {};  // the materials' picture throws none of the engine's
  return gr::read_particles(d, w.particles);
}

void resize_world(ge::gpu::Device& d, WorldDraw& f, uint32_t width, uint32_t height) {
  width = std::max(1u, width);
  height = std::max(1u, height);
  if (f.out_w == width && f.out_h == height) return;
  f.out_w = width;
  f.out_h = height;
  make_targets(d, f);
}

void own_sky(WorldDraw& f, bool own) { f.own_sky = own; }

void wave_clock(WorldDraw& f, double seconds) { f.wave_clock = seconds; }

void from_above(WorldDraw& f, bool on) { f.from_above = on; }

double time_refresh(ge::gpu::Device& d, WorldDraw& f, gr::FrameView view, const FxFrame& fx,
                    int frames, bool one_frame, int width, int height,
                    const std::function<wgpu::TextureView()>& acquire,
                    const std::function<void()>& present) {
  ge::ui::DrawList none;
  none.begin(width, height);
  const double heading = view.heading;
  const auto from = std::chrono::steady_clock::now();
  wgpu::TextureView target;
  for (int i = 0; i < frames; ++i) {
    if (!one_frame || !target) target = acquire();
    if (!target) return 0;
    view.heading = heading + 2 * std::numbers::pi * i / frames;
    draw_world(d, f, view, fx, nullptr, 0, none, target);
    if (!one_frame) present();
  }
  if (one_frame) present();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

int world_fog_level(const WorldDraw& w) { return w.fog_level; }
void keep_world_fog(WorldDraw& next, const WorldDraw& last) { next.fog_level = last.fog_level; }

bool world_reload_due(ReloadWatch& watch, const WorldDraw* w, bool busy, bool typing, double t) {
  if (w == nullptr || !w->has_map || busy) return false;
  const bool by_materials = w->materials && materials_map(*w->materials);
  return watch.due(w->made, *w->picture, by_materials, typing, t);
}

gr::MorphBurn world_burn(const WorldDraw& f, int entity) { return burn_skin_of(f.burning, entity); }

MaterialsStats world_materials_stats(const WorldDraw& w) {
  return w.materials ? materials_stats(*w.materials) : MaterialsStats{};
}

void set_air_draws(WorldDraw& f, int n) {
  if (f.extras) set_extras_air_draws(*f.extras, n);
}

const gr::FrameStats& world_stats(const WorldDraw& f) { return f.rec.stats; }

void watch_passes(FreezeWatch& watch, const gr::FrameStats& drawn) {
  for (int i = 0; i < drawn.count; ++i) {
    const gr::PassStat& p = drawn.passes[size_t(i)];
    if (p.draws > 0 || p.dispatches > 0) watch.pass(p.name);
  }
}

double after_world_frame(const WorldDraw& w, gr::GpuWatch& watch,
                         shooters_edge::menu::QualityAuto& quality, double wall,
                         ge::console::Console& con, int width, int height) {
  const gr::FrameStats& drawn = w.rec.stats;
  gr::gpu_watch_frame(watch, drawn, wall, con);
  if (!w.note.empty()) con.print(std::exchange(w.note, {}));  // r_showcluster's line
  const double ms = gpu_busy_ms(drawn.passes, drawn.count);   // the drawable wait left out
  shooters_edge::menu::quality_auto_frame(con, quality, ms, width, height);
  return ms;
}

namespace {

// A map of the other families' lists (29, 38): its wall pictures as the map names them, and the
// models and skins the server's model list opened (ModelMemo), by name.
void classic_lists(const WorldDraw& w, int kind, std::vector<gr::AssetRow>& rows) {
  if (kind == 0) {
    for (const ge::bsp::Texture& t : w.scene.map.textures) {
      if (t.name.empty()) continue;
      const bool sized = t.width > 0 && t.height > 0;
      rows.push_back({t.name, t.indexed.size(),
                      sized ? std::to_string(t.width) + " x " + std::to_string(t.height)
                            : std::string("a wall picture read from its own file")});
    }
    return;
  }
  if (w.models_memo == nullptr) return;
  if (kind == 2) {
    for (const auto& [name, model] : w.models_memo->opened) {
      if (model == nullptr) continue;
      using Form = ge::classic::content::ModelForm;
      std::string detail = "a brush model";
      if (model->form == Form::morph)
        detail = std::to_string(model->morph.frames.size()) + " frames, " +
                 std::to_string(model->morph.skins.size() + model->morph.skin_paths.size()) +
                 " skins";
      else if (model->form == Form::sprite)
        detail = std::to_string(model->sprite.frames.size()) + " sprite frames";
      rows.push_back({name, 0, std::move(detail)});
    }
  } else if (kind == 3) {
    for (const auto& [name, morph] : w.models_memo->morphs)
      rows.push_back(
          {name, morph.skin.rgba.size(),
           std::to_string(morph.skin.width) + " x " + std::to_string(morph.skin.height)});
  }
  std::sort(rows.begin(), rows.end(),
            [](const gr::AssetRow& a, const gr::AssetRow& b) { return a.name < b.name; });
}

}  // namespace

ge::render::AssetLists world_asset_lists(const WorldDrawPtr& world) {
  using Rows = std::vector<gr::AssetRow>;
  const auto of = [&world](int kind) {
    Rows rows;
    if (world == nullptr) return rows;
    // A map of the other families (29, 38), when one is read: no materials there, but for the
    // game's own things.
    if (world->materials == nullptr || !materials_map(*world->materials)) {
      if (world->has_map && kind != 1) classic_lists(*world, kind, rows);
      if (world->materials == nullptr) return rows;
    }
    Rows* want[4] = {};
    want[kind] = &rows;
    materials_list(*world->materials, want[0], want[1], want[2], want[3]);
    return rows;
  };
  gr::AssetLists lists;
  lists.images = [of] { return of(0); };
  lists.shaders = [of] { return of(1); };
  lists.models = [of] { return of(2); };
  lists.skins = [of] { return of(3); };
  return lists;
}

uint64_t world_frame(const WorldDraw& f) { return f.rec.frame; }

void record_span(const WorldDraw& f, PassTimes& p) {
  const gr::FrameStats& stats = f.rec.stats;
  if (stats.timed_count == 0 || stats.timed_frame == p.timed_frame) return;
  p.timed_frame = stats.timed_frame;
  span_add(p, stats.gpu_span_ms());
  for (int i = 0; i < stats.timed_count; i++) {
    const gr::TimedPass& s = stats.timed[size_t(i)];
    if (s.worked) pass_add(p, s.name, s.gpu_ms);
  }
}

}  // namespace shooters_edge::client
