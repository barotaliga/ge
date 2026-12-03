// LAB `se-own-shadow`: DOES THE PLAYER'S OWN SHADOW MOVE WITH HIS EYE? The local player's figure is
// never drawn in his own eyes, but it still casts his shadow, so the shadow is only as smooth as
// the place and the pose that figure is given. The eye is drawn between the listen server's states,
// one server frame behind (client/present.hpp); the figure must be too (client/world_fx.hpp's
// `FxFrame::self` through client/model_lerp.hpp), or the shadow runs a server frame ahead of the
// view by a share that changes with every picture, and its limbs jump ten times a second.
//
// The player runs (`--turn` degrees a second: a circle) on the listen server at `--fps` pictures a
// second. Each picture is read twice off the same server: THE FIGURE AS THE GAME HOLDS IT (the
// server's newest state, its frame as stepped) and THE FIGURE AS DRAWN (`FxFrame::self`).
//
// | Number | What |
// | --- | --- |
// | `lead.held`, `lead.drawn` | the figure from the eye across the floor, mean, units |
// | `jitter.held`, `jitter.drawn` | the mean change of that between two pictures, units |
// | `pose-jumps.held`, `pose-jumps.drawn` | pictures a second a whole frame from the last |
//
// With `--game` and a GPU (PRIVATE pictures only: the pack's maps and models): a GIF of every
// picture, the two side by side and where they differ (`se-own-shadow.gif`, `differ.mean`), the eye
// looking down at the floor ahead, the run begun a pace before a fire so his shadow lies ahead.
//
// ge:summary Lab: the local player's shadow against his eye: the figure's lead, jitter, pose jumps
// ge:keywords lab se-own-shadow own-shadow player-shadow shadow-jitter self-shadow shadow-caster
// ge:keywords first-person-shadow shadow-lerp shadow-smooth lead jitter r_lerpmove gif
// ge:skill shooter render labs
// ge:test tests/shooters_edge_model_lerp_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "progs/file.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/model_lerp.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace br = ge::brush;
namespace sh = ge::shooter;

using ge::core::num::to_fixed;

// The fixture halls with a deathmatch spot in the hall facing east, in a pack.
bool fixture_files(cl::SearchPath& files, std::string& error) {
  br::Fixture f = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}};
  f.entities.push_back(spot);
  std::vector<uint8_t> map, pak;
  if (!br::write_bsp(f, br::Family::v29, &map, &error)) return false;
  if (!ge::vfs::write_pak({{"maps/halls.bsp", map}}, &pak, &error)) return false;
  return cl::add_archive(files, "pak0.pak", std::move(pak), error);
}

bool open_at(const br::Map& m, float x, float y, float z) {
  const float q[3] = {x, y, z};
  return br::hull_contents(m, q, 0, 0) != -2;  // not solid
}

// A run with the player's shadow ahead of him: from a pace off a fire (a torch, a flame: a light
// whose source shows, so it throws a figure's shadow), straight away from it over the longest open
// floor, up to `want` units. False when the map has no fire with 128 units of floor before it.
bool run_from_fire(const br::Map& m, float want, sh::Vec3f& start, float& yaw) {
  float best = 128;
  bool found = false;
  for (const br::Entity& e : m.entities) {
    const std::string cls = e.get("classname");
    if (!cls.starts_with("light_torch") && !cls.starts_with("light_flame")) continue;
    float o[3];
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &o[0], &o[1], &o[2]) != 3) continue;
    for (int k = 0; k < 16; k++) {
      const double a = k * 3.14159265358979 / 8;
      const auto dx = static_cast<float>(ge::core::libm::cos(a));
      const auto dy = static_cast<float>(ge::core::libm::sin(a));
      const float x = o[0] + 56 * dx, y = o[1] + 56 * dy;
      if (!open_at(m, x, y, o[2]) || !open_at(m, o[0] + 20 * dx, o[1] + 20 * dy, o[2])) continue;
      float z = o[2];  // down to standing height over the floor
      while (z > o[2] - 160 && open_at(m, x, y, z - 24)) z -= 8;
      if (z <= o[2] - 160) continue;
      float open = 0;
      for (int step = 1; 16.0f * static_cast<float>(step) <= want; step++) {
        const float d = 16.0f * static_cast<float>(step);
        if (!open_at(m, x + dx * d, y + dy * d, z) || !open_at(m, x + dx * d, y + dy * d, z + 24) ||
            open_at(m, x + dx * d, y + dy * d, z - 40))
          break;
        open = d;
      }
      if (open > best) {
        best = open;
        start = {x, y, z};
        yaw = static_cast<float>(22.5 * k);
        found = true;
      }
    }
  }
  return found;
}

