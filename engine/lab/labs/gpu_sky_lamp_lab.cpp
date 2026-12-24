// LAB `sky-lamp`: the drawn sky as the lamp over a world (engine/render/sky_lamp.hpp). A walled
// yard with a porch, built here, or `--scene=<file>`, is solved once under a clear noon; then each
// sky is drawn over it and its light handed to that same field, as a game does frame by frame.
//
//   UNLIT     the sky drawn and none of its light: the world by its lamps alone
//   NOON      a clear blue noon; HIDDEN the same sun behind a heap of cloud
//   OVERCAST  a grey lid; SUNSET a low red sun on one side
//   MOON      a full moon; NIGHT no moon at all
//   and painted skies: BLAZE (a fire low on one side), DUSK (a dark lid)
//
// The table says what each sky gives level ground and a figure's six sides. The field's hash is
// taken under a dome of plain numbers, so the smoke digest holds the solver on every platform; the
// skies' own numbers and the pictures are measured.
//
// ge:summary Lab: a world lit by the drawn sky: noon, cloud before the sun, overcast, dusk, moon
// ge:keywords lab gpu sky-lamp skylight dome sky sun moon clouds overcast sunset outdoor yard porch
// ge:skill render labs
// ge:test tests/render_sky_lamp_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "gpu_relight_stage.hpp"
#include "lab/lab.hpp"
#include "lab/labs/cloud_stack.hpp"
#include "lab/labs/water_scene.hpp"
#include "relight_scene.hpp"
#include "render/night.hpp"
#include "render/sky_lamp.hpp"
#include "render/sky_style.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace rl = ge::relight;
namespace rs = ge::lab::relight_scene;
namespace st = ge::lab::relight_stage;
using gl::Det;

constexpr double kDeg = 3.14159265358979323846 / 180;

struct Sky {
  const char *id, *title, *caption, *look_for;
  double sun, azimuth;  // degrees up, and round from +z
  double moon = -90;    // degrees up; its light a full moon's
  const char* clouds = "";
  double cover = -1;    // the first layer's; negative: its kind's own
  double overcast = 0;  // the grey day's lid (Weather::cover)
  const char* style = "earth";
  bool lit = true, hidden = false;  // hidden: the clock run on until a cloud stands before the sun
};

constexpr Sky kSkies[] = {
    {"unlit", "THE LAMPS ALONE", "The sky drawn, none of its light on the world.",
     "a bright sky over a yard as dark as a cellar: what the sky's lamp is for", 52, 150, -90, "",
     -1, 0, "earth", false},
    {"noon", "A CLEAR NOON", "The sun and the blue sky.",
     "grass and walls bright, the figure lit from every side and most from the sun's; the porch "
     "dimmer the farther in, no hard edge",
     52, 150},
    {"hidden", "A CLOUD BEFORE THE SUN", "The same noon, a heap of cloud before the sun.",
     "dimmer and flatter than noon, the light still broad and from above", 52, 150, -90, "cumulus",
     0.5, 0, "earth", true, true},
    {"overcast", "A GREY LID", "No sun to be seen; the whole sky one lamp.",
     "even light, every side of the figure alike but its underside", 40, 150, -90, "", -1, 1},
    {"sunset", "A LOW RED SUN", "The sun four degrees up.",
     "warm light on what faces it, blue from the other side of the sky", 4, 100},
    {"moon", "A FULL MOON", "The sun long gone.",
     "cool and dim, brighter toward the moon, the porch's lamp the warmest thing there", -40, 150,
     48},
    {"night", "NO MOON", "The dark sky alone.", "the porch's lamp is all but all of the light", -40,
     150},
    {"blaze", "A PAINTED FIRE", "An orange lid, a white fire low on one side.",
     "orange light, whiter from the fire's side", 40, 150, -90, "", -1, 0, "blaze"},
    {"dusk", "A PAINTED DARK LID", "A low dark lid of brown streaks.",
     "a little brown light and no more", 40, 150, -90, "", -1, 0, "dusk"},
};

