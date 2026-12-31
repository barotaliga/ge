// LAB `se-q3-single`: QUAKE III ARENA'S SINGLE PLAYER, a ladder level played to its end. The
// rules are the window's own (games/q3/server/q3_server.hpp) set to the single-player game, a
// person joins (who stands, turning and firing), the arena's bots join at their times through the
// window's room, and the match runs until its arena's limit ends it (or `--seconds` run out: then
// it is ended there, and said so). The table is who joined when; the chart every player's score
// over time with the limit; the person's report as the rules ask the console to show it. With
// `--basedir` (the game's own packs) and a GPU, the winners' stand is drawn from the intermission's
// view: the stand's model with the first three on it, the winner at rest and then in his gesture.
// Without the packs the match is played on the hall with a ladder and a roster of the lab's own.
//
// ge:summary Lab: Quake III Arena's single player: an arena played to its limit, the winners' stand
// ge:keywords lab q3 single-player arenas podium winners-stand postgame se-q3-single ladder
// ge:skill bots classic labs
// ge:test tests/shooters_edge_q3_single_test.cpp
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "bot/runs/pilot_run.hpp"
#include "bsp/app/material_draw.hpp"
#include "bsp/app/material_scene.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "console/cvar.hpp"
#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/classic/app/q3_map_places.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/labs/gpu_q3_figure_stage.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_bots.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace cc = ge::classic::content;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace ba = ge::bsp::app;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::classic::labs;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;
using gl::Det;

// The hall's ladder and roster, for a run without the packs.
constexpr const char* kArenas =
    R"({ map "hall" bots "rook gull" fraglimit 3 longname "The Hall" })";
constexpr const char* kRoster = R"(
{ name Rook  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
)";

constexpr int kSlots = 8;  // the seats the lab follows

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// One figure on the stand as the rules hold it at a moment.
struct Figure {
  int32_t client = -1;
  std::array<float, 3> origin{};
  float yaw = 0;
  int32_t weapon = 0, torso = 0;
  std::string model, name;
};
struct Stand {
  std::array<float, 3> origin{};
  float yaw = 0;
  std::vector<Figure> figures;
  std::array<float, 3> eye{};
  float pitch = 0, look = 0;
};

Stand stand_of(const sv::Q3Game& g) {
  Stand out;
  const sv::Q3Level& level = g.level;
  for (int n = 0; n < level.entity_count; ++n) {
    const sv::Q3Ent& e = g.ents[n];
    if (e.in_use && e.class_name == "podium") {
      out.origin = {e.r.origin.x, e.r.origin.y, e.r.origin.z};
      out.yaw = e.s.apos.base[1];
    }
  }
  for (const int32_t at : level.podium) {
    if (at < 0) continue;
    const sv::Q3Ent& e = g.ents[at];
    Figure f;
    f.client = e.s.client;
    f.origin = {e.r.origin.x, e.r.origin.y, e.r.origin.z};
    f.yaw = e.s.apos.base[1];
    f.weapon = e.s.weapon;
    f.torso = e.s.torso_anim & ~gc::kQ3AnimToggle;
    f.model = ge::gen3::info_get(g.user_info[f.client], "model");
    f.name = ge::gen3::clean_text(ge::gen3::info_get(g.user_info[f.client], "name"));
    out.figures.push_back(f);
  }
  out.eye = {level.intermission_origin.x, level.intermission_origin.y, level.intermission_origin.z};
  out.pitch = level.intermission_angle.x;
  out.look = level.intermission_angle.y;
  return out;
}

// The weapon model a figure holds.
std::string held_model(int32_t weapon) {
  const int32_t row = gc::q3_find_item(gc::kQ3ItemWeapon, weapon);
  return row > 0 ? std::string(gc::q3_items()[size_t(row)].models[0]) : std::string();
}