gl::Picture side_by_side(const gl::Picture& a, const gl::Picture& b) {
  gl::Picture out{a.width + b.width + 4, std::max(a.height, b.height), {}};
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 0);
  for (size_t i = 3; i < out.rgba.size(); i += 4) out.rgba[i] = 255;
  const auto put = [&](const gl::Picture& p, int x0) {
    for (int y = 0; y < p.height; y++)
      std::copy_n(&p.rgba[size_t(y) * size_t(p.width) * 4], size_t(p.width) * 4,
                  &out.rgba[(size_t(y) * size_t(out.width) + size_t(x0)) * 4]);
  };
  put(a, 0);
  put(b, a.width + 4);
  return out;
}

// One reading of the figure in every picture.
struct Read {
  std::vector<double> t, lead;
  int pose_jumps = 0, last_frame = -1;
};

void read_figure(Read& r, double t, const cl::Placed& p, const ge::render::FrameView& view) {
  const ge::camera::Vec3 at = cl::engine_point(p.origin);
  const double dx = at.x - view.eye[0], dz = at.z - view.eye[2];
  r.t.push_back(t);
  r.lead.push_back(std::sqrt(dx * dx + dz * dz) / br::kUnitM);
  if (r.last_frame >= 0 && p.frame != r.last_frame &&
      !(p.frame_from == r.last_frame && p.frame_f < 0.75f))
    r.pose_jumps++;
  r.last_frame = p.frame;
}

double mean(const std::vector<double>& v) {
  double s = 0;
  for (const double x : v) s += x;
  return v.empty() ? 0 : s / static_cast<double>(v.size());
}

double jitter(const std::vector<double>& v) {
  double s = 0;
  for (size_t k = 1; k < v.size(); k++) s += std::fabs(v[k] - v[k - 1]);
  return v.size() < 2 ? 0 : s / static_cast<double>(v.size() - 1);
}

