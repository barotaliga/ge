// LAB `se-signs`: WHO WEARS WHICH SIGN OVER HIS HEAD, AND DOES A CARRIER STAND OUT? The pictures
// over players' heads (client/hud/signs.hpp over genres/shooter/signs.hpp) placed by the window's
// own rules over players on a map and drawn as the window draws them.
//
// With `--game=<base>/<folder>` (a game folder of packs; `--rules=q2` for Quake II's) it is that
// map and the pack's own figures, for PRIVATE pictures only:
//   - `signs`: five players in a row, one calling out, one typing, one not heard from, one who
//     cannot be hurt yet and one who waits for help, as a team mate sees them and as an enemy does.
//   - `carrier`: a player with each side's flag, from the front and from behind, standing (and, for
//     Quake II's, crouched), as others see him; and with a wall between (`--wall=x,y,z`: the eye).
//   - `off`: the same with both settings off, the game's own picture.
//
// Without `--game` the placed pictures' heights and numbers are the digest, and the sheet of the
// pictures themselves is drawn on the CPU, so the smoke run checks them on any machine.
//
// ge:summary Lab: the signs over players' heads and a flag carrier's mark on a real map
// ge:keywords lab se-signs signs carrier-mark r_player_signs r_carrier_mark overhead crouched
// ge:keywords ctf flag typing call-out quiet team-mate enemy
// ge:skill shooter labs render
// ge:test tests/shooters_edge_signs_test.cpp
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "shooter/body_boxes.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace es = ge::lab::explosion_scene;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::core::libm;

constexpr double kRad = 3.14159265358979 / 180;
constexpr double kNow = 100;
constexpr const char* kWho[] = {"calls out", "types", "went quiet", "cannot be hurt",
                                "waits for help"};

cl::SignedPlayer player(int entity) {
  cl::SignedPlayer p;
  p.entity = entity;
  p.facts.heard_s = kNow;
  return p;
}

// Five players, each up to one thing.
std::vector<cl::SignedPlayer> five(bool ally) {
  std::vector<cl::SignedPlayer> out;
  for (int i = 0; i < 5; i++) {
    out.push_back(player(i + 1));
    out.back().ally = ally;
  }
  out[0].facts.called_s = kNow - 0.5;
  out[1].facts.typing = true;
  out[2].facts.heard_s = kNow - 1.5;
  out[3].facts.guarded = true;
  out[4].facts.waiting = true;
  return out;
}

const cl::CarrierMark kFixtureFlags[] = {{.effect = 1, .picture = int(cl::SignArt::red_flag)},
                                         {.effect = 2, .picture = int(cl::SignArt::blue_flag)}};

// The rules on players made up here, and the pictures as painted.
void made(gl::Lab& lab) {
  std::vector<cl::Placed> figures(5);
  for (int i = 0; i < 5; i++) {
    figures[size_t(i)].entity = i + 1;
    figures[size_t(i)].origin = {float(i) * 40, 0, 24};
  }
  std::vector<cl::SignDraw> out;
  const auto told = [&](const char* name, std::vector<cl::SignedPlayer> who, int own,
                        const cl::SignSwitches& on) {
    cl::place_signs(who, figures, own, kNow, kFixtureFlags, on, out);
    lab.metric(std::string("made.") + name + ".drawn", double(out.size()), "count");
    double height = 0;
    for (const cl::SignDraw& d : out) height = std::max(height, double(d.at.z) - 24);
    lab.metric(std::string("made.") + name + ".highest", height, "units");
  };
  const cl::SignSwitches both{.signs = true, .carriers = true};
  told("team-mate", five(true), 0, both);
  told("enemy", five(false), 0, both);
  told("own", five(true), 1, both);
  told("off", five(true), 0, {});
  std::vector<cl::SignedPlayer> carriers = {player(1), player(2)};
  carriers[0].effects = 1;
  carriers[1].effects = 2;
  carriers[1].top = sh::kQ2Body.crouch_top;
  told("carriers", carriers, 0, both);
  carriers[0].facts.typing = true;
  told("carrier-types", carriers, 0, both);
  std::vector<gl::Picture> pictures;
  std::vector<std::string> labels = {"call",    "typing",   "quiet",    "guarded",
                                     "waiting", "red flag", "blue flag"};
  for (const ge::render::SpriteFrame& f : cl::sign_frames()) {
    gl::Picture p{int(f.width) * 3, int(f.height) * 3, {}};
    p.rgba.resize(size_t(p.width) * size_t(p.height) * 4);
    for (int y = 0; y < p.height; y++)
      for (int x = 0; x < p.width; x++) {
        const size_t from = (size_t(y / 3) * f.width + size_t(x / 3)) * 4;
        const size_t to = (size_t(y) * size_t(p.width) + size_t(x)) * 4;
        const int a = f.rgba[from + 3];
        for (size_t c = 0; c < 3; c++)
          p.rgba[to + c] = uint8_t((f.rgba[from + c] * a + 110 * (255 - a)) / 255);
        p.rgba[to + 3] = 255;
      }
    pictures.push_back(std::move(p));
  }
  lab.shot({"pictures",
            "THE PICTURES OVER PLAYERS' HEADS",
            "Each picture as it is painted, three times its size, on a grey ground.",
            "seven pictures, each told apart at a glance, dark edges round them",
            {}},
           es::sheet_of(pictures, labels, 4), gl::Det::deterministic);
}

