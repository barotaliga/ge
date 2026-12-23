// LAB `gpu-seeking-bolts`: LIGHTNING THAT FINDS ITS MARK (particles/seeking_bolt.hpp drawn through
// render/thrown_look.hpp and the beams' pass) on the software adapter, by night: a shock gun in a
// stone hall with nobody there, its bolts on the walls; the same gun with two figures in reach; a
// charged creature in the open yard, its bolts on the ground about it; a broken machine whose
// bolts creep; and six moments of one hold.
//
// Named views: `shapes`, the lines drawn flat (the CPU's, deterministic); `wall`, `foes`, `open`,
// `machine`; `hold`. Measured: bolts on foes, walls and in the air, forks, segments, and THE COST
// LINE: the CPU's time for one source's marks and lines. Checks: a figure in reach takes a bolt;
// a held bolt keeps its mark between frames; the bolts light the scene; no GPU error; no pipeline
// after the load.
//
// ge:summary Lab: seeking bolts on walls, on foes, round a creature, from a machine; their cost
// ge:keywords lab gpu lightning tesla seeking-bolt chain-lightning fork probe creep foes wall cost
// ge:skill render labs
// ge:test tests/render_thrown_look_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/thrown_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "particles/seeking_bolt.hpp"
#include "render/beam.hpp"
#include "render/beams.hpp"
#include "render/thrown_look.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace pt = ge::particles;
namespace th = ge::lab::thrown_scene;
using ge::lab::lit_scene::kCx;
using ge::lab::lit_scene::kCz;
using ge::lab::lit_scene::Scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::paste;
using ge::lab::water_scene::placeholders;
using gl::Det;

using At = std::array<double, 3>;

struct View {
  std::string id, title, what, expect;
  At from, bearer, aim, spot, eye, target;  // from the hall's middle
  std::vector<At> foes;
  pt::SeekLaw law;
  pt::BoltLook look;
};

At world(const At& p) { return {kCx + p[0], p[1], kCz + p[2]}; }

// The beam's look the bolts wear: the glow as wide as the bolt, a white-hot core a tenth of it,
// a hit's light shared among the bolts.
gr::BeamLook beam_of(const pt::SeekLaw& law, const pt::BoltLook& look) {
  gr::BeamLook b;
  gr::beam_look("bolt", b);
  b.glow_m = look.width;
  b.core_m = 0.1f * look.width;
  b.core_keys = 6;
  b.glow_keys = 0.7f;
  b.root_cd = 25;
  b.hit_cd = 80 / law.bolts;
  return b;
}

std::vector<View> views() {
  std::vector<View> v(4);
  v[0].id = "wall";
  v[0].title = "NOBODY THERE: THE BOLTS HOLD THE WALLS";
  v[0].what = "A shock gun held in the hall with no foe in reach, seen from beside the shooter.";
  v[0].expect =
      "four crooked blue-white bolts from one point fan out to the walls, the pillars, the ceiling "
      "or the floor, each fading toward its end, some with a thinner fork; a pool of blue light "
      "at the gun and where they end";
  v[0].law.spread_up = 0.4f;
  v[0].from = {0.3, 1.4, 1.5};
  v[0].bearer = {0, 1.6, 1.0};
  v[0].aim = {-0.14, 0.17, 0.975};
  v[0].eye = {-3.6, 2.0, -2.2};
  v[0].target = {0.6, 1.9, 7};
  v[1] = v[0];
  v[1].id = "foes";
  v[1].title = "TWO FIGURES IN REACH";
  v[1].what = "The same gun with two figures down the hall, and a third behind a pillar.";
  v[1].expect =
      "one bolt to each of the two standing in the open, whole to its end and without forks; the "
      "other two bolts on the walls; none to the figure behind the pillar at the right";
  v[1].foes = {{-1.4, 1.2, 7.5}, {1.8, 1.2, 9.5}, {4.4, 1.2, 10.4}};
  v[2].id = "open";
  v[2].title = "A CREATURE IN THE OPEN";
  v[2].what = "A charged creature in the night yard with nobody near it, its bolts on the ground.";
  v[2].expect =
      "short bolts from its body to the flags on every side, none ending in the air, each lighting "
      "the flags where it lands";
  v[2].from = {0, 1.75, -10};
  v[2].bearer = {0, 1.3, -10};
  v[2].aim = {0, 0, 1};
  v[2].eye = {-2, 1.9, -14.5};
  v[2].target = {0, 0.8, -10};
  v[2].law.bolts = 6;
  v[2].law.probe = pt::BoltProbe::below;
  v[2].law.probe_reach = 2.5f;
  v[2].law.stay_least_s = 0.1f;
  v[2].law.stay_most_s = 0.2f;
  v[3].id = "machine";
  v[3].title = "A BROKEN MACHINE";
  v[3].what = "Bolts from a machine on the left wall toward one spot in the hall.";
  v[3].expect =
      "four bolts cross the hall together and part near the spot by the crate, ending on it, on "
      "the floor or in the air";
  v[3].from = {-6.9, 2.6, 6};
  v[3].bearer = v[3].from;
  v[3].spot = {4.9, 1.2, 10.3};
  v[3].aim = {0.94, -0.11, 0.34};
  v[3].eye = {-1.0, 2.2, -1.0};
  v[3].target = {0.2, 1.8, 9};
  v[3].law.probe = pt::BoltProbe::around;
  v[3].law.probe_reach = 1.4f;
  v[3].law.creep = 1;
  v[3].law.stay_least_s = v[3].law.stay_most_s = 0.5f;
  return v;
}

