// LAB `gen3-shadows`: THE SHADOWS A MODEL CASTS ON A THIRD-GENERATION GAME'S CLASSIC PICTURE
// (kits/brush/app/cast_shadows.hpp), HELD TO THE GAME'S OWN. A map of the player's install is
// drawn by its materials with one model standing in it, without shadows and with them, and the
// pixels that part are the shadow: counted, and with `--orig` laid over the original's.
//
// `--orig` is a folder of pairs the original drew with the world held still: `<name>_0.png` with
// its shadows off and `<name>_2.png` with them on, each with its eye, angles and fields of view
// beside it as JSON, and `stands.txt`, a line a pair: `<name> <model> <x> <y> <z> <yaw>`, where
// the model stood. Every pair of the map is drawn and scored by how much of the two shadows is
// one: the pixels both darken over the pixels either does. Without it `--model` stands
// `--ahead` before the map's first player start, turned to face it.
//
// THE COST: `--crowd` of the model stand in rows before the first view, and the frame is timed
// without shadows and with them: the CPU's part (the sides found and staged) and the whole
// frame to its last pixel.
//
// `--basedir` is an install; with none a small map and its model built in memory, so the lab
// runs anywhere.
//
// ge:summary Lab: a model's shadow in a third-generation game against the original's, and its cost
// ge:keywords lab gen3-shadows cast-shadows stencil-shadow cg_shadows original compare crowd cost
// ge:keywords rtcw q3 quality-0 classic-picture shadow-volume overlap
// ge:skill brush gen3 render labs
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "brush/read.hpp"
#include "core/libm/libm.hpp"
#include "gen3/app/model_meshes.hpp"
#include "gen3/lod_model.hpp"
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
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "shooters_edge/q3/defs/q3_set_fixture.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace br = ge::brush;
namespace ba = ge::brush::app;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::classic::labs;

float cos_of(float turn) { return float(ge::core::libm::cos(turn)); }
float sin_of(float turn) { return float(ge::core::libm::sin(turn)); }
using gl::Det;

// The model in the set built in memory.
constexpr const char* kOwnModel = "models/players/sarge/upper.md3";

struct Stand {
  std::string model;
  float at[3] = {};
  float yaw = 0;
};

struct Shot {
  lm::View view;
  Stand stand;
  gl::Picture without;  // the original's own, shadows off; width 0: none
};

// The pairs of `folder` on `map` (every map when it is empty), by stands.txt.
std::vector<Shot> pairs_of(gl::Lab& lab, const std::string& folder, const std::string& map,
                           float standing_eye) {
  const std::vector<lm::View> frames = lm::views_of(lab, folder, map, standing_eye);
  const auto frame = [&](const std::string& id) -> const lm::View* {
    const auto found =
        std::find_if(frames.begin(), frames.end(), [&](const lm::View& v) { return v.id == id; });
    return found == frames.end() ? nullptr : &*found;
  };
  std::vector<Shot> out;
  std::ifstream rows(folder + "/stands.txt");
  for (std::string line; std::getline(rows, line);) {
    std::istringstream words(line);
    std::string id;
    Shot shot;
    if (!(words >> id >> shot.stand.model >> shot.stand.at[0] >> shot.stand.at[1] >>
          shot.stand.at[2] >> shot.stand.yaw))
      continue;
    const lm::View *off = frame(id + "_0"), *on = frame(id + "_2");
    if (off == nullptr || on == nullptr) continue;
    shot.view = *on;
    shot.view.id = id;
    shot.without = off->original;
    out.push_back(std::move(shot));
  }
  return out;
}

// Which pixels of two frames of one eye part at all.
std::vector<bool> shadow_of(const gl::Picture& without, const gl::Picture& with) {
  std::vector<bool> out(with.rgba.size() / 4);
  if (without.rgba.size() != with.rgba.size()) return out;
  for (size_t i = 0; i < out.size(); ++i)
    out[i] = !std::equal(&with.rgba[i * 4], &with.rgba[i * 4] + 3, &without.rgba[i * 4]);
  return out;
}

