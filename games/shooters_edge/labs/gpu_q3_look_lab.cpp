// LAB `q3-look`: A QUAKE III ARENA MAP DRAWN BY ITS MATERIALS, HELD TO THE GAME'S OWN PICTURE
// (genres/brush/app/material_scene.hpp, material_draw.hpp): the classic picture, quality 0. A
// map of the player's install is read, its materials found, and the map drawn from a list of
// eyes. With `--orig`, a folder of the game's own frames from those eyes (each a PNG with the
// eye, angles, fields of view and game time beside it as JSON), every view is scored against
// the game's frame: the share of pixels within 4 and within 16 levels of it, and the three laid
// side by side (the game's, ours, where they part). Without it the map is drawn from its first
// player starts, unscored.
//
// `--figure=<name>` stands a player's figure at each view's place, holding `--held`, and looks
// at it from the eye the game puts behind a figure (its frames then are taken in third person,
// porting/parity/q3-look/shots.sh's `figure`): the game's models drawn as it draws them.
//
// `--lights` and `--player-light` add the lights that move (material_light.hpp): a list of
// lights in the map, and one where each view's player stands (the game's frames then are taken
// with the player holding a power-up, shots.sh's `light`). The game picks such a light's radius
// anew each frame, so `--light-flicker=N` draws the view at each of N whole radii, the surfaces
// holding what the widest left them, and scores the one nearest the game's frame. `--shell` and
// `--held-shell` draw a power-up's shell over the figure and what it holds.
//
// `--basedir` is an install (the folder that holds `baseq3`); with none, a small map and its
// pictures built in memory, so the lab runs anywhere.
//
// ge:summary Lab: a Quake III map drawn by its materials, scored against the game's own frames
// ge:keywords lab q3 q3-look quality-0 classic-picture pixel-match within-4 material-scene
// ge:keywords material-draw original compare look-check score moving-light power-up-shell
// ge:skill classic brush render labs
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "core/json_read.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/content/q3_figure_fixture.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/labs/gpu_q3_figure_stage.hpp"
#include "shooters_edge/labs/gpu_q3_modern_view.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cp = ge::classic::protocol;
namespace br = ge::brush;
namespace ba = ge::brush::app;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::classic::labs;
namespace fs = std::filesystem;
using gl::Det;

struct View {
  std::string id;  // the shot's name
  std::string map;
  ba::MaterialView eye;
  ba::MaterialView figure_eye;    // with a figure: the eye behind it
  std::array<float, 3> origin{};  // where the player stands whose eye it is
  gl::Picture original;           // the game's own frame from this eye; width 0: none
};

std::string slurp(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The views of `folder`: every <name>.json with its <name>.png, in name order.
std::vector<View> views_of(gl::Lab& lab, const std::string& folder, const std::string& only_map) {
  std::vector<View> out;
  std::vector<fs::path> files;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(folder, ec)) {
    if (e.path().extension() == ".json") files.push_back(e.path());
  }
  std::sort(files.begin(), files.end());
  for (const fs::path& file : files) {
    ge::core::FlatJson json;
    std::string error;
    if (!ge::core::read_flat(slurp(file), json, error, true)) {
      lab.fail("q3-look: " + file.string() + " is not a view: " + error,
               "next: write it again with porting/parity/q3-look/shots.sh");
      continue;
    }
    const auto number = [&](const std::string& key, double fallback) {
      const auto it = json.find(key);
      return it != json.end() ? it->second.number : fallback;
    };
    View v;
    v.id = file.stem().string();
    v.map = json.count("state.map") != 0 ? json["state.map"].text : std::string();
    if (v.map.empty() || (!only_map.empty() && v.map != only_map)) continue;
    for (int k = 0; k < 3; ++k) {
      v.eye.eye[k] = float(number("state.eye." + std::to_string(k), 0));
      v.origin[size_t(k)] =
          float(number("state.origin." + std::to_string(k), v.eye.eye[k] - (k == 2 ? 26 : 0)));
    }
    v.eye.pitch = float(number("state.angles.0", 0));
    v.eye.yaw = float(number("state.angles.1", 0));
    v.eye.roll = float(number("state.angles.2", 0));
    v.eye.fov_x = float(number("state.fov.0", 90));
    v.eye.fov_y = float(number("state.fov.1", 73.74));
    v.eye.seconds = float(number("state.time", 0));
    fs::path png = file;
    png.replace_extension(".png");
    const std::string bytes = slurp(png);
    const auto* data = reinterpret_cast<const uint8_t*>(bytes.data());
    if (auto img = ge::assets::decode_png({data, bytes.size()})) {
      v.original = gl::Picture{img->width, img->height, std::move(img->rgba)};
    }
    out.push_back(std::move(v));
  }
  return out;
}