struct Stage {
  ge::gpu::Device* device = nullptr;
  cl::WorldDraw* world = nullptr;
  ge::gpu::Target* out = nullptr;
};

gl::Picture draw(Stage& s, const cl::FxFrame& fx, const double eye_u[3], const double at_u[3],
                 double fov_deg) {
  const float eye_f[3] = {float(eye_u[0]), float(eye_u[1]), float(eye_u[2])};
  const float at_f[3] = {float(at_u[0]), float(at_u[1]), float(at_u[2])};
  ge::render::FrameView v;
  double eye[3], at[3];
  br::to_engine(eye_f, eye);
  br::to_engine(at_f, at);
  for (int c = 0; c < 3; c++) v.eye[c] = eye[c];
  const double dx = at[0] - eye[0], dy = at[1] - eye[1], dz = at[2] - eye[2];
  v.heading = lm::atan2(dx, dz);
  v.pitch = lm::atan2(dy, std::sqrt(dx * dx + dz * dz));
  v.fov_y = fov_deg * kRad;
  v.time_s = 1;
  for (uint64_t k = 0; k < 2; k++) {  // twice: the first frame settles the lights and the poses
    v.frame = k;
    cl::draw_world(*s.device, *s.world, v, fx, nullptr, 0, {}, s.out->view);
  }
  const ge::gpu::Image img = ge::gpu::read_now(*s.device, *s.out);
  return {int(img.width), int(img.height), img.rgba};
}