// The two shadows on one picture: white where both lie, red the original's alone, blue ours alone.
gl::Picture laid_over(const std::vector<bool>& theirs, const std::vector<bool>& ours, int width,
                      int height, double* overlap) {
  gl::Picture out = gl::create_picture(width, height, {0, 0, 0});
  size_t both = 0, either = 0;
  for (size_t i = 0; i < ours.size(); ++i) {
    both += theirs[i] && ours[i] ? 1 : 0;
    either += theirs[i] || ours[i] ? 1 : 0;
    out.rgba[i * 4] = theirs[i] ? 255 : 0;
    out.rgba[i * 4 + 1] = theirs[i] && ours[i] ? 255 : 0;
    out.rgba[i * 4 + 2] = ours[i] ? 255 : 0;
  }
  *overlap = either == 0 ? 100 : 100.0 * double(both) / double(either);
  return out;
}

struct Opened {
  std::string name;
  ge::gen3::LodModel model;
  ge::gen3::ModelLook look;
};

void add_stand(ge::gen3::MeshList& list, const br::Map& map, const ba::MaterialLook& look,
               const Opened& what, const Stand& stand, const ba::MaterialView& view) {
  ge::gen3::ModelOnFrame on;
  on.model = &what.model;
  on.look = &what.look;
  const float turn = stand.yaw * 3.14159265f / 180;
  on.place.axis = {{{cos_of(turn), sin_of(turn), 0}, {-sin_of(turn), cos_of(turn), 0}, {0, 0, 1}}};
  std::copy_n(stand.at, 3, on.place.origin.begin());
  on.lit_at = on.place.origin;
  ge::gen3::add_model_by_eye(list, map.light_grid, look, on, {ba::eye_of(view), view.fov_y});
}

