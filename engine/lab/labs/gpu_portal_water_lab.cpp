// LAB `gpu-portal-water`: a teleporter's standing water (engine/render/portal_water.hpp,
// engine/water/standing.hpp). The windows lab's rooms with water in the hole between them, or a
// scene file with faces of stuff `portal`; somebody stands, walks up, goes through, and shoots.
//
//   FACING   straight on: the far room bent through it, the eye's own figure on it
//   ASLANT   at a shallow angle: the near room mirrored far more than seen through
//   REACHES  somebody right before it: arms of water stand out round them
//   SHOT     a tenth of a second after a bullet: a dent, a ring, drops out of both faces
//   ENTERED  a tenth of a second after somebody went in: the crown on the side they went in by
//   COLUMN   the same water standing as a round column in the room, and one shot through
//
// The water's own numbers (the heights, the drops) are deterministic and held by the digest; the
// pictures and the times are the machine's.
//
// ge:summary Lab: a teleporter's water: facing, aslant, reaching for a player, shot, entered
// ge:keywords lab gpu portal teleporter water standing reach arms splash shot crossing film column
// ge:skill render water labs
// ge:test tests/render_portal_water_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gpu_glass_stage.hpp"
#include "gpu_glass_world.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/png.hpp"
#include "relight_scene.hpp"
#include "water/standing.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace gs = ge::lab::glass_stage;
namespace rs = ge::lab::relight_scene;
namespace libm = ge::core::libm;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

struct Moment {
  std::string id, title, caption, look_for;
  double eye[3] = {0, 0, 0};
  double heading = 0, pitch = 0;
  bool own = true;                 // the eye's own body stands under it
  double other[4] = {0, 0, 0, 0};  // else somebody else's feet, and how they are turned
  enum What : uint8_t { nothing, shot, entered, left } what = nothing;
  double column[6] = {0, 0, 0, 0, 0, 0};  // its middle, radius at the foot and the top, half height
};

rs::World portal_rooms() {
  rs::World w = gs::windowed_rooms();
  for (rs::Texture& t : w.textures)
    if (t.stuff == rs::Stuff::glass) t.stuff = rs::Stuff::portal;
  // Only the whole slab holds water: the broken one's faces are taken out of the level.
  size_t kept = 0;
  for (size_t t = 0; t < w.scene.triangles(); t++) {
    const uint32_t m = w.scene.tri_material[t];
    const float x = w.scene.positions[size_t{w.scene.indices[t * 3]} * 3];
    if (w.textures[m].stuff == rs::Stuff::portal && x > 1) continue;
    std::copy_n(&w.scene.indices[t * 3], 3, &w.scene.indices[kept * 3]);
    std::copy_n(&w.uv[t * 6], 6, &w.uv[kept * 6]);
    w.scene.tri_material[kept++] = m;
  }
  w.scene.indices.resize(kept * 3);
  w.scene.tri_material.resize(kept);
  w.scene.tri_chart.resize(kept);
  w.uv.resize(kept * 6);
  return w;
}

std::vector<Moment> built_in_moments() {
  Moment facing{
      "facing",
      "FACING",
      "The water straight on.",
      "the far room bent through it, the eye's own figure on it, threads of light in its depth",
      {-1.0, 1.6, -2.6},
      0,
      0};
  Moment aslant{"aslant",
                "ASLANT",
                "The same water at a shallow angle.",
                "this room mirrored far more than the other is seen",
                {-3.4, 1.6, -0.75},
                1.25,
                0};
  Moment reaches{"reaches",
                 "REACHES",
                 "Somebody right before it.",
                 "arms of water standing out round them, closing in",
                 {-3.2, 1.7, -2.4},
                 0.85,
                 -0.05};
  reaches.own = false;
  reaches.other[0] = -1.0;
  reaches.other[2] = -0.62;
  Moment shot{"shot",
              "SHOT",
              "A tenth of a second after a bullet.",
              "a dent with a ring round it, drops flying out sideways",
              {-2.6, 1.7, -1.9},
              0.75,
              -0.05};
  shot.what = Moment::shot;
  Moment entered{"entered",
                 "ENTERED",
                 "A tenth of a second after somebody went in.",
                 "a crown of drops out of the side they went in by",
                 {-3.4, 1.7, -2.2},
                 0.85,
                 -0.05};
  entered.what = Moment::entered;
  Moment column{"column",
                "COLUMN",
                "The same water as a round column in the room.",
                "a pillar of water out of the floor, the room bent through it, no seam round it",
                {-3.1, 1.6, -1.6},  // where its edges meet is the middle of the picture
                1.43,
                -0.35};
  const double stands[6] = {-1.0, 1.2, -1.3, 0.55, 0.5, 1.3};
  std::copy_n(stands, 6, column.column);
  Moment pierced = column;
  pierced.id = "column-shot";
  pierced.title = "COLUMN, SHOT";
  pierced.caption = "A tenth of a second after a bullet through the column.";
  pierced.look_for = "drops out of its near side, a dent with a ring round it";
  pierced.what = Moment::shot;
  pierced.eye[0] = -1.2;
  pierced.eye[2] = -3.1;
  pierced.heading = 0.1;
  pierced.pitch = -0.02;
  return {facing, aslant, reaches, shot, entered, column, pierced};
}

