// LAB `map-overview`: A MAP'S INTENDED GAMEPLAY FROM ABOVE, for any version 29 map. The map is
// drawn straight down on the CPU from its own faces: every floor's texture under its lightmap, the
// highest floor in each column, the levels told apart by a soft shade where a wall or a higher
// floor stands over a lower one and by a low sun's shadows; water, slime and lava laid over what
// lies under them. Over it, the INTENT (the plan's `area` and `trick` lines, or the same lines in
// an `.intent` file beside a map made anywhere else): each area washed and outlined in its
// intent's colour (a camp hatched), numbered, named; each trick an arrow from where it starts to
// where it lands, its kind on it and its colour its level. The ITEMS are pictures of the game's
// own models (its pack's armour, powers and weapons; its health and ammo boxes, which are small
// maps) drawn on the CPU from three quarters above, cut out and set larger than in the game, the
// powers glowing and the respawn beside them; the starts and the teleporters marked. A panel
// beside it keys the colours and lists the areas with their notes.
//
// THE PHOTO PASS: the lab writes `views.txt`, a place and a look for each area (or, with no
// intent, spots spread over the floors), in the form `se-client --views` takes, so
// `.agents/skills/map-design/scripts/photos.sh` photographs every room in the game's own window.
//
// With `--game` (a game folder, `<basedir>/<game>`: its packs and loose files) and `--map` (a
// name under maps/ or a path to a .bsp) it is that map with the pack's models; without, the lab's
// sample plan compiled with patterns and the items drawn as badges, so it runs on any machine.
//
// ge:summary Lab: a map's intended gameplay from above: floors, areas, tricks, model item icons
// ge:keywords lab map-overview overview intended-gameplay top-down plan-view floor-plan areas
// ge:keywords tricks item-icons model-icons camp hold fight route power perch spawn legend
// ge:keywords photo-pass views map-design intent
// ge:skill map-design brush labs
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "assets/pcx.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/overview_floors.hpp"
#include "brush/compile/compile.hpp"
#include "brush/compile/plan.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "morph/model.hpp"
#include "morph/read.hpp"
#include "overview/plate.hpp"
#include "shooter/bsp_world.hpp"
#include "shooter/intent_draft.hpp"
#include "shooterbots/jump_finder.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/labs/gpu_map_overview.hpp"
#include "shooters_edge/livemap/icons.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace br = ge::brush;
namespace ba = ge::brush::app;
namespace mc = ge::brush::mapc;
namespace cl = shooters_edge::client;
namespace ui = ge::ui;
using shooters_edge::livemap::icon_size;
using shooters_edge::livemap::ItemKind;
using shooters_edge::livemap::Tier;
namespace icons = shooters_edge::livemap;
using ge::overview::Floors;
using ge::overview::Frame;
using ge::overview::kNone;
using ge::overview::shade_floors;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

// The sample: two halls, a bridge between them over a pool, a high ledge, and the intent.
constexpr const char* kSample = R"(# map-overview's sample
modes duel,2on2
room west z=0..384 box 0,0 512,768
room east z=0..384 box 896,0 1408,768
room bridge z=96..224 box 512,320 896,448
room pit z=-128..0 box 512,0 896,768 floor=floor01_5
room pitup z=0..96 box 512,0 896,768
liquid z=-128..-48 box 512,0 896,768 kind=water tex=*water1
solid ledge z=0..208 box 1152,512 1408,768
stairs z=0..96 box 384,288 512,480 up=+x
stairs z=0..96 box 896,288 1024,480 up=-x
light 256,384,300 300
light 1152,384,300 300
light 704,384,200 200
entity info_player_deathmatch 128,128,24 angle=45
entity info_player_deathmatch 1280,128,24 angle=135
entity item_armorInv 1280,640,232
entity weapon_rocketlauncher 256,640,24
entity item_health 704,384,120 spawnflags=2
entity item_rockets 320,96,24
entity item_shells 1088,96,24
area west z=0..384 box 0,0 512,768 intent=hold note="the west team's room"
area ledge z=208..384 box 1152,512 1408,768 intent=camp note="red armour: one way up"
area bridge z=96..224 box 512,320 896,448 intent=fight note="over the pool, seen from both rooms"
area pit z=-128..0 box 512,0 896,768 intent=route note="the long way under the bridge"
trick ledge-rj from 1056,640,24 to 1280,640,232 kind=rj level=1
trick pit-jump from 448,96,24 to 960,96,24 kind=hop level=2
)";

