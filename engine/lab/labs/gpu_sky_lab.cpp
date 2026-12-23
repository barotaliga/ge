// LAB `sky`: THE SKY AT EVERY HOUR, as a player on the ground sees it: one place (46 N, 8 E) and
// one real date a scene, the sun, the moon and the stars where they stand on it, and a stack of
// cloud kinds (render/cloud_kinds.hpp) at their own heights. The scenes go round the day (noon,
// a low sun, sunset, dusk, the last blue light, a moonless night's Milky Way, a full moon's
// night, dawn) and through the cloud kinds that matter to a sky's look, with a range of far
// mountains on the horizon to give the eye a scale.
//
// Every still is drawn as a game draws it: `--settle` frames run a sixtieth of a second apart, so
// what is spread over frames has settled as it would have. `--bench=N` then times N frames of
// each scene at `--bench-width`, the whole frame's and pass by pass (the sky's tables, the sky,
// the clouds), waiting for each frame's work: the numbers a change of the sky is judged by. With
// `--land=none` the frame is the sky's alone (a software adapter puts off a pass's pixels into
// the next, so there only the whole frame's time says what the sky costs). `--film=<scene>` writes
// `--film-frames` frames of the scene as numbered pictures (`day` runs the clock round from
// midnight to midnight, any scene's name runs its own clouds at `--film-rate` seconds a frame),
// for ffmpeg to join.
//
// The digest holds where the sun and the moon stand in each scene (the CPU's, the same bits on
// every machine); the pictures and the times are the GPU's and measured.
//
// ge:summary Lab: the sky at every hour and under each stack of clouds, its cost by pass, films
// ge:keywords lab sky clouds hours dawn noon sunset dusk night stars milky-way moon film
// ge:keywords timelapse time-lapse sky-cost sky-bench airplanes contrails
// ge:skill render labs
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/moon.hpp"
#include "core/solar.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"
#include "render/aircraft.hpp"
#include "render/bloom.hpp"
#include "render/cloud_kinds.hpp"
#include "render/clouds.hpp"
#include "render/far_land.hpp"
#include "render/frame.hpp"
#include "render/night.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/sky_style.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace gc = ge::core;
namespace ls = ge::lab::liquid_scene;
using gl::Det;
constexpr double kDeg = gc::kPi / 180;
constexpr double kLatitude = 46, kLongitude = 8;

