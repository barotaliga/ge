// LAB `se-timedemo`: THE DEMO BENCHMARK WITHOUT A WINDOW. A recorded game played flat out the
// way the window's `timedemo` command plays it (client/demos/timedemo.hpp: one demo frame a drawn
// frame, every frame timed but the first after a level start), drawn into an offscreen target by
// the window's own world frame and HUD. By default the demo is written in code (demo_write.hpp):
// a walk round the fixture halls (kits/bsp) in the format `--format` names, in a pack on
// the search path; `--format=match` is the highlight finder's four-player match instead (with
// `--stage-pak=fixture`, the other players drawn as the window draws them). `--basedir` (and
// `--game`) opens a game folder instead and `--demo` names its demo (`demo1`), so the same lab
// measures a real recording on any machine. Frames are paced as the window paces them: at most one
// in flight, the frame before waited for once this one is submitted, so the CPU's part overlaps
// the GPU's; the three pictures' frames (each waits for its read back) are not timed.
//
// THE EFFECTS' CLOCK (`--clock`): the demo's own by default, so a frame holds the blasts, smoke and
// marks the game would show in it, however fast the run goes. On the wall's (`--clock=wall`) a run
// at ten times the game's pace keeps ten times the blasts on screen.
//
// THE CPU (`cpu by zone`): every timed frame's timing zones (prof/zones.hpp: the demo's step, the
// HUD, the world's prepares, its encode and submit, the wait for the frame before), each zone's
// median a frame, as a note and as `cpu.<zone>` metrics. THE SLOW FRAMES: every frame over twice
// the median counted (`frame.slow-share`), and the dearest in a table with the GPU's span beside
// each and the zones that ran past their own medians, so a hitch says whether the CPU or the GPU
// held it, and where; the frames `--frames` names; then the GPU's longest spans, each with the
// passes that made it so.
//
// What it shows: three frames of the run (its start, the middle, the end), the frame time and the
// GPU span of every timed frame as lines with the median and the 99th percentile as rules, and
// the report as metrics. The frame count and the levels are deterministic; every time is measured.
//
// THE PRICE (`--price=1`): the demo played again with each drawn classic-enhance switch off in turn
// and once without the HUD, each run between two all-on runs; each run's frames as a box and what
// each switch saved off the median frame against the all-on runs either side (timedemo.hpp's
// `prices`). A pass's own GPU timestamps cannot rank the passes (a tiled GPU overlaps them); the
// whole frame with one thing gone can. `--price-stops=1` prices the dear rows' stops the same way
// (shadows, water, skies: each lowered alone to each stop under its top, then the floor);
// `--price-cvars` any set of the picture's cvars, a level of the quality preset among them
// ("q5=r_quality 5"). The fog's: `--fog="0.03 0.4 0.4 0.45" --price-cvars="no fog=r_fog_density
// 0"`.
//
// ge:summary Lab: the demo benchmark headless: a demo played flat out, its frames and fps chart
// ge:keywords lab se-timedemo timedemo benchmark demo fps frame-time one-percent-low chart gpu
// ge:keywords slow-frames one-frame hitch stall spike frame-tail
// ge:keywords offscreen price switch-off-pricing cpu-zones frame-in-flight price-stops
// ge:keywords r_quality quality-levels load-time map-load
// ge:skill shooter perf labs
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numeric>
#include <span>
#include <string>
#include <vector>

#include "bsp/map_fog.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/output.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "prof/zones.hpp"
#include "render/bakes.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/client/demos/demo_ahead.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/staged.hpp"
#include "shooters_edge/labs/timedemo_fixture.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace ls = ge::lab::liquid_scene;

uint64_t now_ns() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch())
                                   .count());
}

std::string fixed(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

// `--particles=sample`: a mod's own effects (engine/particles/effect.hpp) in a pack of their own
// over the game's, thrown in place of the classic blast and rocket trail (the classic look).
constexpr const char* kSampleEffects = R"(# The lab's sample: a mod's own blast and rocket trail.
effect explosion
  light 300 0.4 1 0.5 0.6
  burst 400
    ball 12
    speed 120 260
    life 0.4 0.9
    size 6 9
    colour 0.3 1 0.4 0.9 1 0.2
    cool 0.5 0.15
    fall 40
    drag 1
  burst 40
    ball 24
    rise 20 50
    life 1.5 2.5
    size 24 40
    smoke 0.35 0.5
    grow 30
    fall 0

effect rocket_trail
  trail 2
    box 1
    speed 4 12
    life 0.4 0.7
    size 1.5 2
    colour 0.3 0.6 1 0.8 0.9 1
    cool 0.3 0.2
    fall -20
)";

// One play of the demo with `picture` (and the HUD unless `no_hud`): every timed frame and its
// GPU span; the three pictures when `picks` is given.
// A point in front of the demo's eye: within about 40 degrees of where it looks.
constexpr int64_t kBlastLag = 1;  // frames from a blast read to its picture
constexpr double kDegToRad = 3.14159265358979323846 / 180;
bool in_front(const cl::DemoState& s, const ge::shooter::Vec3f& at) {
  const double yaw = s.angles.y * kDegToRad, pitch = s.angles.x * kDegToRad;
  const double f[3] = {ge::core::libm::cos(pitch) * ge::core::libm::cos(yaw),
                       ge::core::libm::cos(pitch) * ge::core::libm::sin(yaw),
                       -ge::core::libm::sin(pitch)};
  const double d[3] = {at.x - s.eye.x, at.y - s.eye.y, at.z - s.eye.z};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  return len > 0 && (f[0] * d[0] + f[1] * d[1] + f[2] * d[2]) / len > 0.75;
}