void real(gl::Lab& lab, const std::string& folder) {
  const bool q2 = lab.arg("rules") == "q2";
  const cl::ClientModule* game = cl::client_module(q2 ? "q2" : "q1");
  if (game == nullptr || game->adapter == nullptr || game->carriers.size() < 2) {
    lab.fail("se-signs: the game of --rules is not in this build",
             "Build it in (SE_GAMES) or pass the other. Skill: shooter.");
    return;
  }
  const std::string map_name = !lab.arg("map").empty() ? lab.arg("map") : q2 ? "demo1" : "e1m1";
  const size_t cut = folder.find_last_of('/');
  std::string error;
  cl::SearchPath files;
  std::unique_ptr<cl::LoadedMap> map;
  if (cl::open_game_dir(cut == std::string::npos ? "." : folder.substr(0, cut),
                        cut == std::string::npos ? folder : folder.substr(cut + 1), files, error))
    map = cl::load_named_map(files, map_name, error);
  if (!map) {
    lab.fail("se-signs: " + error,
             "Pass --game=<base>/<game folder> and a --map its packs hold. Skill: shooter.");
    return;
  }
  // Where they stand: `--at=x,y,z,yaw` (the middle, the way they face), else before the map's
  // first deathmatch spawn, facing it.
  std::vector<double> at = lab.arg_nums("at");
  if (at.size() < 4) {
    std::vector<br::Entity> ents;
    std::string why;
    br::parse_entities(map->spec.entities, &ents, &why);
    for (const br::Entity& e : ents) {
      if (e.get("classname") != "info_player_deathmatch") continue;
      float o[3] = {0, 0, 0};
      if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &o[0], &o[1], &o[2]) != 3) continue;
      const double yaw = std::atof(e.get("angle").c_str());
      at = {o[0] + 170 * lm::cos(yaw * kRad), o[1] + 170 * lm::sin(yaw * kRad), o[2], yaw + 180};
      break;
    }
  }
  if (at.size() < 4) {
    lab.fail("se-signs: " + map_name + " has no deathmatch spawn",
             "Pass --at=x,y,z,yaw. Skill: shooter.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "se-signs", .validation = 1});
  if (!device) {
    lab.note("No GPU adapter on this machine: no pictures of the map.");
    return;
  }
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? uint32_t(size[0]) : 1280;
  const uint32_t h = size.size() > 1 ? uint32_t(size[1]) : 720;
  const std::vector<std::string> names = {"", "maps/" + map_name + ".bsp",
                                          q2 ? "players/male/tris.md2" : "progs/player.mdl"};
  shooters_edge::look::Picture look;
  look.classic = lab.arg("look") != "modern";
  cl::WorldDrawPtr world =
      cl::create_world_draw(*device, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, look, {},
                            error, cl::ModelLoad{names, {}, {}}, game->adapter());
  if (!world) {
    lab.fail("se-signs: " + error, "Read the gpu: lines above. Skill: render.");
    return;
  }
  ge::gpu::Target out = ge::gpu::create_target(*device, "se-signs.final", w, h);
  Stage s{device.get(), world.get(), &out};
  const double fwd[2] = {lm::cos(at[3] * kRad), lm::sin(at[3] * kRad)};
  const double right[2] = {fwd[1], -fwd[0]};
  const int stand = q2 ? 0 : 12, crouch = 135;
  const auto figure = [&](int entity, double side, double yaw, bool low) {
    cl::Placed p;
    p.entity = entity;
    p.modelindex = 2;
    p.frame = low ? crouch : stand;
    p.origin = {float(at[0] + right[0] * side), float(at[1] + right[1] * side), float(at[2])};
    p.angles = {0, float(yaw), 0};
    p.top = p.bottom = entity % 2 == 0 ? 13 : 4;
    return p;
  };
  const auto from = [&](double ahead, double side, double up, double(&eye)[3]) {
    eye[0] = at[0] + fwd[0] * ahead + right[0] * side;
    eye[1] = at[1] + fwd[1] * ahead + right[1] * side;
    eye[2] = at[2] + up;
  };
  const std::vector<std::pair<std::string, std::string>> params = {
      {"map", map_name}, {"look", look.classic ? "classic" : "modern"}};
  double eye[3];
  const double mid[3] = {at[0], at[1], at[2] + 16};

  // THE ROW, to a team mate, to an enemy and with the settings off.
  cl::FxFrame fx;
  // Facing the eye, so his left is its right: the first stands at its left.
  for (int i = 0; i < 5; i++) fx.models.push_back(figure(i + 1, (2 - i) * 44, at[3], false));
  from(150, 0, 26, eye);
  std::vector<gl::Picture> sheet;
  std::vector<std::string> labels;
  for (const auto& [ally, on, label] :
       {std::tuple{true, true, "a team mate sees"}, std::tuple{false, true, "an enemy sees"},
        std::tuple{true, false, "r_player_signs 0"}}) {
    cl::place_signs(five(ally), fx.models, 0, kNow, game->carriers, {.signs = on}, fx.signs);
    lab.metric(std::string("real.") + label, double(fx.signs.size()), "count");
    sheet.push_back(draw(s, fx, eye, mid, 55));
    labels.emplace_back(label);
  }
  std::string row = "From left to right a player who";
  for (const char* who : kWho) row += std::string(who == kWho[0] ? " " : ", ") + who;
  lab.shot({"signs", "WHO WEARS WHICH SIGN", row + ".",
            "a sign over each head for a team mate, none over the last for an enemy, none at all "
            "with the setting off",
            params},
           es::sheet_of(sheet, labels, 1), gl::Det::measured);

  // THE CARRIERS, from the front and from behind, standing and crouched.
  sheet.clear();
  labels.clear();
  for (const bool low : {false, true}) {
    if (low && !q2) continue;  // Quake's player never crouches
    std::vector<cl::SignedPlayer> two = {player(1), player(2)};
    fx.models = {figure(1, -26, at[3], low), figure(2, 26, at[3], low)};
    for (size_t k = 0; k < 2; k++) {
      two[k].effects = game->carriers[k].effect;
      if (low) two[k].top = sh::kQ2Body.crouch_top;
    }
    cl::place_signs(two, fx.models, 0, kNow, game->carriers, {.carriers = true}, fx.signs);
    for (const double ahead : {120.0, -120.0}) {
      from(ahead, 0, 30, eye);
      sheet.push_back(draw(s, fx, eye, mid, 60));
      labels.push_back(std::string(low ? "crouched" : "standing") +
                       (ahead > 0 ? ", from the front" : ", from behind"));
    }
  }
  if (const auto wall = lab.arg_nums("wall"); wall.size() >= 3) {
    const double there[3] = {wall[0], wall[1], wall[2]};
    sheet.push_back(draw(s, fx, there, mid, 60));
    labels.emplace_back("with a wall between");
  }
  lab.shot({"carrier", "A FLAG'S CARRIER FROM EVERY SIDE",
            "Two players, one with the red flag and one with the blue, each wearing its picture "
            "over his head as every other player sees him.",
            "the same picture from the front and from behind, facing the eye; lower when he "
            "crouches; none through a wall",
            params},
           es::sheet_of(sheet, labels, 2), gl::Det::measured);
  ls::checked(lab, int(device->errors.load()), int(device->pipelines_after_load));
}

void run(gl::Lab& lab) {
  made(lab);
  if (const std::string folder = lab.arg("game"); !folder.empty()) real(lab, folder);
}

const gl::LabSpec kSpec{
    "se-signs",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/hud/signs (the signs over players' heads, the carrier's mark) by "
    "genres/shooter/signs's rules",
    "shooter",
    "Does each player wear the sign he should, seen by whom it should, and does a carrier stand "
    "out from every side?",
    {{"game", "",
      "a game folder of packs (<base>/<folder>): its map and figures, private pictures"},
     {"rules", "q1", "whose folder it is: q1 or q2"},
     {"map", "", "the map with --game (default e1m1, Quake II's demo1)"},
     {"at", "", "x,y,z,yaw: where they stand (default: before the first deathmatch spawn)"},
     {"wall", "", "x,y,z: an eye with a wall between it and the carriers"},
     {"look", "classic", "the picture's look: classic or modern"},
     {"size", "1280,720", "the frame's width and height, px"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
