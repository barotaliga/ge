// LAB `gpu-explosion`: EXPLOSIONS (render/explosion.hpp, render/explosions.hpp) on the software
// adapter, on a flat dirt yard with a 4 m wall across its far side. Named views: a blast on the
// ground 14 m ahead through its life by day and at dusk (its fireball swelling white-hot,
// orange, then smoke rising, its sparks streaking out and reddening); a rocket's and a grenade's
// blast through their lives side by side (one code, two looks); every preset at two moments; a
// sweep of the knobs, each at its two ends; a blast against the wall's foot (the wall and the
// ground clip the ball pixel by pixel); twenty rockets on one spot, no two alike; one blast on open
// floor, at a wall's foot, under a low roof and beside a body; the flash lighting the yard and the
// wall round a blast by day, at dusk and at night (its flash a local light every frame); the scorch
// two blasts leave on the floor and the wall's face, its embers and its soot; blood bled before a
// blast, hidden by its smoke behind it and seen in front of it; the eye inside a ball; the march's
// steps 6, 10 and 16
// beside each other; and with `--frames=N` N frames of the day sequence for an animation.
// `--look=<id>` picks the preset the day, dusk and animation views draw and `--set=knob=value,...`
// turns its knobs (render/explosion.hpp's `blast_knobs`). Measured: what a blast costs the GPU, as
// the wall clock of a frame with one, with 32 and with one filling the screen, against the same
// frame without (the software adapter: only the ratios mean anything; a real GPU's times need the
// Mac), the pixels a blast's march runs on, and the CPU's staging of 32 blasts. It fails on a GPU
// error or a pipeline made after the load. Without an adapter it notes that, with grey cards.
//
// ge:summary Lab: explosions through their life, looks and knobs, clipping, steps, and their cost
// ge:keywords lab gpu explosion fireball smoke sparks blast cost steps clip sequence animation
// ge:keywords knobs preset rocket grenade flash local-light scorch decal marks embers night
// ge:keywords unlike variation seed rooms corner roof body
// ge:keywords picture software-adapter stain blood-under-smoke
// ge:skill render labs
// ge:test tests/render_explosion_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include "core/heightfield.hpp"
#include "detail/decals.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/explosion.hpp"
#include "render/explosions.hpp"
#include "render/frame.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/terrain.hpp"
#include "render/view.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::paste;
using ge::lab::water_scene::placeholders;
using gl::Det;
using namespace ge::lab::explosion_scene;

gr::Blast blast_at(double x, double y, double z, uint32_t seed, const gr::BlastLook* look = nullptr,
                   double born = 0) {
  gr::Blast b;
  b.at[0] = x;
  b.at[1] = y;
  b.at[2] = z;
  b.on_surface = true;
  b.seed = seed;
  b.look = look;
  b.born_s = born;
  return b;
}

// A life's sequence from one eye: the blast goes off at 0, its sparks thrown then, the pool
// flown frame to frame between the moments shown.
std::vector<gl::Picture> sequence(ge::gpu::Device& d, Scene& s, const gr::Blast& b,
                                  const std::vector<double>& moments, double sun_el, int settle) {
  gr::clear_particles(d, s.particles);
  gr::throw_blast(s.particles, b);
  const std::vector<gr::Blast> one = {b};
  std::vector<gl::Picture> out;
  out.reserve(moments.size());
  double t = 0;
  for (const double m : moments) {
    while (t + 1e-9 < m) {
      const double dt = std::min(1.0 / 60, m - t);
      t += dt;
      draw(d, s, eye_at(kMid, 1.7, 100, -0.02, sun_el, t, 0), one, dt);
    }
    out.push_back(settled(d, s, eye_at(kMid, 1.7, 100, -0.02, sun_el, m, 0), one, settle));
  }
  return out;
}