// Three numbers of an entity's value, missing ones 0.
void three(const std::string& text, float out[3]) {
  const char* at = text.c_str();
  for (int k = 0; k < 3; ++k) {
    char* end = nullptr;
    out[k] = float(std::strtod(at, &end));
    at = end;
  }
}

// The map's mirrors and portal cameras as the game stands them: a portal surface entity with no
// target mirrors; one with a target shows its camera's view, the way the camera looks sent as
// one of the protocol's 162 directions and its roll in 256ths of a turn.
std::vector<ba::PortalPlace> portals_of(const br::Map& map) {
  const auto named = [&](const std::string& name) -> const br::Entity* {
    for (const br::Entity& e : map.entities) {
      if (!name.empty() && e.get("targetname") == name) return &e;
    }
    return nullptr;
  };
  std::vector<ba::PortalPlace> out;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "misc_portal_surface") continue;
    ba::PortalPlace place;
    three(e.get("origin"), place.origin);
    const br::Entity* camera = named(e.get("target"));
    if (camera != nullptr) {
      place.mirror = false;
      three(camera->get("origin"), place.camera);
      float look[3] = {1, 0, 0};
      if (const br::Entity* aim = named(camera->get("target")); aim != nullptr) {
        float at[3];
        three(aim->get("origin"), at);
        for (int k = 0; k < 3; ++k) look[k] = at[k] - place.camera[k];
      } else {
        // An angle of −1 looks straight up, −2 straight down, any other round the compass.
        const double angle = std::strtod(camera->get("angle").c_str(), nullptr);
        constexpr double kDeg = 3.14159265358979323846 / 180.0;
        look[0] = angle == -1 || angle == -2 ? 0 : float(ge::core::libm::cos(angle * kDeg));
        look[1] = angle == -1 || angle == -2 ? 0 : float(ge::core::libm::sin(angle * kDeg));
        look[2] = angle == -1 ? 1 : angle == -2 ? -1 : 0;
      }
      const auto& sent = cp::directions()[size_t(cp::direction_index(look))];
      std::copy(sent.begin(), sent.end(), place.look);
      const long flags = std::strtol(camera->get("spawnflags").c_str(), nullptr, 10);
      const int roll = int(std::strtod(camera->get("roll").c_str(), nullptr) / 360.0 * 256.0);
      place.roll = float(int(roll / 256.0 * 360.0));
      place.spin = (flags & 1) != 0 ? 25.0f : (flags & 2) != 0 ? 75.0f : 0.0f;
      place.turn = (flags & 4) != 0     ? ba::PortalTurn::still
                   : place.spin != 0.0f ? ba::PortalTurn::spin
                                        : ba::PortalTurn::sway;
    }
    out.push_back(place);
  }
  return out;
}

// The first `most` places a player starts at in `map`, as views from a standing eye.
std::vector<View> starts_of(const br::Map& map, const std::string& name, int most) {
  std::vector<View> out;
  for (const char* kind : {"info_player_deathmatch", "info_player_start"}) {
    for (const br::Entity& e : map.entities) {
      if (int(out.size()) >= most || e.get("classname") != kind) continue;
      View v;
      v.map = name;
      v.id = name + "-" + std::to_string(out.size() + 1);
      const char* at = e.get("origin").c_str();
      for (float& coord : v.eye.eye) {
        char* end = nullptr;
        coord = float(std::strtod(at, &end));
        at = end;
      }
      for (size_t k = 0; k < 3; ++k) v.origin[k] = v.eye.eye[k];
      v.eye.eye[2] += 26;  // a standing player's eye over his feet
      v.eye.yaw = float(std::strtod(e.get("angle").c_str(), nullptr));
      out.push_back(std::move(v));
    }
    if (!out.empty()) break;
  }
  if (out.empty() && !map.models.empty()) {
    View v;
    v.map = name;
    v.id = name + "-1";
    for (int k = 0; k < 3; ++k) {
      v.eye.eye[k] = (map.models[0].mins[k] + map.models[0].maxs[k]) / 2;
      v.origin[size_t(k)] = v.eye.eye[k] - (k == 2 ? 26 : 0);
    }
    out.push_back(std::move(v));
  }
  return out;
}

// A small picture of two tones in checks, as a TGA file.
std::vector<uint8_t> checks(uint8_t r, uint8_t g, uint8_t b) {
  ge::assets::Image img;
  img.width = img.height = 32;
  img.rgba.resize(size_t{32} * 32 * 4);
  for (size_t y = 0; y < 32; ++y) {
    for (size_t x = 0; x < 32; ++x) {
      const bool light = ((x / 8) + (y / 8)) % 2 == 0;
      uint8_t* t = &img.rgba[(y * 32 + x) * 4];
      t[0] = light ? r : uint8_t(r / 2);
      t[1] = light ? g : uint8_t(g / 2);
      t[2] = light ? b : uint8_t(b / 2);
      t[3] = 255;
    }
  }
  return ge::assets::encode_tga(img);
}