using shooters_edge::labs::overview_lab::arrow;
using shooters_edge::labs::overview_lab::curve;
using shooters_edge::labs::overview_lab::draw_found;
using shooters_edge::labs::overview_lab::draw_spawn;
using shooters_edge::labs::overview_lab::found_tag;
using shooters_edge::labs::overview_lab::glow;
using shooters_edge::labs::overview_lab::Hue;
using shooters_edge::labs::overview_lab::hue_of;
using shooters_edge::labs::overview_lab::inside;
using shooters_edge::labs::overview_lab::kFound;
using shooters_edge::labs::overview_lab::kHues;
using shooters_edge::labs::overview_lab::kind_tag;
using shooters_edge::labs::overview_lab::kLevel;
using shooters_edge::labs::overview_lab::kLevelWord;
using shooters_edge::labs::overview_lab::kLifted;
using shooters_edge::labs::overview_lab::origin_of;
using shooters_edge::labs::overview_lab::photo_views;
using shooters_edge::labs::overview_lab::pill;
using shooters_edge::labs::overview_lab::Placed;
using shooters_edge::labs::overview_lab::ringed;
using shooters_edge::labs::overview_lab::shade;
using shooters_edge::labs::overview_lab::View;
using shooters_edge::labs::overview_lab::wash;

// ---- the lab ------------------------------------------------------------------------------

bool read_text(const std::string& path, std::string* out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out->assign(std::istreambuf_iterator<char>(in), {});
  return true;
}