// The water alone, the same on every platform: a push's ring, a body's arms, a splash's drops.
void water_metrics(gl::Lab& lab) {
  namespace gw = ge::water;
  const auto tallest = [](const gw::StandingWater& w, std::vector<float>& f) {
    gw::standing_field(w, f);
    float most = 0;
    for (size_t i = 0; i < f.size(); i += 4) most = std::max(most, std::fabs(f[i]));
    return static_cast<double>(most);
  };
  std::vector<float> f;
  gw::StandingSettings still;
  still.breath = 0;
  gw::StandingWater w = gw::make_standing(0.6, 1.2, still, 5);
  gw::StandingSplash s;
  s.push = 2.5;
  gw::splash_standing(w, s);
  gw::step_standing(w, 0.05, {});
  lab.metric("shot.height-50ms", tallest(w, f), "m");
  size_t flying = w.drops.size();
  lab.metric("shot.drops", static_cast<double>(flying), "count");
  for (int i = 0; i < 30; i++) gw::step_standing(w, 0.1, {});
  lab.metric("shot.height-3s", tallest(w, f), "m");
  lab.metric("shot.drops-3s", static_cast<double>(w.drops.size()), "count");
  for (const double off : {2.0, 1.2, 0.8, 0.55}) {
    gw::StandingWater v = gw::make_standing(0.6, 1.2, still, 5);
    gw::StandingBody b;
    b.id = 1;
    b.at[2] = off;
    b.at[1] = -0.3;
    for (int i = 0; i < 60; i++) gw::step_standing(v, 1.0 / 60, {&b, 1});
    lab.metric("reach.at-" + std::to_string(static_cast<int>(std::lround(off * 100))) + "cm",
               tallest(v, f), "m");
  }
}

// Where a walker is at the film's picture `i`: a start, a walk, a stop.
double walked(int i, int count) {
  const double x = std::clamp((i + 1.0) / std::max(count, 1), 0.0, 1.0);
  return x * x * (3 - 2 * x);
}

// The mean light of a picture's middle tenth, each way: 0..1, its curve undone.
double middle_light(const gl::Picture& p) {
  const int w = p.width / 10, h = p.height / 10;
  double sum = 0;
  for (int i = 0; i < w * h; i++) {
    const uint8_t* texel = &p.rgba[static_cast<size_t>((p.height * 9 / 20 + i / w) * p.width +
                                                       p.width * 9 / 20 + i % w) *
                                   4];
    for (int k = 0; k < 3; k++) sum += texel[k] * texel[k];
  }
  return sum / (3.0 * 255 * 255 * w * h);
}

struct Run {
  gl::Lab& lab;
  ge::gpu::Device& d;
  gs::Stage& stage;
  uint32_t w, h;
  double bright, fov;