// The set built in memory: a map of the fixture halls, its pictures, and its scripts.
bool mount_own_set(cc::SearchPath& files, std::string& error) {
  br::Fixture fixture = br::sample_fixture();
  for (auto& room : fixture.rooms) {
    room.floor = "floor";
    room.wall = "wall";
    room.ceiling = "glow";
  }
  // The hall's floor is a mirror, so a view through a portal is drawn too.
  fixture.rooms[0].floor = "mirror";
  br::Entity glass;
  glass.pairs = {{"classname", "misc_portal_surface"}, {"origin", "256 192 0"}};
  fixture.entities.push_back(glass);
  std::vector<uint8_t> map;
  if (!br::write_bsp(fixture, br::Family::v46, &map, &error)) return false;
  const std::string_view script =
      "textures/fixture/glow\n{\n\t{\n\t\tmap $lightmap\n\t\trgbGen identity\n\t}\n\t{\n"
      "\t\tmap textures/fixture/wall.tga\n\t\tblendFunc GL_DST_COLOR GL_ZERO\n"
      "\t\trgbGen identity\n\t}\n\t{\n\t\tmap textures/fixture/glow.tga\n"
      "\t\tblendFunc GL_ONE GL_ONE\n\t\trgbGen wave sin 0.5 0.5 0 1\n\t}\n}\n"
      "textures/fixture/mirror\n{\n\tportal\n\t{\n\t\tmap textures/fixture/floor.tga\n"
      "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n\t\talphaGen const "
      "0.5\n\t\tdepthWrite\n\t}\n}\n";
  std::vector<std::pair<std::string, std::vector<uint8_t>>> set = {
      {"scripts/own.shader", {script.begin(), script.end()}},
      {"maps/halls.bsp", map},
      {"textures/fixture/floor.tga", checks(150, 150, 160)},
      {"textures/fixture/wall.tga", checks(190, 130, 90)},
      {"textures/fixture/glow.tga", checks(90, 160, 220)}};
  for (auto& file : cc::q3_figure_fixture("sarge", true)) set.push_back(std::move(file));
  return cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error);
}

// How far two frames part at each pixel: black within 4 levels, amber within 16, red beyond.
gl::Picture parted(const gl::Picture& a, const gl::Picture& b, double* within4, double* within16,
                   double* mean) {
  gl::Picture out = gl::create_picture(a.width, a.height, {0, 0, 0});
  size_t close = 0, near = 0;
  double sum = 0;
  const size_t pixels = size_t(a.width) * size_t(a.height);
  for (size_t i = 0; i < pixels; ++i) {
    int most = 0;
    for (size_t c = 0; c < 3; ++c) {
      const int d = std::abs(int(a.rgba[i * 4 + c]) - int(b.rgba[i * 4 + c]));
      most = std::max(most, d);
      sum += d;
    }
    close += most <= 4;
    near += most <= 16;
    uint8_t* t = &out.rgba[i * 4];
    if (most > 16)
      t[0] = 230, t[1] = 40, t[2] = 40;
    else if (most > 4)
      t[0] = 200, t[1] = 150, t[2] = 30;
  }
  *within4 = pixels != 0 ? 100.0 * double(close) / double(pixels) : 0;
  *within16 = pixels != 0 ? 100.0 * double(near) / double(pixels) : 0;
  *mean = pixels != 0 ? sum / double(pixels * 3) : 0;
  return out;
}

// The picture's mean level, 0 .. 255, over its three colours.
double brightness(const gl::Picture& p) {
  uint64_t sum = 0;
  const size_t pixels = size_t(p.width) * size_t(p.height);
  for (size_t i = 0; i < pixels; ++i) sum += p.rgba[i * 4] + p.rgba[i * 4 + 1] + p.rgba[i * 4 + 2];
  return pixels != 0 ? double(sum) / double(pixels * 3) : 0;
}

