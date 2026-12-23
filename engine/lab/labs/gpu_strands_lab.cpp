// LAB `gpu-strands`: TRAILS (render/strands.hpp) on the software adapter, on the explosion labs'
// yard. Every flight is laid as a game lays it, a frame at a time. Named views: a rocket crossing
// from the side, near and far; the rocket seen down its own way as who fired it sees it; a grenade
// lobbed; a hot barrel's breath, standing and on the move; every look side by side; a blast
// throwing the smoke that was there aside; each under water; smoke in the dark lit by a later
// blast. Measured: the pass's GPU time with one rocket from behind and with sixteen in the air. It
// fails on a GPU error or a pipeline made after the load. Without an adapter it notes that, with
// grey cards.
//
// ge:summary Lab: trails laid as a game lays them: rocket, grenade, every look, a blast, wet, cost
// ge:keywords lab gpu strands trail smoke rocket grenade plasma nail rail bubbles gust picture cost
// ge:keywords gas-lights
// ge:skill render labs
// ge:test tests/render_strand_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/strands.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

struct Flight {
  const char* look = "strand.rocket";
  double from[3]{}, v[3]{};
  double fall = 0;  // m/s^2
  double born = 0;
  double life = 9;
  double rests = 1e9;  // s after which it lies still
  bool wet = false;
  bool whole = false;  // laid in one go
  uint32_t tint = 0;
  float light = 1;  // on it as it is laid, whites
};

void place(const Flight& f, double t, double out[3]) {
  t = std::min(t, f.rests);
  for (int k = 0; k < 3; ++k) out[k] = f.from[k] + f.v[k] * t;
  out[1] = std::max(out[1] - 0.5 * f.fall * t * t, 0.06);
}

// The yard's strands as they stand at `now`, every flight laid at 72 frames a second.
void fly(gr::Strands& s, const std::vector<Flight>& flights, double now) {
  gr::clear_strands(s);
  std::vector<uint32_t> id(flights.size(), 0);
  const auto frames = static_cast<int>(std::lround(now * 72));
  for (int i = 0; i <= frames; ++i) {
    const double t = i / 72.0;
    for (size_t k = 0; k < flights.size(); ++k) {
      const Flight& f = flights[k];
      const double age = t - f.born;
      if (age < 0) continue;
      const gr::StrandLook& look = *gr::strand_look(f.look);
      gr::StrandPoint p;
      p.t_s = t;
      p.wet = f.wet;
      p.tint = f.tint;
      for (float& c : p.light) c = f.light;
      place(f, age, p.at);
      if (f.whole) {
        if (id[k] == 0) {
          gr::StrandPoint a = p;
          for (int q = 0; q < 3; ++q) {
            a.at[q] = f.from[q];
            p.at[q] = f.from[q] + f.v[q];
          }
          gr::lay_line(s, look, static_cast<uint32_t>(k * 7 + 3), a, p);
          id[k] = 1;
        }
        continue;
      }
      if (age > f.life) {
        gr::end_strand(s, id[k]);
        continue;
      }
      if (id[k] == 0) id[k] = gr::begin_strand(s, look, static_cast<uint32_t>(k * 7 + 3));
      gr::lay_strand(s, id[k], p);
    }
  }
}

// The mean of a picture's pixels where it is not the ground's (its upper half), 0..255.
double level_of(const gl::Picture& p) {
  double sum = 0;
  const size_t n = static_cast<size_t>(p.width) * static_cast<size_t>(p.height / 2);
  for (size_t i = 0; i < n; ++i) sum += p.rgba[4 * i] + p.rgba[4 * i + 1] + p.rgba[4 * i + 2];
  return sum / static_cast<double>(std::max<size_t>(3 * n, 1));
}