// A SCENE: the date, the sun's elevation it is seen at (degrees, true) rising or setting (or, with
// `hour` set, the clock's apparent solar hour), where the eye looks against the sun's azimuth, or
// with `true_heading` as a world heading (degrees), its pitch and lens, and the clouds.
struct Scene {  // NOLINT(clang-analyzer-optin.performance.Padding): fields in row order
  const char* id;
  const char* title;
  const char* look_for;
  double month, day;
  double sun_el;
  bool rising;
  double hour;     // < 0: found from the sun's elevation
  double heading;  // off the sun's azimuth, or a world heading
  bool true_heading;
  double pitch, fov;
  const char* clouds;
  double cover = -1;       // the first layer's cover; < 0: the middle of its kind's band
  bool at_moon = false;    // the heading and the pitch are off the moon's place
  int flights = 0;         // the airliners crossing (render/aircraft.hpp)
  bool at_flight = false;  // the heading and the pitch are off the nearest one's place
};
constexpr Scene kScenes[] = {
    {"noon", "FAIR DAY, NOON",
     "white heaps with grey flat bases at one height, ice streaks over "
     "them, a blue that deepens overhead",
     6, 20, 0, false, 12.5, 130, false, 17, 60, "cumulus+cirrus"},
    {"clear", "CLEAR, MID MORNING", "a smooth blue with no bands, paler to the horizon", 6, 20, 35,
     true, -1, 110, false, 20, 60, ""},
    {"heaps", "TOWERING HEAPS, AFTERNOON",
     "towers with cauliflower tops, lit side white, shaded "
     "side blue grey, distance by haze",
     7, 10, 28, false, -1, 75, false, 16, 55, "congestus"},
    {"low-sun", "LOW SUN INTO THE HEAPS",
     "rims burning toward the sun, gold on the tops, long "
     "depth",
     9, 20, 9, false, -1, 18, false, 12, 60, "cumulus+altocumulus+cirrus"},
    {"sunset", "SUNSET",
     "low cloud dark, high cloud still lit gold to pink, the sun's disc red "
     "and a little flat",
     9, 20, 0.8, false, -1, 8, false, 9, 60, "stratocumulus+altocumulus+cirrus", 0.35},
    {"dusk", "DUSK, THE SUN 4 DEG DOWN",
     "the highest ice pink over a violet to orange band, the "
     "low cloud a silhouette",
     9, 20, -4, false, -1, 12, false, 14, 65, "altocumulus+cirrus"},
    {"blue-hour", "THE LAST BLUE LIGHT, 9 DEG DOWN",
     "deep blue overhead, a thin warm band at the "
     "horizon, the first stars",
     9, 20, -9, false, -1, 15, false, 18, 65, "cirrus"},
    {"milky-way", "MOONLESS NIGHT, SOUTH",
     "the Milky Way's bright core with its dark lanes over "
     "the horizon, stars of many colours and sizes",
     7, 14, 0, false, 23.6, 188, true, 24, 70, ""},
    {"moonlit", "FULL MOON, BROKEN CLOUD",
     "cloud edges silver round the moon, a dark blue sky, "
     "only the bright stars",
     12, 23, 0, false, 23.0, 150, true, 48, 60, "stratocumulus+cirrus", 0.45},
    {"dawn", "DAWN, THE SUN 2 DEG DOWN", "the cloud's undersides lit from below, pink to gold", 10,
     15, -2, true, -1, -10, false, 13, 65, "altocumulus+cirrostratus"},
    {"mackerel", "RIPPLES AND STREAKS, OVERHEAD", "fine ripples in patches, no repeating tile", 5,
     15, 40, false, -1, 60, false, 62, 70, "cirrocumulus+cirrus"},
    {"storm", "A STORM'S TOWER", "one tower far taller than wide, its anvil spread at the top", 7,
     20, 20, false, -1, 100, false, 14, 60, "cumulonimbus"},
    {"overcast", "OVERCAST", "a grey lid with soft folds, darker where thick, no blue", 11, 5, 18,
     false, -1, 60, false, 22, 65, "stratus"},
    {"moonrise", "THE MOON BEHIND THIN CLOUD",
     "its seas and rays sharp, a corona in the cloud, its "
     "edge soft",
     12, 24, 0, false, 19.5, 0, false, 0, 7, "altocumulus", 0.45, true},
    {"sun-disc", "THE SUN AT THE HORIZON", "a flattened disc, redder at its foot", 9, 20, 2.2,
     false, -1, 0, false, 2.6, 7, ""},
    {"night-wide", "THE WHOLE NIGHT", "the constellations and the galaxy's arch over the land", 10,
     12, 0, false, 21.5, 210, true, 38, 100, ""},
    {"trails", "AIRLINERS OVER A CLEAR MORNING",
     "thin double threads behind each, old ones spread and "
     "torn, one or two crossing",
     5, 3, 22, true, -1, 100, false, -12, 70, "", -1, false, 9, true},
    {"trails-dusk", "TRAILS AFTER SUNSET",
     "trails still burning gold and pink over a darkening "
     "land",
     9, 20, -2.5, false, -1, 10, false, 16, 65, "", -1, false, 7},
    {"trails-night", "AN AIRLINER BY NIGHT", "red and white blinking lights among the stars", 10,
     12, 0, false, 21.5, 0, true, -4, 50, "", -1, false, 9, true},
    {"airliner", "AN AIRLINER THROUGH A GLASS",
     "swept wings and a tail, two threads starting behind it", 5, 3, 30, true, -1, 0, false, 0, 1.2,
     "", -1, false, 9, true},
    {"below", "LOOKING DOWN PAST THE HORIZON",
     "the ground's haze under a world's horizon; with --world=void --floating=1 the stars, the "
     "nebula and the planet go on below, with no line",
     6, 20, 30, true, -1, 60, false, -8, 75, ""},
};

struct Frame {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  gr::FrameHistory history;
  wgpu::BindGroupLayout layout;
  gr::FrameGroup frame;
  wgpu::BindGroup post_group;
  gr::Sky sky;
  gr::CloudPass clouds;
  gr::Bloom bloom;
  gr::Post post;
  gr::FarLand land;
  gr::SkyStyle world{};  // the kind of sky (render/sky_style.hpp)
  bool has_land = false;
  gr::FrameRecorder rec;
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
  uint64_t number = 0;
};

