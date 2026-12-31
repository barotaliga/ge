// The slime's staging on a real map's pool (slime_cast.hpp).
//
// ge:summary film_slime: the cast let fall, the shots fired, the pictures, the film and the sound
// ge:keywords lab slime film_slime rail blast hear_liquids film wav changed-share
// ge:skill labs shooter water
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include "audio/meter.hpp"
#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/labs/liquid_spot.hpp"
#include "shooters_edge/labs/slime_cast.hpp"
#include "shooters_edge/menu/quality.hpp"

namespace shooters_edge::labs {

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace gr = ge::render;
namespace ga = ge::audio;
namespace num = ge::core::num;

constexpr double kDt = 1.0 / 30;
constexpr double kGravity = 800, kSinks = 14;  // units/s^2, and units/s once in
constexpr double kItemS = 0.4, kGibS = 1.2, kBodyS = 2, kRailS = 3.8, kBlastS = 4.8, kEndS = 6.5;

void let_fall(SlimeFall& f, double rt, float level) {
  f.there = rt >= f.at_s;
  if (!f.there) return;
  const double t = rt - f.at_s, meets = std::sqrt(2 * double(f.drop) / kGravity);
  double over = double(f.drop) - 0.5 * kGravity * t * t;
  if (t > meets) over = std::max(-kSinks * (t - meets), std::min(0.0, double(f.rest)));
  f.now = {f.x, f.y, level + float(over) + std::max(0.0f, f.rest)};
}

// The runner `rt` seconds in: from `a` to `b` and back, a run's pace.
void run_through(SlimeCast& c, const float a[2], const float b[2], double rt, float floor) {
  constexpr double kPace = 220;  // units/s
  const double dx = b[0] - a[0], dy = b[1] - a[1], way = ge::core::hypot(dx, dy);
  const double gone = std::max(0.0, rt) * kPace / way;
  const int laps = static_cast<int>(gone);
  const bool back = laps % 2 != 0;
  const float f = float(back ? 1 - (gone - laps) : gone - laps);
  c.runs = rt >= 0;
  c.runner = {float(a[0] + dx * f), float(a[1] + dy * f), floor};
  c.runner_yaw =
      float(ge::core::libm::atan2(back ? -dy : dy, back ? -dx : dx) * 180 / ge::core::kPi);
}

double changed_share(const gl::Picture& a, const gl::Picture& b) {
  size_t n = 0;
  const size_t px = size_t(a.width) * size_t(a.height);
  for (size_t i = 0; i < px; ++i) {
    int most = 0;
    for (size_t k = 0; k < 3; ++k)
      most = std::max(most, std::abs(int(a.rgba[i * 4 + k]) - int(b.rgba[i * 4 + k])));
    n += most > 6;
  }
  return px != 0 ? double(n) / double(px) : 0;
}

}  // namespace

