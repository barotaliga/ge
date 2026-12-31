// LAB `se-see-through`: IS WHAT LIES BEHIND A SEE-THROUGH FACE SEEN THROUGH IT, NEVER OVER IT?
// Two rooms of the fixture writer (kits/bsp) walled in a teleporter's texture, a wall's breadth
// of solid between them and a doorway in one corner; a wall torch's flame and an armour (the
// fixture model, kits/morph) in the far room, under the baseline mod as a listen server. The eye
// stands in the near room and looks through both walls at the torch, with `r_wateralpha` under 1,
// so the walls go through the world's see-through pass (bsp/app/bsp_draw.hpp's "bsp.liquids"),
// which tests the depth and writes none.
//
// - THE ORDER: the window's frame (client/world/world_draw.hpp) draws that pass after the models
//   ("morph") and the flames ("flames"); drawn before them, they were drawn over the walls in
//   front of them (the torch behind start's episode-four teleporter shown in its face).
// - THE PICTURES, each look's at two opacities: the frame with the far room's things drawn and
//   without (r_drawentities, r_drawflame), side by side, and their difference. At r_wateralpha
//   0.99 nothing behind the two walls may show (`changed`, the pixels that moved, under
//   kMostChanged; drawn over the walls, the flame moved hundreds); at 0.5 the torch and the armour
//   show dimmed through both (measured, not held).
// - THE SKY: the same rooms walled in a sky texture. The frame's sky fills the pixels nothing was
//   drawn at, which its faces are made into; what stands behind one is still hidden
//   (bsp/app/bsp_sky_wall.hpp). Nothing behind the sky's faces may move a pixel in either look
//   (an item in a room above a yard was drawn on the yard's sky).
//
// ge:summary Lab: things behind a see-through face or the sky are never drawn over it
// ge:keywords lab se-see-through see-through teleporter r_wateralpha bsp-liquids pass-order
// ge:keywords flame torch behind-face depth sky-face behind-the-sky seen-through-the-sky
// ge:skill shooter render labs
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/write.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "morph/write.hpp"
#include "render/frame.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::core::libm;

// A pixel moved when a channel moved more than this (of 255): over the noise of the frame's
// temporal resolve, under a flame's or a figure's least contrast against the swirl.
constexpr int kMoved = 24;
// The most pixels that may move in the modern look (a hair's breadth of the resolve's edges).
constexpr double kMostChanged = 24;
// Frames drawn for each state before its read back, so the resolve's history is that state's.
constexpr int kSettle = 12;
constexpr const char* kLooks[] = {"modern", "classic"};
// The teleporter's opacities drawn: nearly solid (held: nothing behind may move a pixel by
// kMoved), and half (shown: what is behind dimmed through both walls).
struct Alpha {
  const char* name;
  const char* cvar;
  const char* title;
  bool held;
};
constexpr Alpha kAlphas[] = {{"solid", "0.99", "NEARLY SOLID", true},
                             {"half", "0.5", "HALF SEE-THROUGH", false}};
// The rooms' walls: a teleporter's, seen through; the sky's, which nothing is seen through.
constexpr const char* kThrough = "*teleport";
constexpr const char* kSkyWall = "sky1";

br::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The near room (the spawn), the far room (the torch and the armour) a wall's breadth east of
// it, and the doorway joining them in their north corner, off the line the eye looks along; every
// wall `walls`, the floors and ceilings plain.
bool fixture_pack(const char* walls, std::vector<uint8_t>& out, std::string& error) {
  br::Fixture f;
  f.message = "The see-through rooms";
  const auto room = [&](const char* name, std::array<int32_t, 6> b, const char* wall) {
    br::FixtureRoom r;
    r.name = name;
    for (int k = 0; k < 3; ++k) r.min[k] = b[size_t(k)], r.max[k] = b[size_t(k) + 3];
    r.floor = "flagstone";
    r.wall = wall;
    r.ceiling = "plaster";
    f.rooms.push_back(r);
  };
  room("near", {0, 0, 0, 256, 256, 192}, walls);
  room("doorway", {256, 192, 0, 288, 256, 128}, "metal");
  room("far", {288, 0, 0, 544, 256, 192}, walls);
  f.lights = {br::FixtureLight{{128, 128, 160}, 320, 200},
              br::FixtureLight{{416, 128, 160}, 320, 200}};
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "48 80 40"}, {"angle", "0"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "420 96 104"}, {"light", "200"}}));
  f.entities.push_back(entity({{"classname", "item_armor1"}, {"origin", "420 56 24"}}));
  std::vector<uint8_t> bsp;
  if (!br::write_bsp(f, br::Family::v29, &bsp, &error)) return false;
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < 256; ++i) {
    palette[i * 3] = static_cast<uint8_t>(std::min<size_t>(255, i + 30));
    palette[i * 3 + 1] = static_cast<uint8_t>(i * 7 / 8 + 20);
    palette[i * 3 + 2] = static_cast<uint8_t>(i * 3 / 4 + 10);
  }
  return ge::vfs::write_pak(
      {{"maps/rooms.bsp", bsp},
       {"gfx/palette.lmp", palette},
       {"progs/armor.mdl", ge::morph::write_model(ge::morph::sample_model())}},
      &out, &error);
}