std::string fixed(double v, int places) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", places, v);
  return buf;
}

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size()) {
    const size_t comma = s.find(',', at);
    const size_t end = comma == std::string::npos ? s.size() : comma;
    if (end > at) out.push_back(s.substr(at, end - at));
    if (comma == std::string::npos) break;
    at = comma + 1;
  }
  return out;
}

const Scene* find_scene(const std::string& id) {
  for (const Scene& s : kScenes)
    if (id == s.id) return &s;
  return nullptr;
}

// Where the sun and the moon stand in a scene at `hour` (its apparent solar hour).
struct When {
  double jd = 0, hour = 0;
  gc::DatedSunPlace sun{};
  gc::MoonSky moon{};
};
When when_of(const Scene& s, double hour) {
  const double jd0 = gc::julian_day(2026, s.month, s.day);
  When w;
  w.hour = hour;
  w.sun = gc::sun_on_date(hour, kLatitude, kLongitude, jd0);
  w.jd = jd0 + gc::universal_hour_of(jd0, hour, kLongitude) / 24;
  w.moon = gc::moon_sky(w.jd, kLatitude, kLongitude);
  return w;
}
double hour_of(const Scene& s) {
  if (s.hour >= 0) return s.hour;
  const double jd0 = gc::julian_day(2026, s.month, s.day);
  return gc::hour_of_sun_on_date(s.sun_el * kDeg, s.rising, kLatitude, kLongitude, jd0)
      .value_or(12.0);
}

// The stack's layers, each kind at the middle of its bands (the first layer's cover the
// scene's), all under one wind that veers and freshens with height, `t` seconds on.
void lay_clouds(const Scene& s, const std::string& stack, double t, gr::FrameView& v) {
  const gr::CloudKind* kinds[gr::kCloudLayers] = {};
  int n = 0;
  gr::cloud_stack_named(stack, kinds, n);
  v.clouds.count = n;
  for (int i = 0; i < n; ++i) {
    const gr::CloudKind& k = *kinds[i];
    gr::CloudLayer& l = v.clouds.layers[i];
    const auto mid = [](const double b[2]) { return 0.5 * (b[0] + b[1]); };
    const double depth = mid(k.depth);
    l.base_m = mid(k.base);
    l.top_m = l.base_m + depth;
    gr::take_form(k, depth, l);
    l.cover = i == 0 && s.cover >= 0 ? s.cover : mid(k.cover);
    l.cell_m = mid(k.cell);
    l.warp = 1.0;
    const double speed = std::max(k.speed, 5 + l.base_m * 0.002);
    l.heading = (70 + 25 * i) * kDeg;
    l.drift_m = 9000.0 + 5300.0 * i + speed * t;
    l.evolve = 2.7 + 1.9 * i + t / k.life;
  }
}

constexpr double kMiddle[3] = {0, 0, 0};

gr::FrameView view_of(const Scene& s, const When& w, double heading, double t,
                      const std::string& stack) {
  gr::FrameView v;
  v.eye[1] = 12;
  v.altitude_m = 450;
  v.traffic.flights = s.flights;
  v.heading = heading;
  v.pitch = s.pitch * kDeg + (s.at_moon ? w.moon.elevation : 0);
  v.fov_y = 2 * gc::libm::atan(gc::libm::tan(s.fov * kDeg / 2) * 9 / 16);
  v.near_m = 0.1;
  v.time_s = t;
  if (s.at_flight) {  // the heading and the pitch are off the nearest airliner
    double best = 1e18;
    for (const gr::Flight& f : gr::flights_at(v.traffic, t, kMiddle)) {
      const double x = f.position[0] - v.eye[0], z = f.position[2] - v.eye[2];
      const double y = f.position[1] - v.altitude_m - v.eye[1], flat = std::sqrt(x * x + z * z);
      if (flat + 0.5 * y > best) continue;
      best = flat + 0.5 * y;
      v.heading = gc::libm::atan2(x, z) + s.heading * kDeg;
      v.pitch = gc::libm::atan2(y, flat) + s.pitch * kDeg;
    }
  }
  v.sun_elevation = w.sun.elevation;
  v.sun_azimuth = w.sun.azimuth;
  lay_clouds(s, stack, t, v);
  gr::set_night(v, gr::moon_of(w.moon), kLatitude, gc::sidereal_time(w.jd) + kLongitude);
  return v;
}