struct Played {
  cl::Timedemo bench;
  int64_t frames = 0;
  std::string stop;
  int64_t explosions = 0, effects = 0;  // the demo's temporary entities read (demo_fx.hpp)
  int64_t blast_frame = -1;             // the frame the `blast` picture caught (-1: none)
  int64_t scripted = 0;                 // the effects the game's files define (particles/*.fx)
  // Every level start's load on the wall clock (ms): the map read from the files, then the
  // world's draw made from it (its textures, models and pipelines). Not in the frames' times.
  double load_map_ms = 0, load_world_ms = 0;
  double upscaler_ms = 0;  // the GPU's time in the upscaler's own device, over the run
  // With `zones` asked for: each timing zone's ms in every timed frame (prof/zones.hpp), the
  // zones in the order they first opened.
  bool zones = false;
  std::vector<std::pair<uint32_t, std::vector<double>>> zone_ms;
  // With `zones`: each `load.` zone's ms summed over the run, timed frames or not (a level's load
  // and the frames its world's GPU half is built over), in the order they first opened.
  std::vector<std::pair<uint32_t, double>> load_zone_ms;
  // With `zones`: every timed frame's zones (name, ms) and its GPU span (NaN: none read), in the
  // order of the bench's frame times, so a slow frame can be told apart from the rest.
  std::vector<std::vector<std::pair<uint32_t, double>>> frame_zones;
  std::vector<double> frame_span;
  std::vector<uint64_t> frame_drawn;  // each one's number (world_frame): a reading finds it by this
  // Each of those frames' passes, by their place in the run's pass_ms (the GPU's dear frames).
  std::vector<std::vector<std::pair<size_t, double>>> frame_passes;
};

struct Rig {
  gl::Lab& lab;
  const cl::SearchPath& files;
  std::string name;
  ge::gpu::Device* device = nullptr;
  ge::gpu::Target* out = nullptr;
  uint32_t w = 0, h = 0;
  int64_t total = 0;
  std::string fog{};       // the `fog` command's words, given on every level (--fog)
  bool demo_clock = true;  // the effects live on the demo's own time (--clock)
  int stride = 1;          // draw every stride-th of the demo's frames (--stride, the price's runs)
  // The demo's game (the one whose folder --game names): its recordings, maps and models.
  const cl::GameAdapter* game = &cl::home_adapter();
};