void run(gl::Lab& lab) {
  std::string error;
  cl::SearchPath files;
  std::vector<uint8_t> map_bytes, palette_store;
  std::span<const uint8_t> palette;
  std::string map_name = "sample";
  mc::PlanIntent intent;
  const std::string folder = lab.arg("game");
  if (!folder.empty()) {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail("map-overview: " + error, "Pass --game=<basedir>/<game folder>. Skill: map-design.");
      return;
    }
    palette = cl::game_palette(files, palette_store);
    const std::string& m = lab.arg("map");
    std::string text;
    if (m.size() > 4 && m.substr(m.size() - 4) == ".bsp" && read_text(m, &text)) {
      map_bytes.assign(text.begin(), text.end());
      const size_t s = m.find_last_of('/');
      map_name = m.substr(s == std::string::npos ? 0 : s + 1,
                          m.size() - 4 - (s == std::string::npos ? 0 : s + 1));
    } else {
      std::vector<uint8_t> store;
      const std::span<const uint8_t> f = cl::find_file(files, "maps/" + m + ".bsp", store);
      map_bytes.assign(f.begin(), f.end());
      map_name = m;
    }
    if (map_bytes.empty()) {
      lab.fail("map-overview: no map " + m + " in " + folder,
               "Pass --map=<a name under maps/ or a .bsp path>. Skill: map-design.");
      return;
    }
  } else {
    // The sample, compiled with the compiler's patterns over a warm ramp.
    mc::Source src;
    if (!mc::read_plan(kSample, &src, &error, &intent)) {
      lab.fail("map-overview: the sample plan: " + error,
               "Fix the lab's sample. Skill: map-design.");
      return;
    }
    mc::CompileReport rep;
    if (!mc::compile_map(src, {}, &map_bytes, &rep, &error)) {
      lab.fail("map-overview: the sample: " + error, "Fix the lab's sample. Skill: brush.");
      return;
    }
    palette_store.resize(768);
    for (int i = 0; i < 256; ++i) {
      palette_store[size_t(i) * 3] = uint8_t(std::min(255, i + 30));
      palette_store[size_t(i) * 3 + 1] = uint8_t(i * 7 / 8 + 20);
      palette_store[size_t(i) * 3 + 2] = uint8_t(i * 3 / 4 + 14);
    }
    palette = palette_store;
  }
  // The intent: `--intent` (a plan or an .intent file of area, trick and modes lines; `auto`
  // drafts one from the map's items once it is read, below).
  if (const std::string& ip = lab.arg("intent"); !ip.empty() && ip != "auto") {
    std::string text;
    if (!read_text(ip, &text)) {
      lab.fail("map-overview: the intent " + ip + " does not open",
               "Pass --intent=<a .plan or .intent file>. Skill: map-design.");
      return;
    }
    intent = {};
    if (!mc::read_intent(text, &intent, &error)) {
      lab.fail("map-overview: " + ip + ": " + error, "Fix the line it names. Skill: map-design.");
      return;
    }
  }
  ba::Pack pack;
  pack.bytes = map_bytes;
  pack.files.push_back({"maps/" + map_name + ".bsp", 0, uint32_t(map_bytes.size())});
  ba::Scene scene;
  if (!ba::load_scene(pack, pack.files[0].name, palette, &scene, &error)) {
    lab.fail("map-overview: " + error, "Pass a version 29 map. Skill: brush.");
    return;
  }
  if (lab.arg("intent") == "auto") {
    // A draft from the map's items (shooter/intent_draft.hpp), attached for the agent to edit.
    const std::string text = sh::draft_intent(scene.map);
    intent = {};
    if (!mc::read_intent(text, &intent, &error)) {
      lab.fail("map-overview: the drafted intent does not read: " + error,
               "Run tests/shooter_intent_draft_test.cpp. Skill: map-design.");
      return;
    }
    lab.attach(map_name + ".intent", std::vector<uint8_t>(text.begin(), text.end()));
  }
  // The frame: the floors' bounds (map units), fitted to `--size` px wide.
  Frame fr;
  const double k = 1 / br::kUnitM;
  fr.lo[0] = scene.mins[0] * k, fr.hi[0] = scene.maxs[0] * k;
  fr.lo[1] = scene.mins[2] * k, fr.hi[1] = scene.maxs[2] * k;
  fr.lo[2] = scene.mins[1] * k, fr.hi[2] = scene.maxs[1] * k;
  const double size = std::max(400.0, lab.arg_num("size"));
  fr.scale =
      (size - 2 * fr.pad) / std::max(1.0, std::max(fr.hi[0] - fr.lo[0], fr.hi[1] - fr.lo[1]));
  fr.width = int(std::ceil((fr.hi[0] - fr.lo[0]) * fr.scale)) + 2 * fr.pad;
  fr.height = int(std::ceil((fr.hi[1] - fr.lo[1]) * fr.scale)) + 2 * fr.pad;
  // The jump finder: the map's move world, its nav graph, one proven jump a ledge.
  std::vector<sb::FoundJump> jumps;
  sb::JumpFinderCounts jc;
  if (lab.arg_bool("jumps")) {
    sh::BspWorld bsp;
    if (sh::bsp_world(scene.map, &bsp, &error)) {
      sb::JumpFinderSettings js;
      if (lab.arg_num("reach") > 0) js.reach = float(lab.arg_num("reach"));
      // The walls that are brush models (func_wall) as solids; the lifts (func_plat) as movers
      // the graph rides (built at their top, lowered by their height, 150 units/s), so a jump
      // from a lift's top is tried and a ride up counts as a way there; the teleporters as links.
      auto world = std::make_unique<sh::MoveWorld>();
      sb::map_world(bsp.models[0], *world);
      std::vector<sb::NavMover> movers;
      struct Tele {
        sh::Vec3f lo, hi;
        std::string target;
      };
      std::vector<Tele> teles_at;
      std::map<std::string, sh::Vec3f> dests_at;
      for (const br::Entity& e : scene.map.entities) {
        const std::string& cls = e.get("classname");
        double o[3];
        if ((cls.rfind("item_", 0) == 0 || cls.rfind("weapon_", 0) == 0 ||
             cls.rfind("info_player", 0) == 0) &&
            origin_of(e, o))
          js.places.push_back({float(o[0]), float(o[1]), float(o[2]) + 24});
        if (cls == "info_teleport_destination" && origin_of(e, o))
          dests_at[e.get("targetname")] = {float(o[0]), float(o[1]), float(o[2]) + 27};
        const std::string& model = e.get("model");
        if (model.size() < 2 || model[0] != '*') continue;
        const size_t mi = size_t(std::atoi(model.c_str() + 1));
        if (mi == 0 || mi >= bsp.models.size()) continue;
        const sh::BrushModel& m = bsp.models[mi];
        if (cls == "trigger_teleport") teles_at.push_back({m.mins, m.maxs, e.get("target")});
        if (cls == "func_wall" && world->count < sh::kMaxSolids) {
          sh::Solid& so = world->solids[world->count++];
          so = sh::Solid{};
          so.kind = sh::SolidKind::brush;
          so.point_hull = m.hulls[0];
          so.clip_hull = m.hulls[1];
          so.mins = m.mins;
          so.maxs = m.maxs;
        }
        if (cls == "func_plat") {
          const float rise = e.get("height").empty() ? m.maxs.z - m.mins.z - 8
                                                     : float(std::atof(e.get("height").c_str()));
          sb::NavMover mv;
          mv.ent = int(movers.size());
          mv.model = &m;
          mv.rest = {0, 0, -rise};
          mv.travel = {0, 0, rise};
          mv.absmin = m.mins + mv.rest;
          mv.absmax = m.maxs + mv.rest;
          mv.ride_s = 1 + rise / 150;
          movers.push_back(mv);
        }
      }
      sb::NavGraph g;
      sb::NavSettings ns;
      ns.treads = true;  // the stairs' treads walked: a jump up a stair is no trick
      sb::build_nav(*world, movers, sh::MoveSettings{}, ns, g);
      // A teleporter: from every floor node its trigger touches to the node at its destination.
      std::vector<sb::NavExtraLink> tl;
      for (const Tele& t : teles_at) {
        const auto d = dests_at.find(t.target);
        if (d == dests_at.end()) continue;
        const int32_t to = sb::nav_nearest(g, d->second);
        if (to < 0) continue;
        for (size_t n = 0; n < g.nodes.size(); ++n) {
          const sh::Vec3f q = g.nodes[n].origin;
          // Touched from the floor beside it: a trigger stands in an alcove a grid step (32) and
          // the player's half width (16) from the nearest node.
          if (q.x < t.lo.x - 48 || q.x > t.hi.x + 48 || q.y < t.lo.y - 48 || q.y > t.hi.y + 48 ||
              q.z < t.lo.z - 24 || q.z > t.hi.z + 32)
            continue;
          sb::NavExtraLink x;
          x.from = int32_t(n);
          x.to = to;
          x.teleport = true;
          tl.push_back(x);
        }
      }
      sb::nav_add_links(g, tl);
      lab.note("the floors' graph: " + std::to_string(g.nodes.size()) + " nodes, " +
               std::to_string(g.links.size()) + " links, " + std::to_string(movers.size()) +
               " lifts ridden, " + std::to_string(tl.size()) + " teleporter links");
      if (const std::string& at = lab.arg("from"); !at.empty()) {
        float p[3] = {0, 0, 0};
        if (std::sscanf(at.c_str(), "%f,%f,%f", &p[0], &p[1], &p[2]) == 3) {
          jumps = sb::jumps_from(*world, sh::MoveSettings{}, g, {p[0], p[1], p[2]}, js, &jc);
          const int32_t n = sb::nav_nearest(g, {p[0], p[1], p[2]});
          if (n >= 0) {
            const sh::Vec3f o = g.nodes[size_t(n)].origin;
            lab.note("from the floor at " + std::to_string(int(o.x)) + "," +
                     std::to_string(int(o.y)) + "," + std::to_string(int(o.z)) + ": " +
                     std::to_string(jc.ledges) + " ledges tried");
          }
        }
      } else {
        jumps = sb::find_jumps(*world, sh::MoveSettings{}, g, js, &jc);
      }
    } else {
      lab.note("the jump finder skipped: " + error);
    }
  }
  const Floors floors = ba::overview_floors(scene, fr, 2);
  ui::Image map_img = shade_floors(floors, fr);
  // The areas' washes go straight into the floor picture.
  for (const mc::PlanArea& a : intent.areas)
    wash(map_img, fr, a, hue_of(a.intent), a.intent == "camp");
  // The items' icons, once a kind.
  std::map<const ItemKind*, ui::Image> icons;
  std::vector<Placed> placed;
  struct Spot {
    float x, y;
    double angle;
  };
  std::vector<Spot> spawns;
  std::vector<std::pair<ui::Vec2, std::string>> teles;  // the trigger's middle, its target
  std::map<std::string, ui::Vec2> dests;
  int drawn = 0, badges = 0;
  for (const br::Entity& e : scene.map.entities) {
    const std::string& cls = e.get("classname");
    double o[3] = {0, 0, 0};
    const bool has = origin_of(e, o);
    if (cls == "info_player_deathmatch" && has) {
      spawns.push_back({fr.px(o[0]), fr.py(o[1]), std::atof(e.get("angle").c_str())});
      continue;
    }
    if (cls == "info_teleport_destination" && has) {
      dests[e.get("targetname")] = {fr.px(o[0]), fr.py(o[1])};
      continue;
    }
    if (cls == "trigger_teleport") {
      const std::string& model = e.get("model");
      if (model.size() > 1 && model[0] == '*') {
        const size_t mi = size_t(std::atoi(model.c_str() + 1));
        if (mi < scene.map.models.size()) {
          const auto& md = scene.map.models[mi];
          teles.push_back(
              {{fr.px((md.mins[0] + md.maxs[0]) / 2), fr.py((md.mins[1] + md.maxs[1]) / 2)},
               e.get("target")});
        }
      }
      continue;
    }
    const ItemKind* kind = icons::item_of(e);
    if (!kind || !has) continue;
    if (!icons.count(kind)) {
      icons::Mesh mesh;
      const bool ok = kind->box ? icons::box_mesh(files, palette, kind->model, &mesh)
                                : icons::model_mesh(files, palette, kind->model, kind->skin, &mesh);
      ui::Image img;
      if (ok && !mesh.idx.empty()) {
        img = icons::draw_icon(mesh, icon_size(kind->tier) * 2, kind->box ? -90 : 30,
                               kind->box ? 40 : 32);
        ++drawn;
      } else {
        ++badges;
      }
      icons.emplace(kind, std::move(img));
    }
    // Under a higher floor (a bridge, a ledge over water): the picture shows that floor, not the
    // item's, so it is drawn dim.
    bool under = false;
    {
      const int X = int(double(fr.px(o[0])) * floors.ss), Y = int(double(fr.py(o[1])) * floors.ss);
      if (X >= 0 && Y >= 0 && X < floors.w && Y < floors.h) {
        const float top = floors.top[size_t(Y) * size_t(floors.w) + size_t(X)];
        under = top != kNone && top > o[2] + 48;
      }
    }
    placed.push_back({fr.px(o[0]), fr.py(o[1]), under, kind, &icons[kind]});
  }
  // The picture: the map, a panel beside it.
  const int panel = 400;
  const int W = fr.width + panel, H = std::max(fr.height, 820);
  ui::Image img = ui::make_image(W, H, ui::hex(0x0b0f15));
  for (int y = 0; y < fr.height; ++y)
    std::copy_n(&map_img.rgba[size_t(y) * size_t(fr.width) * 4], size_t(fr.width) * 4,
                &img.rgba[size_t(y) * size_t(W) * 4]);
  const ui::Font& bold = ui::ui_font(ui::Weight::semibold);
  const ui::Font& body = ui::ui_font(ui::Weight::medium);
  ui::DrawList dl;
  dl.begin(W, H);
  // Areas: the outline, the number and the name at the box's top left.
  int number = 0;
  struct Key {
    int n;
    const mc::PlanArea* a;
  };
  std::vector<Key> keys;
  for (const mc::PlanArea& a : intent.areas) {
    const ui::Color c = hue_of(a.intent);
    std::vector<ui::Vec2> pts;
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (const auto& [x, y] : a.poly) {
      pts.push_back({fr.px(x), fr.py(y)});
      lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x);
      lo[1] = std::min(lo[1], y), hi[1] = std::max(hi[1], y);
    }
    dl.polyline(pts, 9, ui::with_alpha(c, 0.18f), true, 6);
    dl.polyline(pts, 2.2f, c, true);
    ++number;
    if (!a.copy) keys.push_back({number, &a});
    const float x = fr.px(lo[0]) + 6, y = fr.py(hi[1]) + 6;
    ui::Box num;
    num.rect = {x, y, 22, 22};
    num.radius = 11;
    num.fill = ui::solid(c);
    dl.box(num);
    dl.text(bold, 14, x + 11, y + 16, std::to_string(a.copy ? number - 1 : number),
            ui::hex(0x0d1117), ui::Align::center);
    if (!a.copy) pill(dl, x + 26, y, a.name, 14, ui::hex(0x0d1117, 0.82f), ui::hex(0xf2f2f2), bold);
    if (a.copy) --number;
  }
  // Teleporters: a ring, a thin dashed way to where it puts you.
  for (const auto& [at, target] : teles) {
    const auto d = dests.find(target);
    if (d != dests.end()) {
      const std::vector<ui::Vec2> pts = curve(at, d->second, 20);
      for (size_t i = 0; i + 1 < pts.size(); i += 2)
        dl.line(pts[i], pts[i + 1], 2, ui::with_alpha(ui::hex(0xc77dff), 0.8f));
      // Arrowheads along the way, pointing where it puts you (a one-way teleporter reads as one).
      for (const size_t i : {pts.size() / 2, pts.size() - 2}) {
        if (i + 1 >= pts.size()) continue;
        const ui::Vec2 p = pts[i + 1], q = pts[i];
        const float len =
            std::max(0.001f, std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y)));
        const float ux = (p.x - q.x) / len, uy = (p.y - q.y) / len;
        const ui::Color c = ui::hex(0xe0b3ff);
        dl.line(p, {p.x - 9 * (ux - uy * 0.6f), p.y - 9 * (uy + ux * 0.6f)}, 2.2f, c);
        dl.line(p, {p.x - 9 * (ux + uy * 0.6f), p.y - 9 * (uy - ux * 0.6f)}, 2.2f, c);
      }
      dl.box(ringed({d->second.x - 6, d->second.y - 6, 12, 12}, 6, ui::hex(0xc77dff, 0.35f), 2,
                    ui::hex(0xc77dff)));
    }
    glow(dl, at.x, at.y, 26, ui::hex(0xc77dff), 0.55f);
    dl.arc(at, 11, 3, 0, 4.5f, ui::solid(ui::hex(0xe0b3ff)), true);
  }
  for (const sb::FoundJump& j : jumps) draw_found(dl, j, fr, bold);
  for (const mc::PlanTrick& t : intent.tricks) arrow(dl, t, fr, bold);
  for (const Spot& s : spawns) draw_spawn(dl, s.x, s.y, s.angle);
  // Items: the small ones first, the powers last and on top.
  std::stable_sort(placed.begin(), placed.end(),
                   [](const Placed& a, const Placed& b) { return a.kind->tier > b.kind->tier; });
  for (const Placed& p : placed) {
    const float s = float(icon_size(p.kind->tier));
    const ui::Color c = ui::hex(p.kind->colour);
    const float dim = p.under ? 0.38f : 1.0f;
    if (p.kind->tier == Tier::power && !p.under) glow(dl, p.x, p.y, s * 0.95f, c, 0.55f);
    ui::Box sh;
    sh.rect = {p.x - s * 0.36f, p.y + s * 0.18f, s * 0.72f, s * 0.2f};
    sh.radius = s * 0.1f;
    sh.fill = ui::solid({0, 0, 0, 0.5f});
    sh.feather = 6;
    sh.opacity = dim;
    dl.box(sh);
    if (!p.icon->empty()) {
      ui::Box b;
      b.rect = {p.x - s / 2, p.y - s / 2 - s * 0.08f, s, s};
      b.image = p.icon;
      b.uv = {0, 0, float(p.icon->width), float(p.icon->height)};
      b.opacity = dim;
      dl.box(b);
    } else {
      ui::Box b;
      const float bs = s * 0.62f;
      b.rect = {p.x - bs / 2, p.y - bs / 2, bs, bs};
      b.radius = bs * 0.22f;
      b.fill = ui::solid(shade(c, 0.85f));
      b.border = 2;
      b.border_color = ui::hex(0x0d1117, 0.9f);
      dl.box(b);
      dl.text(bold, std::max(11.0f, bs * 0.36f), p.x, p.y + bs * 0.14f, p.kind->tag,
              ui::hex(0x0d1117), ui::Align::center);
    }
    if (p.kind->tier != Tier::minor) {
      std::string tag = p.kind->tag;
      if (p.kind->respawn > 0) tag += "  " + std::to_string(p.kind->respawn) + "s";
      const float tw = dl.text(bold, 12, -10000, -10000, tag, {0, 0, 0, 0});
      pill(dl, p.x - (tw + 14) / 2, p.y + s * 0.4f, tag, 12, ui::hex(0x0d1117, 0.85f), c, bold);
    }
  }
  // The panel.
  const float px0 = float(fr.width) + 8;
  dl.rect({px0 - 8, 0, float(panel), float(H)}, ui::hex(0x111722));
  dl.line({px0 - 8, 0}, {px0 - 8, float(H)}, 1, ui::hex(0x263042));
  float y = 58;
  dl.text(bold, 40, px0 + 20, y, map_name, ui::hex(0xf4f1ea));
  y += 26;
  dl.text(body, 16, px0 + 20, y, "Intended gameplay", ui::hex(0x8d97a8));
  y += 18;
  float cx = px0 + 20;
  for (const std::string& m : [&] {
         std::vector<std::string> v;
         std::stringstream ss(intent.modes);
         for (std::string s; std::getline(ss, s, ',');)
           if (!s.empty()) v.push_back(s);
         return v;
       }()) {
    cx += pill(dl, cx, y, m, 13, ui::hex(0x263042), ui::hex(0xdfe6f2), bold) + 6;
  }
  y += 44;
  const auto heading = [&](const std::string& t) {
    dl.text(bold, 15, px0 + 20, y, t, ui::hex(0x8d97a8), ui::Align::left, 1.5f);
    y += 10;
    dl.line({px0 + 20, y}, {float(W) - 24, y}, 1, ui::hex(0x263042));
    y += 22;
  };
  if (!keys.empty()) {
    heading("AREAS");
    for (const Key& kk : keys) {
      const ui::Color c = hue_of(kk.a->intent);
      ui::Box num;
      num.rect = {px0 + 20, y - 15, 20, 20};
      num.radius = 10;
      num.fill = ui::solid(c);
      dl.box(num);
      dl.text(bold, 13, px0 + 30, y, std::to_string(kk.n), ui::hex(0x0d1117), ui::Align::center);
      const float nw = dl.text(bold, 17, px0 + 48, y, kk.a->name, ui::hex(0xf2f2f2));
      std::string up = kk.a->intent;
      for (char& ch : up) ch = char(std::toupper(static_cast<unsigned char>(ch)));
      dl.text(bold, 12, px0 + 56 + nw, y, up, c, ui::Align::left, 1.2f);
      y += 18;
      if (!kk.a->note.empty()) {
        // The note, wrapped to the panel.
        std::string line, word;
        std::stringstream ws(kk.a->note);
        while (ws >> word) {
          std::string next = line;
          if (!next.empty()) next += " ";
          next += word;
          if (dl.text(body, 14, -10000, -10000, next, {0, 0, 0, 0}) > float(panel) - 90 &&
              !line.empty()) {
            dl.text(body, 14, px0 + 48, y, line, ui::hex(0xa9b3c4));
            y += 17;
            line = word;
          } else {
            line = next;
          }
        }
        if (!line.empty()) {
          dl.text(body, 14, px0 + 48, y, line, ui::hex(0xa9b3c4));
          y += 17;
        }
      }
      y += 10;
      if (y > float(H) - 260) break;
    }
    y += 6;
  }
  heading("KEY");
  for (const Hue& h : kHues) {
    bool used = intent.areas.empty();
    for (const mc::PlanArea& a : intent.areas) used = used || a.intent == h.intent;
    if (!used) continue;
    dl.rect({px0 + 20, y - 12, 26, 14}, ui::with_alpha(h.c, 0.35f), 3);
    dl.polyline(
        std::vector<ui::Vec2>{
            {px0 + 20, y - 12}, {px0 + 46, y - 12}, {px0 + 46, y + 2}, {px0 + 20, y + 2}},
        1.6f, h.c, true);
    std::string up = h.intent;
    for (char& ch : up) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    const float tw = dl.text(bold, 13, px0 + 56, y, up, h.c, ui::Align::left, 1.2f);
    dl.text(body, 14, px0 + 64 + tw, y, h.word, ui::hex(0xa9b3c4));
    y += 22;
  }
  if (!intent.tricks.empty()) {
    for (int l = 0; l < 3; ++l) {
      dl.line({px0 + 20, y - 5}, {px0 + 46, y - 5}, 3, kLevel[l]);
      dl.text(body, 14, px0 + 56, y, std::string("trick for ") + kLevelWord[l], ui::hex(0xa9b3c4));
      y += 20;
    }
    dl.text(body, 13, px0 + 20, y + 2, "Dashed: through the air (RJ, GJ, HEAD, B-RL, B-2).",
            ui::hex(0x6f7a8c));
    y += 22;
  }
  if (!jumps.empty()) {
    for (int lifted = 0; lifted < 2; ++lifted) {
      const ui::Color c = lifted ? kLifted : kFound;
      for (int d = 0; d < 4; ++d) {
        ui::Box b;
        b.rect = {px0 + 20 + float(d) * 7, y - 7, 4.4f, 4.4f};
        b.radius = 2.2f;
        b.fill = ui::solid(c);
        dl.box(b);
      }
      dl.text(body, 14, px0 + 56, y,
              lifted ? "a found jump a ramp or a rising lift carries"
                     : "a found rocket jump near its reach",
              ui::hex(0xa9b3c4));
      y += 20;
    }
    y += 4;
  }
  draw_spawn(dl, px0 + 33, y - 6, 0);
  dl.text(body, 14, px0 + 56, y, "a start, facing its way", ui::hex(0xa9b3c4));
  y += 28;
  // The scale: a second's run at 320 units a second.
  float run = float(320 * fr.scale);
  std::string run_words = "one second's run (320 units)";
  if (run > 160) run = float(160 * fr.scale), run_words = "half a second's run (160 units)";
  if (run > 160) run = float(64 * fr.scale), run_words = "64 units";
  dl.line({px0 + 20, y}, {px0 + 20 + run, y}, 3, ui::hex(0xdfe6f2));
  dl.line({px0 + 20, y - 6}, {px0 + 20, y + 6}, 2, ui::hex(0xdfe6f2));
  dl.line({px0 + 20 + run, y - 6}, {px0 + 20 + run, y + 6}, 2, ui::hex(0xdfe6f2));
  dl.text(body, 14, px0 + 28 + run, y + 5, run_words, ui::hex(0xa9b3c4));
  ui::render(dl, img);
  // Write: the shot, the bare picture, the photo pass's places.
  gl::Picture pic{img.width, img.height, img.rgba};
  lab.shot(
      {"overview",
       map_name + ": intended gameplay",
       "The map from above as its floors are lit, the intent's areas washed in their colours and "
       "numbered, the tricks as arrows coloured by who can do them, the items as the game's own "
       "models (badges where the pack has none), the starts and the teleporters.",
       "every area where the plan puts it; the powers glowing; nothing hidden under a label",
       {{"map", map_name}, {"intent", lab.arg("intent")}, {"size", lab.arg("size")}}},
      pic, folder.empty() ? gl::Det::deterministic : gl::Det::measured);
  lab.attach("overview.png", gl::encode_png(pic), gl::Det::measured);
  const std::vector<View> views = photo_views(intent, floors, fr);
  std::string vt;
  for (const View& v : views) {
    char line[256];
    std::snprintf(line, sizeof line, "%s %.0f,%.0f,%.0f,%.0f,%.0f\n", v.name.c_str(), v.at[0],
                  v.at[1], v.at[2], v.yaw, v.pitch);
    vt += line;
  }
  lab.attach("views.txt", std::vector<uint8_t>(vt.begin(), vt.end()));
  lab.metric("areas", double(intent.areas.size()), "count");
  lab.metric("tricks", double(intent.tricks.size()), "count");
  lab.metric("items", double(placed.size()), "count");
  lab.metric("icons-drawn", double(drawn), "count");
  lab.metric("icons-as-badges", double(badges), "count");
  lab.metric("starts", double(spawns.size()), "count");
  lab.metric("photo-views", double(views.size()), "count");
  lab.metric("jumps-found", double(jumps.size()), "count");
  lab.metric("jumps-lifted", double(jc.lifted), "count");
  lab.metric("jump-arcs", double(jc.arcs), "count");
  lab.metric("jump-reach", double(jc.reach), "units");
  lab.metric("jumps-walkable", double(jc.walkable), "count");
  for (const sb::FoundJump& j : jumps) {
    char line[240];
    std::snprintf(
        line, sizeof line,
        "jump: %s from %.0f,%.0f,%.0f to %.0f,%.0f,%.0f run %.0f lift %.0f pitch %.0f apex %.0f "
        "health %.0f flight %.2f s walk %.1f s",
        found_tag(j).c_str(), j.from.x, j.from.y, j.from.z, j.to.x, j.to.y, j.to.z, j.speed,
        j.lift_vz, j.pitch, j.apex, j.health, j.time_s, j.walk_s);
    lab.note(line);
  }
}

const gl::LabSpec kSpec{
    "map-overview",
    gl::LabKind::picture,
    "game:shooters_edge",
    "a map's intended gameplay from above (any version 29 map; the intent from a plan or an "
    ".intent file) and the photo pass's places",
    "map-design",
    "Does the picture from above show where each area is and what it is for, how the tricks run, "
    "and every item as the game's own model, so a player sees how the map is meant to play?",
    {
        {"game", "", "a game folder, <basedir>/<game>: the map and the models (empty: the sample)"},
        {"map", "", "with --game: a map under maps/ by name, or a path to a .bsp"},
        {"intent", "",
         "a plan or an .intent file (area, trick and modes lines) to draw; auto: one drafted "
         "from the map's items, attached as <map>.intent"},
        {"size", "1400", "the map's width in px (the panel is beside it)"},
        {"jumps", "1",
         "1: find and draw one proven rocket jump a ledge (shooterbots/jump_finder.hpp)"},
        {"from", "",
         "x,y,z: instead of one jump a ledge, every ledge a rocket jump reaches from there"},
        {"reach", "0",
         "a standing rocket jump's highest ledge, units (0: the finder's, from map-moves)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