bool film_slime(gl::Lab& lab, const cl::SearchPath& files, const SlimeStage& stage) {
  const std::string who = lab.spec().id;
  std::string error;
  const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, stage.map, error);
  if (!map) {
    lab.fail(who + ": " + error, "Name a map the folder holds. Skill: shooter.");
    return false;
  }
  const br::Map& m = map->bsp.map;
  const std::string pool = stage.lava ? "lava" : "slime";
  float a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
  if (!find_walk(m, stage.lava ? kLava : kSlime, a, b, stage.wade,
                 stage.near ? stage.spot : nullptr, stage.side)) {
    lab.fail(who + ": " + stage.map + " has no " + pool + " a body wades 96 units through",
             "Name a map with one. Skill: bsp.");
    return false;
  }
  const auto along = [&](float f, int k) { return a[k] + (b[k] - a[k]) * f; };
  // A place on the cast's row: the walk's own, drawn in round its middle when it is long.
  const float drawn = std::min(1.0f, float(220 / ge::core::hypot(b[0] - a[0], b[1] - a[1])));
  const auto row = [&](float f, int k) { return along(0.5f + (f - 0.5f) * drawn, k); };
  const float lap_a[2] = {row(0, 0), row(0, 1)}, lap_b[2] = {row(1, 0), row(1, 1)};
  const float mid[3] = {along(0.5f, 0), along(0.5f, 1), a[2]};
  Eye eye;
  if (!find_eye(m, mid, a, b, 96, 360, 72, eye)) {
    lab.fail(who + ": " + stage.map + "'s " + pool + " has no eye in the clear over it",
             "Name another map. Skill: bsp.");
    return false;
  }
  auto device = ge::gpu::create_device({.label = "slime-cast", .validation = 1});
  if (!device) {
    lab.note("no GPU device: no pictures (install Mesa's Vulkan drivers; skill: gpu)");
    return false;
  }
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  look::Picture look;
  ge::console::Console con;
  look::add_picture_cvars(con, look);
  menu::add_quality(con);  // `--cvars="r_quality 0"`: the first picture, which has none of it
  con.execute(lab.cvars());
  cl::ModelLoad models;
  models.names = stage.models;
  models.figures = stage.figures;
  ga::Synth synth(1);  // outlives the world heard on it
  cl::WorldDrawPtr world =
      cl::create_world_draw(*device, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, look, {},
                            error, models, *stage.adapter);
  if (!world) {
    lab.fail(who + ": " + error, "Read the gpu: lines above. Skill: render.");
    return false;
  }
  ge::gpu::Target out = ge::gpu::create_target(*device, "slime-cast.final", w, h);
  gr::FrameView view;
  const ge::camera::Vec3 e = cl::engine_point({eye.at[0], eye.at[1], eye.at[2]});
  view.eye[0] = e.x, view.eye[1] = e.y, view.eye[2] = e.z;
  view.heading = cl::engine_heading(eye.yaw);
  view.pitch = cl::engine_pitch(eye.pitch);
  view.fov_y = 1.1;
  const auto metres = [](float x, float y, float z, double to[3]) {
    const ge::camera::Vec3 q = cl::engine_point({x, y, z});
    to[0] = q.x, to[1] = q.y, to[2] = q.z;
  };
  const bool every_frame = lab.arg_num("film-frames") != 0;
  std::vector<float> heard;
  // The cast along the walk, each over open slime.
  SlimeCast cast;
  cast.item = {.at_s = kItemS, .x = row(0.2f, 0), .y = row(0.2f, 1), .rest = stage.item_rest};
  cast.gib = {.at_s = kGibS, .x = row(0.45f, 0), .y = row(0.45f, 1), .rest = stage.gib_rest};
  cast.body = {.at_s = kBodyS, .x = row(0.75f, 0), .y = row(0.75f, 1), .rest = stage.body_rest};
  cast.rail = {.at_s = kRailS,
               .from = {row(0.6f, 0), row(0.6f, 1), a[2] + 110},
               .to = {row(0.32f, 0), row(0.32f, 1), a[2] - 24}};
  cast.rocket = {.at_s = kBlastS, .to = {row(0.1f, 0), row(0.1f, 1), a[2] + 4}};
  struct Moment {
    double at_s;
    const char* id;
    std::string what;
    const char* look_for;
  };
  const std::vector<Moment> moments =
      stage.runner
          ? std::vector<Moment>{{1.0, "stride", "someone running through it",
                                 "a wake torn open behind him, froth at his legs"},
                                {3.0, "laps", "after a few laps",
                                 "his trails crossing, drops off his legs, vapour"},
                                {kEndS - 0.1, "last", "at the end",
                                 "the older trails gone back to the pool"}}
          : std::vector<Moment>{
                {kItemS + 0.75, "item", stage.item_what, "a ring of froth, drops thrown up"},
                {kGibS + 0.75, "gib", "a gib gone in beside it",
                 "red staining the slime, a fiercer boil than round the armour"},
                {kBodyS + 0.6, "body-in", "a body fallen in",
                 "a crown of drops, the slime heaving"},
                {kBodyS + 1.7, "body-eaten", "the body eaten for a second",
                 "froth and blisters along its whole length, vapour, blood in the slime"},
                {kRailS + 0.12, "rail", "a rail shot through the surface",
                 "a spout where it went in"},
                {kBlastS + 0.2, "blast", "a rocket gone off on the surface",
                 "a crater, a wave going out, a crown of drops"},
                {kEndS - 0.1, "after", "a second and a half later",
                 "the wave gone, the things still seething"}};
  const std::array<const char*, 7> molten = {
      "the crust broken where it went in, melt bared, drops thrown up",
      "a second hole in the crust, the plates round it shoved off",
      "plates broken under it, a crown of melt",
      "the plates parting round the body, the melt bright along it",
      "a spout of melt where it went in",
      "the crust blown open wide, the walls lit by it",
      "the holes skinning over again"};
  // One run from the same start: the light settled, then the cast (or, `with` false, nothing).
  const auto run = [&](bool with, std::vector<gl::Picture>& shots, std::vector<gl::Picture>* film) {
    double t = 10;
    std::vector<gr::Blast> blasts;
    size_t next = 0;
    const auto draw = [&](double rt) {
      cl::FxFrame fx;
      view.time_s = t;
      cast.rt = rt;
      for (SlimeFall* f : {&cast.item, &cast.gib, &cast.body})
        let_fall(*f, with && !stage.runner ? rt : -1, a[2]);
      for (SlimeShot* s : {&cast.rail, &cast.rocket})
        s->there = with && !stage.runner && rt >= s->at_s;
      if (stage.runner) run_through(cast, lap_a, lap_b, with ? rt : -1, a[2] - stage.wade);
      stage.place(cast, t, fx);
      if (!stage.own_shots && cast.rail.there && rt - kDt < kRailS) {  // laid once, as it is fired
        cl::TrailLine rail;
        rail.look = gr::strand_look("strand.rail");
        rail.seed = 9;
        metres(cast.rail.from.x, cast.rail.from.y, cast.rail.from.z, rail.from);
        metres(cast.rail.to.x, cast.rail.to.y, cast.rail.to.z, rail.to);
        fx.trail_lines.push_back(rail);
      }
      if (!stage.own_shots && cast.rocket.there) {
        double heart[3];
        metres(cast.rocket.to.x, cast.rocket.to.y, cast.rocket.to.z, heart);
        const cl::BodyBlow blow = cl::blast_blow(heart, t - (rt - kBlastS));
        fx.blows.push_back(blow);
        if (blasts.empty())
          shooters_edge::effects::blast(blow.at, nullptr, 7, t, &blasts, &fx.births);
        fx.puffs = blasts;
        for (const gr::Blast& q : blasts) {
          effects::Light l;
          if (shooters_edge::effects::blast_light(q, t, &l)) fx.lights.push_back(l);
          break;
        }
      }
      cl::draw_world(*device, *world, view, fx, nullptr, kDt, {}, out.view);
      t += kDt;
      if (film != nullptr) {
        std::vector<float> chunk(2 * size_t(ga::kRate / 30));
        synth.render(chunk.data(), int(chunk.size() / 2));
        heard.insert(heard.end(), chunk.begin(), chunk.end());
      }
    };
    const auto grab = [&] {
      const ge::gpu::Image img = ge::gpu::read_now(*device, out);
      return gl::Picture{int(img.width), int(img.height), img.rgba};
    };
    for (int i = 0; i < 45; ++i) draw(-1);
    heard.clear();
    const int frames = int(kEndS / kDt);
    for (int i = 0; i < frames; ++i) {
      const double rt = i * kDt;
      draw(rt);
      const bool moment = next < moments.size() && rt + 1e-9 >= moments[next].at_s;
      const bool filmed = film != nullptr && i % 2 == 0;
      const bool framed = film != nullptr && every_frame;
      if (!moment && !filmed && !framed) continue;
      gl::Picture p = grab();
      if (framed) {
        const std::string at = std::to_string(1000 + i);  // in order by name
        lab.attach("frames/" + stage.id + "-" + at.substr(1) + ".png", gl::encode_png(p),
                   gl::Det::measured);
      }
      if (filmed) film->push_back(gl::shrink(p, 400));
      if (moment) {
        shots.push_back(std::move(p));
        ++next;
      }
    }
  };
  std::vector<gl::Picture> still, thrown, film;
  run(false, still, nullptr);
  cl::hear_liquids(*world, synth, 1);
  run(true, thrown, &film);
  for (size_t k = 0; k < thrown.size() && k < still.size(); ++k) {
    const Moment& q = moments[k];
    const double share = changed_share(still[k], thrown[k]);
    lab.metric(stage.id + ".changed." + q.id, share, "ratio", gl::Det::measured);
    lab.shot({stage.id + "-" + q.id,
              stage.game + ", " + stage.map + ": " + q.what,
              (stage.runner ? "Someone running to and fro through the map's " + pool + "; "
                            : "An armour, a gib and a body let fall into the map's " + pool +
                                  ", a rail shot through it and a rocket's blast on "
                                  "it; ") +
                  num::to_fixed(moments[k].at_s, 1) + " s in; changes " +
                  num::to_fixed(share * 100, 1) + "% of the picture the pool alone makes.",
              stage.lava && !stage.runner && k < molten.size() ? molten[k] : q.look_for,
              {{"map", stage.map},
               {"eye", num::to_fixed(eye.at[0], 0) + " " + num::to_fixed(eye.at[1], 0) + " " +
                           num::to_fixed(eye.at[2], 0)}}},
             thrown[k], gl::Det::measured);
  }
  lab.attach(stage.id + "-film.gif", gl::encode_gif_frames(film, 15), gl::Det::measured);
  const ga::Meter meter = ga::measure(heard);
  lab.metric(stage.id + ".loudest", meter.loudest_db, "dB", gl::Det::measured);
  lab.metric(stage.id + ".peak", meter.peak_db, "dB", gl::Det::measured);
  lab.attach(stage.id + ".wav", ga::wav_bytes(heard), gl::Det::measured);
  return true;
}

}  // namespace shooters_edge::labs