  gs::Shot view(const Moment& m, const double eye[3]) const {
    gs::Shot s;
    for (int k = 0; k < 3; k++) s.eye[k] = eye[k];
    s.heading = m.heading;
    s.pitch = m.pitch;
    s.fov_y = fov;
    s.bright = static_cast<float>(bright);
    s.figures = m.what == Moment::nothing || m.own;
    s.own = m.own;
    gr::PortalBody b;
    b.id = 1;
    for (int k = 0; k < 3; k++) b.at[k] = m.own ? eye[k] : m.other[k];
    b.at[1] = m.own ? eye[1] - 0.8 : m.other[1] + 0.85;
    s.bodies.push_back(b);
    return s;
  }

  // What happens: a bullet along the view, or a body through the nearest portal.
  void happen(const Moment& m, const double eye[3]) const {
    const double way[3] = {libm::sin(m.heading) * libm::cos(m.pitch), libm::sin(m.pitch),
                           libm::cos(m.heading) * libm::cos(m.pitch)};
    double to[3];
    for (int k = 0; k < 3; k++) to[k] = eye[k] + 30 * way[k];
    if (m.what == Moment::shot) gr::shoot_portals(stage.portals, eye, to);
    if (m.what == Moment::entered || m.what == Moment::left) {
      const ge::glass::Sheet* s = nearest_water(eye);
      if (!s) return;
      const double before = (eye[0] - s->middle.x) * s->normal.x +
                            (eye[1] - s->middle.y) * s->normal.y +
                            (eye[2] - s->middle.z) * s->normal.z;
      const double go = (before > 0 ? -7.0 : 7.0) * (m.what == Moment::left ? -1 : 1);
      const double at[3] = {s->middle.x, s->middle.y - s->half[1] + 0.85, s->middle.z};
      const double v[3] = {s->normal.x * go, s->normal.y * go, s->normal.z * go};
      gr::cross_portal(stage.portals, at, v, m.what == Moment::left);
    }
  }

  // `count` pictures 1/30 s apart. `walk`: where the eye goes meanwhile (x, y, z, heading, pitch),
  // or somebody else's feet (x, y, z); who meets the water on the way is taken by it.
  void film(const Moment& start, int count, const std::vector<double>& walk) const {
    const std::vector<double> shots = lab.arg_nums("burst");
    Moment m = start;
    bool gone = false;
    double before = 0;
    for (int i = 0; i < count; i++) {
      if (shots.size() == 8 && i % 4 == 0 && i / 4 < static_cast<int>(shots[6])) {
        // A little beside one another, as a burst goes.
        const int nth = i / 4;
        const double turn = 2.4 * nth, off = nth == 0 ? 0 : 0.6;
        const double to[3] = {shots[3] + off * libm::sin(turn), shots[4] + off * libm::cos(turn),
                              shots[5] + off * libm::sin(turn)};
        gr::shoot_portals(stage.portals, shots.data(), to, shots[7]);
      }
      if (walk.size() >= 3) {
        const double x = walked(i, count);
        double by[3];
        for (size_t k = 0; k < 3; k++) {
          const double from = m.own ? start.eye[k] : start.other[k];
          by[k] = (walk[k] - from) * x;
          (m.own ? m.eye[k] : m.other[k]) = from + by[k];
        }
        if (m.own && walk.size() >= 5) {
          m.heading = start.heading + (walk[3] - start.heading) * x;
          m.pitch = start.pitch + (walk[4] - start.pitch) * x;
        }
        gs::move_figures(d, stage, by);
        const double met = x_to_water(m);
        if (!gone && i > 0 && before * met < 0) {
          gone = true;
          const double* at = m.own ? m.eye : m.other;
          const double middle[3] = {at[0], at[1] + (m.own ? -0.4 : 0.85), at[2]};
          const double way[3] = {by[0] * 6, by[1] * 6, by[2] * 6};
          gr::cross_portal(stage.portals, middle, way, false);
        }
        before = met;
      }
      gs::Shot s = view(m, m.eye);
      if (gone) {
        s.figures = false;
        s.bodies.clear();
      }
      gs::draw_glass_stage(d, stage, s, false);
      const gl::Picture p = gs::draw_glass_stage(d, stage, s, true);
      lab.attach(m.id + "-" + std::to_string(1000 + i) + ".png", gl::encode_png(p), Det::measured);
    }
  }