// Where pass `name` stands in the frame's passes (-1: not drawn).
int pass_at(const ge::render::FrameStats& s, std::string_view name) {
  for (int i = 0; i < s.count; ++i)
    if (s.passes[size_t(i)].name == name) return i;
  return -1;
}

// The pixels where `a` and `b` differ by more than kMoved in a channel, and the difference as a
// picture: the frame greyed, the moved pixels red.
double moved(const gl::Picture& a, const gl::Picture& b, gl::Picture& diff) {
  diff = a;
  double n = 0;
  for (size_t i = 0; i + 3 < a.rgba.size() && i + 3 < b.rgba.size(); i += 4) {
    int most = 0;
    for (size_t k = 0; k < 3; ++k)
      most = std::max(most, std::abs(int(a.rgba[i + k]) - b.rgba[i + k]));
    const uint8_t grey = uint8_t((a.rgba[i] + a.rgba[i + 1] + a.rgba[i + 2]) / 9);
    diff.rgba[i] = most > kMoved ? 255 : grey;
    diff.rgba[i + 1] = most > kMoved ? 40 : grey;
    diff.rgba[i + 2] = most > kMoved ? 40 : grey;
    diff.rgba[i + 3] = 255;
    if (most > kMoved) ++n;
  }
  return n;
}

// Two pictures side by side.
gl::Picture side_by_side(const gl::Picture& a, const gl::Picture& b) {
  gl::Picture s{a.width * 2, a.height,
                std::vector<uint8_t>(size_t(a.width) * 2 * size_t(a.height) * 4, 0)};
  ls::paste(s, a, 0, 0);
  ls::paste(s, b, a.width, 0);
  return s;
}