void run(gl::Lab& lab) {
  const std::string folder = lab.arg("game");
  std::string error;
  cl::SearchPath files;
  if (folder.empty()) {
    if (!fixture_files(files, error)) {
      lab.fail("se-own-shadow: the fixture halls: " + error,
               "Read the reason above. Skill: brush.");
      return;
    }
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail("se-own-shadow: " + error, "Pass --game=<base>/<game folder>. Skill: shooter.");
      return;
    }
  }
  ge::progs::Progs progs;
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes =
        folder.empty() ? std::span<const uint8_t>{} : cl::find_file(files, "progs.dat", store);
    if (bytes.empty() ||
        !ge::progs::load_progs(bytes.data(), bytes.size(), progs, error, ge::progs::every_form())) {
      error.clear();
      if (!cl::baseline_progs(progs, error)) {
        lab.fail("se-own-shadow: the baseline mod: " + error,
                 "Read the reason above. Skill: progs.");
        return;
      }
    }
  }
  const std::string map_name = folder.empty() ? "halls" : lab.arg("map");
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map) {
    lab.fail("se-own-shadow: " + error, "Pass --map=<a map of the folder>. Skill: shooter.");
    return;
  }
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.files = &files;
  if (!folder.empty()) lo.console = {"deathmatch 1"};  // nobody else on the map
  cl::Listen l;
  if (!cl::listen_start(l, progs, std::move(map), lo, error)) {
    lab.fail("se-own-shadow: " + error, "Read the reason above. Skill: shooter.");
    return;
  }
  const double fps = std::max(10.0, lab.arg_num("fps"));
  const double pic = 1.0 / fps;
  for (int i = 0; i < 40; i++) cl::listen_advance(l, pic, {});  // the spawn settles
  const int own = cl::player_state(l).entity;
  const auto at = lab.arg_nums("pos");
  double yaw = lab.arg_num("yaw");
  const double speed = lab.arg_num("speed");
  sh::Vec3f from{};
  float away = 0;
  bool placed = at.size() >= 3;
  if (placed) {
    from = {static_cast<float>(at[0]), static_cast<float>(at[1]), static_cast<float>(at[2])};
  } else if (run_from_fire(l.map->bsp.map, static_cast<float>(speed * lab.arg_num("seconds")), from,
                           away)) {
    placed = true;
    yaw = away;
    lab.note("se-own-shadow: the run starts a pace before a fire at " + to_fixed(from.x, 0) + " " +
             to_fixed(from.y, 0) + " " + to_fixed(from.z, 0) + ", yaw " + to_fixed(away, 1));
  }
  if (placed) {
    sh::Edict& me = l.server->sv.edicts[size_t(own)];
    me.origin = from;
    me.oldorigin = me.origin;
    me.velocity = {};
  }
  const float pitch = static_cast<float>(lab.arg_num("pitch"));
  const double turn = lab.arg_num("turn");
  l.view = {pitch, static_cast<float>(yaw), 0};

  const int pictures = std::max(10, static_cast<int>(lab.arg_num("seconds") * fps));
  std::unique_ptr<ge::gpu::Device> device;
  if (!folder.empty()) device = ge::gpu::create_device({.label = "se-own-shadow", .validation = 1});
  if (!folder.empty() && !device)
    lab.note("no GPU device: no pictures (install Mesa's Vulkan drivers; skill: gpu)");
  const auto size = lab.arg_nums("size");
  const uint32_t kW = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 400;
  const uint32_t kH = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 250;
  shooters_edge::look::Picture look;
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, look);
  con.execute(lab.arg("cvars"));
  con.execute(lab.cvars());
  cl::WorldDrawPtr worlds[2];
  std::unique_ptr<ge::gpu::Target> outs[2];
  if (device) {
    for (int w = 0; w < 2; w++) {
      worlds[w] =
          cl::create_world_draw(*device, files, *l.map, kW, kH, wgpu::TextureFormat::RGBA8Unorm,
                                look, {}, error, {l.server->models, {}, {}});
      if (!worlds[w]) {
        lab.fail("se-own-shadow: " + error, "Read the gpu: lines above. Skill: render.");
        return;
      }
      outs[w] = std::make_unique<ge::gpu::Target>(
          ge::gpu::create_target(*device, "se-own-shadow.final", kW, kH));
    }
  }
  cl::ViewState shown;
  shown.lerp = true;  // r_lerpmove: the eye between the server's states
  cl::FxState fx_state;
  cl::FxFrame fx;
  fx_state.models = worlds[1] ? &cl::world_models(*worlds[1]) : nullptr;
  fx_state.on.lerp = {.frames = true, .moves = true};
  Read held, drawn;  // the figure as the game holds it, and as drawn
  std::vector<gl::Picture> gif;
  gl::Picture still[3];
  double differ_sum = 0;
  size_t differ_pixels = 0;
  sh::MoveCmd cmd;
  cmd.forward = static_cast<int16_t>(speed);
  int unseen = 0;
  // The lights round the start take their shadow cubes a few a picture: drawn in first.
  if (device) {
    l.view = {pitch, static_cast<float>(yaw), 0};
    cl::listen_advance(l, pic, {});
    const ge::render::FrameView v0 = cl::frame_view(l, shown, 1, 0, pic);
    cl::step_fx(l, shown, fx_state, 0, pic, fx);
    for (int i = 0; i < 48; i++)
      for (int w = 0; w < 2; w++)
        cl::draw_world(*device, *worlds[w], v0, fx, nullptr, 0, {}, outs[w]->view);
  }
  for (int k = 0; k < pictures; k++) {
    const double t = (k + 1) * pic;
    yaw += turn * pic;
    l.view = {pitch, static_cast<float>(yaw), 0};
    const int frames = cl::listen_advance(l, pic, cmd);
    ge::render::FrameView view = cl::frame_view(l, shown, frames, t, pic);
    view.time_s = t;
    cl::step_fx(l, shown, fx_state, t, pic, fx);
    // As the game holds him: the server's newest state, his frame as stepped.
    const sh::Edict& ed = l.server->sv.edicts[size_t(own)];
    cl::Placed raw = fx.self;
    raw.entity = own;
    raw.modelindex = ed.modelindex;
    raw.origin = ed.origin;
    raw.angles = ed.angles;
    raw.frame = static_cast<int>(cl::field_named(l, own, "frame"));
    raw.frame_from = -1;
    raw.frame_f = 1;
    raw.lerp = false;
    read_figure(held, t, raw, view);
    if (fx.has_self)
      read_figure(drawn, t, fx.self, view);
    else
      unseen++;
    if (!device) continue;
    gl::Picture two[2];
    for (int w = 0; w < 2; w++) {
      const cl::Placed kept = fx.self;
      if (w == 0) fx.self = raw;
      cl::draw_world(*device, *worlds[w], view, fx, nullptr, pic, {}, outs[w]->view);
      fx.self = kept;
      const ge::gpu::Image img = ge::gpu::read_now(*device, *outs[w]);
      two[w] = gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
    }
    // Where the two differ, 24 times over: the same eye on the same world, so only his shadow.
    gl::Picture differ = two[0];
    for (size_t i = 0; i + 3 < differ.rgba.size(); i += 4) {
      int most = 0;
      for (size_t c = 0; c < 3; c++)
        most = std::max(most, std::abs(int(two[0].rgba[i + c]) - int(two[1].rgba[i + c])));
      differ_sum += most;
      differ.rgba[i] = differ.rgba[i + 1] = differ.rgba[i + 2] =
          static_cast<uint8_t>(std::min(255, most * 24));
    }
    differ_pixels += differ.rgba.size() / 4;
    gif.push_back(side_by_side(side_by_side(two[0], two[1]), differ));
    if (k == pictures / 5) still[0] = two[0], still[1] = two[1], still[2] = differ;
  }
  if (unseen > 0)
    lab.note("se-own-shadow: the player had no figure in " + std::to_string(unseen) +
             " pictures (no model, or dead): the drawn numbers leave them out");

  // THE NUMBERS.
  const double secs = pictures * pic;
  lab.metric("lead.held", mean(held.lead), "units");
  lab.metric("lead.drawn", mean(drawn.lead), "units");
  lab.metric("jitter.held", jitter(held.lead), "units");
  lab.metric("jitter.drawn", jitter(drawn.lead), "units");
  lab.metric("pose-jumps.held", held.pose_jumps / secs, "per-s");
  lab.metric("pose-jumps.drawn", drawn.pose_jumps / secs, "per-s");
  gl::LineChart ch;
  ch.spikes = false;
  ch.frame = {"THE SHADOW'S FIGURE AGAINST THE EYE",
              "the player running, " + map_name + ", " + to_fixed(fps, 0) + " pictures a second",
              "t (s)", "from the eye across the floor (units)"};
  ch.traces = {{"as the game holds him (the newest server state)", held.t, held.lead},
               {"as drawn (between the states, with the eye)", drawn.t, drawn.lead}};
  lab.shot(
      {"lead",
       ch.frame.title,
       "How far the figure that casts the player's shadow stands from his eye across the "
       "floor, in each picture. Held: mean " +
           to_fixed(mean(held.lead), 2) + " units, changing " + to_fixed(jitter(held.lead), 2) +
           " a picture. Drawn: mean " + to_fixed(mean(drawn.lead), 2) + ", changing " +
           to_fixed(jitter(drawn.lead), 2) + ".",
       "the drawn line flat at 0: the shadow under the eye in every picture; the held one a "
       "saw between 0 and a server frame's run",
       {{"map", map_name}}},
      gl::to_picture(gl::line_chart(ch).plot));
  if (!device || gif.empty()) return;
  const char* names[2] = {"held", "drawn"};
  for (int w = 0; w < 2; w++)
    lab.shot(
        {std::string("eye-") + names[w],
         std::string("THE PLAYER'S SHADOW, HIS FIGURE ") + (w ? "AS DRAWN" : "AS HELD"),
         std::string("The player's own eyes looking down at the floor ahead, early in the run, his "
                     "shadow cast by his figure ") +
             (w ? "drawn between the server's states." : "as the server's newest state has it."),
         "his shadow on the floor ahead of him, lit from behind",
         {{"map", map_name}}},
        still[w], gl::Det::measured);
  lab.shot({"eye-differ",
            "WHERE THE TWO PICTURES DIFFER",
            "The same picture's two sides held against each other, 24 times over: the same eye "
            "on the same world, so what shows is his shadow lying somewhere else, in another pose.",
            "the outline of his shadow on the floor ahead; black where the two agree",
            {{"map", map_name}}},
           still[2], gl::Det::measured);
  lab.metric("differ.mean", differ_pixels > 0 ? differ_sum / double(differ_pixels) : 0, "levels",
             gl::Det::measured);
  lab.attach("se-own-shadow.gif",
             gl::encode_gif_frames(gif, static_cast<int>(std::lround(100 / fps))),
             gl::Det::measured);
  lab.note("se-own-shadow.gif: his figure as held, as drawn, and where the two differ, " +
           std::to_string(gif.size()) + " pictures");
}