bool play(Rig& rig, const shooters_edge::look::Picture& asked, bool no_hud, bool shots, Played& p) {
  gl::Lab& lab = rig.lab;
  shooters_edge::look::Picture picture = asked;  // the world reads it every frame
  // A level starts in its map's own fog, so a typed one is given again once its world stands.
  const auto type_fog = [&] {
    if (rig.fog.empty()) return;
    picture.fog = rig.fog;
    ++picture.fog_serial;
  };
  std::string error;
  if (!cl::timedemo_start(rig.files, rig.name, p.bench, error, *rig.game)) {
    lab.fail(error, "Name a demo the packs hold (--demo=demo1). Skill: shooter.");
    return false;
  }
  cl::Timedemo& bench = p.bench;
  cl::WorldDrawPtr world;
  size_t world_models = 0;  // the model list's length the world was made with
  cl::FxFrame fx;
  cl::FxState fx_state;  // the demo's effects as they live, as the window
  cl::DemoFx demo_fx;
  fx_state.on = cl::fx_switches(picture);
  ge::particles::Book book;  // the game's files' effects, as the window reads them
  std::vector<std::string> faults;
  cl::load_effects(rig.files, book, faults);
  for (const std::string& f : faults)
    rig.lab.fail("particles: " + f, "Fix the file. Skill: render.");
  fx_state.book = &book;
  p.scripted = static_cast<int64_t>(book.effects.size());
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> pal = cl::find_file(rig.files, "gfx/palette.lmp", store);
    fx_state.palette.assign(pal.begin(), pal.end());
  }
  std::unique_ptr<cl::LoadedMap> map;
  se::Hud hud = se::make_hud();
  se::HudArt art = se::free_art();
  art.finish();
  const int64_t total = rig.total;
  const int64_t picks[3] = {std::min<int64_t>(total - 1, cl::kSkipAfterLevel + 1), total / 2,
                            total - 1};
  const char* ids[3] = {"start", "middle", "end"};
  int shot = shots ? 0 : 3;
  int64_t blast_at = -1;  // the frame the `blast` picture is taken (-1: no blast seen yet)
  const uint32_t w = rig.w, h = rig.h;
  ge::gpu::Device* device = rig.device;
  const uint64_t first_ns = now_ns();
  double demo_s = 0, last_s = -1;  // the demo's time played, on over its levels
  // At most one frame in flight, as the window keeps it (client/window/main.cpp): the frame before
  // this one is waited for after this one is submitted, so the CPU's part overlaps the GPU's.
  wgpu::Future in_flight{};
  const auto settle = [&] {
    if (device && in_flight.id != 0) ge::gpu::wait(*device, in_flight);
    in_flight = {};
  };
  std::vector<ge::prof::ZoneTotal> rows;
  if (p.zones) {
    ge::prof::start(4096);
    rows.reserve(64);
  }
  for (;;) {
    cl::TimedemoStep st;
    {
      GE_ZONE("demo.step");
      st = cl::timedemo_step(bench, error);
    }
    if (st == cl::TimedemoStep::end) break;
    if (st == cl::TimedemoStep::error) {
      p.stop = error;
      break;
    }
    if (st == cl::TimedemoStep::new_level) {
      settle();
      if (world) p.upscaler_ms += cl::take_upscaler_ms(*world);
      demo_fx = {};
      fx_state.explosions_seen = fx_state.effects_seen = 0;
      const uint64_t load_ns = now_ns();
      map = cl::load_named_map(rig.files, bench.demo.state.map, error);
      if (!map) {
        p.stop = "the demo's map " + bench.demo.state.map + ": " + error;
        break;
      }
      const uint64_t world_ns = now_ns();
      p.load_map_ms += static_cast<double>(world_ns - load_ns) * 1e-6;
      if (device) {
        world.reset();
        // The level read ahead: its world made with the model list the level ends with.
        const std::vector<std::string> ahead = cl::level_models_ahead(bench.demo);
        world = cl::create_world_draw(*device, rig.files, *map, w, h,
                                      wgpu::TextureFormat::RGBA8Unorm, picture, {}, error,
                                      {ahead, {}, cl::demo_vweps(bench.demo.state)}, *rig.game);
        world_models = ahead.size();
        p.load_world_ms += static_cast<double>(now_ns() - world_ns) * 1e-6;
        if (!world) {
          lab.fail(error, "Read the gpu: lines above. Skill: render.");
          return false;
        }
        type_fog();
      }
    }
    // A client recording's model list may grow after its level started: the window's rule (the
    // models read again in the world, the map kept; the world made again only where it cannot).
    if (device && world && map && bench.demo.state.models.size() > world_models) {
      settle();
      const cl::ModelLoad load{bench.demo.state.models, {}, cl::demo_vweps(bench.demo.state)};
      std::string grow_error;
      if (!cl::remake_world_models(*device, *world, rig.files, load, grow_error, *rig.game)) {
        world.reset();
        world =
            cl::create_world_draw(*device, rig.files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                                  picture, {}, error, load, *rig.game);
        if (!world) {
          lab.fail(error, "Read the gpu: lines above. Skill: render.");
          return false;
        }
        type_fog();
      }
      world_models = bench.demo.state.models.size();
    }
    for (const cl::DemoEffect& e : bench.demo.state.effects)
      (e.kind == cl::DemoEffectKind::explosion ? p.explosions : p.effects)++;
    // The time the effects live by: the demo's own, so a blast is over in as many of the demo's
    // frames as in the game; or the wall clock's, on which a fast run piles up the blasts of
    // seconds of play.
    double t = static_cast<double>(now_ns() - first_ns) * 1e-9, dt = 1.0 / 72;
    if (rig.demo_clock) {
      dt = last_s < 0 ? 0 : std::clamp(bench.time - last_s, 0.0, 0.25);
      last_s = bench.time;
      t = demo_s += dt;
    }
    if (device && world) {
      ge::render::FrameView view =
          cl::demo_view(bench.demo.state, ge::camera::FirstPersonRow{}.fov_y, t);
      view.frame = static_cast<uint64_t>(p.frames);
      ge::ui::DrawList overlay;
      overlay.begin(static_cast<int>(w), static_cast<int>(h));
      if (!no_hud) {
        GE_ZONE("hud");
        se::fill_hud(hud, cl::demo_status(bench.demo.state, t), art);
        hud.layout.draw(overlay,
                        hud.layout.frame(static_cast<int>(w), static_cast<int>(h), se::hud_style()),
                        se::hud_style());
      }
      {
        GE_ZONE("placed");  // the players, entities and effects, as the window
        fx_state.models = &cl::world_models(*world);
        const size_t had = demo_fx.explosions.size();
        cl::demo_fx_step(bench.demo.state, demo_fx, map.get(), view, fx_state, t, dt, fx);
        // The first explosion in front of the eye: its picture a few frames into its burst.
        for (size_t k = had; blast_at < 0 && k < demo_fx.explosions.size(); k++)
          if (in_front(bench.demo.state, demo_fx.explosions[k])) blast_at = p.frames + kBlastLag;
      }
      // A frame between the stride's is stepped, never drawn nor timed; a picture's is drawn.
      const bool pictured =
          shots && ((shot < 3 && p.frames == picks[shot]) || p.frames == blast_at);
      const bool drawn = pictured || rig.stride <= 1 || p.frames % rig.stride == 0;
      if (!drawn) bench.skip = std::max(bench.skip, 1);
      if (drawn) {
        cl::draw_world(*device, *world, view, fx, nullptr, 0, overlay, rig.out->view);
        // A picture's frame waits for its read back, which a window never does: not timed.
        if (pictured) bench.skip = std::max(bench.skip, 1);
        if (bench.skip == 0) {
          const size_t had_spans = bench.passes.span_ms.size();
          std::vector<size_t> had_ms;
          had_ms.reserve(bench.passes.pass_ms.size());
          for (const auto& [pass, ms] : bench.passes.pass_ms) had_ms.push_back(ms.size());
          const uint64_t had_frame = bench.passes.timed_frame;
          cl::record_span(*world, bench.passes);
          if (p.zones) {
            p.frame_drawn.push_back(cl::world_frame(*world));
            p.frame_span.push_back(std::nan(""));
            p.frame_passes.emplace_back();
          }
          // The reading goes to the frame it is of, a few back.
          const uint64_t of = bench.passes.timed_frame;
          const auto at = std::lower_bound(p.frame_drawn.begin(), p.frame_drawn.end(), of);
          if (of != had_frame && at != p.frame_drawn.end() && *at == of) {
            const auto k = static_cast<size_t>(at - p.frame_drawn.begin());
            if (bench.passes.span_ms.size() > had_spans)
              p.frame_span[k] = bench.passes.span_ms.back();
            for (size_t i = 0; i < bench.passes.pass_ms.size(); i++) {
              const std::vector<double>& ms = bench.passes.pass_ms[i].second;
              if (ms.size() > (i < had_ms.size() ? had_ms[i] : 0))
                p.frame_passes[k].emplace_back(i, ms.back());
            }
          }
        }
        if (shots && p.frames == blast_at) {
          settle();
          const ge::gpu::Image img = ge::gpu::read_now(*device, *rig.out);
          lab.shot({"blast",
                    "A BLAST IN A PLAYED DEMO",
                    "The first explosion the demo sends in front of the recorded eye, " +
                        std::to_string(kBlastLag) +
                        " frames into its burst: the temporary entity the recording carries, drawn "
                        "by the effects a game played here draws.",
                    "the fireball and its light on the walls and floor where the rocket ended; "
                    "the rocket's trail before it",
                    {{"demo", bench.name}, {"frame", std::to_string(p.frames)}}},
                   gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
                   gl::Det::measured);
          p.blast_frame = p.frames;
        }
        if (shot < 3 && p.frames == picks[shot]) {
          settle();
          const ge::gpu::Image img = ge::gpu::read_now(*device, *rig.out);
          lab.shot({ids[shot],
                    "DEMO FRAME " + std::to_string(p.frames) + " OF " + std::to_string(total),
                    "The benchmark's frame " + std::to_string(p.frames) + " of " + bench.name +
                        " on " + bench.demo.state.map +
                        ", drawn by the window's world frame and "
                        "HUD from the demo's eye.",
                    "the map from the recorded eye, the other players where the demo has them, the "
                    "HUD's "
                    "stats from the demo",
                    {{"demo", bench.name}, {"size", lab.arg("size")}}},
                   gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
                   gl::Det::measured);
          shot++;
        } else {
          const wgpu::Future done = device->queue.OnSubmittedWorkDone(
              wgpu::CallbackMode::WaitAnyOnly, [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {});
          GE_ZONE("gpu.wait");
          settle();
          in_flight = done;
        }
      }
    } else if (!device && shot < 3 && p.frames == picks[shot]) {
      ls::placeholders(lab, {ids[shot++]});
    }
    // The frame's zones, kept when it is timed (the frames a level's load holds back are not).
    if (p.zones) {
      ge::prof::totals(ge::prof::spans(), rows);
      for (const ge::prof::ZoneTotal& z : rows) {
        // The sky's own stages (render/sky.cpp) run inside load.frame.sky: kept beside it.
        const std::string_view name = ge::prof::zone_name(z.name);
        if (!name.starts_with("load.") && !name.starts_with("sky.")) continue;
        auto at = std::find_if(p.load_zone_ms.begin(), p.load_zone_ms.end(),
                               [&](const auto& e) { return e.first == z.name; });
        if (at == p.load_zone_ms.end())
          at = p.load_zone_ms.insert(p.load_zone_ms.end(), {z.name, 0});
        at->second += static_cast<double>(z.incl_ns) * 1e-6;
      }
      if (bench.skip == 0) {
        p.frame_zones.emplace_back();
        for (const ge::prof::ZoneTotal& z : rows)
          p.frame_zones.back().emplace_back(z.name, static_cast<double>(z.incl_ns) * 1e-6);
        for (const ge::prof::ZoneTotal& z : rows) {
          auto at = std::find_if(p.zone_ms.begin(), p.zone_ms.end(),
                                 [&](const auto& e) { return e.first == z.name; });
          if (at == p.zone_ms.end()) at = p.zone_ms.insert(p.zone_ms.end(), {z.name, {}});
          at->second.push_back(static_cast<double>(z.incl_ns) * 1e-6);
        }
      }
      ge::prof::clear();
    }
    cl::timedemo_mark(bench, now_ns());
    p.frames++;
  }
  settle();
  if (world) p.upscaler_ms += cl::take_upscaler_ms(*world);
  if (p.zones) ge::prof::stop();
  return true;
}