gr::FrameView view_under(const Sky& s, double time) {
  gr::FrameView v;
  v.time_s = time;
  v.toe = false;
  v.sun_elevation = s.sun * kDeg;
  v.sun_azimuth = s.azimuth * kDeg;
  gr::sky_style_named(s.style, v.style);
  if (s.clouds[0] != 0) gl::lay_clouds(s.clouds, s.cover, time, v);
  v.weather.cover = s.overcast;
  if (s.overcast > 0) v.weather.sun_pass = 1 - s.overcast;
  if (s.sun < 0) {
    const gr::Moon moon{s.moon * kDeg, s.azimuth * kDeg, s.moon > 0 ? 1.0 : 0.0, 384400};
    gr::set_night(v, moon, 46, 120);
  }
  return v;
}

// The sky with a cloud well before its sun, if the wind brings one within ten minutes.
gr::FrameView settled(const Sky& s, const gr::SkyLampSpec& spec) {
  double best = 2, at = 0;
  for (double t = 0; s.hidden && t < 600 && best > 0.1; t += 15) {
    const double pass = gr::sky_light(view_under(s, t), spec).pass;
    if (pass >= best) continue;
    best = pass;
    at = t;
  }
  return view_under(s, at);
}

// A dome of plain numbers: blue overhead, warm on one side.
ge::bake::SkyDome plain_dome() {
  ge::bake::SkyDome d;
  for (size_t p = 0; p < d.light.size(); p++) {
    const auto n = static_cast<float>(p);
    d.light[p] = {0.25f + n / 32, 0.375f + n / 64, 0.75f};
  }
  return d;
}