const gl::LabSpec kSpec{
    "se-own-shadow",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "the local player's figure, which casts his shadow (client/world_fx.hpp's FxFrame::self), "
    "drawn between the listen server's states (client/model_lerp.hpp) with his eye "
    "(client/present.hpp)",
    "shooter",
    "Does the player's own shadow move with his eye? The player running on the listen server, his "
    "figure read as the game holds it and as drawn, against the eye of every picture.",
    {
        {"game", "", "a game folder (<base>/<folder>); empty: the fixture halls, numbers only"},
        {"map", "dm6", "with --game: the map"},
        {"pos", "",
         "where the run starts (x,y,z, map units); empty: a pace before a fire of the "
         "map, running away from it (his shadow ahead), else the spawn"},
        {"speed", "320", "how fast he runs, units a second"},
        {"yaw", "0", "the way he faces at the start, degrees"},
        {"turn", "0", "degrees a second he turns as he runs (a circle)"},
        {"pitch", "40", "his eyes' pitch, degrees down"},
        {"fps", "60", "pictures a second"},
        {"seconds", "3", "how long"},
        {"size", "400,250", "with --game: each picture's size, px"},
        {"cvars", "r_look modern", "with --game: picture cvars"},
    },
    "--seconds=1",
    run,
};
GE_LAB(kSpec);

}  // namespace