// SMOKE BORN IN THE DARK, LIT BY A LATER BLAST (FrameView::gas): the same trail and puffs before
// it, as it burns and after, and each moment again without the lights. Measured: how much the
// lights add at the height of it, and long after, where it must be nothing.
void dark_room(gl::Lab& lab, ge::gpu::Device& d, es::Scene& s, std::vector<gl::Picture>& pics,
               std::vector<std::string>& labels) {
  constexpr double kGoesOff = 1.2;
  const double m = es::kMid;
  Flight f{.from = {m - 14, 1.9, 134}, .v = {25, 0, 0}, .life = 1.0};
  f.light = 0.03f;
  gr::Blast blast;
  blast.at[0] = m + 1.6;
  blast.at[1] = 0.7;
  blast.at[2] = 135;
  blast.look = gr::blast_look_by_id("explosion.rocket");
  blast.born_s = kGoesOff;
  blast.seed = 5;
  double peak = 0;
  for (int k = 0; k < 40; ++k) {
    peak = std::max(peak, gr::flash_at(blast, kGoesOff + k * 0.005).candela);
  }
  double added[2] = {0, 0};
  for (const double after : {-0.1, 0.03, 0.12, 0.25, 0.5, 1.2}) {
    const double t = kGoesOff + after;
    fly(s.strands, {f}, t);
    gr::clear_particles(d, s.particles);
    std::vector<gr::Particle> puffs;
    for (int k = 0; k < 26; ++k) {
      gr::Particle p{};
      p.p[0] = static_cast<float>(m - 3.4 + 0.2 * k + 0.17 * ((k * 7) % 5));
      p.p[1] = 1.0f + 0.13f * static_cast<float>((k * 5) % 7);
      p.p[2] = 134.6f + 0.2f * static_cast<float>((k * 3) % 5);
      p.age = static_cast<float>(1.5 + after);
      p.life = 9;
      p.size = 0.5f;
      p.grow = 0.25f;
      p.albedo = 0.6f;
      p.opacity = 0.7f;
      p.kelvin = -0.03f;  // the dark's own light on it
      for (float& c : p.tint) c = 0.6f;
      puffs.push_back(p);
    }
    gr::emit_particles(s.particles, puffs);
    gr::FrameView v = es::eye_at(m, 1.6, 130, 0, -0.3, t, 0);
    v.adapt_cd = 40;  // an eye used to lit rooms: the dark stays dark
    const gl::Picture plain = es::draw(d, s, v, {blast}, 0).pic;
    const gr::Flash flash = gr::flash_at(blast, t);
    if (after > 0 && flash.candela > 0) {
      gr::GasLight& l = v.gas.light[v.gas.count++];
      for (int c = 0; c < 3; ++c) {
        l.at[c] = flash.at[c];
        l.colour[c] = 9 * flash.candela / peak * flash.colour[c];
      }
      l.core_m = 0.6;
      l.reach_m = 12;
    }
    pics.push_back(es::draw(d, s, v, {blast}, 0).pic);
    labels.push_back(fixed(after, 2) + " S FROM THE BLAST");
    const double more = level_of(pics.back()) - level_of(plain);
    if (after == 0.03) added[0] = more;
    if (after == 1.2) added[1] = more;
  }
  gr::clear_particles(d, s.particles);
  lab.metric("flash.lit", added[0], "level", Det::measured);
  lab.metric("flash.left", added[1], "level", Det::measured);
  if (added[0] < 2 || std::fabs(added[1]) > 0.01) {
    lab.fail("a blast adds " + fixed(added[0], 2) + " levels to the smoke beside it and " +
                 fixed(added[1], 2) + " once it has burnt out; 2 or more and 0 are right",
             "next: look at gas_light in engine/render/wgsl/gas_lights.wgsl and FrameView::gas");
  }
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=480.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-strands", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(
        lab,
        {"side", "behind", "grenade", "barrel", "fuse", "looks", "rail", "blast", "wet", "flash"},
        w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  es::Scene s;
  if (!es::make_scene(d, s, w, h, 8)) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: gpu.");
    return;
  }
  std::vector<gl::Picture> pics;
  std::vector<std::string> labels;
  const auto still = [&](const gr::FrameView& v0, double t) {
    gr::FrameView v = v0;
    v.time_s = t;
    return es::draw(d, s, v, {}, 0).pic;
  };
  const auto take = [&](const std::vector<Flight>& f, const gr::FrameView& v, double t,
                        std::string label) {
    fly(s.strands, f, t);
    pics.push_back(still(v, t));
    labels.push_back(std::move(label));
  };
  const auto show = [&](const char* id, const char* title, const char* what, const char* look,
                        int cols) {
    lab.shot({id, title, what, look, {}}, es::sheet_of(pics, labels, cols), Det::measured);
    pics.clear();
    labels.clear();
  };
  const double m = es::kMid;
  const auto side = [&](double back, double sun) {
    gr::FrameView v = es::eye_at(m, 1.6, 134 - back, 0, sun, 0, 0);
    v.fov_y = 1.0;
    return v;
  };

  for (const double back : {2.5, 7.0})
    for (const double t : {0.42, 0.62, 1.0, 1.7})
      take({{.from = {m - 14, 1.6, 134}, .v = {25, 0, 0}, .life = 1.0}}, side(back, 0.6), t,
           fixed(back, 1) + " M " + fixed(t, 2) + " S");
  show(
      "side", "A ROCKET CROSSING", "Seen from 2.5 and 7 m at four moments; gone by after a second.",
      "one unbroken thread out of a short bright flame, widening into billows that drift apart", 2);

  for (const double sun : {0.6, -0.03})
    for (const double t : {0.08, 0.2, 0.5, 1.1}) {
      gr::FrameView v = es::eye_at(m, 1.6, 100, 0, sun, 0, 0);
      take({{.from = {m + 0.2, 1.4, 100.7}, .v = {0, 0, 25}}}, v, t, fixed(t, 2) + " S");
    }
  show("behind", "WHO FIRED IT", "Straight ahead from the eye, by day and at dusk.",
       "a thread that opens toward the eye without rings or cards", 4);

  for (const double t : {0.3, 0.7, 1.2, 1.9})
    take({{.look = "strand.grenade", .from = {m - 6, 1.4, 134}, .v = {8, 5, 0}, .fall = 9.81}},
         side(4, 0.6), t, fixed(t, 2) + " S");
  show("grenade", "A GRENADE LOBBED", "Eight metres a second, from 4 m.",
       "a thin dark curling line along the arc", 2);

  // A hot barrel's breath, as the one who holds it sees it: the eye goes with the gun.
  for (const double mps : {0.0, 1.0, 5.0})
    for (const double t : {0.15, 0.4, 0.75, 1.1}) {
      const Flight f{.look = "strand.wisp",
                     .from = {m + 0.09, 1.47, 100.6},
                     .v = {mps * 0.6, 0, mps * 0.8},
                     .life = 0.8};
      double tip[3];
      place(f, t, tip);
      gr::FrameView v = es::eye_at(tip[0] - 0.09, 1.6, tip[2] - 0.6, 0, -0.03, 0, 0);
      take({f}, v, t, fixed(mps, 0) + " M/S " + fixed(t, 2) + " S");
    }
  show("barrel", "A HOT BARREL'S BREATH", "Standing, creeping and running, for 0.8 s after a shot.",
       "a faint haze that opens as it climbs, never a line; next to nothing on the move", 4);

  const auto low = [&](double sun) {
    gr::FrameView v = side(1.7, sun);
    v.eye[1] = 0.8;
    v.pitch = -0.12;
    return v;
  };
  for (const double sun : {0.6, -0.06})
    for (const double t : {0.45, 0.6, 0.85, 2.0})
      take({{.look = "strand.fuse",
             .from = {m - 2.4, 1.2, 134},
             .v = {3, 2.6, 0},
             .fall = 9.81,
             .rests = 0.8}},
           low(sun), t, fixed(t, 2) + " S");
  show("fuse", "A BURNING FUSE THROWN, THEN LYING STILL", "By day and at night, from 1.7 m.",
       "sparks spat from the burning end, never twice the same, and a hair of pale smoke; lying "
       "still it smokes on",
       4);

  const char* names[] = {"strand.rocket", "strand.grenade", "strand.plasma", "strand.bolt",
                         "strand.nail",   "strand.pellet",  "strand.rail",   "strand.ember"};
  for (const double sun : {0.6, -0.06})
    for (const char* n : names) {
      const std::string id = n;
      const bool whole = id == "strand.pellet" || id == "strand.rail";
      const double t = whole ? 0.06 : 0.6;
      take({{.look = n,
             .from = {m - 14, 1.6, 134},
             .v = {whole ? 28.0 : 25.0, 0, 0},
             .whole = whole}},
           side(1.8, sun), t, id.substr(7));
    }
  show("looks", "EVERY LOOK", "Each crossing at 1.8 m, by day and at night.",
       "each its own: smoke, dark thread, blue and amber glow, hair lines, a white column", 4);

  for (const double t : {0.1, 0.35, 0.7, 1.4, 2.4, 3.6})
    take({{.look = "strand.rail", .from = {m - 10, 1.6, 134}, .v = {20, 0, 0}, .whole = true}},
         side(2.5, 0.25), t * 0.4, "RAIL " + fixed(t * 0.4, 2) + " S");
  for (const double t : {0.06, 0.25, 0.6})
    for (const uint32_t tint : {0u, 0xff3010u}) {
      gr::FrameView v = es::eye_at(m, 1.6, 100, 0, -0.03, 0, 0);
      take({{.look = "strand.rail",
             .from = {m + 0.2, 1.35, 100.5},
             .v = {-0.2, 0.25, 38},
             .whole = true,
             .tint = tint}},
           v, t, "FIRED " + fixed(t, 2) + " S");
    }
  show("rail", "A SLUG'S COLUMN COMING APART", "Laid at once: from 2.5 m aside, then as fired.",
       "white hot, then a coil opening round a cold thread that unravels", 3);

  for (const double after : {-0.02, 0.05, 0.15, 0.5}) {
    const double t = 0.8 + after;
    fly(s.strands, {{.from = {m - 14, 1.6, 134}, .v = {25, 0, 0}, .life = 0.75}}, t);
    const double at[3] = {m + 0.2, 1.0, 134.2};
    if (after > 0) gr::gust(s.strands, at, 0.8, 1.4f, 1.1f);
    pics.push_back(still(side(4, 0.6), t));
    labels.push_back(fixed(after, 2) + " S FROM THE BLAST");
  }
  show("blast", "A BLAST UNDER IT", "The smoke that was there thrown aside.",
       "a hole opening in the trail, its edges pushed out", 2);

  for (const char* n : {"strand.rocket", "strand.nail", "strand.rail"})
    for (const double t : {0.45, 0.8}) {
      const bool whole = std::string(n) == "strand.rail";
      take({{.look = n,
             .from = {m - 7, 1.4, 134},
             .v = {whole ? 14.0 : 16.0, 0, 0},
             .life = 0.6,
             .wet = true,
             .whole = whole}},
           side(1.6, 0.6), t, std::string(n + 7) + " " + fixed(t, 2) + " S");
    }
  show("wet", "UNDER WATER", "As if under water, from 1.6 m.",
       "a short white boil and a line of separate bubbles climbing", 2);

  dark_room(lab, d, s, pics, labels);
  show("flash", "A BLAST LIGHTS THE SMOKE IN THE DARK",
       "A trail and a bank of puffs hang in the dark; a rocket goes off beside them.",
       "all but black, then lit from the blast's side, then dark again as it burns out", 2);

  const auto cost = [&](const std::vector<Flight>& f, const gr::FrameView& v0, double t) {
    std::vector<double> ms;
    fly(s.strands, f, t);
    gr::FrameView v = v0;
    v.time_s = t;
    for (int k = 0; k < 9; ++k) {
      es::draw(d, s, v, {}, 0);
      for (int i = 0; i < s.rec.stats.count; ++i) {
        const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
        if (p.name == "strands" && p.gpu_ms == p.gpu_ms) ms.push_back(p.gpu_ms);
      }
    }
    if (ms.empty()) return 0.0;
    std::sort(ms.begin(), ms.end());
    return ms[ms.size() / 2];
  };
  lab.metric("pass.behind",
             cost({{.from = {m + 0.2, 1.4, 100.7}, .v = {0, 0, 25}}},
                  es::eye_at(m, 1.6, 100, 0, 0.6, 0, 0), 1.2),
             "ms", Det::measured);
  std::vector<Flight> many;
  many.reserve(16);
  for (int k = 0; k < 16; ++k)
    many.push_back({.from = {m - 14 + 0.4 * k, 0.4 + 0.2 * k, 134}, .v = {20, 0, 0.3 * k}});
  lab.metric("pass.sixteen", cost(many, side(8, 0.6), 1.2), "ms", Det::measured);

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above (each names its object's label). Skill: render.");
  }
  if (late != 0) {
    lab.fail("a pipeline was made after the load",
             "Add it to create_strands' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-strands",
    gl::LabKind::picture,
    "engine",
    "engine/render/strands.hpp",
    "render",
    "Does a thing in flight leave one unbroken thread of gas, at any angle, and at what cost?",
    {
        {"width", "480", "each view's width, px"},
        {"height", "270", "each view's height, px"},
    },
    "--width=64 --height=36",
    run,
};

GE_LAB(kSpec);

}  // namespace