  // How far the walker is before the nearest water, m; below 0: behind its front.
  double x_to_water(const Moment& m) const {
    const double* at = m.own ? m.eye : m.other;
    double best = 1e9, off = 0;
    for (const gr::PortalWater::Pool& p : stage.portals.pools) {
      const ge::glass::Sheet& c = stage.portals.plan.sheets[p.front];
      const double d2 =
          ge::core::hypot3(c.middle.x - at[0], c.middle.y - at[1], c.middle.z - at[2]);
      if (d2 >= best) continue;
      best = d2;
      off = (at[0] - c.middle.x) * c.normal.x + (at[1] - c.middle.y) * c.normal.y +
            (at[2] - c.middle.z) * c.normal.z;
    }
    return off;
  }

  void take(const Moment& m, int settle, int after) const {
    const gs::Shot s = view(m, m.eye);
    for (int i = 0; i < settle; i++) gs::draw_glass_stage(d, stage, s, false);
    happen(m, m.eye);
    for (int i = 0; i + 1 < after; i++) gs::draw_glass_stage(d, stage, s, false);
    const gl::Picture p = gs::draw_glass_stage(d, stage, s, true);
    lab.shot({m.id,
              m.title,
              m.caption,
              m.look_for,
              {{"size", std::to_string(w) + "x" + std::to_string(h)}}},
             p, Det::measured);
  }

  // The front of the water nearest a place; none: nullptr.
  const ge::glass::Sheet* nearest_water(const double at[3]) const {
    const ge::glass::Sheet* found = nullptr;
    double best = 1e9;
    for (const gr::PortalWater::Pool& p : stage.portals.pools) {
      const ge::glass::Sheet& c = stage.portals.plan.sheets[p.front];
      const double away =
          ge::core::hypot3(c.middle.x - at[0], c.middle.y - at[1], c.middle.z - at[2]);
      if (away < best) found = &c, best = away;
    }
    return found;
  }

  // The light a carried lamp adds to the water right before the eye, `off` m from it: the mean over
  // the middle of the picture, 0..1. The water stands still meanwhile.
  double lamp_adds(const Moment& m, double off, bool turned, gl::Picture* kept = nullptr) const {
    const ge::glass::Sheet* s = nearest_water(m.eye);
    if (!s) return 0;
    const double before = (m.eye[0] - s->middle.x) * s->normal.x +
                          (m.eye[1] - s->middle.y) * s->normal.y +
                          (m.eye[2] - s->middle.z) * s->normal.z;
    const double side = before > 0 ? 1 : -1;
    const double along = side * off - before, way = turned ? side : -side;
    const gr::GlassLamp lamp{
        .at = {m.eye[0] + along * s->normal.x, m.eye[1] + along * s->normal.y,
               m.eye[2] + along * s->normal.z},
        .light = {20, 20, 20},
        .in_white = true,
        .image = 0,
        .dir = {static_cast<float>(way * s->normal.x), static_cast<float>(way * s->normal.y),
                static_cast<float>(way * s->normal.z)},
        .cone_cos = {0.5f, 0.3f},
        .core = 3.5f,
        .reach = 30,
    };
    gs::Shot shot = view(m, m.eye);
    const double now = stage.time - 1.0 / 60;
    stage.time = now;
    const double dark = middle_light(gs::draw_glass_stage(d, stage, shot, true));
    shot.lamps.push_back(lamp);
    stage.time = now;
    const gl::Picture p = gs::draw_glass_stage(d, stage, shot, true);
    if (kept) *kept = p;
    return middle_light(p) - dark;
  }

  // A FLASHLIGHT held up to the water must not wash it out: it lights it from 0.3 m about as from 3
  // m, and not at all when it is turned away.
  void torch(const Moment& m) const {
    gl::Picture close;
    const double near = lamp_adds(m, 0.3, false, &close), far = lamp_adds(m, 3, false),
                 away = lamp_adds(m, 0.3, true);
    lab.metric("lamp.near", near, "", Det::measured);
    lab.metric("lamp.far", far, "", Det::measured);
    lab.metric("lamp.turned-away", away, "", Det::measured);
    lab.shot({"lamp",
              "A FLASHLIGHT HELD UP TO IT",
              "The water straight on with an aimed lamp 0.3 m before it.",
              "the water as before, a little lighter; never one flat colour",
              {}},
             close, Det::measured);
    if (!(near > 0.005 && far > 0.005 && near < 2 * far && far < 2 * near) ||
        std::fabs(away) > 0.001)
      lab.fail("an aimed lamp lights the water by " + std::to_string(near) + " from 0.3 m, " +
                   std::to_string(far) + " from 3 m and " + std::to_string(away) + " turned away",
               "next: read lamp_lights in engine/render/wgsl/glass_rooms.wgsl; skill: render");
  }
};