double median(std::vector<double> v) {
  std::sort(v.begin(), v.end());
  return v.empty() ? 0 : v[v.size() / 2];
}

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir"), orig = lab.arg("orig"), game = lab.arg("game");
  std::string map_name = lab.arg("map");
  const cc::Profile* content = cc::find_profile(game);
  cc::SearchPath files;
  std::string error;
  bool mounted = false;
  if (content != nullptr && basedir.empty()) {
    const auto set = cc::q3_set_fixture(error);
    mounted =
        !set.empty() && cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error);
    map_name = cc::kFixtureMap;
  } else if (content != nullptr) {
    mounted = cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content);
  }
  if (!mounted) {
    lab.fail("gen3-shadows: the files of " + game + " did not mount: " + error,
             "next: --game=q3 or rtcw, and --basedir the folder that holds baseq3 or main");
    return;
  }
  const bool rtcw = content->id == "rtcw";
  const float standing_eye = rtcw ? 40.0f : 26.0f;

  std::vector<Shot> shots;
  if (!orig.empty()) {
    shots = pairs_of(lab, orig, map_name, standing_eye);
    if (shots.empty()) {
      lab.fail("gen3-shadows: " + orig + " holds no pair",
               "next: write <name>_0 and <name>_2 .png and .json and a line in stands.txt a pair");
      return;
    }
    map_name = shots.front().view.map;  // one map a run
    std::erase_if(shots, [&](const Shot& s) { return s.view.map != map_name; });
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cc::find_file(files, "maps/" + map_name + ".bsp", store);
  br::Map map;
  if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
    lab.fail("gen3-shadows: maps/" + map_name + ".bsp " +
                 (bytes.empty() ? std::string("is not in the files") : "did not read: " + error),
             "next: name a map the install holds (--map=xlabs, --map=q3dm1)");
    return;
  }
  if (shots.empty()) {
    for (lm::View& v : lm::starts_of(map, map_name, 1, standing_eye)) {
      Shot shot;
      const float turn = v.eye.yaw * 3.14159265f / 180, ahead = float(lab.arg_num("ahead"));
      shot.stand.model = basedir.empty() ? kOwnModel : lab.arg("model");
      shot.stand.at[0] = v.origin[0] + cos_of(turn) * ahead;
      shot.stand.at[1] = v.origin[1] + sin_of(turn) * ahead;
      shot.stand.at[2] = v.origin[2];
      shot.stand.yaw = v.eye.yaw + 180;
      shot.view = std::move(v);
      shots.push_back(std::move(shot));
    }
  }

  br::MaterialOptions reading;
  reading.merge_add = false;  // the games' renderers here multiply two layers, never add
  reading.rules = cc::material_rules_of_map(*content, map_name);
  const cc::MaterialSet set = cc::open_materials(files, reading);
  ba::MaterialLook look;
  look.picmip = int(lab.arg_num("picmip"));
  if (rtcw) {
    // Its display brightens nothing at its settings, so its light is lifted twice as it loads.
    look.light_bits = 2;
    look.light_scale = 1;
    look.display_bits = 0;
    look.picture_gamma = 1.3f;
  }
  const ba::PictureSource source = [&](std::string_view name, ge::assets::Image* out) {
    std::optional<ge::assets::Image> img = cc::open_picture(files, name);
    if (!img) return false;
    *out = std::move(*img);
    return true;
  };
  ba::MaterialScene scene;
  if (!ba::build_material_scene(map, set.book, source, look, &scene, &error)) {
    lab.fail("gen3-shadows: no scene of " + map_name + ": " + error, "next: read the reason above");
    return;
  }
  std::vector<Opened> models;
  models.reserve(shots.size());
  const ge::gen3::LodFind find = [&](const std::string& name, std::vector<uint8_t>& kept) {
    return cc::find_file(files, name, kept);
  };
  const auto model_of = [&](const std::string& name) -> const Opened* {
    for (const Opened& m : models)
      if (m.name == name) return &m;
    Opened& m = models.emplace_back();
    m.name = name;
    if (!ge::gen3::open_lod_model(find, name, m.model, error, {.compressed_first = rtcw}))
      return nullptr;
    m.look = ge::gen3::model_look(scene, set.book, source, m.model, nullptr);
    return &m;
  };
  for (const Shot& shot : shots) {
    if (model_of(shot.stand.model) != nullptr) continue;
    lab.fail("gen3-shadows: the model " + shot.stand.model + " did not open: " + error,
             "next: name a model the install holds, ending .md3 (--model=models/...)");
    return;
  }

  auto device = ge::gpu::create_device({.label = "gen3-shadows", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    lab.note("No GPU adapter on this machine: no pictures.");
    for (const Shot& s : shots) ls::placeholders(lab, {s.view.id.c_str()});
    if (lab.arg_num("crowd") > 0) ls::placeholders(lab, {"crowd"});
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  // The crowd: rows of four before the first view.
  const int crowd = int(lab.arg_num("crowd"));
  const auto spacing = float(lab.arg_num("spacing"));
  std::vector<Stand> rows;
  {
    const ba::MaterialView& eye = shots.front().view.eye;
    const float turn = eye.yaw * 3.14159265f / 180;
    for (int i = 0; i < crowd; ++i) {
      Stand s = shots.front().stand;
      const int row = i / 4;
      const float across = (float(i % 4) - 1.5f) * spacing, along = float(row) * spacing;
      s.at[0] += cos_of(turn) * along - sin_of(turn) * across;
      s.at[1] += sin_of(turn) * along + cos_of(turn) * across;
      rows.push_back(s);
    }
  }
  ge::gen3::MeshList list;
  list.fogs = map.fogs;
  const auto stood = [&](const std::vector<Stand>& stands, const ba::MaterialView& view) {
    list.clear();
    for (const Stand& s : stands) add_stand(list, map, look, *model_of(s.model), s, view);
    return list.placed();
  };
  ba::MeshRoom room;
  room.casts = true;
  const auto fit = [&](const std::vector<Stand>& stands, const ba::MaterialView& view) {
    stood(stands, view);
    const ba::MeshRoom one = list.room();
    room.meshes = std::max(room.meshes, one.meshes);
    room.vertices = std::max(room.vertices, one.vertices);
    room.indices = std::max(room.indices, one.indices);
  };
  for (const Shot& s : shots) fit({s.stand}, s.view.eye);
  fit(rows, shots.front().view.eye);
  ge::gpu::PipelineSet pipelines;
  ba::MaterialDraw draw;
  ba::create_material_draw(d, pipelines, draw, scene, w, h, room);
  if (!pipelines.finish(d)) {
    lab.fail("gen3-shadows: the pipelines did not build",
             "Read the gpu: lines above (kits/brush/app/cast_shadows.wgsl). Skill: render.");
    return;
  }
  ge::gpu::end_load(d);

  // A game's own limit on the vertices drawn at once (`CastRules::batch`): Quake III Arena's is
  // low enough that its detailed models cast nothing. In Return to Castle Wolfenstein every
  // model tried casts, up to the largest it ships (1549 vertices).
  auto batch = uint32_t(lab.arg_num("batch"));
  if (batch == 0) batch = rtcw ? 4000 : 1000;
  using Clock = std::chrono::steady_clock;
  double cpu_ms = 0, whole_ms = 0;
  const auto frame = [&](const std::vector<Stand>& stands, ba::MaterialView eye, bool casts) {
    list.casts = casts;
    eye.sight = &map;
    eye.meshes = stood(stands, eye);
    eye.cast.on = casts;
    eye.cast.batch = batch;
    const auto began = Clock::now();
    ba::prepare_material_draw(d, draw, eye);
    cpu_ms = std::chrono::duration<double, std::milli>(Clock::now() - began).count();
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    ba::encode_material_draw(d, draw, pipelines, e);
    wgpu::CommandBuffer cb = e.Finish();
    d.queue.Submit(1, &cb);
    ge::gpu::Image img = ge::gpu::read_now(d, draw.colour);
    whole_ms = std::chrono::duration<double, std::milli>(Clock::now() - began).count();
    ba::display_frame(img.rgba, look.display_bits);
    return gl::Picture{int(img.width), int(img.height), std::move(img.rgba)};
  };

  gl::LabTable scores{
      "Each model's shadow against the original's",
      {"view", "model", "original's, px", "ours, px", "one of them, %", "frame within 4 levels, %"},
      {}};
  double worst = 100;
  for (const Shot& s : shots) {
    if (!lab.wants(s.view.id)) continue;
    const gl::Picture without = frame({s.stand}, s.view.eye, false);
    const gl::Picture with = frame({s.stand}, s.view.eye, true);
    const std::vector<bool> ours = shadow_of(without, with);
    const auto dark = double(std::count(ours.begin(), ours.end(), true));
    lab.metric(s.view.id + ".shadow", dark, "px", Det::measured);
    const std::vector<std::pair<std::string, std::string>> inputs = {
        {"map", map_name},
        {"model", s.stand.model},
        {"sides", std::to_string(draw.cast.staged.size())}};
    const bool scored = s.without.width == with.width && s.without.height == with.height &&
                        s.view.original.width == with.width &&
                        s.view.original.height == with.height;
    gl::Picture sheet = gl::create_picture(
        with.width * 2 + 30, with.height * (scored ? 2 : 1) + (scored ? 52 : 30), {24, 26, 30});
    const auto put = [&](const gl::Picture& p, int column, int row, const std::string& words) {
      const int x = 10 + column * (with.width + 10), y = 22 + row * (with.height + 22);
      gl::draw_text(sheet, x, y - 14, words, {236, 236, 236});
      ls::paste(sheet, p, x, y);
    };
    if (!scored) {
      put(without, 0, 0, "NO SHADOWS");
      put(with, 1, 0, "SHADOWS");
      lab.shot({s.view.id, s.view.id + ": A MODEL AND ITS SHADOW",
                "Left the model without its shadow, right with it.",
                "The floor or the wall behind the model darkened once, in its shape.", inputs},
               sheet, Det::measured);
      continue;
    }
    double overlap = 0, within4 = 0, within16 = 0, mean = 0;
    const std::vector<bool> theirs = shadow_of(s.without, s.view.original);
    const gl::Picture both = laid_over(theirs, ours, with.width, with.height, &overlap);
    lm::parted(s.view.original, with, &within4, &within16, &mean);
    worst = std::min(worst, overlap);
    lab.metric(s.view.id + ".overlap", overlap, "%", Det::measured);
    lab.metric(s.view.id + ".within-4", within4, "%", Det::measured);
    scores.rows.push_back({s.view.id, s.stand.model,
                           std::to_string(std::count(theirs.begin(), theirs.end(), true)),
                           ls::fixed(dark, 0), ls::fixed(overlap, 1), ls::fixed(within4, 2)});
    put(s.view.original, 0, 0, "THE ORIGINAL, SHADOWS ON");
    put(with, 1, 0, "OURS");
    put(without, 0, 1, "OURS, SHADOWS OFF");
    put(both, 1, 1, "WHITE: BOTH SHADOWS. RED: THE ORIGINAL'S ALONE. BLUE: OURS ALONE");
    lab.shot({s.view.id, s.view.id + ": " + ls::fixed(overlap, 1) + "% OF THE SHADOWS IS ONE",
              "Above the original's frame and ours; below ours without shadows, and the two "
              "shadows laid over each other.",
              "The last pane white with at most an edge of red or blue.", inputs},
             sheet, Det::measured);
  }
  if (!scores.rows.empty()) {
    lab.table(scores, Det::measured);
    lab.metric("worst.overlap", worst, "%", Det::measured);
  }

  if (crowd > 0 && lab.wants("crowd")) {
    const ba::MaterialView& eye = shots.front().view.eye;
    std::vector<double> cpu[2], whole[2];
    gl::Picture shown;
    for (int i = 0; i < std::max(1, int(lab.arg_num("frames"))); ++i) {
      for (const int casts : {0, 1}) {
        gl::Picture p = frame(rows, eye, casts != 0);
        cpu[casts].push_back(cpu_ms);
        whole[casts].push_back(whole_ms);
        if (casts != 0) shown = std::move(p);
      }
    }
    lab.metric("crowd.sides", double(draw.cast.staged.size()), "count", Det::measured);
    lab.metric("crowd.casting", double(draw.cast.runs[0].size()), "count", Det::measured);
    for (const int casts : {0, 1}) {
      const std::string kind = casts != 0 ? "crowd.shadows" : "crowd.plain";
      lab.metric(kind + ".prepare-ms", median(cpu[casts]), "ms", Det::measured);
      lab.metric(kind + ".frame-ms", median(whole[casts]), "ms", Det::measured);
    }
    lab.shot({"crowd",
              std::to_string(crowd) + " MODELS AND THEIR SHADOWS",
              "The first view with the model stood in rows of four, every one casting.",
              "Where shadows cross, the ground is no darker than under one.",
              {{"map", map_name}, {"model", rows.front().model}}},
             shown, Det::measured);
  }
  ls::checked(lab, int(d.errors.load()), int(d.pipelines_after_load));
}

const gl::LabSpec kSpec{
    "gen3-shadows",
    gl::LabKind::picture,
    "plugin:brush",
    "kits/brush/app/cast_shadows.hpp",
    "brush",
    "Does a model cast the shadow the original game draws for it, and what do sixteen cost?",
    {{"game", "q3", "the content row: q3 or rtcw"},
     {"basedir", "", "the install: the folder holding baseq3 or main (none: a set in memory)"},
     {"map", "", "the map drawn (xlabs, q3dm1); with --orig, only that map's pairs"},
     {"orig", "", "a folder of the original's pairs and its stands.txt"},
     {"model", "", "without --orig: the model stood, ending .md3"},
     {"ahead", "100", "without --orig: how far before the player's start it stands, units"},
     {"crowd", "16", "how many of the first model the cost is taken with; 0 no cost"},
     {"spacing", "56", "how far apart the crowd stands, units"},
     {"frames", "9", "frames timed each way; the median is kept"},
     {"batch", "0", "the vertices a body's meshes are put together under; 0 the game's own"},
     {"width", "640", "the frame's width, px"},
     {"height", "480", "the frame's height, px"},
     {"picmip", "1", "the texture-detail setting: sides halved this many times"}},
    "--width=160 --height=120 --crowd=4 --frames=1",
    run};
GE_LAB(kSpec);

}  // namespace
