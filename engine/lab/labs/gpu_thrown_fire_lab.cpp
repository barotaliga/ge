// LAB `gpu-thrown-fire`: THROWN FIRE (particles/thrown_fire.hpp, render/thrown_look.hpp) on the
// software adapter: a nozzle throwing a stream of flames by night, in the open yard and into a
// stone hall's back wall, where it turns and spreads; the thrower's own view of it; and the stream
// let go. The flight is the lab's own and plain (each part slows, swells, rises a little and turns
// along what it meets), since how a weapon's fire flies is the game's rule.
//
// Named views: `film`, the film's frames; `open`, from the side; `wall`, into the wall;
// `thrower`, from behind the nozzle; `let-go`, six moments after the trigger goes.
// Measured: parts, billows and strips each view draws, how many were joined or left out as crowded,
// the sprites, and THE COST LINE: the CPU's time for one stream's draw. Checks: the fire
// brightens the hall and is warm; no GPU error; no pipeline after the load.
//
// ge:summary Lab: thrown fire in the open, against a wall, from the thrower's eye, let go; its cost
// ge:keywords lab gpu flamethrower thrown-fire flame-stream film billow jet pilot wall yard cost
// ge:skill render labs
// ge:test tests/render_thrown_look_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/thrown_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "particles/thrown_fire.hpp"
#include "render/sprite_shapes.hpp"
#include "render/sprites.hpp"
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

constexpr double kStep = 1.0 / 120;
constexpr double kLife = 1.3;  // s

// THE LAB'S FLIGHT.
struct Flying {
  pt::FirePart part;
  double speed = 0;
};
struct Stream {
  std::vector<Flying> parts;  // the newest first
  ge::core::Rng rng = ge::core::make_rng(7);
};

void fly(Stream& s, const std::vector<th::Box>& boxes, const double nozzle[3], const double aim[3],
         bool fed) {
  for (Flying& f : s.parts) {
    pt::FirePart& p = f.part;
    p.age_s += static_cast<float>(kStep);
    p.burnt = static_cast<float>(p.age_s / kLife);
    p.size = 0.08f + 2.6f * p.burnt;
    f.speed = f.speed * (1 - 1.7 * kStep);
    // Hot gas rises more as it slows.
    double way[3] = {p.way[0] * f.speed, p.way[1] * f.speed + 1.2 * kStep * p.burnt * 6,
                     p.way[2] * f.speed};
    double to[3];
    for (int k = 0; k < 3; ++k) to[k] = p.at[k] + way[k] * kStep;
    const th::Met met = th::trace(boxes, p.at, to);
    if (met.fraction < 1) {
      // Along the face, slower; a nudge off its line, so it spreads.
      double into = 0;
      for (int k = 0; k < 3; ++k) into += way[k] * met.normal[k];
      for (int k = 0; k < 3; ++k) {
        way[k] -= into * met.normal[k];
        if (met.normal[k] == 0) way[k] += ge::core::range(s.rng, -0.7, 0.7) * std::abs(into);
        to[k] = p.at[k] + (to[k] - p.at[k]) * met.fraction + met.normal[k] * 0.02;
      }
    }
    f.speed = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    for (int k = 0; k < 3; ++k) {
      p.at[k] = to[k];
      p.way[k] = static_cast<float>(way[k] / std::max(f.speed, 1e-9));
    }
  }
  std::erase_if(s.parts, [](const Flying& f) { return f.part.burnt >= 1; });
  if (!fed) return;
  Flying f;
  f.speed = 17 + ge::core::range(s.rng, -0.6, 0.6);
  double way[3], n = 0;
  for (int k = 0; k < 3; ++k) {
    way[k] = aim[k] + ge::core::range(s.rng, -0.025, 0.025);
    n += way[k] * way[k];
    f.part.at[k] = nozzle[k];
  }
  for (int k = 0; k < 3; ++k) f.part.way[k] = static_cast<float>(way[k] / std::sqrt(n));
  f.part.size = 0.06f;
  f.part.roll = static_cast<float>(ge::core::range(s.rng, 0, 6.2831853));
  s.parts.insert(s.parts.begin(), f);
}