// The same for several blasts from any eye (x, y, z, pitch): their sparks thrown as each goes off.
std::vector<gl::Picture> sequence_of(ge::gpu::Device& d, Scene& s, const std::vector<gr::Blast>& bl,
                                     const std::vector<double>& moments, const double eye[4],
                                     double sun_el, int settle) {
  gr::clear_particles(d, s.particles);
  std::vector<bool> thrown(bl.size(), false);
  std::vector<gl::Picture> out;
  out.reserve(moments.size());
  double t = 0;
  const auto throw_due = [&] {
    for (size_t i = 0; i < bl.size(); ++i) {
      if (thrown[i] || bl[i].born_s > t) continue;
      gr::throw_blast(s.particles, bl[i]);
      thrown[i] = true;
    }
  };
  for (const double m : moments) {
    while (t + 1e-9 < m) {
      const double dt = std::min(1.0 / 60, m - t);
      t += dt;
      throw_due();
      draw(d, s, eye_at(eye[0], eye[1], eye[2], eye[3], sun_el, t, 0), bl, dt);
    }
    out.push_back(settled(d, s, eye_at(eye[0], eye[1], eye[2], eye[3], sun_el, m, 0), bl, settle));
  }
  return out;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  const int settle = std::clamp(static_cast<int>(lab.arg_num("settle")), 1, 16);
  const int frames = std::clamp(static_cast<int>(lab.arg_num("frames")), 0, 600);
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=640.");
    return;
  }
  // The look the day, dusk and animation views draw: a preset, its knobs turned.
  const gr::BlastLook* preset = gr::blast_look_by_id(lab.arg("look"));
  if (!preset) {
    lab.fail("no blast look \"" + lab.arg("look") + "\"",
             "next: pass --look=explosion (or .rocket, .grenade, .small, .large).");
    return;
  }
  gr::BlastLook chosen = *preset;
  for (std::string_view rest = lab.arg("set"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string_view one = rest.substr(0, comma);
    rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    const size_t eq = one.find('=');
    if (eq == std::string_view::npos ||
        !gr::set_knob(chosen, one.substr(0, eq),
                      std::strtod(std::string(one.substr(eq + 1)).c_str(), nullptr))) {
      lab.fail(
          "--set: \"" + std::string(one) + "\" is not knob=value for a known knob",
          "next: name a knob from render/explosion.hpp's blast_knobs, e.g. --set=fire_time=1.");
      return;
    }
  }
  // The CPU's half: 32 blasts staged, timed over many frames.
  {
    gr::Explosions ex;
    ex.staged.assign(gr::kMaxExplosions, gr::GpuBlast{});
    ex.order.reserve(256);
    std::vector<gr::Blast> many;
    many.reserve(32);
    for (uint32_t i = 0; i < 32; ++i) {
      many.push_back(blast_at(kMid - 24 + 1.5 * i, 0, 112 + (i % 4) * 5.0, i, nullptr, -0.05 * i));
    }
    const auto t0 = std::chrono::steady_clock::now();
    constexpr int kRounds = 2000;
    for (int k = 0; k < kRounds; ++k) {
      gr::stage_explosions(ex, many, eye_at(kMid, 1.7, 100, -0.02, 0.6, 1.0, 0), w, h);
    }
    const double us =
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() /
        kRounds;
    lab.metric("cpu.stage-32", us, "us", Det::measured);
  }
  // The flash's lights (CPU only, so a row with no adapter cuts the same digest): the blast the
  // FLASH shot draws, 8 m short of the wall.
  {
    const std::vector<gr::Blast> bl = {blast_at(kMid, 0, kWallZ - 8, 31)};
    std::vector<gr::LocalLight> lamps;
    gr::flash_lights(bl, 0.05, lamps);
    const double on_wall[3] = {kMid, 1.5, kWallZ - 0.5};
    lab.metric("flash.lights", static_cast<double>(lamps.size()), "count");
    lab.metric("flash.cd-0.05", lamps.empty() ? 0 : lamps[0].candela, "cd", Det::measured);
    lab.metric("flash.wall-lux-0.05", gr::lamp_lux_at(lamps, on_wall, 0.05), "lx", Det::measured);
    lamps.clear();
    gr::flash_lights(bl, 3.0, lamps);
    lab.metric("flash.lights-3s", static_cast<double>(lamps.size()), "count");
  }
  auto device = ge::gpu::create_device({.label = "gpu-explosion", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab,
                 {"day", "dusk", "rocket-grenade", "presets", "knobs", "smoke-speed", "wall",
                  "unlike-early", "unlike-fire", "unlike-smoke", "rooms", "flash", "scorch",
                  "stain", "inside", "field", "steps"},
                 w, h);
    return;
  }
  Scene s;
  if (!make_scene(*device, s, w, h, 10, static_cast<uint32_t>(lab.arg_num("coarse-from")))) {
    lab.fail("the explosions' pipelines did not build",
             "Read the gpu: lines above. Skill: render.");
    return;
  }
  const gr::Blast centre = blast_at(kMid, 0, 110, 7);
  const gr::Blast shown = blast_at(kMid, 0, 110, 7, &chosen);
  const std::vector<double> moments = {0.02, 0.08, 0.2, 0.4, 0.6, 0.85, 1.2, 2.0, 3.0};
  std::vector<std::string> labels;
  labels.reserve(moments.size());
  for (const double m : moments) labels.push_back(fixed(m, 2) + " S");

  lab.shot(
      {"day",
       "A BLAST THROUGH ITS LIFE, BY DAY",
       "The common blast (\"explosion\") on the dirt 10 m ahead, under a sun 34 degrees up, "
       "at nine moments of its life; the march's jitter settled over " +
           std::to_string(settle) + " frames as the resolve settles it.",
       "a white-hot core swelling in a twentieth of a second, sparks streaking out; then one fire "
       "cooling evenly, yellow, orange and dull red each seen in turn, its smoke lit by it as it "
       "builds; then grey smoke lit on its sunward side, rising and thinning away",
       {{"look", std::string(chosen.id)}}},
      sheet_of(sequence(*device, s, shown, moments, 0.6, settle), labels, 3), Det::measured);
  if (lab.wants("dusk"))
    lab.shot({"dusk",
              "THE SAME BLAST AT DUSK",
              "As above, under a sun 3 degrees below the horizon: the eye adapted to the dusk, "
              "so the fire is far brighter than its surroundings.",
              "the fireball blown white-yellow, then orange and red in turn, no two moments a jump "
              "apart, the smoke in it glowing until it is out, the sparks bright red streaks",
              {{"look", std::string(chosen.id)}}},
             sheet_of(sequence(*device, s, shown, moments, -0.05, settle), labels, 3),
             Det::measured);

  // A rocket's and a grenade's blast: one code, two looks, through their lives.
  if (lab.wants("rocket-grenade")) {
    const std::vector<double> at = {0.04, 0.15, 0.4, 1.0, 2.2};
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    pics.reserve(2 * at.size());
    names.reserve(2 * at.size());
    for (const char* id : {"explosion.rocket", "explosion.grenade"}) {
      const gr::Blast b = blast_at(kMid, 0, 110, 7, gr::blast_look_by_id(id));
      for (gl::Picture& p : sequence(*device, s, b, at, 0.6, settle)) pics.push_back(std::move(p));
      for (const double m : at)
        names.push_back(std::string(std::string_view(id).substr(10)) + " " + fixed(m, 2) + " S");
    }
    lab.shot({"rocket-grenade",
              "A ROCKET AND A GRENADE",
              "\"explosion.rocket\" (top) and \"explosion.grenade\" (bottom) 10 m ahead at five "
              "moments: the same code, two looks.",
              "the rocket white-hot and quick, a spray of fast streaking sparks, thin dark smoke "
              "rising fast; the grenade a duller, short flash, a fat cloud of pale brown dust, "
              "more chunks of debris on arcs, the cloud hanging longer",
              {}},
             sheet_of(pics, names, 5), Det::measured);
  }

  // Every preset at a fifth and at 1.2 s.
  if (lab.wants("presets")) {
    const auto looks = gr::blast_looks();
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    pics.reserve(2 * looks.size());
    names.reserve(2 * looks.size());
    for (const double m : {0.2, 1.2}) {
      for (size_t k = 0; k < looks.size(); ++k) {
        const gr::Blast b = blast_at(kMid, 0, 116, 11 + static_cast<uint32_t>(k), &looks[k]);
        gr::clear_particles(*device, s.particles);
        pics.push_back(settled(*device, s, eye_at(kMid, 1.7, 100, 0.02, 0.6, m, 0), {b}, settle));
        names.push_back(std::string(looks[k].id) + " " + fixed(m, 1) + " S");
      }
    }
    lab.shot({"presets",
              "THE PRESETS",
              "Every preset 16 m ahead, at 0.2 s and at 1.2 s, fire and smoke only.",
              "five looks of the same fire: sizes, heats and smokes that tell them apart",
              {}},
             sheet_of(pics, names, static_cast<int>(looks.size())), Det::measured);
  }

  // The knobs, each at its two ends, on the common blast at 0.5 s.
  if (lab.wants("knobs")) {
    struct Sweep {
      const char* knob;
      double lo, hi;
      double at;
    };
    const Sweep sweeps[] = {{"fire", 0.25, 1, 0.15},        {"fire_time", 0.2, 1.4, 0.6},
                            {"heat", 1600, 3000, 0.08},     {"smoke", 0.3, 1.8, 1},
                            {"smoke_albedo", 0.05, 0.6, 1}, {"billows", 0.15, 1.4, 0.5},
                            {"billow_size", 0.5, 2.2, 0.5}, {"fray", 0, 0.8, 0.5}};
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    pics.reserve(2 * std::size(sweeps));
    names.reserve(2 * std::size(sweeps));
    for (const Sweep& sw : sweeps) {
      for (const double v : {sw.lo, sw.hi}) {
        gr::BlastLook look = gr::default_look();
        gr::set_knob(look, sw.knob, v);
        const gr::Blast b = blast_at(kMid, 0, 112, 7, &look);
        gr::clear_particles(*device, s.particles);
        pics.push_back(
            settled(*device, s, eye_at(kMid, 1.7, 100, 0.03, 0.6, sw.at, 0), {b}, settle));
        names.push_back(std::string(sw.knob) + "=" + fixed(v, 2) + " " + fixed(sw.at, 2) + " S");
      }
    }
    lab.shot({"knobs",
              "THE KNOBS AT THEIR ENDS",
              "The common blast 12 m ahead with one knob turned low (left) and high (right), each "
              "at the moment it shows best.",
              "each pair differing only in what the knob names: the fire's amount, its duration "
              "and heat, the smoke's thickness and paleness, the billows' depth, size and fray",
              {}},
             sheet_of(pics, names, 4), Det::measured);
  }

  // How fast the smoke clears (Blast::smoke_speed), the player's setting.
  if (lab.wants("smoke-speed")) {
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    for (const double speed : {0.5, 1.0, 2.0, 4.0}) {
      gr::Blast b = blast_at(kMid, 0, 112, 7);
      b.smoke_speed = speed;
      gr::clear_particles(*device, s.particles);
      for (const double m : {0.5, 1.5, 2.6}) {
        pics.push_back(settled(*device, s, eye_at(kMid, 1.7, 100, 0.03, 0.6, m, 0), {b}, settle));
        names.push_back("SPEED " + fixed(speed, 1) + " " + fixed(m, 1) + " S");
      }
    }
    lab.shot(
        {"smoke-speed",
         "HOW FAST THE SMOKE CLEARS",
         "The common blast 12 m ahead at r_explosions_smoke_speed 0.5, 1 (the default), 2 and "
         "4, at 0.5, 1.5 and 2.6 s.",
         "the same fire in every row at 0.5 s; the smoke thick and still there at 0.5, thinning "
         "at 1, all but gone by 1.5 s at 2, gone with the fire at 4",
         {}},
        sheet_of(pics, names, 3), Det::measured);
  }

  // Against the wall's foot: clipped by the wall and the ground.
  if (lab.wants("wall")) {
    gr::Blast b = blast_at(kMid, 0.3, kWallZ - 1.0, 21);
    b.normal[1] = 0;
    b.normal[2] = -1;  // off the wall's face, toward the eye
    std::vector<gl::Picture> pics;
    pics.reserve(2);
    for (const double m : {0.1, 0.6}) {
      pics.push_back(
          settled(*device, s, eye_at(kMid - 6, 2.5, 126, -0.05, 0.6, m, 0), {b}, settle));
    }
    lab.shot({"wall",
              "A BLAST AT THE WALL'S FOOT",
              "The common blast going off against the 4 m wall from 15 m off, at 0.1 and 0.6 s: "
              "the ball is cut by the scene's depth, not faded against it.",
              "a half ball hugging the wall and the ground, its edges crisp where it meets them, "
              "no fire drawn inside the wall or under the floor",
              {}},
             sheet_of(pics, {"0.10 S", "0.60 S"}, 2), Det::measured);
  }

  // NO TWO ALIKE: twenty rockets on one spot (five at the smoke pass's size), only their seeds
  // apart.
  const int brief = std::min(settle, 4);
  const uint32_t seeds = settle < 4 ? 5 : 20;
  for (const auto& [id, m] : {std::pair{"unlike-early", 0.12}, std::pair{"unlike-fire", 0.35},
                              std::pair{"unlike-smoke", 1.1}}) {
    if (lab.wants(id)) {
      std::vector<gl::Picture> pics;
      std::vector<std::string> names;
      for (uint32_t i = 0; i < seeds; ++i) {
        const gr::Blast b = blast_at(kMid, 0, 108, i, gr::blast_look_by_id("explosion.rocket"));
        pics.push_back(settled(*device, s, eye_at(kMid, 1.7, 100, -0.02, 0.6, m, 0), {b}, brief));
        names.push_back(std::to_string(i + 1));
      }
      const std::string when = fixed(m, 2);
      lab.shot({id,
                "TWENTY ROCKETS ON ONE SPOT, " + when + " S",
                "\"explosion.rocket\" twenty times on the same spot at " + when +
                    " s, each with its own seed (render/blast_nature.hpp).",
                "twenty blasts of one kind, no two alike: size, heat, shape, how much smoke, how "
                "black it is and where it drifts",
                {}},
               sheet_of(pics, names, 5), Det::measured);
    }
  }

  // WHAT IS AROUND IT: one blast (one seed) on open floor, at the wall's foot, under a roof 1.8 m
  // up (felt, not drawn: the yard has none) and beside a body.
  if (lab.wants("rooms")) {
    const auto felt = [](gr::Blast b, double roof, std::span<const gr::BlastBody> bodies) {
      const auto trace = [&](const double from[3], const double dir[3], double reach,
                             gr::RoomHit& hit) {
        bool any = false;
        hit.dist = reach;
        const auto meet = [&](double gap, double toward, double nx, double ny, double nz) {
          if (toward <= 1e-9 || gap / toward >= hit.dist) return;
          hit = {gap / toward, {nx, ny, nz}};
          any = true;
        };
        meet(from[1], -dir[1], 0, 1, 0);
        meet(kWallZ - 0.5 - from[2], dir[2], 0, 0, -1);
        meet(roof - from[1], dir[1], 0, -1, 0);
        return any;
      };
      b.room = gr::feel_room(b.at, b.normal, gr::look_of(b).radius_m * b.scale, trace, bodies);
      return b;
    };
    const gr::BlastLook* rocket = gr::blast_look_by_id("explosion.rocket");
    const gr::BlastBody body{{kMid, 0.9, 129.1}, 0.4, 0.5};
    const gr::Blast open = blast_at(kMid, 0, 130, 5, rocket);
    const gr::Blast foot = blast_at(kMid, 0, kWallZ - 0.9, 5, rocket);
    const std::pair<const char*, gr::Blast> cases[] = {
        {"OPEN FLOOR", felt(open, gr::kOpenM, {})},
        {"WALL'S FOOT", felt(foot, gr::kOpenM, {})},
        {"LOW ROOF", felt(open, 1.8, {})},
        {"BESIDE A BODY", felt(open, gr::kOpenM, {&body, 1})}};
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    for (const auto& [name, b] : cases) {
      for (const double m : {0.06, 0.2, 0.5, 1.4}) {
        // From the side, so what it does against the wall shows.
        gr::FrameView v = eye_at(b.at[0] - 7, 1.7, b.at[2], -0.02, 0.6, m, 0);
        v.heading = 1.5707963267948966;
        pics.push_back(settled(*device, s, v, {b}, brief));
        names.push_back(std::string(name) + " " + fixed(m, 2) + " S");
      }
    }
    lab.shot({"rooms",
              "ONE BLAST IN FOUR PLACES",
              "The same rocket's blast (one seed) on open floor, at the wall's foot, under a roof "
              "1.8 m up (felt but not drawn) and beside a body 0.9 m to its right, from 7 m to "
              "the side (render/blast_room.hpp).",
              "a dome on the open floor; thrown up and away from the wall; a wide pancake under "
              "the roof, its smoke never higher; thinned where the body shelters what is behind",
              {}},
             sheet_of(pics, names, 4), Det::measured);
  }

  // THE FLASH IN THE WORLD: a blast 8 m short of the wall, by day and at night, its flash a local
  // light (flash_lights) lighting the floor round it and the wall's face.
  if (lab.wants("flash")) {
    const std::vector<gr::Blast> bl = {blast_at(kMid, 0, kWallZ - 8, 31)};
    const double eye[4] = {kMid - 4, 1.7, kWallZ - 28, -0.02};
    const std::vector<double> at = {0.03, 0.1, 0.3, 1.0};
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    for (const auto& [sun, when] :
         {std::pair{0.6, "DAY"}, std::pair{-0.05, "DUSK"}, std::pair{-0.4, "NIGHT"}}) {
      for (gl::Picture& p : sequence_of(*device, s, bl, at, eye, sun, settle))
        pics.push_back(std::move(p));
      for (const double m : at) names.push_back(std::string(when) + " " + fixed(m, 2) + " S");
    }
    lab.shot({"flash",
              "THE FLASH LIGHTS THE YARD",
              "The common blast on the floor 8 m short of the wall, from 20 m off, by day, at "
              "dusk and at night, at 0.03, 0.1, 0.3 and 1 s. Each frame its flash (the fireball's "
              "blackbody light, render/explosion.hpp's flash_at) is a local light, so the floor "
              "round it and the wall's face are lit by the fire.",
              "by day the flash barely shows on the sunlit floor; at dusk and at night the floor "
              "round the ball and the wall behind it lit white-hot at once, then orange and "
              "fading as the fire cools, dark again by 1 s with the smoke lit only by the sky",
              {}},
             sheet_of(pics, names, 4), Det::measured);
  }

  // THE SCORCH: one blast on the floor and one at the wall's foot, their marks pressed with the
  // decals (render/marks.hpp) as they go off, the embers glowing and cooling, the soot left.
  if (lab.wants("scorch")) {
    gr::Blast foot = blast_at(kMid + 3, 0.3, kWallZ - 1.0, 41, nullptr, 0.4);
    foot.normal[1] = 0;
    foot.normal[2] = -1;
    const std::vector<gr::Blast> bl = {blast_at(kMid - 3, 0, kWallZ - 7, 43), foot};
    const double eye[4] = {kMid, 2.6, kWallZ - 15, -0.14};
    const std::vector<double> at = {0.3, 1.2, 3.0, 10.0};
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    for (const auto& [sun, when] : {std::pair{0.6, "DAY"}, std::pair{-0.4, "NIGHT"}}) {
      for (gl::Picture& p : sequence_of(*device, s, bl, at, eye, sun, settle))
        pics.push_back(std::move(p));
      for (const double m : at) names.push_back(std::string(when) + " " + fixed(m, 2) + " S");
    }
    // Measured: the GPU scene counts them, and a row with no adapter has none.
    lab.metric("scorch.marks", s.marked, "count", Det::measured);
    lab.shot({"scorch",
              "THE SCORCH IT LEAVES",
              "A blast on the floor 7 m short of the wall and one 0.4 s later at the wall's foot, "
              "from 15 m off and 2.6 m up, by day and at night, at 0.3, 1.2, 3 and 10 s. Each "
              "blast's scorch (render/explosion.hpp's scorch_of) is pressed onto the floor or the "
              "wall's face with engine/detail's decals as it goes off and drawn as the beams "
              "pass's burns (render/marks.hpp).",
              "a dark burnt star under each ball, the wall's on its face and not on the floor; "
              "its embers glowing orange in the first second and a half (bright at night), then "
              "a soot mark with its cracks that stays once the smoke has cleared (by day; at "
              "night, with the fire out, it is as dark as the yard)",
              {}},
             sheet_of(pics, names, 4), Det::measured);
  }

  // THE STAIN UNDER THE SMOKE: blood on the floor before a blast goes off, one pool behind the
  // blast's smoke as the eye sees it and one beside it, nearer the eye and clear of the smoke. The
  // smoke hides the pool behind it as it hides the floor, and leaves the near one seen.
  if (lab.wants("stain")) {
    const gr::Blast b = blast_at(kMid, 0, kWallZ - 12, 47);
    const double eye[4] = {kMid, 2.0, kWallZ - 22, -0.1};
    const ge::detail::Vec3 behind{kMid, 0, kWallZ - 8.5}, before{kMid - 3.2, 0, kWallZ - 17.5};
    const auto stain_at = [](ge::detail::Vec3 at, double size, uint32_t variant) {
      ge::detail::DecalAt d;
      d.at = at;
      d.size_m = size;
      d.kind = ge::detail::DecalKind::blood_pool;
      d.variant = variant;
      d.now_s = -1;  // bled a second before the blast
      d.life_s = -1;
      return d;
    };
    const std::vector<ge::detail::DecalAt> stains = {stain_at(behind, 1.6, 1),
                                                     stain_at(before, 1.2, 2)};
    const std::vector<double> at = {0.15, 0.6, 1.5, 3.0};
    s.stains = stains;
    std::vector<gl::Picture> pics = sequence_of(*device, s, {b}, at, eye, 0.6, settle);
    std::vector<std::string> names;
    names.reserve(at.size());
    for (const double m : at) names.push_back(fixed(m, 2) + " S");
    // How much of each pool still shows at 1.5 s: the picture's change over a box round it made by
    // the pool, under the smoke over in the clear (the same view with no blast). 0: hidden; 1: as
    // seen with no smoke.
    const gr::FrameView v = eye_at(eye[0], eye[1], eye[2], eye[3], 0.6, 1.5, 0);
    const gr::CameraMatrices cam = gr::camera_matrices(v, double(w) / double(h));
    const auto pixel_of = [&](ge::detail::Vec3 p) {
      const float r[4] = {float(p.x - eye[0]), float(p.y - eye[1]), float(p.z - eye[2]), 1};
      float c[4] = {0, 0, 0, 0};
      for (int row = 0; row < 4; ++row)
        for (int k = 0; k < 4; ++k) c[row] += cam.view_proj.m[k * 4 + row] * r[k];
      return std::pair{int((c[0] / c[3] * 0.5 + 0.5) * w), int((0.5 - c[1] / c[3] * 0.5) * h)};
    };
    const auto change = [&](const gl::Picture& a, const gl::Picture& z, ge::detail::Vec3 p) {
      const auto [cx, cy] = pixel_of(p);
      double sum = 0;
      int n = 0;
      for (int y = std::max(cy - 4, 0); y <= std::min(cy + 4, a.height - 1); ++y)
        for (int x = std::max(cx - 6, 0); x <= std::min(cx + 6, a.width - 1); ++x, ++n)
          for (int k = 0; k < 3; ++k) {
            const size_t i = (size_t(y) * size_t(a.width) + size_t(x)) * 4 + size_t(k);
            sum += std::abs(double(a.rgba[i]) - double(z.rgba[i]));
          }
      return n > 0 ? sum / n : 0;
    };
    // The frame's cost on the GPU at 1.5 s with both pools (the marks' pass apart from the
    // beams' since the stain view landed): its span, the median of 31.
    {
      std::vector<double> t;
      t.reserve(31);
      for (int k = 0; k < 31; ++k) t.push_back(draw(*device, s, v, {b}, 0).span_ms);
      std::sort(t.begin(), t.end());
      lab.metric("stain.frame-gpu", t[15], "ms", Det::measured);
    }
    const std::vector<double> one = {1.5};
    const gl::Picture smoke = sequence_of(*device, s, {b}, one, eye, 0.6, settle)[0];
    const gl::Picture clear = sequence_of(*device, s, {}, one, eye, 0.6, settle)[0];
    s.stains.clear();
    const gl::Picture smoke_bare = sequence_of(*device, s, {b}, one, eye, 0.6, settle)[0];
    const gl::Picture clear_bare = sequence_of(*device, s, {}, one, eye, 0.6, settle)[0];
    for (const auto& [name, p] : {std::pair{"behind", behind}, std::pair{"before", before}}) {
      const double seen = change(clear, clear_bare, p);
      lab.metric(std::string("stain.") + name + "-seen",
                 seen > 0 ? change(smoke, smoke_bare, p) / seen : 0, "ratio", Det::measured);
    }
    lab.shot({"stain",
              "BLOOD UNDER THE SMOKE",
              "Two pools of blood bled on the floor a second before a blast goes off 10 m ahead: "
              "one 3.5 m beyond the blast, seen through its smoke, and one nearer the eye and to "
              "its left, clear of it; by day at 0.15, 0.6, 1.5 and 3 s. The pools are the beams "
              "pass's paint (render/marks.hpp), drawn before the particles and the explosions so "
              "the smoke lies over them.",
              "the far pool hidden by the smoke as the floor round it is, showing again as the "
              "smoke thins by 3 s; the near pool dark red at every moment",
              {}},
             sheet_of(pics, names, 4), Det::measured);
  }

  // THE COST: the explosions pass's GPU time (its timestamps) with none, one, 32 and one
  // filling the screen (the eye inside it), each the median of seven. A software adapter books a
  // pass's late pixels on whatever follows it, so `cpu.*` is what a whole frame takes of the
  // processor (every thread's time, which other programs do not stretch) over the same frame with
  // no blast in it: its real price there, and nothing to read on a real GPU.
  auto cpu_ms = [&](const gr::FrameView& v, const std::vector<gr::Blast>& bl) {
    std::vector<double> t;
    t.reserve(15);
    for (int k = 0; k < 15; ++k) {
      const std::clock_t t0 = std::clock();
      draw(*device, s, v, bl, 0);
      t.push_back(1e3 * static_cast<double>(std::clock() - t0) / CLOCKS_PER_SEC);
    }
    std::sort(t.begin(), t.end());
    return t[7];
  };
  auto median_ms = [&](const gr::FrameView& v, const std::vector<gr::Blast>& bl) {
    std::vector<double> t;
    t.reserve(7);
    gr::clear_particles(*device, s.particles);
    for (int k = 0; k < 3; ++k) draw(*device, s, v, bl, 0);
    for (int k = 0; k < 7; ++k) t.push_back(draw(*device, s, v, bl, 0).ms);
    std::sort(t.begin(), t.end());
    return t[3];
  };
  const gr::FrameView far_eye = eye_at(kMid, 1.7, 100, -0.02, 0.6, 0.3, 0);
  const double base = median_ms(far_eye, {});
  const double one = median_ms(far_eye, {centre});
  std::vector<gr::Blast> many;
  many.reserve(32);
  for (uint32_t i = 0; i < 32; ++i) {
    many.push_back(
        blast_at(kMid - 24 + 1.5 * i, 0, 112 + (i % 4) * 5.0, i, nullptr, 0.3 - 0.07 * i));
  }
  const double field = median_ms(far_eye, many);
  const uint32_t drawn32 = s.explosions.drawn;
  const gr::FrameView in_eye = eye_at(kMid, 1.0, 109.5, -0.02, 0.6, 0.3, 0);
  const double in_base = median_ms(in_eye, {});
  const double inside = median_ms(in_eye, {centre});
  lab.metric("timed", s.rec.timed ? 1 : 0, "bool", Det::measured);
  lab.metric("frame.gpu", draw(*device, s, far_eye, {}, 0).frame_ms, "ms", Det::measured);
  lab.metric("pass.none", base, "ms", Det::measured);
  lab.metric("pass.one", one, "ms", Det::measured);
  lab.metric("pass.32", field, "ms", Det::measured);
  lab.metric("pass.filling", inside, "ms", Det::measured);
  lab.metric("pass.filling-empty", in_base, "ms", Det::measured);
  lab.metric("drawn.32", drawn32, "count", Det::measured);
  {
    s.flash = false;  // its light on the ground is another pass's
    const double far_bare = cpu_ms(far_eye, {}), in_bare = cpu_ms(in_eye, {});
    lab.metric("cpu.none", far_bare, "ms", Det::measured);
    lab.metric("cpu.one", cpu_ms(far_eye, {centre}) - far_bare, "ms", Det::measured);
    lab.metric("cpu.32", cpu_ms(far_eye, many) - far_bare, "ms", Det::measured);
    lab.metric("cpu.filling", cpu_ms(in_eye, {centre}) - in_bare, "ms", Det::measured);
    s.flash = true;
  }
  {
    // The march's own pixels: its flash on the ground left out (it lights pixels it costs nothing).
    s.flash = false;
    const gl::Picture bare = draw(*device, s, far_eye, {}, 0).pic;
    const gl::Picture lit = draw(*device, s, far_eye, {centre}, 0).pic;
    s.flash = true;
    const int px = changed(bare, lit);
    lab.metric("pixels.one", px, "px", Det::measured);
    lab.metric("pixels.one-share", 100.0 * px / (w * h), "%", Det::measured);
    if (px > 0) lab.metric("pass.per-mpx", (one - base) / (px / 1e6), "ms", Det::measured);
  }
  lab.shot({"inside",
            "THE EYE INSIDE A BALL",
            "The eye 0.5 m from the blast's centre at 0.3 s: the whole screen is marched.",
            "the screen filled with dense grey-brown smoke lit warm from within, no seam at "
            "the screen's edge",
            {}},
           settled(*device, s, in_eye, {centre}, settle), Det::measured);
  {
    gl::Picture field_pic = settled(*device, s, far_eye, many, settle);
    lab.shot({"field",
              "THIRTY-TWO AT ONCE",
              "32 blasts in four rows 12 to 27 m ahead, each born 0.07 s before the next, seen "
              "when the youngest goes off (ages 0 to 2.2 s); the most the pass draws.",
              "fire and smoke at every stage of a blast's life, sorted: nearer balls over "
              "farther ones",
              {}},
             field_pic, Det::measured);
  }

  // THE STEPS: 6, 10 and 16 through a ball, on scenes of their own.
  if (lab.wants("steps")) {
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    pics.reserve(3);
    names.reserve(3);
    for (const uint32_t steps : {6u, 10u, 16u}) {
      auto dev = ge::gpu::create_device({.label = "gpu-explosion.steps", .validation = 1});
      Scene q;
      if (!dev || !make_scene(*dev, q, w, h, steps)) continue;
      const gr::FrameView v = eye_at(kMid, 1.7, 104, 0.08, 0.6, 0.35, 0);
      pics.push_back(settled(*dev, q, v, {centre}, 1));
      std::vector<double> t;
      t.reserve(5);
      for (int k = 0; k < 3; ++k) draw(*dev, q, v, {centre}, 0);
      for (int k = 0; k < 5; ++k) t.push_back(draw(*dev, q, v, {centre}, 0).ms);
      std::sort(t.begin(), t.end());
      names.push_back(std::to_string(steps) + " STEPS  " + fixed(t[2], 1) + " MS");
      lab.metric("pass.steps-" + std::to_string(steps), t[2], "ms", Det::measured);
    }
    if (!pics.empty()) {
      lab.shot({"steps",
                "THE MARCH'S STEPS",
                "The same blast 6 m ahead at 0.35 s marched in 6, 10 (the default) and 16 "
                "steps, a single frame each (no settling), with the pass's GPU time.",
                "6 steps a little grainier at the billows' edges, 10 and 16 alike",
                {}},
               sheet_of(pics, names, 3), Det::measured);
    }
  }

  // The animation's frames: the day sequence at 30 a second, for a page to play.
  if (frames > 0) {
    std::vector<double> ts;
    ts.reserve(static_cast<size_t>(frames));
    for (int i = 0; i < frames; ++i) ts.push_back((i + 1) / 30.0);
    const std::vector<gl::Picture> pics = sequence(*device, s, shown, ts, 0.6, settle);
    for (size_t i = 0; i < pics.size(); ++i) {
      char id[32];
      std::snprintf(id, sizeof id, "anim-%03zu", i);
      lab.shot({id, "FRAME", "The day sequence at 30 frames a second.", "", {}}, pics[i],
               Det::measured);
    }
  }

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
             "Add it to create_explosions' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-explosion",
    gl::LabKind::picture,
    "engine",
    "engine/render/explosions.hpp",
    "render",
    "Does a blast read as fire and smoke through its life, by day and at dusk, clipped by what "
    "it meets, lighting the yard round it and leaving its scorch, and how little does it cost?",
    {
        {"width", "640", "each view's width, px"},
        {"height", "360", "each view's height, px"},
        {"coarse-from", "640", "march one ray a 2 x 2 block from views this wide (0: never)"},
        {"settle", "6", "frames the march's jitter is averaged over for a still"},
        {"frames", "0", "also N frames of the day sequence at 30 a second (an animation)"},
        {"look", "explosion", "the preset the day, dusk and animation views draw"},
        {"set", "", "knob=value,... turned on that look (render/explosion.hpp's blast_knobs)"},
    },
    "--width=128 --height=72 --settle=2",
    run,
};
GE_LAB(kSpec);

}  // namespace
