// LAB `gpu-relight`: the living light (engine/relight, engine/render/relight.hpp). A world is taken
// in (two rooms built here, or `--scene=<file>`), its light field worked out on the CPU, and the
// world drawn lit by it: each wall by the lamps it can see, at the pixel, with the room's bounce.
//
//   ROOM     the rooms as shown, then the light alone
//   FIGURE   a stand-in of balls beside the pillar: lit by the lamps it sees, its shadow on the
//            floor and on itself taken out of each lamp's own light
//   BLAST    a bright moving lamp behind the pillar: its shadows and its bounce, the same frame
//   DARK     every lamp put out: only the lava's glow and the bounce it makes are left
//
// The field's counts and its hash are deterministic, so the smoke digest holds the solver on every
// platform. The pictures and the times are the machine's.
//
// ge:summary Lab: a world lit live by the lamps its walls see: rooms, a figure, a blast, lamps out
// ge:keywords lab gpu relight living-light light-field shadow figure blast bounce lamps solve-time
// ge:skill render labs
// ge:test tests/render_relight_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu_relight_stage.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "relight_scene.hpp"

namespace {

namespace gl = ge::lab;
namespace libm = ge::core::libm;
namespace rl = ge::relight;
namespace rs = ge::lab::relight_scene;
namespace st = ge::lab::relight_stage;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

double now_ms() {
  using Clock = std::chrono::steady_clock;
  return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count();
}

// FNV-1a over a vector's bytes, 32 bits of it (a metric is a double).
template <class T>
uint32_t mix(uint32_t h, const std::vector<T>& v) {
  const auto* p = reinterpret_cast<const unsigned char*>(v.data());
  for (size_t i = 0; i < v.size() * sizeof(T); i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

struct Ball {
  double at[3], size[3];
};

// A ball as rings of quads, its middle and half sizes in the model's frame.
void add_ball(ge::render::MorphModel& m, const Ball& b) {
  constexpr int kAround = 20, kUp = 12;
  const auto first = static_cast<uint32_t>(m.uv.size() / 2);
  for (int j = 0; j <= kUp; j++) {
    for (int i = 0; i <= kAround; i++) {
      const double a = i * 6.283185307179586 / kAround,
                   e = (j / double{kUp} - 0.5) * 3.141592653589793;
      const double way[3] = {libm::cos(e) * libm::sin(a), libm::sin(e),
                             libm::cos(e) * libm::cos(a)};
      double n[3], len = 0;
      for (int k = 0; k < 3; k++) {
        m.positions[0].push_back(static_cast<float>(b.at[k] + way[k] * b.size[k]));
        n[k] = way[k] / b.size[k];
        len += n[k] * n[k];
      }
      for (const double k : n) m.normals[0].push_back(static_cast<float>(k / std::sqrt(len)));
      m.uv.push_back(static_cast<float>(i) / kAround);
      m.uv.push_back(static_cast<float>(j) / kUp);
    }
  }
  for (uint32_t j = 0; j < kUp; j++) {
    for (uint32_t i = 0; i < kAround; i++) {
      const uint32_t p = first + j * (kAround + 1) + i, q = p + kAround + 1;
      for (const uint32_t k : {p, p + 1, q + 1, p, q + 1, q}) m.indices.push_back(k);
    }
  }
}

// Somebody 1.8 m tall made of balls, one arm held out before the chest: a figure that shades
// itself.
ge::render::MorphModel stand_in() {
  ge::render::MorphModel m;
  m.positions.resize(1);
  m.normals.resize(1);
  const Ball parts[] = {
      {{0, 1.62, 0}, {0.13, 0.17, 0.14}},    {{0, 1.15, 0}, {0.24, 0.36, 0.17}},
      {{-0.12, 0.42, 0}, {0.1, 0.44, 0.11}}, {{0.12, 0.42, 0}, {0.1, 0.44, 0.11}},
      {{-0.33, 1.1, 0}, {0.08, 0.36, 0.09}}, {{0.2, 1.3, 0.34}, {0.07, 0.07, 0.36}}};
  for (const Ball& b : parts) add_ball(m, b);
  m.skin.width = m.skin.height = 4;
  for (int i = 0; i < 16; i++) m.skin.rgba.insert(m.skin.rgba.end(), {172, 166, 156, 255});
  m.skin.marks.assign(16, 0);
  return m;
}

// The same body in brushed metal: a figure whose skin has a material.
ge::render::MorphModel in_metal() {
  ge::render::MorphModel m = stand_in();
  auto& s = m.skin.surface;
  s.width = s.height = 4;
  for (int i = 0; i < 16; i++) s.rgba.insert(s.rgba.end(), {255, 90, 255, 255});
  return m;
}

struct Wanted {
  const char *id, *title, *caption, *look_for;
  st::Shot shot;
  float lamps = 1;  // every lamp's level
};

st::Shot look(double x, double y, double z, double heading, double pitch) {
  st::Shot s;
  s.eye[0] = x;
  s.eye[1] = y;
  s.eye[2] = z;
  s.heading = heading;
  s.pitch = pitch;
  return s;
}

std::vector<Wanted> built_in_shots() {
  std::vector<Wanted> out;
  const st::Shot room = look(1.2, 1.7, 4.4, -2.55, -0.08);
  out.push_back(
      {"room", "THE ROOM", "Two rooms, a pillar, a grating under a lamp, two flames.",
       "the grating's bars drawn sharp near them and soft on the floor; colour from the red "
       "pillar on the walls by it; no square or stair-stepped shadow",
       room});
  st::Shot light = room;
  light.show = st::Show::light;
  out.push_back({"light", "THE LIGHT ALONE", "The same view without the walls' paint.",
                 "no seams between tiles; the shade lit by the bounce, darker in the corners",
                 light});
  st::Shot figure = look(0.4, 1.6, 3.2, -2.1, -0.16);
  figure.figures.push_back({0, 0, {-2.6, 0, 1.4}, 0.9});
  figure.figures.push_back({1, 0, {-1.3, 0, 0.2}, 0.4});
  out.push_back(
      {"figure", "SOMEBODY UNDER THE LAMP",
       "Two stand-ins of balls beside the pillar, one of metal, lit by the lamps they can see.",
       "a shadow at its feet, sharp there and softer farther off; the arm's shadow on the "
       "chest; its dark side lit by the room and not black; the lamps' gleam on the metal",
       figure});
  st::Shot door = room;
  door.doors.push_back({{1.9f, 0.8f, 0.6f}, {2.1f, 5, 5}});
  out.push_back(
      {"door", "A DOOR COMING DOWN",
       "The room again, the way to the other room shut down to 0.8 m by a door behind the "
       "eye.",
       "the other room's cold light gone from the walls and left on the floor alone; the "
       "warm lamps as they were",
       door});
  st::Shot blast = room;
  blast.show = st::Show::picture;
  ge::bake::Light bang;
  bang.pos[0] = -3.6;
  bang.pos[1] = 1;
  bang.pos[2] = 0.9;
  bang.colour[0] = 16;
  bang.colour[1] = 9;
  bang.colour[2] = 3.5;
  bang.radius = 0.25;
  bang.core = 0.4;
  bang.reach = 9;
  blast.guests.push_back(bang);
  out.push_back(
      {"blast", "A BLAST BEHIND THE PILLAR", "A bright moving lamp left of the pillar.",
       "the pillar throws a shadow away from the blast; the far walls warmed by its bounce",
       blast});
  // The first room flooded knee-deep: the same pool lit by one grey number, then by its grid.
  static constexpr const char* kPools[][4] = {
      {"slime-grey", "SLIME UNDER ONE GREY LIGHT", "slime", "SLIME UNDER THE LAMPS"},
      {"water-grey", "WATER UNDER ONE GREY LIGHT", "water", "WATER UNDER THE LAMPS"},
      {"lava-grey", "LAVA UNDER ONE GREY LIGHT", "lava", "LAVA UNDER THE LAMPS"}};
  st::Shot flooded = look(1.4, 2.1, 4.4, -2.45, -0.3);
  for (const auto& p : kPools) {
    flooded.pool++;
    flooded.pool_living = false;
    out.push_back({p[0], p[1], "The room flooded, the pool lit by the mean of its light, grey.",
                   "the pool the same all over, whatever lamp stands near it", flooded});
    flooded.pool_living = true;
    out.push_back({p[2], p[3], "The same pool lit by its own grid of light.",
                   "bright and warm by the flames and under the lamp, dark behind the pillar, as "
                   "the walls beside it",
                   flooded});
  }
  out.push_back(
      {"dark", "EVERY LAMP OUT", "The lamps at level 0: the bounce has followed them.",
       "the lava trough's glow on the walls round it and nothing left of the lamps' bounce",
       look(3.2, 1.7, 3.6, 2.9, -0.2), 0});
  return out;
}

void field_metrics(gl::Lab& lab, const rl::Field& f, const rl::Stats& stats) {
  lab.metric("tiles", static_cast<double>(f.tiles.size()), "count");
  lab.metric("view-pages", static_cast<double>(f.page_count()), "count");
  lab.metric("links", static_cast<double>(f.links.size()), "count");
  uint32_t h = mix(mix(mix(2166136261u, f.pages), f.rest), f.lean);
  std::vector<float> weights;
  weights.reserve(f.links.size());
  for (const rl::Link& l : f.links) weights.push_back(l.weight);
  lab.metric("field-hash", mix(h, weights), "hash");
  const size_t rest = f.rest.size() / 3;
  const double bytes = static_cast<double>(f.pages.size() + rest * 4 + f.lean.size() +
                                           f.links.size() * 4 + f.tiles.size() * 64);
  lab.metric("field-size", bytes / 1048576, "MB");
  lab.metric("solve.lamps", stats.ms_lamps, "ms", Det::measured);
  lab.metric("solve.bounce", stats.ms_gather, "ms", Det::measured);
  lab.metric("solve", stats.ms_lattice + stats.ms_lamps + stats.ms_gather + stats.ms_finish, "ms",
             Det::measured);
}

// What the picture's passes took on the GPU, the middle of `frames` frames.
void pass_metrics(gl::Lab& lab, ge::gpu::Device& d, st::Stage& s, const rs::World& w,
                  const rl::Field& f, const Wanted& want, int frames) {
  std::vector<std::pair<std::string, std::vector<double>>> seen;
  for (int i = 0; i < frames; i++) {
    st::draw_stage(d, s, w, f, want.shot, false);
    s.rec.wait(d);
    for (int p = 0; p < s.rec.stats.count; p++) {
      const ge::render::PassStat& pass = s.rec.stats.passes[static_cast<size_t>(p)];
      if (!(pass.gpu_ms >= 0)) continue;
      auto at = std::find_if(seen.begin(), seen.end(),
                             [&](const auto& row) { return row.first == pass.name; });
      if (at == seen.end()) at = seen.insert(seen.end(), {std::string(pass.name), {}});
      at->second.push_back(pass.gpu_ms);
    }
  }
  for (auto& [name, ms] : seen) {
    std::sort(ms.begin(), ms.end());
    lab.metric(std::string(want.id) + ".gpu." + name, ms[ms.size() / 2], "ms", Det::measured);
  }
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  const int frames = static_cast<int>(lab.arg_num("frames"));
  rs::World world;
  const std::string& file = lab.arg("scene");
  std::vector<Wanted> shots = built_in_shots();
  if (file.empty()) {
    world = rs::built_in_world();
  } else {
    std::string why;
    if (!rs::read_relight_scene(file, world, why)) {
      lab.fail("the scene could not be read",
               why + "; next: write it again with this build, or leave --scene out");
      return;
    }
    const std::vector<double> at = lab.arg_nums("view");
    if (at.size() != 5) {
      lab.fail("a scene file needs a view", "next: --view=x,y,z,heading,pitch (m, rad)");
      return;
    }
    const st::Shot view = look(at[0], at[1], at[2], at[3], at[4]);
    shots = {
        {"view", "THE VIEW", "The scene file's world lit live.", "soft edges, no seams", view}};
  }
  rl::Spec spec;
  spec.mood = lab.arg_num("mood");
  if (file.empty()) spec.fill = 1;  // its paint is as light as a wall's
  rl::Stats stats;
  const rl::Field field = rl::build_field(world.scene, spec, rs::mood_of(world), &stats, now_ms);
  field_metrics(lab, field, stats);

  auto device = ge::gpu::create_device({});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU adapter (GE_GPU_REQUIRE is set)",
               "next: install a Vulkan driver (lavapipe) or unset GE_GPU_REQUIRE; skill: gpu");
      return;
    }
    std::vector<std::string> ids;
    ids.reserve(shots.size());
    for (const Wanted& s : shots) ids.emplace_back(s.id);
    placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  st::Stage stage;
  if (file.empty() && std::any_of(shots.begin(), shots.end(), [&](const Wanted& s) {
        return s.shot.pool >= 0 && lab.wants(s.id);
      })) {
    for (const char* liquid : {"slime-sludge", "", "lava-crusted"})
      stage.pools.push_back({{-6, -5, 2, 5}, 0.35, liquid, {}, 0});
  }
  if (!st::create_stage(d, stage, world, field, w, h, {stand_in(), in_metal()})) {
    lab.fail("the living light's pipelines failed",
             "next: read the error lines above; run make shaders-check; skill: render");
    return;
  }
  for (Wanted& want : shots) {
    if (!lab.wants(want.id)) continue;
    want.shot.bright = static_cast<float>(lab.arg_num("bright"));
    want.shot.dark = static_cast<float>(lab.arg_num("dark"));
    want.shot.lamps = want.lamps;
    // The bounce goes round in two frames, so a change needs a few to come home.
    const int settle = want.shot.guests.empty() && want.lamps == 1 ? 0 : 32;
    for (int i = 0; i < settle; i++) st::draw_stage(d, stage, world, field, want.shot, false);
    const gl::Picture p = st::draw_stage(d, stage, world, field, want.shot);
    lab.shot({want.id,
              want.title,
              want.caption,
              want.look_for,
              {{"size", std::to_string(w) + "x" + std::to_string(h)}, {"mood", lab.arg("mood")}}},
             p, Det::measured);
    if (frames > 0) pass_metrics(lab, d, stage, world, field, want, frames);
  }
  for (const st::Pool& p : stage.pools) {
    const std::string of = "pool." + (p.liquid.empty() ? std::string("water") : p.liquid);
    lab.metric(of + ".build", p.ms_build, "ms", Det::measured);
    lab.metric(of + ".light", p.ms_light, "ms", Det::measured);
  }
  const int errors = static_cast<int>(d.errors.load());
  const int late = static_cast<int>(d.pipelines_after_load);
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0 || late != 0) {
    lab.fail("the device reported " + std::to_string(errors) + " errors and " +
                 std::to_string(late) + " pipelines built after the load",
             "next: read the validation lines above; run make shaders-check; skill: gpu");
  }
}

const gl::LabSpec kSpec{
    "gpu-relight",
    gl::LabKind::picture,
    "engine",
    "engine/render/relight.hpp",
    "render",
    "Is a world lit by the lamps its walls can see, live, with soft edges, a figure's own shadows "
    "and a blast's bounce, the liquids in it as the walls round them, and what does it cost?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"scene", "", "a scene file instead of the built-in rooms (relight_scene.hpp)"},
     {"view", "", "the eye in a scene file's world: x,y,z,heading,pitch (m, rad)"},
     {"mood", "0", "1: as bright as the scene's own lightmap; 0: the lamps' own light"},
     {"bright", "1", "the light shown, times this"},
     {"dark", "0", "the dimmest light shown up to 1 + this stronger"},
     {"frames", "0", "frames a view is timed over (0: untimed)"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