std::vector<pt::FirePart> parts_of(const Stream& s) {
  std::vector<pt::FirePart> v;
  v.reserve(s.parts.size());
  for (const Flying& f : s.parts) v.push_back(f.part);
  return v;
}

double mean_luma(const gl::Picture& p) {
  double sum = 0;
  for (size_t i = 0; i < p.rgba.size(); i += 4)
    sum += 0.2126 * p.rgba[i] + 0.7152 * p.rgba[i + 1] + 0.0722 * p.rgba[i + 2];
  return sum / (static_cast<double>(p.rgba.size()) / 4);
}

// Every other frame of the film over black, its light as the eye would see it.
gl::Picture film_sheet(const std::vector<gr::SpriteFrame>& film) {
  constexpr int kCols = 8, kPad = 4;
  const int px = static_cast<int>(film[0].width);
  const int rows = (static_cast<int>(film.size()) + kCols - 1) / kCols;
  gl::Picture sheet =
      gl::create_picture(kCols * (px + kPad) + kPad, rows * (px + kPad) + kPad, {40, 40, 46});
  for (size_t i = 0; i < film.size(); ++i) {
    gl::Picture one = gl::create_picture(px, px, {0, 0, 0});
    for (size_t k = 0; k < one.rgba.size(); k += 4) {
      const double a = std::sqrt(film[i].rgba[k + 3] / 255.0);
      for (size_t c = 0; c < 3; ++c)
        one.rgba[k + c] = static_cast<uint8_t>(std::lround(film[i].rgba[k + c] * a));
    }
    const int at = static_cast<int>(i);
    paste(sheet, one, kPad + at % kCols * (px + kPad), kPad + at / kCols * (px + kPad));
  }
  return sheet;
}