// What ran past its usual in one frame, the furthest first ("world +1.2, hud +0.4"): `over` holds
// each thing's ms past it and its name.
std::string over_line(std::vector<std::pair<double, std::string_view>>& over, size_t most) {
  std::sort(over.rbegin(), over.rend());
  std::string line;
  for (size_t j = 0; j < over.size() && j < most; j++)
    line.append(j ? ", " : "").append(over[j].second).append(" +").append(fixed(over[j].first, 1));
  return line.empty() ? "-" : line;
}

// The zones of frame `i` more than `least` ms past their medians. A zone's median is over the whole
// run: work done on fewer than half the frames (a skin read once) usually costs nothing.
std::string zones_over(const Played& p, size_t i, double least, size_t most) {
  std::vector<std::pair<double, std::string_view>> over;
  for (const auto& [zone, ms] : p.frame_zones[i]) {
    double usual = 0;
    for (const auto& [z, all] : p.zone_ms)
      if (z == zone && all.size() * 2 >= p.frame_zones.size()) usual = cl::median_of(all);
    if (ms - usual > least) over.emplace_back(ms - usual, ge::prof::zone_name(zone));
  }
  return over_line(over, most);
}

// The GPU's passes of frame `i`, the same way.
std::string passes_over(const Played& p, size_t i, double least, size_t most) {
  std::vector<std::pair<double, std::string_view>> over;
  for (const auto& [pass, ms] : p.frame_passes[i]) {
    const auto& [name, all] = p.bench.passes.pass_ms[pass];
    const double usual = all.size() * 2 < p.bench.passes.span_ms.size() ? 0 : cl::median_of(all);
    if (ms - usual > least) over.emplace_back(ms - usual, name);
  }
  return over_line(over, most);
}

// The GPU's span of timed frame `i`: "-" where its times skipped the frame, and for every frame of
// a run with no GPU, which keeps no spans at all.
std::string span_text(const Played& p, size_t i) {
  return i >= p.frame_span.size() || std::isnan(p.frame_span[i]) ? "-" : fixed(p.frame_span[i], 1);
}

// THE SLOW FRAMES: every timed frame over twice the median, counted, and the dearest of them with
// the GPU's own span of it beside it (none where the GPU's times skipped it) and the zones that ran
// longest past their own medians: a frame slow on the CPU names its zone, one slow on the GPU shows
// a long span with no zone past its usual.
void slow_frames(gl::Lab& lab, const Played& p, const std::vector<double>& frame_s, double p50_ms) {
  if (p.frame_zones.size() != frame_s.size() || frame_s.empty()) return;
  std::vector<size_t> slow;
  for (size_t i = 0; i < frame_s.size(); i++)
    if (frame_s[i] * 1e3 > 2 * p50_ms) slow.push_back(i);
  const double share = static_cast<double>(slow.size()) / static_cast<double>(frame_s.size());
  lab.metric("frame.slow-share", share, "fraction", gl::Det::measured);
  std::vector<double> spans;
  for (const double v : p.frame_span)
    if (!std::isnan(v)) spans.push_back(v);
  std::sort(spans.begin(), spans.end());
  if (!spans.empty()) {
    lab.metric("gpu.span.p95", spans[spans.size() * 95 / 100], "ms", gl::Det::measured);
    lab.metric("gpu.span.max", spans.back(), "ms", gl::Det::measured);
  }
  std::sort(slow.begin(), slow.end(), [&](size_t a, size_t b) { return frame_s[a] > frame_s[b]; });
  gl::LabTable t{"the slow frames (over twice the median), the dearest first",
                 {"frame", "ms", "GPU span (ms)", "zones past their median (ms over)"},
                 {}};
  for (size_t k = 0; k < slow.size() && k < 24; k++)
    t.rows.push_back({std::to_string(slow[k]), fixed(frame_s[slow[k]] * 1e3, 1),
                      span_text(p, slow[k]), zones_over(p, slow[k], 0.5, 4)});
  lab.note("slow frames: " + std::to_string(slow.size()) + " of " + std::to_string(frame_s.size()) +
           " over twice the median (" + fixed(2 * p50_ms, 1) + " ms)");
  lab.table(t, gl::Det::measured);
}

