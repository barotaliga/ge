// LAB `living-fog`: the distance fog as the light where it lies (engine/render/living_fog.hpp), in
// the living-light labs' rooms or a scene file's world (`--scene`, `--view`), under any sky type.
//
//   FLAT     the fog in its one colour: every wall fades into it alike
//   LIVING   the same fog, as dense, lit by the lamps it can see, the room and the sky
//   THICK    the same at twice the density: it closes at half the distance
//   ROCKET   a bright moving lamp in the fog: its glow, shadowed by what stands before it
//
// The air's cells and their hash are deterministic, so the smoke digest holds the air's solver on
// every platform. The pictures and the times are the machine's.
//
// ge:summary Lab: distance fog in one colour, lit by lamps and sky, twice as thick, round a rocket
// ge:keywords lab gpu fog living-fog distance-fog air-field lamp-halo rocket-glow sky-lit density
// ge:skill render labs
// ge:test tests/render_living_fog_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "gpu_relight_stage.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "relight/air.hpp"
#include "relight/store.hpp"
#include "relight_scene.hpp"

namespace {

namespace gl = ge::lab;
namespace rl = ge::relight;
namespace rs = ge::lab::relight_scene;
namespace st = ge::lab::relight_stage;
using gl::Det;

double now_ms() {
  using Clock = std::chrono::steady_clock;
  return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count();
}

struct Wanted {
  const char *id, *title, *caption, *look_for;
  double live, thick;
  bool rocket;
};

constexpr Wanted kShots[] = {
    {"flat", "ONE COLOUR", "The level's fog in its own colour.",
     "every far wall fading into the same grey, lit or dark", 0, 1, false},
    {"living", "THE LIVING FOG", "The same fog, as dense, made of the light where it lies.",
     "a glow round each lamp in its colour, none of it round a corner; the dark room's fog dark; "
     "under a sky, the sky's colour by direction; no bands, no blocks",
     1, 1, false},
    {"thick", "TWICE AS THICK", "The same at `thick` 2.",
     "the far walls gone at half the distance, the near ones still clear", 1, 2, false},
    {"rocket", "A ROCKET IN THE FOG", "A bright moving lamp ahead of the eye.",
     "its glow in the fog round it, cut off by what stands between", 1, 1, true},
};

// The field as `file` keeps it, or worked out and kept there.
rl::Field field_of(const rs::World& world, const rl::Spec& spec, const std::string& file) {
  rl::Field field;
  if (!file.empty()) {
    std::ifstream in(file, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    std::string why;
    if (!bytes.empty() && rl::read_field(bytes, world.scene, field, why)) return field;
  }
  field = rl::build_field(world.scene, spec, rs::mood_of(world), nullptr, now_ms);
  if (!file.empty()) {
    const std::vector<uint8_t> bytes = rl::write_field(field);
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
  }
  return field;
}

void air_metrics(gl::Lab& lab, const rl::AirField& air, double ms) {
  uint32_t h = 2166136261u;
  size_t open = 0, lamps = 0;
  for (const rl::AirCell& c : air.cells) {
    unsigned char b[sizeof c];
    std::memcpy(b, &c, sizeof c);
    for (const unsigned char v : b) h = (h ^ v) * 16777619u;
    open += c.open == 255;
    for (const uint16_t l : c.lamp) lamps += c.open == 255 && l != rl::kNoLamp;
  }
  lab.metric("air-cells", static_cast<double>(air.cells.size()), "count");
  lab.metric("air-open", static_cast<double>(open), "count");
  lab.metric("air-lamps", static_cast<double>(lamps), "count");
  lab.metric("air-hash", h, "hash");
  lab.metric("air-size", static_cast<double>(air.cells.size() * sizeof(rl::AirCell)) / 1048576,
             "MB");
  lab.metric("air-solve", ms, "ms", Det::measured);
}

// What the picture's passes took on the GPU, the middle of `frames` frames.
void pass_metrics(gl::Lab& lab, ge::gpu::Device& d, st::Stage& s, const rs::World& w,
                  const rl::Field& f, const char* id, const st::Shot& still, int frames,
                  double fly) {
  std::vector<std::pair<std::string, std::vector<double>>> seen;
  uint32_t asks = 0;
  for (int i = 0; i < frames; i++) {
    st::Shot shot = still;
    for (ge::bake::Light& g : shot.guests) g.pos[2] += fly * (i % 16 - 8);
    st::draw_stage(d, s, w, f, shot, false);
    asks = std::max(asks, s.living_fog.jobs);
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
  // The most the air asked about its guests in one frame (kFogAirAsks at most), three rays each.
  lab.metric(std::string(id) + ".asks", asks, "count", Det::measured);
  for (auto& [name, ms] : seen) {
    std::sort(ms.begin(), ms.end());
    lab.metric(std::string(id) + ".gpu." + name, ms[ms.size() / 2], "ms", Det::measured);
  }
}

bool read_shot(gl::Lab& lab, st::Shot& shot) {
  const std::vector<double> at = lab.arg_nums("view"), rgb = lab.arg_nums("colour"),
                            sun = lab.arg_nums("sun");
  if (at.size() != 5 || rgb.size() != 3 || sun.size() != 2) {
    lab.fail("a view, a colour or a sun is short",
             "next: --view=x,y,z,heading,pitch (m, rad), --colour=r,g,b, --sun=elevation,heading");
    return false;
  }
  std::copy_n(at.begin(), 3, shot.eye);
  shot.heading = at[3];
  shot.pitch = at[4];
  shot.sun_elevation = sun[0];
  shot.sun_azimuth = sun[1];
  shot.bright = static_cast<float>(lab.arg_num("bright"));
  shot.dark = static_cast<float>(lab.arg_num("dark"));
  shot.time = lab.arg_num("time");
  shot.sky_lift = lab.arg_num("sky-lift");
  shot.fog.density = lab.arg_num("density");
  shot.fog.alpha = lab.arg_num("alpha");
  shot.fog.bias = lab.arg_num("bias");
  shot.fog.sky = lab.arg_num("sky-share");
  shot.fog.overhead_m = lab.arg_num("overhead");
  shot.fog.banks = lab.arg_num("banks");
  std::fill_n(shot.fog.tint, 3, lab.arg_num("tint"));
  std::copy_n(rgb.begin(), 3, shot.fog.colour);
  const std::string& sky = lab.arg("sky");
  if (sky == "none") return true;
  for (const ge::render::SkyType& t : ge::render::sky_types())
    if (t.name == sky) shot.sky = &t;
  if (shot.sky == nullptr)
    lab.fail("no sky type is named " + sky, "next: pick one from engine/render/sky_style.cpp");
  return shot.sky != nullptr;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  rs::World world;
  const std::string& file = lab.arg("scene");
  if (file.empty()) {
    world = rs::built_in_world();
  } else {
    std::string why;
    if (!rs::read_relight_scene(file, world, why)) {
      lab.fail("the scene could not be read",
               why + "; next: write it again with this build, or leave --scene out");
      return;
    }
  }
  st::Shot shot;
  if (!read_shot(lab, shot)) return;
  rl::Spec spec;
  if (file.empty()) spec.fill = 1;
  const rl::Field field = field_of(world, spec, lab.arg("field"));
  const ge::bake::Bvh tree = ge::bake::build_bvh(world.scene);
  st::Stage stage;
  stage.foggy = true;
  const double began = now_ms();
  stage.air = rl::build_air(field, world.scene, tree);
  air_metrics(lab, stage.air, now_ms() - began);

  auto device = ge::gpu::create_device({});
  if (!device) {
    if (ge::lab::water_scene::gpu_required()) {
      lab.fail("no GPU adapter (GE_GPU_REQUIRE is set)",
               "next: install a Vulkan driver (lavapipe) or unset GE_GPU_REQUIRE; skill: gpu");
      return;
    }
    std::vector<std::string> ids;
    for (const Wanted& s : kShots) ids.emplace_back(s.id);
    ge::lab::water_scene::placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  if (!st::create_stage(d, stage, world, field, w, h)) {
    lab.fail("the living fog's pipelines failed",
             "next: read the error lines above; run make shaders-check; skill: render");
    return;
  }
  for (const Wanted& want : kShots) {
    if (!lab.wants(want.id)) continue;
    st::Shot s = shot;
    s.fog.live = want.live;
    s.fog.thick = want.thick * lab.arg_num("thick");
    const std::vector<double> at = lab.arg_nums("rocket");
    for (size_t r = 0; want.rocket && r + 3 <= at.size(); r += 3) {
      ge::bake::Light fire;
      std::copy_n(at.begin() + static_cast<std::ptrdiff_t>(r), 3, fire.pos);
      const double colour[3] = {16, 9, 3.5};
      std::copy_n(colour, 3, fire.colour);
      fire.radius = 0.2;
      fire.core = 0.4;
      fire.reach = 9;
      s.guests.push_back(fire);
    }
    // The fog's light is a mean over the last frames.
    for (int i = 0; i < 12; i++) st::draw_stage(d, stage, world, field, s, false);
    const gl::Picture p = st::draw_stage(d, stage, world, field, s);
    lab.shot({want.id,
              want.title,
              want.caption,
              want.look_for,
              {{"size", std::to_string(w) + "x" + std::to_string(h)},
               {"density", lab.arg("density")},
               {"sky", lab.arg("sky")}}},
             p, Det::measured);
    const int frames = static_cast<int>(lab.arg_num("frames"));
    if (frames > 0)
      pass_metrics(lab, d, stage, world, field, want.id, s, frames, lab.arg_num("fly"));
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
    "living-fog",
    gl::LabKind::picture,
    "engine",
    "engine/render/living_fog.hpp",
    "render",
    "Does the distance fog take the light of the lamps, the room and the sky where it lies, with "
    "no light through a wall, at the density the level asks for?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"scene", "", "a scene file instead of the built-in rooms (relight_scene.hpp)"},
     {"field", "", "a file that keeps the world's light field between runs"},
     {"view", "1.2,1.7,4.4,-2.55,-0.08", "the eye: x,y,z,heading,pitch (m, rad)"},
     {"sky", "none", "a sky type (sky_types) behind the open faces; none: each its own colour"},
     {"sky-lift", "1", "FrameView::sky_lift"},
     {"sun", "0.5,0", "the sun's elevation and heading, rad"},
     {"density", "0.12", "FlatFog::density, 1/m"},
     {"thick", "1", "FlatFog::thick, times each shot's own"},
     {"colour", "0.3,0.3,0.32", "FlatFog::colour, linear"},
     {"alpha", "1", "FlatFog::alpha"},
     {"bias", "0", "FlatFog::bias"},
     {"sky-share", "0", "FlatFog::sky"},
     {"overhead", "28", "FlatFog::overhead_m, how deep the fog lies between the eye and the sky"},
     {"tint", "0.6", "FlatFog::tint, grey"},
     {"banks", "0.35", "FlatFog::banks"},
     {"rocket", "-0.9,1.4,1.2", "where the rocket's light is, m; more threes, more rockets"},
     {"fly", "0", "m the rockets go along z each frame timed"},
     {"time", "1", "the lamps' flicker and the banks' drift at this time, s"},
     {"bright", "1", "the light shown, times this"},
     {"dark", "0", "the dimmest light shown up to 1 + this stronger"},
     {"frames", "0", "frames a view is timed over (0: untimed)"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