void pass_times(gl::Lab& lab, ge::gpu::Device& d, gs::Stage& s, const gs::Shot& shot,
                const std::string& id, int frames) {
  std::vector<double> ms[2];
  for (int i = 0; i < frames; i++) {
    gs::draw_glass_stage(d, s, shot, false);
    s.rec.wait(d);
    for (int p = 0; p < s.rec.stats.count; p++) {
      const gr::PassStat& pass = s.rec.stats.passes[static_cast<size_t>(p)];
      if (!(pass.gpu_ms >= 0)) continue;
      if (pass.name == "portal.copy") ms[0].push_back(pass.gpu_ms);
      if (pass.name == "portal.water") ms[1].push_back(pass.gpu_ms);
    }
  }
  for (int k = 0; k < 2; k++) {
    if (ms[k].empty()) continue;
    std::sort(ms[k].begin(), ms[k].end());
    lab.metric(id + (k == 0 ? ".gpu.copy" : ".gpu.water"), ms[k][ms[k].size() / 2], "ms",
               Det::measured);
  }
}

void run(gl::Lab& lab) {
  water_metrics(lab);
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  rs::World world;
  std::vector<Moment> moments = built_in_moments();
  if (const std::string& file = lab.arg("scene"); file.empty()) {
    world = portal_rooms();
  } else {
    std::string why;
    const std::vector<double> at = lab.arg_nums("view");
    if (!rs::read_relight_scene(file, world, why) || at.empty() || at.size() % 5 != 0) {
      lab.fail("the scene and its views could not be read",
               why + "; next: --scene=<file> --view=x,y,z,heading,pitch (m, rad)");
      return;
    }
    moments.clear();
    const std::string& what = lab.arg("what");
    for (size_t i = 0; i < at.size(); i += 5) {
      Moment m;
      m.id = "view" + std::to_string(i / 5 + 1);
      m.title = "THE VIEW";
      m.caption = "The scene file's teleporter.";
      m.look_for = "the room behind bent through it, the eye's own figure on it";
      for (int k = 0; k < 3; k++) m.eye[k] = at[i + static_cast<size_t>(k)];
      m.heading = at[i + 3];
      m.pitch = at[i + 4];
      if (what == "shot") m.what = Moment::shot;
      if (what == "entered") m.what = Moment::entered;
      if (what == "left") m.what = Moment::left;
      if (const std::vector<double> o = lab.arg_nums("other"); o.size() == 4) {
        m.own = false;
        for (int k = 0; k < 4; k++) m.other[k] = o[static_cast<size_t>(k)];
      }
      if (const std::vector<double> c = lab.arg_nums("column"); c.size() == 6)
        std::copy_n(c.data(), 6, m.column);
      moments.push_back(m);
    }
  }
  rs::World figure;
  const std::string& who = lab.arg("figure");
  if (std::string why; who.empty()) {
    figure = gs::stand_in();
  } else if (!rs::read_relight_scene(who, figure, why)) {
    lab.fail("the figure could not be read", why + "; next: --figure=<scene file of one>");
    return;
  }
  for (rs::Texture& t : figure.textures) t.stuff = rs::Stuff::figure;
  std::vector<ge::glass::Picture> pictures;
  const ge::glass::Plan plan = gs::panes_of(world, pictures);
  int portals = 0;
  for (const ge::glass::Sheet& s : plan.sheets)
    portals += s.kind == ge::glass::Kind::portal ? 1 : 0;
  lab.metric("portal-faces", portals, "count");

  auto device = ge::gpu::create_device({});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU adapter (GE_GPU_REQUIRE is set)",
               "next: install a Vulkan driver (lavapipe) or unset GE_GPU_REQUIRE; skill: gpu");
      return;
    }
    std::vector<std::string> ids;
    ids.reserve(moments.size());
    for (const Moment& m : moments) {
      ids.push_back(m.id);
      if (m.id == "facing") ids.emplace_back("lamp");
    }
    placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  gr::GlassSettings settings;
  settings.size = static_cast<uint32_t>(lab.arg_num("size"));
  settings.rooms = static_cast<uint32_t>(lab.arg_num("rooms"));
  const int settle = 6 * static_cast<int>(settings.rooms) + 40;
  int errors = 0;
  // A stage for each moment: the figure is set down once a stage.
  for (const Moment& m : moments) {
    if (!lab.wants(m.id)) continue;
    rs::World body = figure;
    if (m.own)
      gs::set_down(body, m.eye[0], m.eye[1] - lab.arg_num("tall"), m.eye[2], m.heading);
    else
      gs::set_down(body, m.other[0], m.other[1], m.other[2], m.other[3]);
    d.loading = true;
    gs::Stage stage;
    ge::glass::Plan stood = plan;
    if (const double* c = m.column; c[3] > 0)
      ge::glass::add_column(stood, {{c[0], c[1], c[2]}, c[3], c[4], c[5]});
    if (!gs::create_glass_stage(d, stage, world, stood, pictures, settings, w, h, body, true)) {
      lab.fail("the water's pipelines failed",
               "next: read the error lines above; run make shaders-check; skill: render");
      return;
    }
    stage.portals.settings.see_m = lab.arg_num("moves");
    const Run r{lab, d, stage, w, h, lab.arg_num("bright"), lab.arg_num("fov")};
    r.take(m, settle, static_cast<int>(lab.arg_num("after")));
    if (m.id == "facing") r.torch(m);
    r.film(m, static_cast<int>(lab.arg_num("film")), lab.arg_nums("walk"));
    if (const int frames = static_cast<int>(lab.arg_num("frames")); frames > 0)
      pass_times(lab, d, stage, r.view(m, m.eye), m.id, frames);
    errors = static_cast<int>(d.errors.load());
  }
  lab.metric("gpu-errors", errors, "count");
  if (errors != 0)
    lab.fail("the device reported " + std::to_string(errors) + " errors",
             "next: read the validation lines above; run make shaders-check; skill: gpu");
}