// THE FRAMES ASKED FOR (`--frames=211,227`), each between its neighbours: a hitch too small for the
// slow frames' table, or one frame of two runs told apart.
void asked_frames(gl::Lab& lab, const Played& p, const std::vector<double>& frame_s) {
  if (p.frame_zones.size() != frame_s.size() || p.frame_passes.size() != frame_s.size()) return;
  gl::LabTable t{"the frames asked for (--frames)",
                 {"frame", "ms", "GPU span (ms)", "zones past their median (ms over)",
                  "passes past their median (ms over)"},
                 {}};
  std::vector<size_t> rows;
  for (const double asked : lab.arg_nums("frames")) {
    const auto f = size_t(std::max(asked, 0.0));
    for (size_t i = f - std::min<size_t>(f, 2); i <= f + 2 && i < frame_s.size(); i++)
      rows.push_back(i);
  }
  std::sort(rows.begin(), rows.end());
  rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
  for (const size_t i : rows)
    t.rows.push_back({std::to_string(i), fixed(frame_s[i] * 1e3, 2), span_text(p, i),
                      zones_over(p, i, 0.05, 8), passes_over(p, i, 0.05, 6)});
  if (!t.rows.empty()) lab.table(t, gl::Det::measured);
}

// THE GPU'S DEAR FRAMES: the longest spans of the run, each with the passes that ran furthest past
// their own medians, so a hitch the GPU made names its pass. The passes are the slow frame's own
// (FrameStats::timed), and its number is the slow frames table's.
void dear_spans(gl::Lab& lab, const Played& p) {
  std::vector<size_t> order;
  for (size_t i = 0; i < p.frame_span.size(); i++)
    if (!std::isnan(p.frame_span[i])) order.push_back(i);
  if (order.empty() || p.frame_passes.size() != p.frame_span.size()) return;
  std::sort(order.begin(), order.end(),
            [&](size_t a, size_t b) { return p.frame_span[a] > p.frame_span[b]; });
  gl::LabTable t{"the GPU's dearest frames",
                 {"frame", "GPU span (ms)", "passes past their median (ms over)"},
                 {}};
  for (size_t k = 0; k < order.size() && k < 16; k++)
    t.rows.push_back({std::to_string(order[k]), fixed(p.frame_span[order[k]], 1),
                      passes_over(p, order[k], 0.1, 5)});
  lab.table(t, gl::Det::measured);
}

// A run's timed frames in ms.
std::vector<double> ms_of(const std::vector<double>& frame_s) {
  std::vector<double> ms;
  ms.reserve(frame_s.size());
  for (const double f : frame_s) ms.push_back(f * 1e3);
  return ms;
}

// A run's world passes (every pass named "bsp" or "bsp.*"), each its mean over the run's spans,
// as "bsp 1.80, bsp.shadows 0.27": a priced row says which of them its switch made cheaper.
std::string world_passes(const Played& p) {
  std::string line;
  const double spans = static_cast<double>(p.bench.passes.span_ms.size());
  if (spans == 0) return line;
  for (const auto& [pass, ms] : p.bench.passes.pass_ms) {
    if (pass != "bsp" && pass.rfind("bsp.", 0) != 0) continue;
    double sum = 0;
    for (const double m : ms) sum += m;
    if (sum / spans < 0.01) continue;
    line += (line.empty() ? "" : ", ") + pass + " " + fixed(sum / spans, 3);
  }
  return line;
}

cl::PriceRun price_run(const std::string& name, const Played& p) {
  const std::vector<double> ms = ms_of(p.bench.frame_s);
  return {name, cl::median_of(ms),
          p.bench.passes.span_ms.empty() ? std::nan("") : cl::median_of(p.bench.passes.span_ms)};
}

