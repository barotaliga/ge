// LAB `gpu-glass`: real windows (engine/glass, engine/render/glass.hpp). A world is taken in (two
// rooms built here with an etched slab, a broken one and a leaded window painted on the wall, or
// `--scene=<file>`), its windows planned as panes and their pictures read, the rooms round them
// kept, and the panes drawn over the world.
//
//   FACING   the slab straight on: the other room seen through it, its own room faintly on it
//   ASLANT   the same pane at a shallow angle: the room mirrored far more than seen through
//   BROKEN   a slab with a piece gone: its broken rim curls, catches the light and is greener
//   MET      somebody standing by the slab: their mirror image in it, over the kept room
//   PAINTED  a leaded window that is only a picture: each piece takes the room at its own lean
//
// The plan's counts and the pictures' reading are deterministic, so the smoke digest holds them on
// every platform. The pictures and the times are the machine's.
//
// ge:summary Lab: windows as real glass: facing, aslant, a broken slab, a leaded window on a wall
// ge:keywords lab gpu glass window pane reflection fresnel etched broken painted leaded base-map
// ge:skill render labs
// ge:test tests/render_glass_test.cpp
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "gpu_glass_stage.hpp"
#include "gpu_glass_world.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "relight_scene.hpp"

namespace {

namespace gl = ge::lab;
namespace gs = ge::lab::glass_stage;
namespace rs = ge::lab::relight_scene;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

struct Wanted {
  std::string id, title, caption, look_for;
  gs::Shot shot;
};

gs::Shot look(double x, double y, double z, double heading, double pitch) {
  gs::Shot s;
  s.eye[0] = x;
  s.eye[1] = y;
  s.eye[2] = z;
  s.heading = heading;
  s.pitch = pitch;
  return s;
}

std::vector<Wanted> built_in_shots() {
  return {{"facing", "FACING", "A slab with an etched ring, straight on.",
           "the far room clear through the glass, the ring glowing with its light, this room faint",
           look(-1.0, 1.6, -2.6, 0.12, 0)},
          {"aslant", "ASLANT", "The same slab at a shallow angle.",
           "this room's lamp wall mirrored, twice where the slab is thick",
           look(-3.4, 1.6, -0.75, 1.25, 0)},
          {"broken", "BROKEN", "A slab with a piece gone.",
           "a bright green rim along the break, curling, no shine where the piece was",
           look(2.4, 1.6, -2.4, 0.1, 0)},
          {"met", "MET", "Somebody standing before the slab.",
           "their image in the glass, as far behind it as they stand before it",
           look(-3.6, 1.6, -2.6, 0.95, -0.05)},
          {"painted", "PAINTED", "A leaded window painted on the side wall.",
           "each piece shining at its own lean, none on the leads or the frame",
           look(-2.6, 1.5, -2.5, -1.2, 0.05)}};
}

uint32_t mix(uint32_t h, const std::vector<uint8_t>& v) {
  for (const uint8_t b : v) h = (h ^ b) * 16777619u;
  return h;
}

void plan_metrics(gl::Lab& lab, const ge::glass::Plan& plan,
                  const std::vector<ge::glass::Picture>& pictures) {
  int free = 0, rims = 0;
  for (const ge::glass::Edge& e : plan.edges) free += e.free ? 1 : 0;
  for (const ge::glass::Sheet& s : plan.sheets) rims += s.kind == ge::glass::Kind::rim ? 1 : 0;
  lab.metric("windows", static_cast<double>(plan.windows), "count");
  lab.metric("sheets", static_cast<double>(plan.sheets.size()), "count");
  lab.metric("rims", rims, "count");
  lab.metric("edges", static_cast<double>(plan.edges.size()), "count");
  lab.metric("broken-edges", free, "count");
  lab.metric("stands", static_cast<double>(plan.stands.size()), "count");
  uint32_t h = 2166136261u;
  uint32_t pieces = 0;
  for (const ge::glass::Picture& p : pictures) {
    h = mix(mix(h, p.coat), p.form);
    pieces += p.pieces;
  }
  lab.metric("pictures-hash", h, "hash");
  lab.metric("leaded-pieces", pieces, "count");
}

void pass_metrics(gl::Lab& lab, ge::gpu::Device& d, gs::Stage& s, const Wanted& want, int frames) {
  std::vector<std::pair<std::string, std::vector<double>>> seen;
  for (int i = 0; i < frames; i++) {
    gs::draw_glass_stage(d, s, want.shot, false);
    s.rec.wait(d);
    for (int p = 0; p < s.rec.stats.count; p++) {
      const ge::render::PassStat& pass = s.rec.stats.passes[static_cast<size_t>(p)];
      if (!(pass.gpu_ms >= 0)) continue;
      auto at = std::find_if(seen.begin(), seen.end(),
                             [&](const auto& r) { return r.first == pass.name; });
      if (at == seen.end()) at = seen.insert(seen.end(), {std::string(pass.name), {}});
      at->second.push_back(pass.gpu_ms);
    }
  }
  for (auto& [name, ms] : seen) {
    std::sort(ms.begin(), ms.end());
    lab.metric(want.id + ".gpu." + name, ms[ms.size() / 2], "ms", Det::measured);
  }
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  rs::World world;
  std::vector<Wanted> shots = built_in_shots();
  const std::string& file = lab.arg("scene");
  if (file.empty()) {
    world = gs::windowed_rooms();
  } else {
    std::string why;
    if (!rs::read_relight_scene(file, world, why)) {
      lab.fail("the scene could not be read", why + "; next: write it again, or leave --scene out");
      return;
    }
    const std::vector<double> at = lab.arg_nums("view");
    if (at.size() < 5 || at.size() % 5 != 0) {
      lab.fail("a scene file needs a view",
               "next: --view=x,y,z,heading,pitch (m, rad), five more for each other");
      return;
    }
    shots.clear();
    for (size_t i = 0; i < at.size(); i += 5)
      shots.push_back({"view" + (i > 0 ? std::to_string(i / 5 + 1) : std::string()), "THE VIEW",
                       "The scene file's windows.",
                       "the room on the glass, the far side through it",
                       look(at[i], at[i + 1], at[i + 2], at[i + 3], at[i + 4])});
  }
  rs::World figure;
  const std::string& who = lab.arg("figure");
  std::vector<double> stand = lab.arg_nums("stand");
  if (who.empty()) {
    figure = gs::stand_in();
    if (stand.size() != 4) stand = {0.3, 0, -1.3, 2.6};
  } else if (std::string why; !rs::read_relight_scene(who, figure, why) || stand.size() != 4) {
    lab.fail("the figure could not be stood in the world",
             why + "; next: --stand=x,y,z,turn beside --figure");
    return;
  }
  for (rs::Texture& t : figure.textures) t.stuff = rs::Stuff::figure;
  gs::set_down(figure, stand[0], stand[1], stand[2], stand[3]);
  std::vector<ge::glass::Picture> pictures;
  const ge::glass::Plan plan = gs::panes_of(world, pictures);
  plan_metrics(lab, plan, pictures);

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
  gs::Stage stage;
  ge::render::GlassSettings settings;
  settings.size = static_cast<uint32_t>(lab.arg_num("size"));
  settings.fine = static_cast<uint32_t>(lab.arg_num("fine"));
  settings.rooms = static_cast<uint32_t>(lab.arg_num("rooms"));
  settings.reflect = lab.arg_num("reflect");
  settings.dirt = lab.arg_num("dirt");
  settings.waver = lab.arg_num("waver");
  settings.sky = lab.arg_num("sky");
  if (!gs::create_glass_stage(d, stage, world, plan, pictures, settings, w, h, figure,
                              lab.arg_num("shape") > 0)) {
    lab.fail("the windows' pipelines failed",
             "next: read the error lines above; run make shaders-check; skill: render");
    return;
  }
  stage.time = lab.arg_num("start");
  std::vector<ge::render::GlassLamp> bursts;
  if (const std::vector<double> b = lab.arg_nums("burst"); b.size() == 6) {
    const auto light = static_cast<float>(b[4]);
    bursts.push_back({.at = {b[0], b[1], b[2]},
                      .size = b[3],
                      .light = {light, light * 0.6f, light * 0.3f},
                      .in_white = true,
                      .image = static_cast<float>(b[5])});
  } else if (!b.empty()) {
    lab.fail("a burst is six numbers", "next: --burst=x,y,z,size,whites,image");
    return;
  }
  const int frames = static_cast<int>(lab.arg_num("frames"));
  for (Wanted& want : shots) {
    if (!lab.wants(want.id)) continue;
    want.shot.bright = static_cast<float>(lab.arg_num("bright"));
    want.shot.glass = lab.arg_num("glass") > 0;
    want.shot.lamps = bursts;
    want.shot.figures = want.id == "met" || !who.empty();
    want.shot.fov_y = lab.arg_num("fov");
    // Until every room the view asks for is kept and has faded in.
    const int settle = want.shot.glass ? 6 * static_cast<int>(settings.rooms) + 30 : 0;
    for (int i = 0; i < settle; i++) gs::draw_glass_stage(d, stage, want.shot, false);
    const gl::Picture p = gs::draw_glass_stage(d, stage, want.shot, true);
    lab.shot(
        {want.id,
         want.title,
         want.caption,
         want.look_for,
         {{"size", std::to_string(w) + "x" + std::to_string(h)}, {"reflect", lab.arg("reflect")}}},
        p, Det::measured);
    lab.metric(want.id + ".rooms-kept", ge::render::glass_rooms_ready(stage.glass), "count");
    if (frames > 0) pass_metrics(lab, d, stage, want, frames);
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
    "gpu-glass",
    gl::LabKind::picture,
    "engine",
    "engine/render/glass.hpp",
    "render",
    "Does a level's window look like a pane of glass: the room mirrored by its slant, the far side "
    "through it, etching, breaks and leads each lit as what they are, and what does it cost?",
    {{"width", "960", "a view's width, px (16:9)"},
     {"scene", "", "a scene file instead of the built-in rooms (relight_scene.hpp)"},
     {"view", "", "eyes in a scene file's world: x,y,z,heading,pitch (m, rad), one after another"},
     {"figure", "",
      "someone in the scene: a scene file of one, feet at the origin, looking along +z"},
     {"stand", "", "where they stand: x,y,z,turn (m, rad)"},
     {"fov", "1.1", "the view's height, rad"},
     {"glass", "1", "0: the holes with no pane in them"},
     {"size", "384", "texels a face of a room is drawn with"},
     {"fine", "1", "times finer a room is drawn than kept, each way"},
     {"rooms", "6", "rooms kept at once"},
     {"reflect", "1.6", "the mirror against bare window glass's"},
     {"dirt", "1", "dust and grime"},
     {"shape", "1",
      "0: a mirrored ray's end is guessed from the kept rooms, not read off the level"},
     {"waver", "0.0032", "how far from flat the panes are, rad"},
     {"sky", "1", "the sky the panes mirror, times this"},
     {"burst", "",
      "a light no kept room holds: x,y,z,size (m), whites it gives at 1 m, its image's share"},
     {"start", "-5", "the clock at the first frame, s (a level may start below 0)"},
     {"bright", "1", "the light shown, times this"},
     {"frames", "0", "frames a view is timed over (0: untimed)"}},
    "--width=256 --size=64 --rooms=3",
    run};
GE_LAB(kSpec);

}  // namespace