const gl::LabSpec kSpec{
    "gpu-portal-water",
    gl::LabKind::picture,
    "engine",
    "engine/render/portal_water.hpp",
    "render",
    "Does a teleporter look like standing water: the far room bent through it, the player mirrored "
    "on it, light turning in its depth, arms that reach for them, a splash for what goes through?",
    {{"width", "960", "a view's width, px (16:9)"},
     {"scene", "", "a scene file instead of the built-in rooms (relight_scene.hpp)"},
     {"view", "", "eyes in a scene file's world: x,y,z,heading,pitch (m, rad), one after another"},
     {"what", "", "in a scene file's views: shot, entered or left"},
     {"other", "", "somebody else before the water: their feet x,y,z and how they turn"},
     {"column", "",
      "a round column too: its middle x,y,z, radius at its foot and top, half height"},
     {"tall", "1.6", "the eye over the feet, m"},
     {"figure", "", "a scene file of one figure, feet at the origin, looking along +z"},
     {"fov", "1.1", "the view's height, rad"},
     {"size", "384", "texels a face of a kept room is drawn with"},
     {"rooms", "3", "rooms kept at once"},
     {"after", "7", "frames (1/60 s) after what happens that the picture is taken"},
     {"film", "0", "pictures more after that one, 1/30 s apart, as files"},
     {"walk", "",
      "where the eye goes during the film (x,y,z,heading,pitch), or --other's feet (x,y,z)"},
     {"burst", "",
      "a burst through the film: from x,y,z, to x,y,z, how many (4 pictures apart), their weight"},
     {"moves", "60", "how far off the water still moves, m; beyond it is drawn flat"},
     {"bright", "1", "the light shown, times this"},
     {"frames", "0", "frames a view is timed over (0: untimed)"}},
    "--width=256 --size=64 --rooms=2",
    run};
GE_LAB(kSpec);

}  // namespace