// The rooms walled in `walls`, in both looks at each of `alphas`; the pictures' and numbers' names
// begin with `prefix`. Whether they could be drawn: false after a failure or with no GPU.
bool look_through(gl::Lab& lab, const ge::quakec::Progs& progs, ge::gpu::Device* device,
                  const char* walls, const std::string& prefix, std::span<const Alpha> alphas) {
  const bool sky = std::string_view(walls) == kSkyWall;
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  std::string error;
  cl::SearchPath files;
  std::vector<uint8_t> pak;
  if (!fixture_pack(walls, pak, error) ||
      !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
    lab.fail(error, "Read the fixture writers' refusal above. Skill: bsp.");
    return false;
  }
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "rooms", error);
  if (!map ||
      !cl::listen_start(l, progs, std::move(map), shooters_edge::net::listen_options(), error)) {
    lab.fail(error, "The see-through rooms should load under the baseline mod. Skill: shooter.");
    return false;
  }
  constexpr double kTic = 0.013;
  double t = 0;
  for (int i = 0; i < 120; i++) {  // the armour drops to the floor
    cl::listen_frame(l, {});
    t += kTic;
  }
  std::vector<cl::Placed> placed;
  cl::place_models(l, placed);
  bool armour = false;
  for (const cl::Placed& p : placed)
    armour = armour || l.server->models[size_t(p.modelindex)] == "progs/armor.mdl";
  lab.metric(prefix + "placed.armour", armour ? 1 : 0, "count");
  if (device == nullptr) return false;
  const cl::ModelLoad load{l.server->models, {}, {}};
  ge::gpu::Target out = ge::gpu::create_target(*device, "se-see-through.final", w, h);
  for (const char* look_name : kLooks) {
    shooters_edge::look::Picture look;
    look.classic = std::string_view(look_name) == "classic";
    // The see-through pass is what is asked about: as standing water (render/portal_water.hpp) a
    // teleporter is always seen through and mirrors, whatever its opacity.
    look.ce.teleports = false;
    cl::WorldDrawPtr frame = cl::create_world_draw(
        *device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm, look, {}, error, load);
    if (!frame) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return false;
    }
    cl::ViewState shown;
    cl::FxState fx_state;
    cl::FxFrame fx;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t, kTic, fx);
    ge::render::FrameView v = cl::frame_view(l, shown, 0, t, 0);
    // From the near room's west side at eye height, toward the torch through both walls.
    const float e[3] = {48, 80, 72}, at_f[3] = {420, 80, 72};
    double eye[3], at[3];
    br::to_engine(e, eye);
    br::to_engine(at_f, at);
    for (int c = 0; c < 3; c++) v.eye[c] = eye[c];
    const double dx = at[0] - eye[0], dy = at[1] - eye[1], dz = at[2] - eye[2];
    v.heading = lm::atan2(dx, dz);
    v.pitch = lm::atan2(dy, std::sqrt(dx * dx + dz * dz));
    for (const Alpha& alpha : alphas) {
      look.water_alpha = std::strtod(alpha.cvar, nullptr);  // the teleporter follows water
      gl::Picture with, without;
      for (const bool things : {false, true}) {
        look.draw_entities = things;
        look.draw_flame = things;
        for (int i = 0; i < kSettle; ++i)
          cl::draw_world(*device, *frame, v, fx, nullptr, 0, {}, out.view);
        const ge::gpu::Image img = ge::gpu::read_now(*device, out);
        (things ? with : without) = {int(img.width), int(img.height), img.rgba};
      }
      const std::string id = prefix + look_name + "-" + alpha.name;
      // The order the frame drew its passes in (the last frame's: the far room's things drawn).
      const ge::render::FrameStats& s = cl::world_stats(*frame);
      const int over = pass_at(s, "bsp.liquids"), flames = pass_at(s, "flames"),
                models = pass_at(s, "morph");
      lab.metric(id + ".order.see-through", over, "index", gl::Det::measured);
      lab.metric(id + ".order.flames", flames, "index", gl::Det::measured);
      lab.metric(id + ".order.models", models, "index", gl::Det::measured);
      if (!sky && (over < 0 || over < flames || over < models))
        lab.fail(id + ": the see-through pass \"bsp.liquids\" (pass " + std::to_string(over) +
                     ") is not after the flames (" + std::to_string(flames) + ") and the models (" +
                     std::to_string(models) + ")",
                 "Draw it after both: world_draw.cpp's encode_bsp(..., false), then "
                 "encode_extras' encode_bsp_over after the flames. Skill: render.");
      gl::Picture diff;
      const double changed = moved(with, without, diff);
      lab.metric(id + ".changed", changed, "px", gl::Det::measured);
      if (alpha.held && changed > kMostChanged)
        lab.fail(
            id + ": " + std::to_string(int(changed)) +
                " pixels moved with the far room's torch and armour drawn behind two faces of " +
                walls + "; at most " + std::to_string(int(kMostChanged)) + " should",
            "Look at " + id +
                "-diff.png: what lies behind the face is drawn over it. A see-through face: a pass "
                "after \"bsp.liquids\" tests a depth it never wrote. The sky: its faces' depth "
                "was cleared for the sky and not put back (bsp/app/bsp_sky_wall.hpp). Skill: "
                "render.");
      lab.shot({id + "-pair",
                std::string(alpha.title) + ", " + look_name + " look: drawn and not",
                std::string("From the near room toward the far one, both walled in ") + walls +
                    ", r_wateralpha " + alpha.cvar +
                    ": left with the far room's torch flame and armour drawn, right without "
                    "(r_drawentities 0, r_drawflame 0).",
                alpha.held ? "the two halves the same: what is behind the face stays hidden"
                           : "the flame and the armour dimmed behind the swirl on the left, "
                             "never bright over it",
                {{"size", lab.arg("size")}}},
               side_by_side(with, without), gl::Det::measured);
      lab.shot({id + "-diff",
                std::string(alpha.title) + ", " + look_name + " look: what moved",
                "The pixels that moved between the two halves above (red), over the frame greyed.",
                alpha.held ? "no red" : "red only where the flame and the armour show through",
                {{"size", lab.arg("size")}}},
               diff, gl::Det::measured);
    }
  }
  return true;
}

void run(gl::Lab& lab) {
  std::string error;
  ge::quakec::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail(error, "The baseline mod should compile. Skill: quakec.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "se-see-through", .validation = 1});
  if (!device && ls::gpu_required()) {
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  }
  const bool drawn = look_through(lab, progs, device.get(), kThrough, "", kAlphas) &&
                     look_through(lab, progs, device.get(), kSkyWall, "sky-", {kAlphas, 1});
  if (device) {
    if (drawn)
      ls::checked(lab, static_cast<int>(device->errors.load()),
                  static_cast<int>(device->pipelines_after_load));
    return;
  }
  lab.note("No GPU adapter on this machine: no pictures.");
  ls::placeholders(
      lab, {"modern-solid-pair", "modern-solid-diff", "modern-half-pair", "modern-half-diff",
            "classic-solid-pair", "classic-solid-diff", "classic-half-pair", "classic-half-diff",
            "sky-modern-solid-pair", "sky-modern-solid-diff", "sky-classic-solid-pair",
            "sky-classic-solid-diff"});
  ls::checked(lab, 0, 0);
}

const gl::LabSpec kSpec{
    "se-see-through",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world/world_draw (the see-through faces after the models and "
    "flames)",
    "shooter",
    "Is a flame or a model behind a see-through face, or the sky, never drawn over it?",
    {{"size", "960,540", "the frame's width and height, px"}},
    "--size=480,270",
    run,
};
GE_LAB(kSpec);

}  // namespace