bool apply_knobs(gl::Lab& lab, pt::FireLook& look) {
  for (std::string_view rest = lab.arg("set"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string_view one = rest.substr(0, comma);
    rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    const size_t eq = one.find('=');
    if (eq != std::string_view::npos &&
        pt::set_fire_knob(look, one.substr(0, eq),
                          std::strtof(std::string(one.substr(eq + 1)).c_str(), nullptr)))
      continue;
    lab.fail(
        "--set: \"" + std::string(one) + "\" is not knob=value for a known knob",
        "next: name a knob from particles/thrown_fire.cpp's fire_knobs, e.g. --set=crowd=0.1.");
    return false;
  }
  return true;
}

struct View {
  std::string id, title, what, expect;
  std::array<double, 3> nozzle, aim, eye, target;  // from the hall's middle
};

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
  pt::FireLook look;
  if (!apply_knobs(lab, look)) return;
  const std::vector<gr::SpriteFrame> film = gr::fire_film();
  lab.shot({"film",
            "THE FILM OF A BURST OF FIRE",
            "The 24 pictures a billow runs through over its life, made at load from noise and the "
            "blackbody's colours, over black.",
            "a bright yellow-white ball first, then torn orange tongues filling the frame, then a "
            "few red scraps, then nothing; no frame cut off at its edge",
            {}},
           film_sheet(film), Det::measured);

  const std::vector<th::Box> boxes = th::hall();
  const std::vector<View> views = {
      {"open",
       "FIRE THROWN IN THE OPEN",
       "The stream in the night yard, seen from its side a second and a half into the burst.",
       "a thin blue foot at the nozzle at the left, a bright jet widening to the right, then "
       "tumbling orange billows that rise a little and burn out; the flags under it lit",
       {-8, 1.3, -9},
       {1, 0.06, 0},
       {-1.5, 2.2, -19},
       {-1.5, 1.4, -9}},
      {"wall",
       "FIRE THROWN AT A WALL",
       "The same stream into the hall's back wall six metres off, seen from beside the thrower.",
       "the jet meets the wall and its billows spread over it, up and to both sides, none cut "
       "in a straight line by the stone; the hall lit orange, the pillars throwing the light back",
       {-1.5, 1.3, 6},
       {0.12, 0.05, 1},
       {-4.6, 1.9, 2.6},
       {0.4, 1.6, 11}},
      {"thrower",
       "FROM THE THROWER'S EYE",
       "The stream down the hall as the one who throws it sees it, the nozzle low at the right.",
       "the jet leaves the lower right and runs away from the eye; the billows do not white out "
       "the view: the far wall is still made out round them",
       {0.35, 1.35, 0.8},
       {-0.04, 0.03, 1},
       {0, 1.65, 0},
       {0, 1.6, 10}}};

  // THE COST LINE and the counts, from the CPU: a stream a burst and a half long.
  {
    Stream s;
    const double nozzle[3] = {kCx - 8, 1.3, kCz - 9}, aim[3] = {1, 0.06, 0};
    for (int i = 0; i < 180; ++i) fly(s, boxes, nozzle, aim, true);
    const std::vector<pt::FirePart> parts = parts_of(s);
    const pt::FireEye eye{{kCx - 1.5, 2.2, kCz - 19}, {0, 0, 1}};
    pt::FireDrawn drawn;
    std::vector<gr::SpriteDraw> sprites;
    constexpr int kRounds = 500;
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < kRounds; ++k) {
      pt::clear_fire(drawn);
      sprites.clear();
      pt::draw_fire(look, parts, eye, -1, drawn);
      gr::fire_sprites(drawn, {}, eye.at, 1, sprites);
    }
    lab.metric("cost.parts", static_cast<double>(parts.size()), "count");
    lab.metric("cost.sprites", static_cast<double>(sprites.size()), "count");
    lab.metric(
        "cost.draw-one-stream",
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() /
            kRounds,
        "us", Det::measured);
  }

  const std::vector<std::string> ids = {"open", "wall", "thrower", "let-go"};
  auto device = ge::gpu::create_device({.label = "gpu-thrown-fire", .validation = 1});
  if (!device) {
    if (gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  Scene s;
  gr::Sprites sprites;
  std::vector<gr::SpriteFrame> frames = film;
  frames.push_back(gr::glow_disc_frame(64));
  auto more = [&] { return gr::create_sprites(d, s.pipelines, sprites, s.layout, frames); };
  if (!ge::lab::lit_scene::make_scene(d, s, th::surfaces(), th::instances(boxes), w, h,
                                      "gpu-thrown-fire", more)) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  s.last = [&](wgpu::CommandEncoder& e) {
    gr::encode_sprites(sprites, s.pipelines, s.rec, e, s.targets, s.frame);
  };

  pt::FireDrawn drawn;
  std::vector<gr::SpriteDraw> draws;
  // One frame of `stream` from the view's eye; its fire drawn or left out.
  auto picture = [&](Stream& stream, const View& view, double let_go_s, bool fire) {
    gr::FrameView v = th::toward(view.eye, view.target, 1.5);
    v.lamp_lux = 14;
    std::vector<gr::LocalLight> lamps = th::dim_lamps();
    pt::clear_fire(drawn);
    draws.clear();
    if (fire) {
      pt::FireEye eye;
      double far = 0;
      for (size_t k = 0; k < 3; ++k) {
        eye.at[k] = v.eye[k];
        eye.ahead[k] = view.target[k] - view.eye[k];
        far += eye.ahead[k] * eye.ahead[k];
      }
      for (double& a : eye.ahead) a /= std::sqrt(far);
      const std::vector<pt::FirePart> parts = parts_of(stream);
      pt::draw_fire(look, parts, eye, let_go_s, drawn);
      gr::fire_sprites(drawn, {}, v.eye, 1, draws);
      gr::LocalLight fires[4];
      const int n = gr::fire_lights(parts, 1, 2.5, 5, fires);
      lamps.insert(lamps.end(), fires, fires + n);
      for (size_t i = drawn.joined.size(); i-- > 0;)
        stream.parts.erase(stream.parts.begin() + static_cast<std::ptrdiff_t>(drawn.joined[i]));
    }
    gr::prepare_sprites(d, sprites, draws, v);
    return ge::lab::lit_scene::draw(d, s, v, lamps);
  };
  auto world = [](const std::array<double, 3>& p, double out[3]) {
    out[0] = kCx + p[0];
    out[1] = p[1];
    out[2] = kCz + p[2];
  };

  const View* wall = nullptr;
  for (const View& view : views) {
    if (view.id == "wall") wall = &view;
    Stream stream;
    double nozzle[3];
    world(view.nozzle, nozzle);
    for (int i = 0; i < 180; ++i) fly(stream, boxes, nozzle, view.aim.data(), true);
    const gl::Picture without = picture(stream, view, -1, false);
    const gl::Picture with = picture(stream, view, -1, true);
    lab.metric(view.id + ".billows", static_cast<double>(drawn.billows.size()), "count",
               Det::measured);
    lab.metric(view.id + ".joined", static_cast<double>(drawn.joined.size()), "count",
               Det::measured);
    lab.metric(view.id + ".crowded", drawn.crowded, "count", Det::measured);
    lab.metric(view.id + ".sprites", static_cast<double>(draws.size()), "count", Det::measured);
    const double gain = mean_luma(with) - mean_luma(without);
    double red = 0, blue = 0;
    for (size_t i = 0; i < with.rgba.size(); i += 4) {
      red += with.rgba[i] - without.rgba[i];
      blue += with.rgba[i + 2] - without.rgba[i + 2];
    }
    lab.metric(view.id + ".gain", gain, "levels", Det::measured);
    if (gain < 5 || red < 1.3 * blue)
      lab.fail("the thrown fire in \"" + view.id + "\" does not light the picture warm (gain " +
                   fixed(gain, 1) + " levels)",
               "Look at the shot; check fire_sprites' glow and fire_lights' candela "
               "(render/thrown_look.cpp). Skill: render.");
    lab.shot({view.id, view.title, view.what, view.expect, {{"night", "moonless"}, {"t", "1.5 s"}}},
             with, Det::measured);
  }

  // Let go.
  Stream stream;
  double nozzle[3];
  world(wall->nozzle, nozzle);
  for (int i = 0; i < 180; ++i) fly(stream, boxes, nozzle, wall->aim.data(), true);
  const double moments[6] = {0, 0.06, 0.12, 0.3, 0.6, 0.95};
  const int iw = static_cast<int>(w), ih = static_cast<int>(h);
  gl::Picture sheet = gl::create_picture(iw * 3, ih * 2, {0, 0, 0});
  double gone = 0;
  for (int k = 0; k < 6; ++k) {
    for (; gone + kStep / 2 < moments[k]; gone += kStep)
      fly(stream, boxes, nozzle, wall->aim.data(), false);
    paste(sheet, picture(stream, *wall, moments[k], true), k % 3 * iw, k / 3 * ih);
  }
  lab.shot({"let-go",
            "THE TRIGGER LET GO",
            "The stream at the wall 0, 0.06, 0.12, 0.3, 0.6 and 0.95 s after the nozzle stops.",
            "the jet and its blue foot fade within the first three pictures, not all at once; the "
            "billows fly on, spread over the wall and burn out; the hall darkens with them",
            {{"night", "moonless"}}},
           sheet, Det::measured);
  finish(lab, d.errors.load(), d.pipelines_after_load);
}

const gl::LabSpec kSpec{
    "gpu-thrown-fire",
    gl::LabKind::picture,
    "engine",
    "engine/particles/thrown_fire.hpp",
    "render",
    "Does thrown fire read as one stream of burning gas in the open and spread along a wall it "
    "meets, light what is round it, and die down when let go; and what does a stream cost?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"set", "", "knob=value,... of the look (particles/thrown_fire.cpp's fire_knobs)"}},
    "--width=160",
    run};
GE_LAB(kSpec);

}  // namespace