template <class T>
uint32_t mix(uint32_t h, const std::vector<T>& v) {
  const auto* p = reinterpret_cast<const unsigned char*>(v.data());
  for (size_t i = 0; i < v.size() * sizeof(T); i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

double lum(const float c[3]) {
  return 0.2126 * double{c[0]} + 0.7152 * double{c[1]} + 0.0722 * double{c[2]};
}

std::string fixed(double x, int digits) {
  char text[32];
  std::snprintf(text, sizeof text, "%.*f", digits, x);
  return text;
}

double now_us() {
  using Clock = std::chrono::steady_clock;
  return std::chrono::duration<double, std::micro>(Clock::now().time_since_epoch()).count();
}

// The pixels of the room behind the yard's sky, by its pink.
size_t pink_pixels(const gl::Picture& p) {
  size_t n = 0;
  for (size_t i = 0; i + 3 < p.rgba.size(); i += 4)
    n += p.rgba[i] > p.rgba[i + 1] + 60 && p.rgba[i + 2] > p.rgba[i + 1] + 60 ? 1 : 0;
  return n;
}

void field_metrics(gl::Lab& lab, const rs::World& w, const rl::Spec& spec) {
  ge::bake::Scene plain = w.scene;
  plain.dome = plain_dome();
  const rl::Field f = rl::build_field(plain, spec);
  size_t to_sky = 0;
  std::vector<float> weights;
  weights.reserve(f.links.size());
  const size_t first = f.tiles.size() + f.glows.size();
  for (const rl::Link& l : f.links) {
    weights.push_back(l.weight);
    to_sky += l.tile >= first ? 1 : 0;
  }
  lab.metric("tiles", static_cast<double>(f.tiles.size()), "count");
  lab.metric("links", static_cast<double>(f.links.size()), "count");
  lab.metric("links-to-sky", static_cast<double>(to_sky), "count");
  lab.metric("field-hash", mix(mix(mix(2166136261u, f.pages), f.rest), weights), "hash");
}

void run(gl::Lab& lab) {
  const auto width = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t height = width * 9 / 16;
  gr::SkyLampSpec lamp;
  lamp.strength = lab.arg_num("strength");
  lamp.curve = lab.arg_num("curve");
  rs::World world;
  const std::string& file = lab.arg("scene");
  std::vector<double> at = {5.6, 1.7, 5.0, -2.45, -0.06}, stand = {2.6, 0, -0.4};
  if (file.empty()) {
    world = rs::yard_world();
  } else {
    std::string why;
    if (!rs::read_relight_scene(file, world, why)) {
      lab.fail("the scene could not be read",
               why + "; next: write it again with this build, or leave --scene out");
      return;
    }
    at = lab.arg_nums("view");
    if (at.size() != 5) {
      lab.fail("a scene file needs a view", "next: --view=x,y,z,heading,pitch (m, rad)");
      return;
    }
    stand = lab.arg_nums("stand");
  }
  rl::Spec spec;
  spec.mood = 0;
  if (file.empty()) {
    spec.fill = 1;
    field_metrics(lab, world, spec);
    rs::add_room_behind_sky(world);
  }

  std::vector<Sky> skies(std::begin(kSkies), std::end(kSkies));
  const std::string named = lab.arg("sky");
  if (!named.empty()) {
    gr::SkyStyle style;
    if (!gr::sky_style_named(named, style)) {
      lab.fail("--sky=" + named + " is no sky type",
               "next: give one of " + std::string(gr::sky_type_list()));
      return;
    }
    skies = {skies[0], skies[1]};
    skies[1].id = "lit";
    skies[1].title = "LIT BY ITS SKY";
    skies[1].caption = "The same world with its sky's own light on it.";
    for (Sky& s : skies) s.style = named.c_str();
  }
  // Every sky's light, and what it gives somebody stood in the open.
  world.scene.dome = gr::sky_light(view_under(skies[1], 0), lamp).dome;
  const rl::Field field = rl::build_field(world.scene, spec);
  const ge::bake::Bvh tree = ge::bake::build_bvh(world.scene);
  struct Drawn {
    const Sky* sky;
    gr::FrameView view;
    gr::SkyLight light;
  };
  std::vector<Drawn> drawn;
  gl::LabTable table;
  table.title = "WHAT EACH SKY GIVES";
  table.columns = {"sky", "level ground", "sun let by", "body: top", "under", "sides"};
  for (const Sky& s : skies) {
    if (!lab.wants(s.id)) continue;
    Drawn d{&s, settled(s, lamp), {}};
    d.light = gr::sky_light(d.view, lamp);
    if (!s.lit) {
      d.light.dome = {};
      d.light.level = 0;
    }
    std::string sides = "-", top = "-", under = "-";
    if (stand.size() == 3) {
      const double mid[3] = {stand[0], stand[1] + 0.9, stand[2]};
      const rl::BodyLight b =
          rl::light_body(field, world.scene, tree, mid, 0.9, {}, {}, {.sky = &d.light.dome});
      top = fixed(lum(b.cube[2]), 3);
      under = fixed(lum(b.cube[3]), 3);
      sides = fixed(lum(b.cube[0]), 3) + " " + fixed(lum(b.cube[1]), 3) + " " +
              fixed(lum(b.cube[4]), 3) + " " + fixed(lum(b.cube[5]), 3);
    }
    table.rows.push_back(
        {s.id, fixed(d.light.level, 3), fixed(d.light.pass, 2), top, under, sides});
    lab.metric(std::string(s.id) + ".level", d.light.level, "light", Det::measured);
    lab.metric(std::string(s.id) + ".pass", d.light.pass, "share", Det::measured);
    drawn.push_back(d);
  }
  lab.table(table, Det::measured);
  {
    gr::SkyLamp kept;
    gr::FrameView v = view_under(kSkies[2], 0);
    gr::update_sky_lamp(kept, v, lamp);
    constexpr int kFrames = 200;
    const double from = now_us();
    for (int i = 0; i < kFrames; i++) {
      v.time_s += 1.0 / 120;
      gr::update_sky_lamp(kept, v, lamp);
    }
    lab.metric("a-frame", (now_us() - from) / kFrames, "us", Det::measured);
  }

  auto device = ge::gpu::create_device({});
  if (!device) {
    if (ge::lab::water_scene::gpu_required()) {
      lab.fail("no GPU adapter (GE_GPU_REQUIRE is set)",
               "next: install a Vulkan driver (lavapipe) or unset GE_GPU_REQUIRE; skill: gpu");
      return;
    }
    std::vector<std::string> ids;
    ids.reserve(drawn.size());
    for (const Drawn& d : drawn) ids.emplace_back(d.sky->id);
    ge::lab::water_scene::placeholders(lab, ids, width, height);
    return;
  }
  ge::gpu::Device& d = *device;
  st::Stage stage;
  stage.foggy = stage.clouded = true;
  std::vector<gr::MorphModel> models;
  if (stand.size() == 3) models = {st::stand_in()};
  if (!st::create_stage(d, stage, world, field, width, height, std::move(models))) {
    lab.fail("the sky lamp's pipelines failed",
             "next: read the error lines above; run make shaders-check; skill: render");
    return;
  }
  for (const Drawn& one : drawn) {
    st::Shot shot;
    std::copy_n(at.begin(), 3, shot.eye);
    shot.heading = at[3];
    shot.pitch = at[4];
    shot.time = one.view.time_s;
    // What is lit is as bright on the screen whatever the eye makes of the hour.
    shot.bright = static_cast<float>(lab.arg_num("bright") / one.light.white);
    shot.dark = static_cast<float>(lab.arg_num("dark"));
    if (stand.size() == 3) shot.figures.push_back({0, 0, {stand[0], stand[1], stand[2]}, 0.6});
    shot.under = &one.view;
    shot.dome = &one.light.dome;
    // The bounce goes round in two frames, so another sky needs a few to come home.
    stage.history = {};
    for (int i = 0; i < 32; i++) st::draw_stage(d, stage, world, field, shot, false);
    gl::Picture picture = st::draw_stage(d, stage, world, field, shot);
    if (file.empty())
      if (const size_t seen = pink_pixels(picture); seen > 0)
        lab.fail("the room behind the sky shows in \"" + std::string(one.sky->id) + "\" (" +
                     std::to_string(seen) + " pixels)",
                 "next: a sky face hides what stands behind it: gpu_relight_world.wgsl, sky_faces");
    lab.shot({one.sky->id,
              one.sky->title,
              one.sky->caption,
              one.sky->look_for,
              {{"light on level ground", fixed(one.light.level, 3)},
               {"strength", lab.arg("strength")},
               {"curve", lab.arg("curve")}}},
             picture, Det::measured);
  }
  const int errors = static_cast<int>(d.errors.load());
  lab.metric("gpu-errors", errors, "count");
  if (errors != 0)
    lab.fail("the device reported " + std::to_string(errors) + " errors",
             "next: read the validation lines above; run make shaders-check; skill: gpu");
}

const gl::LabSpec kSpec{
    "sky-lamp",
    gl::LabKind::picture,
    "engine",
    "engine/render/sky_lamp.hpp",
    "render",
    "Does the sky a frame draws light the world under it as broadly, as brightly and in the "
    "colours "
    "it shows, and does that light follow the sun, the moon and the clouds?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"scene", "", "a scene file instead of the built-in yard (relight_scene.hpp)"},
     {"view", "", "the eye in a scene file's world: x,y,z,heading,pitch (m, rad)"},
     {"stand", "", "where a figure stands in a scene file's world: x,y,z (m); none: nobody"},
     {"sky", "", "one sky type alone, unlit and lit, in place of the nine"},
     {"strength", "1", "SkyLampSpec::strength"},
     {"curve", "0.75", "SkyLampSpec::curve"},
     {"bright", "1", "the light shown, times this"},
     {"dark", "0", "the dimmest light shown up to 1 + this stronger"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