void run(gl::Lab& lab) {
  // As the window does at its start (client/window/main.cpp): the renderer's CPU tables baked on
  // their own thread, so the level's load is timed as a player meets it.
  ge::render::start_bakes();
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  const std::string basedir = lab.arg("basedir");
  const std::string name = lab.arg("demo");
  const bool stops = lab.arg("price-stops") == "1" || !lab.arg("price-cvars").empty();
  const bool price = lab.arg("price") == "1" || stops;
  std::string error;
  shooters_edge::look::Picture picture;  // the world reads it every frame
  if (!lab.arg("look").empty()) picture.classic = std::string_view(lab.arg("look")) == "classic";
  {
    // The runner's --cvars ("r_scale 0.75"), on every run: the timed one, its pictures and each
    // priced row's base. A level of the quality preset too ("r_quality 0; r_scale 1": the classic
    // look as the game first looked, at the window's size).
    ge::console::Console con;
    shooters_edge::look::add_picture_cvars(con, picture);
    shooters_edge::menu::add_quality(con);
    con.execute(lab.cvars());
    for (const auto& p : con.problems()) lab.note("--cvars: " + p.what);
  }
  cl::SearchPath files;
  if (basedir.empty()) {
#if !SE_BUILT_Q1
    // The fixture is Quake's map and recording: a build without Quake times a built game's own
    // demo, from its packs, or nothing.
    lab.note(
        "this build has no Quake (SE_GAMES), whose recording the fixture is: nothing timed; "
        "pass --basedir and --game for a built game's demo");
    return;
#else
    std::vector<uint8_t> pak;
    if (!shooters_edge::labs::timedemo_fixture_pack(lab.arg("format"), pak, error) ||
        !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail(error, "Read the reason above. Skill: shooter.");
      return;
    }
#endif
  } else if (!cl::open_game_dir(basedir, lab.arg("game"), files, error)) {
    lab.fail(error, "Pass --basedir=<the folder that holds the game folder>. Skill: shooter.");
    return;
  }
  if (lab.arg("particles") == "sample") {
    std::vector<uint8_t> pak;
    const std::string_view text = kSampleEffects;
    if (!ge::vfs::write_pak(
            {{"particles/sample.fx", std::vector<uint8_t>(text.begin(), text.end())}}, &pak,
            &error) ||
        !cl::add_archive(files, "particles.pak", std::move(pak), error)) {
      lab.fail(error, "Read the reason above. Skill: shooter.");
      return;
    }
  } else if (!lab.arg("particles").empty()) {
    lab.fail("--particles=" + lab.arg("particles") + " is not one the lab knows",
             "Pass --particles=sample, or leave it out. Skill: shooter.");
    return;
  }
  if (!shooters_edge::labs::stage_asked(lab, files)) return;
  // The game whose base folder --game names plays the demo (Quake II's baseq2 its own recordings);
  // any other folder, the home game.
  const cl::GameAdapter* game = &cl::home_adapter();
  for (const shooters_edge::profiles::GameProfile& g : shooters_edge::profiles::kGameProfiles)
    if (!lab.arg("game").empty() &&
        shooters_edge::profiles::content_of(g).base_dir == lab.arg("game"))
      game = &cl::adapter_of(g);
  {
    cl::Timedemo probe;
    if (!cl::timedemo_start(files, name, probe, error, *game)) {
      lab.fail(error, "Name a demo the packs hold (--demo=demo1). Skill: shooter.");
      return;
    }
    lab.note("demo: " + probe.found);
  }

  auto device = ge::gpu::create_device({.label = "se-timedemo", .validation = 0});
  if (!device && ls::gpu_required()) {
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  }
  if (device) lab.note("adapter: " + ge::gpu::adapter_line(*device));
  ge::gpu::Target out;
  if (device) out = ge::gpu::create_target(*device, "se-timedemo.final", w, h);

  // First count the frames (no drawing), so the pictures can be taken at the start, the middle
  // and the end of the same run.
  int64_t total = 0;
  int levels = 0;
  {
    cl::Timedemo count;
    cl::timedemo_start(files, name, count, error, *game);
    for (cl::TimedemoStep st; (st = cl::timedemo_step(count, error)) == cl::TimedemoStep::frame ||
                              st == cl::TimedemoStep::new_level;) {
      total++;
      if (st == cl::TimedemoStep::new_level) levels++;
    }
  }
  Rig rig{lab, files, name, device ? device.get() : nullptr, &out, w, h, total};
  rig.game = game;
  rig.demo_clock = lab.arg("clock") != "wall";
  if (!lab.arg("fog").empty()) {
    ge::bsp::MapFog typed;
    if (!ge::bsp::parse_fog(lab.arg("fog"), &typed)) {
      lab.fail("--fog=" + lab.arg("fog") + " is no fog",
               "Give a density and a colour: --fog=\"0.03 0.4 0.4 0.45\". Skill: bsp.");
      return;
    }
    rig.fog = ge::bsp::fog_words(typed);
  }
  Played base;
  base.zones = true;
  rig.stride = std::max(1, static_cast<int>(lab.arg_num("stride")));
  if (!play(rig, picture, false, true, base)) return;
  if (!base.stop.empty()) lab.fail(base.stop, "Read the reason above. Skill: shooter.");
  const cl::Timedemo& bench = base.bench;

  const cl::BenchStats s = cl::bench_stats(bench.frame_s);
  const std::string setup =
      std::to_string(w) + "x" + std::to_string(h) + ", offscreen" +
      (device ? ", " + device->report.name + " on " + device->report.backend : ", no GPU");
  for (const std::string& line : cl::bench_report(bench.name, setup, s)) lab.note(line);
  lab.note(cl::span_report(bench.passes));
  for (const std::string& line : cl::pass_report(bench.passes, bench.passes.span_ms.size()))
    lab.note(line);
  if (base.upscaler_ms > 0 && base.frames > 0) {
    const double ms = base.upscaler_ms / static_cast<double>(base.frames);
    lab.note("the upscaler's own device: " + fixed(ms, 2) +
             " ms of the GPU a frame, beside the passes above");
    lab.metric("gpu.upscaler", ms, "ms", gl::Det::measured);
  }
  for (const auto& [pass, ms] : bench.passes.pass_ms) {
    if (bench.passes.span_ms.empty()) break;
    double sum = 0;
    for (const double m : ms) sum += m;
    lab.metric("gpu.pass." + pass, sum / static_cast<double>(bench.passes.span_ms.size()), "ms",
               gl::Det::measured);
  }
  // Where the CPU's part of a frame goes: each zone's median a timed frame (nested zones inside
  // their parent's), the frame's own median beside them.
  {
    std::string line = "cpu by zone, medians (ms): frame " + fixed(s.p50_ms, 3);
    for (const auto& [zone, ms] : base.zone_ms) {
      const double m = cl::median_of(ms);
      line += "; " + std::string(ge::prof::zone_name(zone)) + " " + fixed(m, 3);
      lab.metric("cpu." + std::string(ge::prof::zone_name(zone)), m, "ms", gl::Det::measured);
    }
    lab.note(line);
    // And their means: work done on some frames only (a torn body's pieces, a blast) has a median
    // of nothing.
    std::string means = "cpu by zone, means (ms)";
    for (const auto& [zone, ms] : base.zone_ms) {
      const double sum = std::accumulate(ms.begin(), ms.end(), 0.0);
      means += "; " + std::string(ge::prof::zone_name(zone)) + " " +
               fixed(sum / static_cast<double>(std::max<size_t>(ms.size(), 1)), 3);
    }
    lab.note(means);
  }
  // Where a level's load goes: each `load.` (and `sky.`) zone's ms over the run (nested zones
  // inside their parent's), so a load's cost reads by stage beside load.map and load.world.
  if (!base.load_zone_ms.empty()) {
    std::string line = "load by zone (ms, the run's levels)";
    for (const auto& [zone, ms] : base.load_zone_ms) {
      line += "; " + std::string(ge::prof::zone_name(zone)) + " " + fixed(ms, 2);
      lab.metric("cpu." + std::string(ge::prof::zone_name(zone)) + ".sum", ms, "ms",
                 gl::Det::measured);
    }
    lab.note(line);
  }
  slow_frames(lab, base, bench.frame_s, s.p50_ms);
  asked_frames(lab, base, bench.frame_s);
  dear_spans(lab, base);
  lab.metric("demo.frames", static_cast<double>(base.frames), "count");
  lab.metric("demo.levels", levels, "count");
  lab.metric("demo.explosions", static_cast<double>(base.explosions), "count");
  lab.metric("demo.effects", static_cast<double>(base.effects), "count");
  lab.metric("particles.effects", static_cast<double>(base.scripted), "count");
  if (rig.stride > 1)
    lab.note("  with --stride=" + std::to_string(rig.stride) +
             " the GPU catches up in the frames that are stepped, not timed: read the GPU span and "
             "the CPU zones; the fps is not a played demo's (--stride=1 gives that)");
  lab.metric("fps.average", s.avg_fps, "fps", gl::Det::measured);
  lab.metric("fps.max", s.max_fps, "fps", gl::Det::measured);
  lab.metric("fps.min", s.min_fps, "fps", gl::Det::measured);
  lab.metric("fps.low-1pct", s.low1_fps, "fps", gl::Det::measured);
  lab.metric("fps.low-0.1pct", s.low01_fps, "fps", gl::Det::measured);
  lab.metric("load.map", base.load_map_ms, "ms", gl::Det::measured);
  lab.metric("load.world", base.load_world_ms, "ms", gl::Det::measured);
  lab.metric("frame.p50", s.p50_ms, "ms", gl::Det::measured);
  lab.metric("frame.p99", s.p99_ms, "ms", gl::Det::measured);
  if (!bench.passes.span_ms.empty())
    lab.metric("gpu.span.p50", cl::median_of(bench.passes.span_ms), "ms", gl::Det::measured);

  gl::LineChart lc;
  lc.frame = {"frame time of every timed frame, " + bench.name, setup, "frame", "frame time (ms)"};
  gl::Trace tr{"frame time", {}, {}};
  for (size_t i = 0; i < bench.frame_s.size(); i++) {
    tr.x.push_back(static_cast<double>(i));
    tr.y.push_back(bench.frame_s[i] * 1e3);
  }
  lc.traces.push_back(std::move(tr));
  if (!bench.passes.span_ms.empty()) {
    gl::Trace sp{"GPU span", {}, {}};
    for (size_t i = 0; i < bench.passes.span_ms.size(); i++) {
      sp.x.push_back(static_cast<double>(i));
      sp.y.push_back(bench.passes.span_ms[i]);
    }
    lc.traces.push_back(std::move(sp));
  }
  lc.rules = {s.p50_ms, s.p99_ms};
  const gl::Chart ch = gl::line_chart(lc);
  lab.note(gl::chart_text(ch, 4));
  lab.shot({"frame-times",
            "FRAME TIMES: " + bench.name,
            "Every timed frame's length in milliseconds, in the order drawn, and its GPU span "
            "where the GPU has timestamp queries; the dashed rules are the median (" +
                fixed(s.p50_ms, 2) + " ms) and the 99th percentile (" + fixed(s.p99_ms, 2) +
                " ms). Average " + fixed(s.avg_fps, 1) + " fps, 1% low " + fixed(s.low1_fps, 1) +
                " fps.",
            "a flat line near the median; spikes are the frames the 1% low is made of",
            {{"demo", bench.name}, {"size", lab.arg("size")}}},
           gl::to_picture(ch.plot), gl::Det::measured);

  // THE PRICE: the demo again with each drawn switch off in turn, each between two all-on runs.
  if (price && device) {
    rig.stride = std::max(1, static_cast<int>(lab.arg_num("price-stride")));
    // With a stride the first all-on run is played again at it, so every run beside a price
    // draws the same frames.
    Played first;
    if (rig.stride > 1 && !play(rig, picture, false, false, first)) return;
    const Played& start = rig.stride > 1 ? first : base;
    std::vector<cl::PriceRun> bases{price_run("", start)}, off;
    std::vector<std::vector<double>> frames_of;                // each switched-off run's frames, ms
    std::vector<double> base_ms = ms_of(start.bench.frame_s);  // every all-on run's frames, ms
    const auto row = [&](const std::string& label, const shooters_edge::look::Picture& pic,
                         bool no_hud) {
      Played p;
      if (!play(rig, pic, no_hud, false, p)) return false;
      off.push_back(price_run(label, p));
      frames_of.push_back(ms_of(p.bench.frame_s));
      Played again;
      if (!play(rig, picture, false, false, again)) return false;
      bases.push_back(price_run("", again));
      const std::vector<double> again_ms = ms_of(again.bench.frame_s);
      base_ms.insert(base_ms.end(), again_ms.begin(), again_ms.end());
      lab.note("price: " + label + (stops ? "" : " off") + ", median frame " +
               fixed(off.back().frame_p50_ms, 2) + " ms, everything on after it " +
               fixed(bases.back().frame_p50_ms, 2) + " ms");
      lab.note("price: " + label + " world passes " + world_passes(p) + "; everything on " +
               world_passes(again));
      return true;
    };
    // THE STOPS (--price-stops=1): each ladder row lowered alone from the top to each stop under
    // it, then the floor (every row off).
    if (lab.arg("price-stops") == "1") {
      namespace lk = shooters_edge::look;
      struct RowLevel {
        const char* id;
        bool ge::classic::Switches::*on;
        std::string lk::Picture::*level;
      };
      const RowLevel rows[] = {
          {"r_shadows_live", &ge::classic::Switches::shadows, &lk::Picture::shadows_quality},
          {"r_water", &ge::classic::Switches::water, &lk::Picture::water_quality},
          {"r_skies", &ge::classic::Switches::skies, &lk::Picture::skies_quality}};
      for (const RowLevel& rl : rows) {
        for (const lk::Stop st : {lk::Stop::off, lk::Stop::low, lk::Stop::medium}) {
          lk::Picture at = picture;
          at.ce.*rl.on = st != lk::Stop::off;
          if (st != lk::Stop::off) at.*rl.level = lk::stop_name(st);
          if (!row(std::string(rl.id) + " " + lk::stop_name(st), at, false)) return;
        }
      }
      lk::Picture floor = picture;
      floor.ce.shadows = floor.ce.water = floor.ce.skies = false;
      if (!row("every row off", floor, false)) return;
    }
    // ANY CVARS (--price-cvars="label=cvars|label=cvars"): each set run between all-on runs.
    for (std::string_view rest = lab.arg("price-cvars"); !rest.empty();) {
      const size_t bar = rest.find('|');
      const std::string_view item = rest.substr(0, bar);
      rest = bar == std::string_view::npos ? std::string_view{} : rest.substr(bar + 1);
      const size_t eq = item.find('=');
      const std::string label(item.substr(0, eq));
      shooters_edge::look::Picture at = picture;  // the runner's --cvars under the set's
      ge::console::Console con;
      shooters_edge::look::add_picture_cvars(con, at);
      shooters_edge::menu::add_quality(con);  // "q5=r_quality 5": a level of the quality preset
      con.execute(eq == std::string_view::npos ? item : item.substr(eq + 1));
      if (!row(label, at, false)) return;
    }
    for (const ge::classic::SwitchSpec& sw : ge::classic::switches()) {
      if (stops || !lab.arg("price-cvars").empty()) break;
      if (sw.group == "SOUND" || !(picture.ce.*sw.field)) continue;
      const std::string only = "," + lab.arg("price-only") + ",";
      if (only != ",," && only.find("," + std::string(sw.id) + ",") == std::string::npos) continue;
      shooters_edge::look::Picture without = picture;
      without.ce.*sw.field = false;
      if (!row(std::string(sw.id), without, false)) return;
    }
    if (!stops && lab.arg("price-only").empty() && !row("the HUD", picture, true)) return;
    const std::vector<cl::Price> saved = cl::prices(bases, off);
    for (const std::string& line : cl::price_report(bases, saved, stops ? "" : " off"))
      lab.note(line);
    // A strided run's drawn frame follows frames that drew nothing, so the GPU starts it idle and
    // its frame time holds the whole of its GPU work and any CPU work the steps between put off:
    // the frames' column is not a played frame's then, and the span's is the one to read.
    if (rig.stride > 1)
      lab.note("  price: with --price-stride=" + std::to_string(rig.stride) +
               " each drawn frame starts with the GPU idle, so read the savings by their span; "
               "the frame column is not a played frame's");
    for (const cl::Price& pr : saved) {
      std::string id = pr.name;  // "r_water low" is metric price.r_water.low
      std::replace(id.begin(), id.end(), ' ', '.');
      lab.metric("price." + id, pr.frame_ms, "ms", gl::Det::measured);
    }
    lab.metric("price.noise", cl::price_noise(bases), "ms", gl::Det::measured);
    // Every all-on run's frames as one box, then each switched-off run's, the most saved first.
    std::vector<gl::Sample> boxes{
        {"everything on (" + std::to_string(bases.size()) + " runs)", base_ms}};
    for (const cl::Price& pr : saved)
      for (size_t i = 0; i < off.size(); i++)
        if (off[i].name == pr.name)
          boxes.push_back(
              {pr.name + (stops ? "" : " off") + ", saves " + fixed(pr.frame_ms, 2), frames_of[i]});
    const gl::Chart pc = gl::box_chart({"frame time with each thing off, " + bench.name +
                                            ", vid_classic " + (picture.classic ? "1" : "0"),
                                        setup, "frame time (ms)", "run"},
                                       boxes);
    lab.note(gl::chart_text(pc, 4));
    lab.shot({"price",
              "THE PRICE: " + bench.name,
              "The whole demo played with each drawn switch off in turn (and once without the "
              "HUD), each run between two runs with everything on; each run's frames as a box, "
              "the most saved first, and its saving against the mean of the all-on runs either "
              "side of it. A saving under " +
                  fixed(cl::price_noise(bases), 2) +
                  " ms (the largest gap between neighbouring all-on runs) is noise.",
              "the rows whose saving clears the noise are what the look pays for",
              {{"demo", bench.name},
               {"size", lab.arg("size")},
               {"look", picture.classic ? "classic" : "modern"}}},
             gl::to_picture(pc.plot), gl::Det::measured);
  }
  if (device)
    ls::checked(lab, static_cast<int>(device->errors.load()),
                static_cast<int>(device->pipelines_after_load));
  else
    ls::checked(lab, 0, 0);
}