// One source over time in the hall.
struct Hold {
  const View* view = nullptr;
  std::vector<pt::SeekFoe> foes;
  pt::Seeker seeker = pt::make_seeker(21);
  pt::SeekSource source;
  pt::SeekTrace trace;
  pt::BoltDrawn drawn;
};

void take(Hold& h, const View& v, const std::vector<th::Box>& boxes) {
  h.view = &v;
  h.foes.clear();
  for (const At& f : v.foes) {
    pt::SeekFoe foe{static_cast<uint32_t>(h.foes.size() + 1), {}};
    std::copy_n(world(f).data(), 3, foe.at);
    h.foes.push_back(foe);
  }
  std::copy_n(world(v.from).data(), 3, h.source.from);
  std::copy_n(world(v.bearer).data(), 3, h.source.bearer);
  std::copy_n(v.aim.data(), 3, h.source.aim);
  std::copy_n(world(v.spot).data(), 3, h.source.spot);
  h.source.foes = h.foes;
  h.trace = [&boxes](const double a[3], const double b[3]) {
    const th::Met met = th::trace(boxes, a, b);
    pt::SeekHit hit;
    hit.fraction = met.fraction;
    std::copy_n(met.normal, 3, hit.normal);
    return hit;
  };
}

std::span<const pt::BoltMark> marks_of(const Hold& h) {
  return std::span(h.seeker.marks).first(static_cast<size_t>(h.view->law.bolts));
}

void frame_of(Hold& h, double now_s, const double eye[3]) {
  pt::seek_bolts(h.view->law, h.source, h.trace, now_s, h.seeker);
  h.drawn.points.clear();
  h.drawn.strands.clear();
  int row = 0;
  for (const pt::BoltMark& m : marks_of(h)) {
    const uint32_t dice = pt::bolt_dice(h.seeker, row++);
    if (m.kind == pt::MarkKind::none) continue;
    pt::draw_bolt(h.view->look, h.source.from, m.at, m.kind == pt::MarkKind::foe, dice,
                  now_s - m.found_s, eye, h.drawn);
  }
}

int count(const Hold& h, pt::MarkKind kind) {
  int n = 0;
  for (const pt::BoltMark& m : marks_of(h)) n += m.kind == kind ? 1 : 0;
  return n;
}

// Eight bolts 8 m long seen from their side, whole and fading.
gl::Picture shapes(const pt::BoltLook& look) {
  constexpr int kW = 880, kRow = 60;
  gl::Picture p = gl::create_picture(kW, 8 * kRow + 20, {250, 250, 248});
  const double from[3] = {0, 0, 0}, to[3] = {8, 0, 0};
  for (int i = 0; i < 8; ++i) {
    pt::BoltDrawn d;
    pt::draw_bolt(look, from, to, i < 3, 100 + static_cast<uint32_t>(i), 0, from, d);
    const double y = 10 + kRow * (i + 0.5);
    for (const pt::BoltStrand& s : d.strands) {
      for (uint32_t k = s.first; k + 1 < s.first + s.count; ++k) {
        const pt::BoltPoint &a = d.points[k], &b = d.points[k + 1];
        const auto g = static_cast<uint8_t>(200 - 180 * a.strength);
        gl::draw_line(p, 20 + a.at[0] * 105, y - a.at[1] * 105, 20 + b.at[0] * 105,
                      y - b.at[1] * 105, {s.fork ? uint8_t{200} : g, g, 200});
      }
    }
  }
  return p;
}