// The lights `text` lists, `;` between them: `x y z radius red green blue` each (spaces or commas
// between the numbers), the place left out when `placed` is false (it is given later). A light
// short of its numbers is left out.
std::vector<ba::MovingLight> lights_of(const std::string& text, bool placed) {
  std::vector<ba::MovingLight> out;
  size_t from = 0;
  while (from < text.size()) {
    const size_t stop = std::min(text.find(';', from), text.size());
    std::string one = text.substr(from, stop - from);
    std::replace(one.begin(), one.end(), ',', ' ');
    from = stop + 1;
    std::vector<float> n;
    const char* at = one.c_str();
    for (char* end = nullptr;; at = end) {
      const double value = std::strtod(at, &end);
      if (end == at) break;
      n.push_back(float(value));
    }
    const size_t first = placed ? 3 : 0;
    if (n.size() < first + 4) continue;
    ba::MovingLight light;
    for (size_t k = 0; k < first; ++k) light.origin[k] = n[k];
    light.radius = n[first];
    for (size_t k = 0; k < 3; ++k) light.colour[k] = n[first + 1 + k];
    out.push_back(light);
  }
  return out;
}

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir");
  const std::string orig = lab.arg("orig");
  std::string map_name = lab.arg("map");
  const cc::Profile* content = cc::find_profile("q3");
  cc::SearchPath files;
  std::string error;
  if (content == nullptr ||
      (basedir.empty()
           ? !mount_own_set(files, error)
           : !cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content))) {
    lab.fail("q3-look: the files did not mount: " + error,
             "next: point --basedir at the folder that holds baseq3");
    return;
  }
  if (basedir.empty()) map_name = "halls";

  std::vector<View> views;
  if (!orig.empty()) {
    views = views_of(lab, orig, map_name);
    if (views.empty()) {
      lab.fail("q3-look: " + orig + " holds no view" +
                   (map_name.empty() ? std::string() : " of " + map_name),
               "next: write them with porting/parity/q3-look/shots.sh, or drop --map");
      return;
    }
    map_name = views.front().map;  // one map a run
    views.erase(std::remove_if(views.begin(), views.end(),
                               [&](const View& v) { return v.map != map_name; }),
                views.end());
  }
  if (map_name.empty()) {
    lab.fail("q3-look: no map named", "next: pass --map=<name> (q3dm1), or --orig=<folder>");
    return;
  }

  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cc::find_file(files, "maps/" + map_name + ".bsp", store);
  br::Map map;
  if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
    lab.fail("q3-look: maps/" + map_name + ".bsp " +
                 (bytes.empty() ? std::string("is not in the files") : "did not read: " + error),
             "next: name a map the install holds (--map=q3dm1)");
    return;
  }
  if (views.empty()) views = starts_of(map, map_name, int(lab.arg_num("views")));
  // The doors, lifts and other brush models, each where its entity stands at rest.
  std::vector<ba::PlacedModel> placed;
  if (lab.arg_num("models") != 0) {
    for (const br::Entity& e : map.entities) {
      const std::string& model = e.get("model");
      if (model.size() < 2 || model[0] != '*') continue;
      ba::PlacedModel at;
      at.model = uint32_t(std::strtoul(model.c_str() + 1, nullptr, 10));
      if (at.model == 0 || at.model >= map.models.size()) continue;
      const char* text = e.get("origin").c_str();
      for (float& coord : at.origin) {
        char* end = nullptr;
        coord = float(std::strtod(text, &end));
        text = end;
      }
      placed.push_back(at);
    }
  }
  const std::vector<ba::PortalPlace> portals = portals_of(map);
  for (View& v : views) {
    v.eye.models = placed;
    v.eye.portals = portals;
  }

  br::MaterialOptions joined;
  joined.merge_add = false;  // the game's own renderer here multiplies two layers, never adds
  const cc::MaterialSet set = cc::open_materials(files, joined);
  ba::MaterialLook look;
  look.picmip = int(lab.arg_num("picmip"));
  ba::MaterialScene scene;
  const ba::PictureSource source = [&](std::string_view name, ge::assets::Image* out) {
    std::optional<ge::assets::Image> img = cc::open_picture(files, name);
    if (!img) return false;
    *out = std::move(*img);
    return true;
  };
  if (!ba::build_material_scene(map, set.book, source, look, &scene, &error)) {
    lab.fail("q3-look: no scene of " + map_name + ": " + error, "next: read the reason above");
    return;
  }
  // The figure stood at each view's place, seen from behind it.
  std::unique_ptr<lm::FigureStage> stage;
  if (!lab.arg("figure").empty()) {
    stage = std::make_unique<lm::FigureStage>();
    if (!lm::open_figure_stage(files, lab.arg("figure"), lab.arg("held"), scene, set.book, source,
                               *stage, error, lab.arg("shell"), lab.arg("held-shell"))) {
      lab.fail("q3-look: no figure " + lab.arg("figure") + ": " + error,
               "next: name a figure the install holds under models/players (--figure=sarge)");
      return;
    }
    if (stage->stood_in)
      lab.note("The figure asked for did not open: the game's default stands in.");
    const auto range = float(lab.arg_num("third-range")), angle = float(lab.arg_num("third-angle"));
    for (View& v : views) {
      lm::third_person_view(v.origin, v.eye.pitch, v.eye.yaw, range, angle,
                            v.original.width != 0 ? v.eye.eye : nullptr, &v.figure_eye);
    }
    const ba::MeshRoom room = stage->room();
    lab.metric("figure.surfaces", room.meshes, "count");
    lab.metric("figure.vertices", room.vertices, "count");
    lab.metric("figure.triangles", room.indices / 3.0, "count");
    lab.metric("figure.stood-in", stage->stood_in ? 1 : 0, "flag");
    lab.metric("figure.held", stage->held.levels.empty() ? 0 : 1, "flag");
    lab.metric("figure.legs.levels", double(stage->figure.legs.levels.size()), "count");
  }
  size_t texels = 0;
  for (const ba::ScenePicture& p : scene.pictures) {
    for (const auto& level : p.levels) texels += level.size() / 4;
  }
  lab.metric("scene.runs", double(scene.runs.size()), "count");
  lab.metric("scene.materials.scripted", scene.scripted, "count");
  lab.metric("scene.materials.plain", scene.plain, "count");
  lab.metric("scene.materials.stand-in", scene.stand_ins, "count");
  lab.metric("scene.pictures", double(scene.pictures.size()), "count");
  lab.metric("scene.pictures.missing", scene.missing_pictures, "count");
  lab.metric("scene.texels", double(texels), "count");
  lab.metric("scene.triangles", double(scene.indices.size()) / 3.0, "count");
  lab.metric("scene.surfaces.hidden", scene.hidden_surfaces, "count");
  lab.metric("scene.models.placed", double(placed.size()), "count");
  lab.metric("scene.patches", double(scene.patches.size()), "count");
  lab.metric("scene.portals", double(scene.portals.size()), "count");
  lab.metric("scene.portals.placed", double(portals.size()), "count");
  if (!scene.portals.empty()) {
    gl::LabTable surfaces{
        "The map's portal surfaces", {"middle", "normal", "range", "what stands there"}, {}};
    for (const ba::ScenePortal& portal : scene.portals) {
      double middle[3] = {};
      for (uint32_t i = 0; i < portal.count; ++i) {
        const float* p = scene.vertices[scene.indices[portal.first + i]].pos;
        for (int k = 0; k < 3; ++k) middle[k] += double(p[k]) / portal.count;
      }
      const ba::PortalPlace* place = ba::place_at(portal, portals);
      surfaces.rows.push_back(
          {ls::fixed(middle[0], 0) + " " + ls::fixed(middle[1], 0) + " " + ls::fixed(middle[2], 0),
           ls::fixed(portal.plane[0], 2) + " " + ls::fixed(portal.plane[1], 2) + " " +
               ls::fixed(portal.plane[2], 2),
           ls::fixed(portal.range, 0),
           place == nullptr ? "nothing"
           : place->mirror  ? "a mirror"
                            : "a camera"});
    }
    lab.table(surfaces);
  }

  auto device = ge::gpu::create_device({.label = "q3-look", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    lab.note("No GPU adapter on this machine: no pictures.");
    // The same shots in the same order as the device draws them: the digest hashes their ids.
    const bool pairs = lab.arg_num("modern") != 0;
    for (const View& v : views) {
      const std::string pair = v.id + "-modern";
      if (pairs) ls::placeholders(lab, {pair.c_str()});
      ls::placeholders(lab, {v.id.c_str()});
    }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  ge::gpu::PipelineSet pipelines;
  ba::MaterialDraw draw;
  // The lights that move: the map's own list, and one where each view's player stands.
  const std::vector<ba::MovingLight> map_lights = lights_of(lab.arg("lights"), true);
  const std::vector<ba::MovingLight> player_light = lights_of(lab.arg("player-light"), false);
  const int flicker = std::max(1, int(lab.arg_num("light-flicker")));
  ba::MeshRoom room = stage != nullptr ? stage->room() : ba::MeshRoom{};
  if (!map_lights.empty() || !player_light.empty())
    room.lights = uint32_t(map_lights.size() + player_light.size());
  ba::create_material_draw(d, pipelines, draw, scene, w, h, room);
  if (!pipelines.finish(d)) {
    lab.fail("q3-look: the material pipelines did not build",
             "Read the gpu: lines above (genres/brush/app/material.wgsl). Skill: render.");
    return;
  }
  // The modern side: the same map as the BSP renderer's scene, in the engine's frame.
  std::unique_ptr<lm::ModernView> modern;
  if (lab.arg_num("modern") != 0) {
    modern = std::make_unique<lm::ModernView>();
    lm::ModernOver over;
    over.pictures = &source;
    over.look = look;
    over.sky = lab.arg_num("own-sky") != 0;
    over.portals = lab.arg_num("through") != 0;
    const bool played = lab.arg_num("over") != 0;
    if (!lm::open_modern_view(d, files, map_name, bytes, w, h, {}, *modern, error,
                              played ? &over : nullptr)) {
      lab.fail(
          "q3-look: no modern view of " + map_name + ": " + error,
          "Read the reason above (games/shooters_edge/labs/gpu_q3_modern_view.cpp). Skill: brush.");
      return;
    }
    lab.note("The modern look's sky: " + modern->sky.why);
    lab.metric("modern.textures", modern->textures, "count", Det::measured);
    lab.metric("modern.textures.pictured", modern->pictured, "count", Det::measured);
    lab.metric("modern.textures.hidden", modern->hidden, "count", Det::measured);
    lab.metric("modern.textures.played-over", modern->over ? modern->over->textures : 0, "count",
               Det::measured);
    lab.metric("modern.runs.played-over", modern->over ? modern->over->runs : 0, "count",
               Det::measured);
    lab.metric("modern.own-sky", modern->own_sky ? 1 : 0, "0 or 1", Det::measured);
    lab.metric("modern.own-sun", modern->own_sun ? 1 : 0, "0 or 1", Det::measured);
    lab.metric("modern.textures.windows", modern->windows, "count", Det::measured);
    lab.metric("modern.textures.glowing", modern->glowing, "count", Det::measured);
    lab.metric("modern.textures.lit-by-vertices", modern->by_vertices, "count", Det::measured);
    lab.metric("modern.textures.as-painted", modern->full, "count", Det::measured);
    lab.metric("modern.triangles", double(modern->scene.indices.size()) / 3.0, "count",
               Det::measured);
    if (!modern->unpictured.empty()) {
      gl::LabTable bare{"The modern look's textures with no picture", {"texture"}, {}};
      for (const std::string& name : modern->unpictured) bare.rows.push_back({name});
      lab.table(bare, Det::measured);
    }
    lab.metric("modern.light-atlas.height", modern->scene.light.height, "px", Det::measured);
  }
  ge::gpu::end_load(d);
  lab.metric("draw.pipelines", double(draw.pipelines.size()), "count", Det::measured);

  gl::LabTable scores{"Each view against the game's own frame",
                      {"view", "within 4 levels, %", "within 16 levels, %", "mean difference"},
                      {}};
  double worst = 100;
  int portal_views = 0;
  uint32_t listed = 0, runs_hidden = 0, faces_hidden = 0, drawn = 0, meshes_drawn = 0;
  uint32_t light_draws = 0;
  int levels[3] = {};
  int through_level = -1;  // the legs' in a view through a portal or a mirror
  uint64_t triangles = 0;
  double frame_ms = 0;
  const bool sight = lab.arg_num("sight") != 0;
  for (const View& v : views) {
    if (!lab.wants(v.id)) continue;
    ba::MaterialView eye = v.eye;
    if (stage != nullptr) {
      for (int k = 0; k < 3; ++k) eye.eye[k] = v.figure_eye.eye[k];
      eye.pitch = v.figure_eye.pitch;
      eye.yaw = v.figure_eye.yaw;
      eye.roll = 0;
    }
    eye.sight = &map;
    eye.whole = !sight;
    // The view's lights, the player's last with `more` on its radius. A light that flickers
    // has stood at every radius in the frames before: what the surfaces hold from its widest
    // is given first by a frame staged and not drawn.
    std::vector<ba::MovingLight> lit = map_lights;
    for (ba::MovingLight own : player_light) {
      for (size_t k = 0; k < 3; ++k) own.origin[k] = v.origin[k];
      lit.push_back(own);
    }
    const auto frame = [&](int more) {
      std::vector<ba::MovingLight> now = lit;
      draw.light_memory.forget();
      if (flicker > 1 && !player_light.empty()) {
        for (size_t i = map_lights.size(); i < now.size(); ++i)
          now[i].radius = lit[i].radius + float(flicker - 1);
        eye.lights = now;
        ba::prepare_material_draw(d, draw, eye);
      }
      for (size_t i = map_lights.size(); i < now.size(); ++i)
        now[i].radius = lit[i].radius + float(more);
      eye.lights = now;
      if (stage != nullptr) {
        // The view through a portal or a mirror picks the figure's levels of detail anew.
        eye.meshes = {};
        ba::PortalView far_view;
        const bool through =
            lab.arg_num("view-levels") != 0 && ba::material_portal(draw, eye, &far_view);
        const std::span<const br::Fog> fogs = lab.arg_num("figure-fog") != 0
                                                  ? std::span<const br::Fog>(map.fogs)
                                                  : std::span<const br::Fog>();
        eye.meshes = lm::stage_figure(*stage, map.light_grid, look, v.origin, v.eye.pitch,
                                      v.eye.yaw, eye, now, fogs, through ? &far_view.eye : nullptr);
      }
      const auto began = std::chrono::steady_clock::now();
      ba::prepare_material_draw(d, draw, eye);
      wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
      ba::encode_material_draw(d, draw, pipelines, e);
      wgpu::CommandBuffer cb = e.Finish();
      d.queue.Submit(1, &cb);
      ge::gpu::Image img = ge::gpu::read_now(d, draw.colour);
      frame_ms +=
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began)
              .count();
      ++drawn;
      ba::display_frame(img.rgba, look.display_bits);
      eye.lights = {};
      if (stage != nullptr) stage->list.lights = {};
      return gl::Picture{int(img.width), int(img.height), std::move(img.rgba)};
    };
    // The game picks a power-up's radius anew each frame: the one its frame was drawn at is the
    // one ours comes nearest at.
    int more = 0;
    if (flicker > 1 && !player_light.empty() && v.original.width == int(w) &&
        v.original.height == int(h)) {
      double best = -1;
      for (int step = 0; step < flicker; ++step) {
        double within4 = 0, within16 = 0, mean = 0;
        parted(v.original, frame(step), &within4, &within16, &mean);
        if (within4 > best) {
          best = within4;
          more = step;
        }
      }
      lab.metric(v.id + ".light-radius", double(player_light.front().radius) + more, "units",
                 Det::measured);
    }
    const gl::Picture ours = frame(more);
    if (stage != nullptr) {
      meshes_drawn += uint32_t(eye.meshes.size());
      for (int p = 0; p < 3; ++p) levels[p] = std::max(levels[p], stage->levels[p]);
      through_level = std::max(through_level, stage->through_levels[0]);
    }
    portal_views += draw.portal_drawn >= 0 ? 1 : 0;
    listed += draw.runs_listed;
    runs_hidden += draw.runs_hidden;
    faces_hidden += draw.faces_hidden;
    light_draws += draw.light_draws;
    for (const ba::MaterialDraw::Call& call : draw.calls) triangles += call.count / 3;
    const std::vector<std::pair<std::string, std::string>> inputs = {
        {"map", v.map},
        {"eye", ls::fixed(eye.eye[0], 1) + " " + ls::fixed(eye.eye[1], 1) + " " +
                    ls::fixed(eye.eye[2], 1)},
        {"pitch", ls::fixed(eye.pitch, 1)},
        {"yaw", ls::fixed(eye.yaw, 1)},
        {"time", ls::fixed(v.eye.seconds, 3)}};
    if (modern != nullptr) {
      const gl::Picture now = lm::draw_modern_view(d, *modern, eye);
      const double was_bright = brightness(ours), now_bright = brightness(now);
      lab.metric(v.id + ".classic.brightness", was_bright, "level", Det::measured);
      lab.metric(v.id + ".modern.brightness", now_bright, "level", Det::measured);
      if (modern->portal != nullptr) {
        lab.metric(v.id + ".modern.looks-through", modern->looks_through ? 1 : 0, "0 or 1",
                   Det::measured);
      }
      gl::Picture pair = gl::create_picture(ours.width * 2 + 30, ours.height + 30, {24, 26, 30});
      gl::draw_text(pair, 10, 8, "CLASSIC, MEAN " + ls::fixed(was_bright, 1), {236, 236, 236});
      gl::draw_text(pair, 20 + ours.width, 8, "MODERN, MEAN " + ls::fixed(now_bright, 1),
                    {236, 236, 236});
      ls::paste(pair, ours, 10, 22);
      ls::paste(pair, now, 20 + ours.width, 22);
      lab.shot(
          {v.id + "-modern", v.id + ": CLASSIC AND MODERN",
           "Left the map drawn stage by stage, right the same eye in the modern look: one "
           "picture a surface under the map's own light, in the engine's frame.",
           "The same room, as bright: every wall textured and lit, none black or checked.", inputs},
          pair, Det::measured);
    }
    const bool scored = v.original.width == ours.width && v.original.height == ours.height;
    if (!scored) {
      if (v.original.width != 0) {
        lab.note(v.id + ": the game's frame is " + std::to_string(v.original.width) + " x " +
                 std::to_string(v.original.height) + ", not ours; pass --width and --height.");
      }
      lab.shot({v.id, "OURS: " + v.id, "The map drawn by its materials from this eye.",
                "Walls lit by their lightmaps, the map's pictures sharp, no gaps.", inputs},
               ours, Det::measured);
      continue;
    }
    double within4 = 0, within16 = 0, mean = 0;
    const gl::Picture apart = parted(v.original, ours, &within4, &within16, &mean);
    worst = std::min(worst, within4);
    scores.rows.push_back(
        {v.id, ls::fixed(within4, 2), ls::fixed(within16, 2), ls::fixed(mean, 2)});
    lab.metric(v.id + ".within-4", within4, "%", Det::measured);
    lab.metric(v.id + ".within-16", within16, "%", Det::measured);
    gl::Picture sheet = gl::create_picture(ours.width * 3 + 40, ours.height + 30, {24, 26, 30});
    gl::draw_text(sheet, 10, 8, "THE GAME'S OWN FRAME", {236, 236, 236});
    gl::draw_text(sheet, 20 + ours.width, 8, "OURS", {236, 236, 236});
    gl::draw_text(sheet, 30 + ours.width * 2, 8,
                  "APART: BLACK WITHIN 4, AMBER WITHIN 16, RED BEYOND", {236, 236, 236});
    ls::paste(sheet, v.original, 10, 22);
    ls::paste(sheet, ours, 20 + ours.width, 22);
    ls::paste(sheet, apart, 30 + ours.width * 2, 22);
    lab.shot({v.id, v.id + ": " + ls::fixed(within4, 1) + "% WITHIN 4 LEVELS",
              "Left the game's own frame from this eye, middle ours, right where they part.",
              "The right pane black: every pixel within 4 levels of the game's.", inputs},
             sheet, Det::measured);
  }
  if (!scores.rows.empty()) {
    lab.table(scores, Det::measured);
    lab.metric("worst.within-4", worst, "%", Det::measured);
  }
  lab.metric("draw.sky-faces", draw.sky_faces_drawn, "count", Det::measured);
  lab.metric("draw.fog-passes", draw.fog_passes, "count", Det::measured);
  lab.metric("draw.sprites", draw.sprites_drawn, "count", Det::measured);
  lab.metric("draw.portal-views", portal_views, "count", Det::measured);
  if (stage != nullptr) {
    lab.metric("draw.figure-meshes", meshes_drawn, "count", Det::measured);
    lab.metric("draw.figure-legs-level", levels[0], "level", Det::measured);
    if (through_level >= 0)
      lab.metric("draw.figure-legs-level-through", through_level, "level", Det::measured);
  }
  lab.metric("draw.runs-listed", listed, "count", Det::measured);
  lab.metric("draw.runs-hidden", runs_hidden, "count", Det::measured);
  lab.metric("draw.faces-hidden", faces_hidden, "count", Det::measured);
  if (!map_lights.empty() || !player_light.empty())
    lab.metric("draw.light-draws", light_draws, "count", Det::measured);
  if (drawn != 0) {
    lab.metric("draw.triangles-a-view", double(triangles) / drawn, "count", Det::measured);
    lab.metric("draw.frame-ms", frame_ms / drawn, "ms", Det::measured);
  }
  ls::checked(lab, int(d.errors.load()), int(d.pipelines_after_load));
}