void draw(ge::gpu::Device& d, Frame& f, gr::FrameView v) {
  v.frame = f.number++;
  v.ridges = f.has_land ? 0.22 : 0;
  v.style = f.world;
  f.rec.begin_frame(d);
  gr::fill_uniforms(f.staged, v, f.w, f.h, &f.history);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::prepare_sky(f.sky, v);
  if (f.has_land) gr::prepare_far_land(d, f.land, v, 0);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(f.sky, f.pipelines, f.rec, e);
  gr::encode_far_land(f.land, f.pipelines, f.rec, e, f.targets, f.frame, true);
  gr::encode_sky(f.sky, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, v, f.staged);
  gr::encode_bloom(f.bloom, f.pipelines, f.rec, e, 0);
  gr::encode_post(f.post, f.pipelines, f.rec, e, f.frame, f.post_group, f.out.view);
  f.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
}

gl::Picture picture(ge::gpu::Device& d, Frame& f) {
  const ge::gpu::Image img = ge::gpu::read_now(d, f.out);
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

// The targets at a size, and what reads them.
void size_to(ge::gpu::Device& d, Frame& f, uint32_t w, uint32_t h) {
  f.w = w;
  f.h = h;
  f.targets = gr::create_targets(d, "sky-lab", w, h);
  gr::bind_cloud_targets(d, f.clouds, f.targets);
  const wgpu::TextureView inputs[2] = {f.targets.hdr_view, f.targets.hdr_view};
  gr::create_bloom_targets(d, f.bloom, w, h, inputs);
  f.post_group = gr::post_group(d, f.post, f.targets.hdr_view, f.bloom.view);
  f.out = ge::gpu::create_target(d, "sky-lab.final", w, h);
  f.history = {};
}

// Whether a pass is the sky's own.
bool is_sky(std::string_view name) {
  return name.starts_with("sky") || name.starts_with("clouds") || name.starts_with("air");
}

void run(gl::Lab& lab) {
  std::vector<const Scene*> scenes;
  for (const std::string& id : split(lab.arg("scenes"))) {
    if (id == "all") {
      for (const Scene& s : kScenes) scenes.push_back(&s);
    } else if (const Scene* s = find_scene(id)) {
      scenes.push_back(s);
    } else {
      std::string list;
      for (const Scene& k : kScenes) list += std::string(" ") + k.id;
      lab.fail("--scenes names no scene: " + id, "next: pick from" + list + ", or all.");
      return;
    }
  }
  const uint32_t w = static_cast<uint32_t>(std::max(64.0, lab.arg_num("width")));
  const uint32_t h = w * 9 / 16;
  const int settle = std::max(1, static_cast<int>(lab.arg_num("settle")));

  gl::LabTable table;
  table.title = "WHERE THE SUN AND THE MOON STAND";
  table.columns = {"scene", "hour", "sun deg", "moon deg", "moon lit", "clouds"};
  std::vector<When> whens;
  for (const Scene* s : scenes) {
    const When t = when_of(*s, hour_of(*s));
    whens.push_back(t);
    lab.metric(std::string(s->id) + ".sun", std::round(t.sun.elevation / kDeg * 100) / 100, "deg");
    lab.metric(std::string(s->id) + ".moon", std::round(t.moon.elevation / kDeg * 100) / 100,
               "deg");
    table.rows.push_back({s->id, fixed(t.hour, 2), fixed(t.sun.elevation / kDeg, 1),
                          fixed(t.moon.elevation / kDeg, 1), fixed(t.moon.lit, 2), s->clouds});
  }
  lab.table(table);

  auto device = ge::gpu::create_device({.label = "sky-lab", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    lab.note("No GPU adapter on this machine: no pictures.");
    for (const Scene* s : scenes) ls::placeholders(lab, {s->id});
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  Frame f;
  f.uniforms =
      gr::make_buffer(d, "sky-lab.uniforms", sizeof(gr::FrameUniforms), wgpu::BufferUsage::Uniform);
  f.layout = gr::frame_layout(d);
  gr::create_sky(d, f.pipelines, f.sky, f.uniforms, f.layout);
  gr::create_clouds(d, f.pipelines, f.clouds, f.layout);
  gr::create_far_land(d, f.pipelines, f.land, f.layout);
  gr::BloomSettings bs;
  bs.strength = 0.04;
  gr::create_bloom_pipelines(d, f.pipelines, f.bloom, bs);
  gr::PostSettings ps;
  ps.bloom = 0.04;
  gr::create_post(d, f.pipelines, f.post, f.layout, wgpu::TextureFormat::RGBA8Unorm, ps);
  if (!f.pipelines.finish(d)) {
    lab.fail("the sky's pipelines did not build",
             "Read the gpu: lines above (engine/render/sky.wgsl, clouds.wgsl). Skill: render.");
    return;
  }
  if (!gr::sky_style_named(lab.arg("world"), f.world)) {
    lab.fail("--world=" + std::string(lab.arg("world")) + " is no sky type",
             "next: give one of sky_types() in engine/render/sky_style.cpp, such as earth, dust or "
             "void.");
    return;
  }
  f.world.floating = lab.arg_num("floating");
  if (const gr::FarLandKind* k = gr::find_far_land(lab.arg("land"))) {
    gr::FarSite site;
    site.radius_m = 60;
    site.seed = 7;
    gr::set_far_land(d, f.land, *k, site, gr::build_far_land(*k, site, 640, 384));
    f.has_land = true;
  }
  ge::gpu::end_load(d);
  f.frame = gr::frame_group(d, f.layout, f.uniforms, f.sky);
  f.rec.init(d, "sky-lab.timer", 24);
  size_to(d, f, w, h);

  const std::string override_clouds = lab.arg("clouds");
  const double start = lab.arg_num("time");
  const auto heading_of = [](const Scene& s, const When& t) {
    if (s.at_moon) return t.moon.azimuth + s.heading * kDeg;
    return s.true_heading ? s.heading * kDeg : t.sun.azimuth + s.heading * kDeg;
  };
  const auto stack_of = [&](const Scene& s) {
    return override_clouds.empty() ? std::string(s.clouds) : override_clouds;
  };

  // THE STILLS.
  for (size_t i = 0; i < scenes.size() && !lab.arg_bool("no-stills"); ++i) {
    const Scene& s = *scenes[i];
    const When& t = whens[i];
    if (!lab.wants(s.id)) continue;
    f.history = {};
    for (int k = 0; k < settle; ++k)
      draw(d, f, view_of(s, t, heading_of(s, t), start + k / 60.0, stack_of(s)));
    gl::Shot shot{s.id,
                  s.title,
                  "46 N, 8 E on " + fixed(s.day, 0) + "/" + fixed(s.month, 0) + " at " +
                      fixed(t.hour, 1) + " h solar: the sun " + fixed(t.sun.elevation / kDeg, 1) +
                      " deg, the moon " + fixed(t.moon.elevation / kDeg, 1) + " deg and " +
                      fixed(100 * t.moon.lit, 0) + " % lit.",
                  s.look_for,
                  {{"clouds", stack_of(s).empty() ? "none" : stack_of(s)},
                   {"settle", std::to_string(settle)}}};
    lab.shot(shot, picture(d, f), Det::measured);
  }

  // THE FILM.
  const std::string film = lab.arg("film");
  if (!film.empty()) {
    const bool day = film == "day";
    const Scene* s = find_scene(day ? "low-sun" : film);
    if (s == nullptr) {
      lab.fail("--film names no scene: " + film, "next: a scene's id, or day.");
      return;
    }
    const int frames = std::max(1, static_cast<int>(lab.arg_num("film-frames")));
    const double rate = lab.arg_num("film-rate");
    const int first = std::clamp(static_cast<int>(lab.arg_num("film-from")), 0, frames - 1);
    const int count = static_cast<int>(lab.arg_num("film-count"));
    const int last = count > 0 ? std::min(first + count, frames) : frames;
    const When still = when_of(*s, hour_of(*s));
    f.history = {};
    for (int k = first; k < last; ++k) {
      Scene shown = *s;
      When t = still;
      double heading = heading_of(shown, t);
      if (day) {
        // Noon to noon, so the night is the film's middle; the eye holds the south-west.
        const double hour = 12 + 24.0 * k / frames;
        shown.day = s->day + (hour >= 24 ? 1 : 0);
        t = when_of(shown, hour >= 24 ? hour - 24 : hour);
        heading = 235 * kDeg;
        shown.pitch = 18;
        shown.fov = 75;
      }
      const double at = start + k * rate;
      const int steps = k == first ? settle : 1;
      for (int q = 0; q < steps; ++q) draw(d, f, view_of(shown, t, heading, at, stack_of(shown)));
      char name[64];
      std::snprintf(name, sizeof name, "film-%s-%04d.png", film.c_str(), k);
      lab.attach(name, gl::encode_png(picture(d, f)), Det::measured);
    }
  }

  // THE COST, pass by pass.
  const int bench = static_cast<int>(lab.arg_num("bench"));
  if (bench > 0) {
    const uint32_t bw = static_cast<uint32_t>(std::max(64.0, lab.arg_num("bench-width")));
    size_to(d, f, bw, bw * 9 / 16);
    gl::LabTable cost;
    cost.title = "THE SKY'S COST AT " + std::to_string(f.w) + "X" + std::to_string(f.h) +
                 ", MEDIAN MS A FRAME";
    cost.columns = {"scene", "whole frame", "sky and clouds", "by pass"};
    for (size_t i = 0; i < scenes.size(); ++i) {
      const Scene& s = *scenes[i];
      f.history = {};
      std::map<std::string, std::vector<double>> times;
      std::vector<double> sums, frames;
      const int warm = settle;
      for (int k = 0; k < warm + bench; ++k) {
        draw(d, f, view_of(s, whens[i], heading_of(s, whens[i]), start + k / 60.0, stack_of(s)));
        f.rec.wait(d);
        if (k < warm) continue;
        double sum = 0;
        for (int p = 0; p < f.rec.stats.count; ++p) {
          const gr::PassStat& st = f.rec.stats.passes[size_t(p)];
          if (!is_sky(st.name) || !std::isfinite(st.gpu_ms)) continue;
          times[std::string(st.name)].push_back(st.gpu_ms);
          sum += st.gpu_ms;
        }
        sums.push_back(sum);
        frames.push_back(f.rec.stats.gpu_span_ms());
      }
      const auto median = [](std::vector<double> x) {
        if (x.empty()) return 0.0;
        std::nth_element(x.begin(), x.begin() + long(x.size() / 2), x.end());
        return x[x.size() / 2];
      };
      std::string by;
      for (const auto& [name, x] : times)
        by += (by.empty() ? "" : ", ") + name + " " + fixed(median(x), 2);
      lab.metric(std::string(s.id) + ".sky-ms", median(sums), "ms", Det::measured);
      lab.metric(std::string(s.id) + ".sky-worst-ms", *std::max_element(sums.begin(), sums.end()),
                 "ms", Det::measured);
      lab.metric(std::string(s.id) + ".frame-ms", median(frames), "ms", Det::measured);
      cost.rows.push_back({s.id, fixed(median(frames), 1), fixed(median(sums), 1), by});
    }
    lab.table(cost, Det::measured);
  }
  ls::checked(lab, static_cast<int>(d.errors.load()), static_cast<int>(d.pipelines_after_load));
}

const gl::LabSpec kSpec{
    "sky",
    gl::LabKind::picture,
    "engine",
    "engine/render/sky.hpp",
    "render",
    "Does the sky look real at every hour of the day and under every stack of clouds, and what "
    "does each of its passes cost a frame?",
    {{"scenes", "all", "the scenes drawn, by id, or all"},
     {"width", "960", "a still's width, px (16:9)"},
     {"settle", "24", "frames drawn before a still is taken, or a scene is timed"},
     {"land", "alps", "the far land on the horizon (render/far_land.hpp), or none"},
     {"world", "earth", "the sky's type (render/sky_style.hpp): another planet's air"},
     {"floating", "0", "1: a sky with no horizon, going on below (with --land=none, --world=void)"},
     {"clouds", "", "a stack of cloud kinds in place of each scene's own"},
     {"time", "600", "the scene's clock at its first frame, s"},
     {"no-stills", "0", "1: only the film and the cost"},
     {"film", "", "a film's frames: day (noon to noon), or a scene's id"},
     {"film-frames", "240", "how many"},
     {"film-from", "0", "the first of them drawn, to draw a part again"},
     {"film-count", "0", "how many of them are drawn; 0: to the end"},
     {"film-rate", "4", "the clouds' seconds a film's frame"},
     {"bench", "0", "frames timed a scene; 0: none"},
     {"bench-width", "1920", "the timed frames' width, px"}},
    "--scenes=noon,sunset,milky-way --width=192 --settle=2 --land=none",
    run};
GE_LAB(kSpec);

}  // namespace