bool apply_knobs(gl::Lab& lab, View& v) {
  for (std::string_view rest = lab.arg("set"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string_view one = rest.substr(0, comma);
    rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    const size_t eq = one.find('=');
    if (eq != std::string_view::npos &&
        pt::set_seek_knob(v.law, v.look, one.substr(0, eq),
                          std::strtof(std::string(one.substr(eq + 1)).c_str(), nullptr)))
      continue;
    lab.fail(
        "--set: \"" + std::string(one) + "\" is not knob=value for a known knob",
        "next: name a knob from particles/seeking_bolt.cpp's seek_knobs, e.g. --set=kick=0.4.");
    return false;
  }
  return true;
}

double mean_luma(const gl::Picture& p) {
  double sum = 0;
  for (size_t i = 0; i < p.rgba.size(); i += 4)
    sum += 0.2126 * p.rgba[i] + 0.7152 * p.rgba[i + 1] + 0.0722 * p.rgba[i + 2];
  return sum / (static_cast<double>(p.rgba.size()) / 4);
}

// The figures and what throws the bolts, stood in the hall for every view.
std::vector<gr::Instance> standing(const std::vector<th::Box>& boxes,
                                   const std::vector<View>& all) {
  std::vector<gr::Instance> v = th::instances(boxes);
  auto put = [&](const At& p, double y, float w, float h, uint32_t mesh, uint32_t mat) {
    v.push_back(ge::lab::lit_scene::at(kCx + p[0], y, kCz + p[2], w, h, w, mesh, mat));
  };
  for (const View& view : all) {
    for (const At& f : view.foes) {
      put(f, 0, 0.45f, 1.5f, 2, th::kCloth);
      put(f, 1.65, 0.14f, 0.16f, 1, th::kCloth);
    }
    if (view.id == "open") put(view.bearer, 1.75, 0.2f, 0.2f, 1, th::kIron);
    if (view.id == "open") put(view.bearer, 0, 0.35f, 1.5f, 2, th::kIron);
    if (view.id == "machine") put(view.from, view.from[1] - 0.4, 0.4f, 0.8f, 0, th::kIron);
  }
  return v;
}

void finish(gl::Lab& lab, uint32_t errors, uint32_t late) {
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors == 0 && late == 0) return;
  lab.fail(
      std::to_string(errors) + " GPU errors, " + std::to_string(late) + " pipelines after the load",
      "Read the gpu: lines above; every pipeline is made in the scene's load. Skill: render.");
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  if (w < 64 || w > 4096) {
    lab.fail("--width must be 64..4096", "next: pass --width=640.");
    return;
  }
  const uint32_t h = w * 9 / 16;
  std::vector<View> all = views();
  for (View& v : all)
    if (!apply_knobs(lab, v)) return;
  lab.shot({"shapes",
            "EIGHT BOLTS FROM THEIR SIDE",
            "Lines 8 m long as the CPU lays them, dark where they are strong: the first three hold "
            "somebody, the other five end on a wall.",
            "eight crooked lines, none alike, each straighter over its last third; the first three "
            "dark to their ends; the others paling to the right, most with a mauve fork or two",
            {}},
           shapes(all[0].look));

  const std::vector<th::Box> boxes = th::hall();
  auto shape = std::make_unique<gr::BeamShape>();
  // What each source's bolts do over two seconds at 60 frames a second, and THE COST LINE.
  for (const View& v : all) {
    Hold hold;
    take(hold, v, boxes);
    const At eye = world(v.eye);
    int moved = 0, forks = 0, on_foes = 0;
    constexpr int kFrames = 120;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kFrames; ++i) {
      frame_of(hold, i / 60.0, eye.data());
      gr::bolt_beam(hold.drawn, hold.source.from, v.look.width, 1, *shape);
      for (const pt::BoltMark& m : marks_of(hold)) moved += m.fresh ? 1 : 0;
      for (const pt::BoltStrand& s : hold.drawn.strands) forks += s.fork ? 1 : 0;
      on_foes = std::max(on_foes, count(hold, pt::MarkKind::foe));
    }
    lab.metric(
        "cost." + v.id,
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() /
            kFrames,
        "us", Det::measured);
    lab.metric(v.id + ".marks-found", moved, "count");
    lab.metric(v.id + ".forks", static_cast<double>(forks) / kFrames, "count");
    lab.metric(v.id + ".on-foes", on_foes, "count");
    lab.metric(v.id + ".segments", shape->count, "count");
    if (moved > kFrames * static_cast<int>(v.law.bolts) / 3)
      lab.fail("the bolts of \"" + v.id + "\" find a new mark almost every frame",
               "A mark holds for stay_least_s..stay_most_s (particles/seeking_bolt.cpp's holds). "
               "Skill: render.");
    if (v.id == "foes" && on_foes != 2)
      lab.fail(std::to_string(on_foes) + " figures take a bolt, not the 2 in plain sight",
               "Check foes_in_sight's reach, cone and trace (particles/seeking_bolt.cpp). "
               "Skill: render.");
  }

  const std::vector<std::string> ids = {"wall", "foes", "open", "machine", "hold"};
  auto device = ge::gpu::create_device({.label = "gpu-seeking-bolts", .validation = 1});
  if (!device) {
    if (gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  Scene s;
  gr::Beams beams;
  auto more = [&] {
    gr::create_beams(d, s.pipelines, beams, s.layout, {});
    return true;
  };
  if (!ge::lab::lit_scene::make_scene(d, s, th::surfaces(), standing(boxes, all), w, h,
                                      "gpu-seeking-bolts", more)) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  gr::bind_beam_targets(d, beams, s.targets);
  s.last = [&](wgpu::CommandEncoder& e) {
    gr::encode_beams(beams, s.pipelines, s.rec, e, s.targets, s.frame);
  };
  auto picture = [&](Hold& hold, double now_s, bool bolts) {
    const View& v = *hold.view;
    gr::FrameView view = th::toward(v.eye, v.target, now_s);
    view.lamp_lux = 7;
    std::vector<gr::LocalLight> lamps = th::dim_lamps();
    const gr::BeamLook look = beam_of(v.law, v.look);
    gr::BeamDraw one{shape.get(), &look, 1};
    if (bolts) {
      frame_of(hold, now_s, view.eye);
      gr::bolt_beam(hold.drawn, hold.source.from, v.look.width, 1, *shape);
      gr::LocalLight lit[1 + pt::kMaxBolts];
      const int n = gr::bolt_lights(look, hold.source.from, marks_of(hold), lit);
      lamps.insert(lamps.end(), lit, lit + n);
    }
    gr::prepare_beams(d, beams, std::span(&one, bolts ? 1u : 0u), {}, view, 0);
    return ge::lab::lit_scene::draw(d, s, view, lamps);
  };

  for (const View& v : all) {
    Hold hold;
    take(hold, v, boxes);
    const gl::Picture without = picture(hold, 0, false);
    const gl::Picture with = picture(hold, 0.1, true);
    const double gain = mean_luma(with) - mean_luma(without);
    lab.metric(v.id + ".gain", gain, "levels", Det::measured);
    if (gain < 1)
      lab.fail("the bolts of \"" + v.id + "\" add " + fixed(gain, 2) + " levels to the picture",
               "Look at the shot; check bolt_beam and bolt_lights (render/thrown_look.cpp). "
               "Skill: render.");
    lab.shot({v.id, v.title, v.what, v.expect, {{"night", "moonless"}, {"t", "0.1 s"}}}, with,
             Det::measured);
  }

  // One hold, six frames.
  Hold hold;
  take(hold, all[0], boxes);
  const int iw = static_cast<int>(w), ih = static_cast<int>(h);
  gl::Picture sheet = gl::create_picture(iw * 3, ih * 2, {0, 0, 0});
  for (int k = 0; k < 6; ++k)
    paste(sheet, picture(hold, 0.1 + 0.25 * k, true), k % 3 * iw, k / 3 * ih);
  lab.shot({"hold",
            "ONE HOLD, A QUARTER OF A SECOND APART",
            "The gun of the first view held on for a second and a quarter.",
            "a bolt stays on its place for a few pictures and turns slowly about its line there, "
            "then finds another; never all four at once",
            {{"night", "moonless"}}},
           sheet, Det::measured);
  finish(lab, d.errors.load(), d.pipelines_after_load);
}

const gl::LabSpec kSpec{
    "gpu-seeking-bolts",
    gl::LabKind::picture,
    "engine",
    "engine/particles/seeking_bolt.hpp",
    "render",
    "Do a source's bolts find the foes in sight and otherwise hold on to walls or the ground, fork "
    "and fade as lightning does, and light where they land; and what does a source cost?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"set", "",
      "knob=value,... of the seeking and the line (particles/seeking_bolt.cpp's "
      "seek_knobs)"}},
    "--width=160",
    run};
GE_LAB(kSpec);

}  // namespace