const gl::LabSpec kSpec{
    "q3-look",
    gl::LabKind::picture,
    "plugin:classic",
    "genres/brush/app/material_draw.hpp",
    "classic",
    "Does a Quake III Arena map drawn by its materials match the game's own frame from the same "
    "eye, pixel for pixel?",
    {{"basedir", "", "the install: the folder holding baseq3 (none: a set built in memory)"},
     {"map", "", "the map drawn (q3dm1); with --orig, only that map's views"},
     {"orig", "", "a folder of the game's own frames: <name>.png and <name>.json a view"},
     {"views", "2", "without --orig: how many of the map's player starts are drawn from"},
     {"models", "0", "1: doors, lifts and other brush models drawn where their entities stand"},
     {"sight", "1", "0: every surface drawn, in the eye's sight or not"},
     {"modern", "0", "1: each view also drawn in the modern look, beside the classic picture"},
     {"over", "1", "0: the modern look without the materials played over it (flames, marks)"},
     {"own-sky", "1", "0: the modern look under the engine's sky, not the map's own"},
     {"through", "1", "0: the modern look's portals and mirrors show no view"},
     {"figure-fog", "1", "0: the figure is not drawn in the fog volume it stands in"},
     {"view-levels", "1", "0: a mirror's view draws the figure at the frame's own level of detail"},
     {"lights", "", "lights that move, `x y z radius red green blue` each, `;` between them"},
     {"player-light", "", "a light where each view's player stands: `radius red green blue`"},
     {"light-flicker", "1", "the player's light tried this many whole radii up; the nearest kept"},
     {"figure", "", "a player's figure stood at each view's place and seen from behind (sarge)"},
     {"held", "models/weapons2/machinegun/machinegun.md3", "the weapon model the figure holds"},
     {"shell", "", "with --figure: a power-up's shell drawn over it, a material (powerups/quad)"},
     {"held-shell", "", "the same over what the figure holds (powerups/quadWeapon)"},
     {"third-range", "40", "with --figure: how far behind the figure the eye stands, units"},
     {"third-angle", "0", "with --figure: the eye swung round the figure, degrees"},
     {"width", "640", "the frame's width, px"},
     {"height", "480", "the frame's height, px"},
     {"picmip", "1", "the texture-detail setting: sides halved this many times"}},
    "--width=160 --height=120 --views=1 --modern=1 --figure=sarge --player-light=200,0.2,0.2,1",
    run};
GE_LAB(kSpec);

}  // namespace