const gl::LabSpec kSpec{
    "se-timedemo",
    gl::LabKind::bench,
    "game:shooters_edge",
    "games/shooters_edge/client (the demo readers, the benchmark, the world's frame)",
    "shooter",
    "How fast does the window's frame play a demo back, and how even are its frames?",
    {{"size", "960,540", "the frame's width and height, px"},
     {"format", "single",
      "the written demo's format: single, client, multiview, or match (four players)"},
     {"basedir", "", "a folder holding a game folder: play its demo instead of the fixture"},
     {"game", ge::classic::content::kProfiles[0].base_dir.data(),
      "the game folder under --basedir"},
     {"demo", "demo1", "the demo to play, by name or path"},
     {"look", "",
      "the look for the run: classic (vid_classic 1) or modern (empty: the game's default)"},
     {"stride", "1",
      "draw and time every Nth of the demo's frames (the rest stepped; the pictures always drawn); "
      "past 1 the fps reads too high"},
     {"clock", "demo",
      "the time the effects live by: demo (as many on screen as in the game) or wall (a fast run "
      "piles them up)"},
     {"fog", "", "`density red green blue`: every level in this fog, as the `fog` command sets it"},
     {"particles", "",
      "sample: a mod's own blast and rocket trail as effect text over the game's (classic look)"},
     {"frames", "",
      "frames to list with their zones and passes, two either side of each (211,227): a small "
      "hitch, or one frame of two runs (--cvars) told apart"},
     {"price", "0",
      "1: play the demo again with each drawn classic-enhance switch off in turn (and without the "
      "HUD), each "
      "between two all-on runs, and chart what each saved off the whole frame"},
     {"price-only", "",
      "with --price=1: price only these switches by name (r_relief,r_parallax); empty: "
      "every drawn one"},
     {"price-stops", "0",
      "1: price the dear rows' stops instead: each of shadows, water and skies lowered alone to "
      "off, low and medium, then every row off, each between two all-on runs"},
     {"price-stride", "1",
      "with a price: draw only every Nth of the demo's frames in the priced runs (the rest "
      "stepped), so a long demo's whole set of switches fits in a sitting"},
     {"price-cvars", "",
      "label=cvars|label=cvars: price these sets of the picture's cvars instead (as the console "
      "takes them: \"water low=r_water_quality low|no mirror shadows=...\", or a quality level: "
      "\"q5=r_quality 5\"), each "
      "between two all-on runs"}},
    "--size=320,180 --stride=8",
    run,
};
GE_LAB(kSpec);

}  // namespace