// The stand drawn from the intermission's view, once at rest and once in the winner's gesture.
void draw_stand(gl::Lab& lab, const cc::SearchPath& files, const br::Map& map,
                const std::string& map_name, const Stand& rest, const Stand& gesture) {
  const char* const kIds[] = {"stand", "gesture"};
  auto device = ge::gpu::create_device({.label = "se-q3-single", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures of the stand.");
    ls::placeholders(lab, {kIds[0], kIds[1]});
    return;
  }
  ge::gpu::Device& d = *device;
  br::MaterialOptions joined;
  joined.merge_add = false;
  const cc::MaterialSet set = cc::open_materials(files, joined);
  ba::MaterialLook look;
  look.picmip = 0;
  ba::MaterialScene scene;
  const ba::PictureSource source = [&](std::string_view name, ge::assets::Image* out) {
    std::optional<ge::assets::Image> img = cc::open_picture(files, name);
    if (!img) return false;
    *out = std::move(*img);
    return true;
  };
  std::string error;
  if (!ba::build_material_scene(map, set.book, source, look, &scene, &error)) {
    lab.fail("se-q3-single: no scene of " + map_name + ": " + error,
             "Read the reason above. Skill: bsp.");
    return;
  }
  std::vector<std::unique_ptr<lm::FigureStage>> stages;
  for (const Figure& f : rest.figures) {
    auto stage = std::make_unique<lm::FigureStage>();
    if (!lm::open_figure_stage(files, f.model.empty() ? "sarge" : f.model, held_model(f.weapon),
                               scene, set.book, source, *stage, error)) {
      lab.fail("se-q3-single: no figure " + f.model + ": " + error,
               "Read open_figure_stage (games/q3/labs/gpu_q3_figure_stage.cpp). Skill: classic.");
      return;
    }
    stages.push_back(std::move(stage));
  }
  cc::Q3Model stand_model;
  gc::app::Q3ModelLook stand_look;
  const bool has_stand =
      cc::open_q3_model(files, "models/mapobjects/podium/podium4.md3", stand_model, error);
  if (has_stand)
    stand_look = gc::app::q3_model_look(scene, set.book, source, stand_model, nullptr);
  else
    lab.note("The stand's model did not open: " + error);
  gc::app::Q3MeshList stand_list;
  ba::MeshRoom room;
  for (const auto& s : stages) {
    const ba::MeshRoom one = s->room();
    room.meshes += one.meshes;
    room.vertices += one.vertices;
    room.indices += one.indices;
  }
  if (has_stand)
    for (const auto& level : stand_model.levels) {
      room.meshes += uint32_t(level.surfaces.size()) * 2;
      room.vertices += level.vertex_count() * 2;
      room.indices += uint32_t(level.indices.size()) * 2;
    }
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  ge::gpu::PipelineSet pipelines;
  ba::MaterialDraw draw;
  ba::create_material_draw(d, pipelines, draw, scene, w, h, room);
  if (!pipelines.finish(d)) {
    lab.fail("se-q3-single: the material pipelines did not build",
             "Read the gpu: lines above (kits/bsp/app/material.wgsl). Skill: render.");
    return;
  }
  ge::gpu::end_load(d);
  const std::vector<ba::PlacedModel> placed = gc::app::q3_rest_models(map);
  const std::vector<ba::PortalPlace> portals = gc::app::q3_rest_portals(map);

  const auto shoot = [&](const Stand& st, bool gesturing) {
    ba::MaterialView eye;
    for (int k = 0; k < 3; ++k) eye.eye[k] = st.eye[size_t(k)];
    eye.pitch = st.pitch;
    eye.yaw = st.look;
    eye.models = placed;
    eye.portals = portals;
    eye.sight = &map;
    std::vector<ba::PlacedMesh> meshes;
    if (has_stand) {
      stand_list.clear();
      gc::app::Q3ModelOnFrame on;
      on.model = &stand_model;
      on.look = &stand_look;
      const sh::ViewAxes axes = sh::angle_vectors({0, st.yaw, 0});
      on.place.origin = st.origin;
      on.place.axis = {{{axes.forward.x, axes.forward.y, axes.forward.z},
                        {-axes.right.x, -axes.right.y, -axes.right.z},
                        {axes.up.x, axes.up.y, axes.up.z}}};
      on.lit_at = st.origin;
      gc::app::Q3FrameEyes eyes;
      eyes.eye = ba::eye_of(eye);
      eyes.fov_y = eye.fov_y;
      gc::app::add_q3_model_by_eye(stand_list, map.light_grid, look, on, eyes);
      for (const ba::PlacedMesh& m : stand_list.placed()) meshes.push_back(m);
    }
    for (size_t i = 0; i < st.figures.size() && i < stages.size(); ++i) {
      const Figure& f = st.figures[i];
      lm::FigureMotion motion;
      motion.legs_anim = gc::kQ3LegsIdle;
      motion.torso_anim =
          gesturing ? f.torso
                    : (f.weapon == gc::kQ3Gauntlet ? gc::kQ3TorsoStand2 : gc::kQ3TorsoStand);
      motion.legs_ms = 1000;
      motion.torso_ms = gesturing ? int32_t(lab.arg_num("gesture-ms")) : 1000;
      for (const ba::PlacedMesh& m : lm::stage_figure(*stages[i], map.light_grid, look, f.origin, 0,
                                                      f.yaw, eye, {}, {}, nullptr, &motion))
        meshes.push_back(m);
    }
    eye.meshes = meshes;
    ba::prepare_material_draw(d, draw, eye);
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    ba::encode_material_draw(d, draw, pipelines, e);
    wgpu::CommandBuffer cb = e.Finish();
    d.queue.Submit(1, &cb);
    ge::gpu::Image img = ge::gpu::read_now(d, draw.colour);
    ba::display_frame(img.rgba, look.display_bits);
    return gl::Picture{int(img.width), int(img.height), std::move(img.rgba)};
  };
  std::string names;
  for (size_t i = 0; i < rest.figures.size(); ++i)
    names += (i > 0 ? ", " : "") + std::to_string(i + 1) + ". " + rest.figures[i].name;
  lab.shot({kIds[0],
            "THE WINNERS' STAND",
            "The intermission's view on " + map_name +
                " as the single-player match ends: the "
                "stand " +
                std::to_string(int(lab.arg_num("dist"))) +
                " units ahead and below, the first three on it facing the view (" + names + ").",
            "the stand with the winner on top, second to his right, third to his left",
            {}},
           shoot(rest, false), Det::measured);
  lab.shot({kIds[1],
            "THE WINNER'S GESTURE",
            "Two seconds on, the winner gestures and taunts; he stands again once it is over.",
            "the winner's arm up in the gesture",
            {}},
           shoot(gesture, true), Det::measured);
  ls::checked(lab, int(d.errors.load()), int(d.pipelines_after_load));
}

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir");
  std::string map_name = basedir.empty() ? "hall" : lab.arg("map");
  cc::SearchPath files;
  std::string error;
  sv::MapSpec spec;
  spec.name = map_name;
  std::shared_ptr<sv::Q3ScenarioHall> hall;
  std::shared_ptr<br::Map> map;
  sv::Q3ServerOptions opt;
  if (basedir.empty()) {
    hall = sv::q3_scenario_hall(&error);
    if (hall == nullptr) {
      lab.fail("the hall did not build: " + error, "Read q3_scenarios.cpp. Skill: labs.");
      return;
    }
    spec.entities = std::string(sv::q3_scenario_entities());
    spec.brushes = std::shared_ptr<const br::Map>(hall, &hall->map);
    opt.read = [](std::string_view path, std::string& bytes) {
      if (path == "scripts/arenas.txt")
        bytes = kArenas;
      else if (path == "scripts/bots.txt")
        bytes = kRoster;
      else
        return false;
      return true;
    };
  } else {
    const cc::Profile* content = cc::find_profile("q3");
    if (content == nullptr ||
        !cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content)) {
      lab.fail("se-q3-single: the files did not mount: " + error,
               "next: point --basedir at the folder that holds baseq3");
      return;
    }
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cc::find_file(files, "maps/" + map_name + ".bsp", store);
    map = std::make_shared<br::Map>();
    if (bytes.empty() || !br::read_bsp(bytes, map.get(), &error)) {
      lab.fail("se-q3-single: maps/" + map_name + ".bsp did not read: " + error,
               "next: name a map the install holds (--map=q3dm3)");
      return;
    }
    spec.brushes = map;
    opt.read = cc::file_reader(files);
    opt.list = [&files](std::string_view dir, std::string_view ext) {
      return cc::files_as_listed(files, dir, ext);
    };
  }
  std::unique_ptr<sv::Q3Server> made = sv::make_q3_server(opt);
  made->cvars.set("g_gametype", std::to_string(gc::kQ3GameSinglePlayer),
                  ge::console::Source::local);
  made->cvars.set("g_spSkill", lab.arg("skill"), ge::console::Source::local);
  made->cvars.set("g_podiumDist", lab.arg("dist"), ge::console::Source::local);
  sv::RulesRunner rules = sv::q3_runner(std::move(made));
  if (!rules.start(spec, error)) {
    lab.fail("Quake III Arena's rules did not start " + map_name + ": " + error,
             "Read the reason above (games/q3/server/q3_server.cpp). Skill: shooter.");
    return;
  }
  sv::Q3Server& s = *sv::q3_of(rules);
  rules.connect(0, "Walker", false, false);
  cl::Room room;
  shooters_edge::labs::lab_stand_in(room.seats);  // the hall has no bot files
  room.lobby.phase = sv::LobbyPhase::match;
  cl::room_enter(room, rules, spec);
  // The person stands where he spawned, turning slowly and pulling the trigger every other
  // second (which also brings him back after a death).
  uint32_t sequence = 0;
  const auto step = [&] {
    std::vector<sh::Packet> packets;
    cl::room_packets(room, rules, bt::kPilotMsec, packets);
    sh::Packet mine;
    mine.client = 0;
    mine.sequence = ++sequence;
    mine.cmds[0].msec = uint8_t(bt::kPilotMsec);
    mine.cmds[0].angles = {0, float(sequence % 360), 0};
    mine.cmds[0].buttons = (s.game.level.time / 1000) % 2 == 0 ? sh::kButtonAttack : 0;
    packets.push_back(mine);
    rules.frame(packets.data(), static_cast<int>(packets.size()));
  };

  gl::LabTable joins{"Who joined the single-player match on " + map_name,
                     {"t (s)", "slot", "player", "skill"},
                     {}};
  std::vector<gl::Trace> scores(kSlots);
  std::string names[kSlots];
  const double seconds = lab.arg_num("seconds");
  const int32_t start = s.game.level.time;
  bool ended = false;
  for (int f = 0;; ++f) {
    step();
    const double t = (s.game.level.time - start) * 0.001;
    for (int slot = 0; slot < kSlots; ++slot) {
      const bool in = s.game.clients[slot].pers.connected == sv::Q3Connected::yes;
      const std::string name =
          in ? ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name")) : "";
      if (name != names[slot] && !name.empty()) {
        joins.rows.push_back({fixed(t, 2), std::to_string(slot), name,
                              std::string(ge::gen3::info_get(s.game.user_info[slot], "skill"))});
        scores[size_t(slot)].label = name;
      }
      names[slot] = name;
      if (in && f % 40 == 0) {
        scores[size_t(slot)].x.push_back(t);
        scores[size_t(slot)].y.push_back(s.game.clients[slot].ps.persistant[gc::kQ3PersScore]);
      }
    }
    if (s.game.level.intermission_time != 0) {
      ended = true;
      break;
    }
    if (t > seconds) break;
  }
  const double ended_at = (s.game.level.time - start) * 0.001;
  if (!ended) {
    lab.note("The limit was not reached in " + fixed(seconds, 0) + " s: the match is ended there.");
    sv::q3_begin_intermission(s.game);
  }
  for (int i = 0; i < 2; ++i) step();  // the report run on the console
  const Stand rest = stand_of(s.game);
  while (s.game.level.time - s.game.level.intermission_time < 2000 + 600) step();
  const Stand gesture = stand_of(s.game);

  lab.table(joins);
  lab.metric("match.frag-limit", s.game.set.frag_limit, "frags");
  lab.metric("match.time-limit", s.game.set.time_limit, "minutes");
  lab.metric("match.ended-by-limit", ended ? 1 : 0, "flag");
  lab.metric("match.seconds", ended_at, "s");
  lab.metric("stand.figures", double(rest.figures.size()), "count");
  gl::LabTable report{"The person's report (the console's postgame line)", {"line"}, {}};
  report.rows.push_back({s.postgame});
  lab.table(report);
  gl::LineChart ch;
  ch.frame = {
      "Scores in the single-player match on " + map_name,
      "every player's score against the arena's limit of " + std::to_string(s.game.set.frag_limit),
      "t (s)", "score"};
  ch.spikes = false;
  for (const gl::Trace& t : scores)
    if (!t.x.empty()) ch.traces.push_back(t);
  lab.shot({"scores",
            "SCORES TO THE LIMIT",
            "Every player's score every half second, the arena's bots joining at their times; the "
            "match ends where the leader reaches the arena's limit.",
            "a line reaching the limit at the end",
            {{"limit", std::to_string(s.game.set.frag_limit)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  if (s.postgame.rfind("postgame ", 0) != 0)
    lab.fail("no postgame report was asked for: \"" + s.postgame + "\"",
             "Read ask_postgame (games/q3/server/q3_podium.cpp). Skill: shooter.");
  if (rest.figures.size() < 2)
    lab.fail("the stand holds " + std::to_string(rest.figures.size()) + " figures",
             "Read q3_podium_begin (games/q3/server/q3_podium.cpp). Skill: shooter.");
  if (gesture.figures.empty() || gesture.figures[0].torso != gc::kQ3TorsoGesture)
    lab.fail("the winner did not gesture two seconds in",
             "Read celebrate (games/q3/server/q3_podium.cpp). Skill: shooter.");
  if (map != nullptr)
    draw_stand(lab, files, *map, map_name, rest, gesture);
  else
    lab.note("No game folder (--basedir): the stand is not drawn.");
}

const gl::LabSpec kSpec{
    "se-q3-single",
    gl::LabKind::drive,
    "game:shooters_edge",
    "Quake III Arena's single player",
    "bots",
    "Does a single-player arena seat its bots, play to its limit and end on the winners' stand?",
    {{"basedir", "",
      "the install: the folder holding baseq3 (none: the hall and the lab's ladder)"},
     {"map", "q3dm3", "with --basedir: the arena's map"},
     {"skill", "3", "the ladder's skill (g_spSkill)"},
     {"dist", "80", "how far ahead the stand is put (g_podiumDist)"},
     {"seconds", "480", "the most seconds the match runs before it is ended"},
     {"gesture-ms", "600", "how far into the winner's gesture the second picture is drawn, ms"},
     {"width", "640", "the pictures' width, px"},
     {"height", "480", "the pictures' height, px"}},
    "--seconds=60",
    run,
};
GE_LAB(kSpec);

}  // namespace
