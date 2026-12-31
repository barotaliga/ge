// LAB `se-deaths`: DO MONSTERS DIE AS QUAKE'S DO? A campaign on the listen server
// (client/listen/listen.hpp) with a single-player program (our campaign in C++,
// games/shooters_edge/ rules; `--progs=pack` the packs' own progs.dat). For each kind in `--kinds`,
// on a fresh map, the map's first monster of that kind is found and the player stood `--range`
// units from it, looking at it, unseen (no-target) and unhurt (god mode), and shoots it twice over:
//
// - DEATH: the monster left on 1 health, one shotgun shot: the body plays its death frames and
//   lies on the last, bleeding where the pellets struck.
// - ROCKET: the monster left on 60, one rocket: thrown, and whole where the rules leave it so.
// - GIB: the quad on and the double-barrelled shotgun: the body bursts, its pieces and its head
//   thrown, each piece leaving a trail of blood as it flies, blood bursting where it stood.
//
// Every server frame for `--seconds` after the shot is read (deterministic: the server's state is
// exact): the body's frame and model, how many pieces fly and how far, and the specks of blood the
// window's effects throw that frame (client/effects/world_fx.hpp's births, red ones). A table per
// kind; a chart of the body's frame and the pieces' height against time.
//
// `--manners=death,rocket,gib` picks them. `--cam=side,up,back` films from a camera of its own that
// many units from where the body stood (to the player's left, or to his right where that is
// clearer, up, and back toward him; nearer where a wall is), which turns after it.
//
// With `--game=<base>/<folder>` (a game folder of packs, `--map` one of its maps) it is that map,
// for PRIVATE pictures only: each shot filmed from the player's eyes at 30 frames a second, a sheet
// of moments and a GIF. Without `--game` it is the fixture halls (kits/bsp) with one soldier
// of our campaign program standing in them: the numbers alone (no models in the fixture), so the
// smoke run checks the death and the gibbing everywhere.
//
// `--wear=q2|q3` puts that game's weapons in the player's hands (classic remix's `cr_items`), and
// `--gun=2|3` picks the shotgun of the gibbing (2 the single-barrelled one): a body bursts by what
// the whole shot did to it, whichever game's gun fired it.
//
// `--before=N` gibs N more of the kind on the same spot first, one after another: a body must
// still burst when the pieces of those before it lie there.
//
// `--as=<model>@<frame>` (with v_ragdoll 1) draws the victim, once dead, as another model from
// that frame on: `--as=progs/player.mdl@50` films a player's body falling on a monster's kill.
//
// ge:summary Lab: monsters shot dead and gibbed on a real map: death frames, gibs, trails, blood
// ge:keywords lab se-deaths death death-frames corpse gib gibs gibbed head blood blood-trail
// ge:keywords quad super-shotgun monsters campaign throw-gib meat-spray
// ge:skill shooter labs
// ge:test tests/shooters_edge_listen_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "quakec/file.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/labs/fallen_notes.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace es = ge::lab::explosion_scene;

constexpr float kFlMonster = 32, kFlGod = 64, kFlNoTarget = 128;  // the program's `flags` bits
constexpr float kItShotgun = 1, kItSuperShotgun = 2, kItRocketLauncher = 32,  // its `items` bits
    kItQuad = 4194304;

// The fixture halls with a start in the hall facing east and one soldier across it, in a pack.
bool fixture_files(cl::SearchPath& files, std::string& error) {
  br::Fixture f = br::sample_fixture();
  br::Entity start, soldier;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "96 192 40"}, {"angle", "0"}};
  soldier.pairs = {{"classname", "monster_army"}, {"origin", "320 192 40"}, {"angle", "180"}};
  f.entities.push_back(start);
  f.entities.push_back(soldier);
  std::vector<uint8_t> map, pak;
  if (!br::write_bsp(f, br::Family::v29, &map, &error)) return false;
  if (!ge::vfs::write_pak({{"maps/halls.bsp", map}}, &pak, &error)) return false;
  return cl::add_archive(files, "pak0.pak", std::move(pak), error);
}

// The model's name an entity shows ("" for none).
std::string model_of(const cl::Listen& l, int e) {
  const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
  if (ed.free || ed.modelindex <= 0 || ed.modelindex >= int(l.server->models.size())) return "";
  return l.server->models[size_t(ed.modelindex)];
}

// A piece of a body: a gib or a head (by its model's name).
bool is_piece(const std::string& m) {
  return m.find("gib") != std::string::npos || m.find("/h_") != std::string::npos;
}

// The living monsters whose model is `kind`'s ("soldier": progs/soldier.mdl, or with `--remix`
// models/monsters/soldier/tris.md2), in entity order.
std::vector<int> monsters_of(const cl::Listen& l, const std::string& kind) {
  std::vector<int> out;
  for (int e = sh::kMaxClients + 1; e < l.server->sv.num_edicts; e++) {
    const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
    if (ed.free) continue;
    const int flags = static_cast<int>(cl::field_named(l, e, "flags"));
    if ((flags & static_cast<int>(kFlMonster)) == 0) continue;
    if (cl::field_named(l, e, "health") <= 0) continue;
    const std::string model = model_of(l, e);
    if (model == "progs/" + kind + ".mdl" || model == "models/monsters/" + kind + "/tris.md2")
      out.push_back(e);
  }
  return out;
}

// Inside a brush entity's box (a door, a plat, a wall that moves): the map's hull does not hold
// them.
bool in_mover(const cl::Listen& l, const float q[3]) {
  const auto between = [](float v, float low, float high) { return v >= low && v <= high; };
  const auto& edicts = l.server->sv.edicts;
  for (int number = 1; number < l.server->sv.num_edicts; number++) {
    const sh::Edict& mover = edicts[size_t(number)];
    const bool brush_model = !mover.free && model_of(l, number).starts_with('*');
    if (brush_model && between(q[0], mover.absmin.x, mover.absmax.x) &&
        between(q[1], mover.absmin.y, mover.absmax.y) &&
        between(q[2], mover.absmin.z, mover.absmax.z))
      return true;
  }
  return false;
}

// Where the player stands to shoot `at`: `range` units off along the first of eight ways with
// nothing solid (the map or a brush entity) on the line (the eye's height above the floor kept),
// and his yaw toward it. `skip` passes over that many clear ways first (round again when fewer
// are clear), so a shot can come from another side.
bool stand_off(const cl::Listen& l, sh::Vec3f at, float range, sh::Vec3f& out, float& yaw,
               int skip = 0) {
  const br::Map& m = l.map->bsp.map;
  int clear_ways = 0;
  for (int k = 0; k < 8 * (skip + 1); k++) {
    if (k == 8 && clear_ways == 0) return false;
    const double a = (k % 8) * 3.14159265358979 / 4;
    const float dx = static_cast<float>(ge::core::libm::cos(a)),
                dy = static_cast<float>(ge::core::libm::sin(a));
    bool clear = true;
    for (float s = 16; s <= range + 24 && clear; s += 8) {
      for (const float z : {0.f, 24.f, -20.f}) {
        const float q[3] = {at.x + dx * s, at.y + dy * s, at.z + z};
        clear = clear && br::hull_contents(m, q, 0, 0) != -2 && !in_mover(l, q);  // solid
      }
    }
    if (!clear || clear_ways++ < skip) continue;
    out = {at.x + dx * range, at.y + dy * range, at.z};
    yaw = static_cast<float>((k % 8) * 45 + 180);
    return true;
  }
  return false;
}

struct Row {
  double t = 0;
  int frame = 0;
  std::string model;
  int pieces = 0;       // gibs and heads flying or lying
  float piece_top = 0;  // the highest piece above the body's place, units
  float piece_far = 0;  // the farthest piece across the plan from it, units
  int specks = 0;       // red specks the window's effects threw this frame
  int all_specks = 0;   // every speck they threw
};

// A speck of blood: redder than it is green or blue by half again.
bool red(const ge::render::Particle& p) {
  return p.tint[0] > 1.5f * p.tint[1] && p.tint[0] > 1.5f * p.tint[2];
}

enum class Manner : uint8_t { death, rocket, gib, apart };
constexpr const char* kMannerNames[] = {"death", "rocket", "gib", "apart"};

struct Shot {
  std::string kind;  // the model's name: soldier, dog, ...
  Manner manner = Manner::death;
  bool gib() const { return manner == Manner::gib; }
  int way = 0;  // the clear ways passed over before the one shot from (stand_off's `skip`)
  std::vector<Row> rows;
  std::vector<gl::Picture> film;
  bool found = false;
  int seen = -1;  // the most of its pieces drawn at once; -1: nothing drawn
  shooters_edge::labs::FallenNotes fallen;  // v_ragdoll: the body it left
  std::vector<std::string> bones;           // and what each model's bones came to
};

// Where `--cam` films from: `cam` (units to the player's left, up, back toward him) off where the
// figure stands, or the same to his right when that is clearer, drawn in where a wall is nearer.
sh::Vec3f camera_place(const cl::Listen& l, const sh::Vec3f& cam, const sh::Vec3f& at,
                       const sh::Vec3f& stand) {
  constexpr float kStep = 4, kOffWall = 10;
  sh::Vec3f back = {stand.x - at.x, stand.y - at.y, 0};
  back = back * (1 / std::max(1e-3f, sh::length(back)));
  const sh::Vec3f side = {back.y, -back.x, 0};
  sh::Vec3f best = at;
  float best_far = -1;
  for (const float hand : {1.f, -1.f}) {
    const sh::Vec3f way = side * (cam.x * hand) + sh::Vec3f{0, 0, cam.y} + back * cam.z;
    const float whole = std::max(1e-3f, sh::length(way));
    const int most = int(std::ceil((whole + kOffWall) / kStep));
    int clear = 0;
    for (; clear < most; ++clear) {
      const sh::Vec3f p = at + way * (float(clear) * kStep / whole);
      const float q[3] = {p.x, p.y, p.z};
      if (br::hull_contents(l.map->bsp.map, q, 0, 0) == -2 || in_mover(l, q)) break;
    }
    const float far = std::min(whole, std::max(0.f, float(clear) * kStep - kOffWall));
    if (far > best_far) best_far = far, best = at + way * (far / whole);
  }
  return best;
}

// The view from `from` (camera_place) of where the figure stood, turned after the body as it goes:
// `look` follows it, world m.
void film_from(const sh::Vec3f& from, const cl::FallenBodies& bodies, ge::core::Vec3& look,
               ge::render::FrameView& view) {
  const ge::core::Vec3 eye = cl::engine_point(from);
  for (const cl::Fallen& b : bodies.bodies) {
    if (!b.used || b.burst) continue;
    const ge::core::Vec3 m = cl::fallen_middle(b);
    const double k = 0.15;
    look = {look.x + (m.x - look.x) * k, look.y + (m.y - look.y) * k, look.z + (m.z - look.z) * k};
  }
  const double dx = look.x - eye.x, dy = look.y - eye.y, dz = look.z - eye.z;
  view.eye[0] = eye.x, view.eye[1] = eye.y, view.eye[2] = eye.z;
  view.heading = ge::core::libm::atan2(dx, dz);
  view.pitch = ge::core::libm::atan2(dy, std::sqrt(dx * dx + dz * dz));
  view.roll = 0;
}

struct Setup {
  const cl::SearchPath* files = nullptr;
  const ge::quakec::Progs* progs = nullptr;
  std::string map;
  std::string base, game;  // the game folder's two halves
  std::string remix;       // `--remix`: the Quake II install whose monsters stand in the map
  int run = 0;             // `--run`: 1 the first death alone; 0 whichever the game draws
  double again = 1;        // `--again`: s after the kill the body is shot apart ("apart")
  float range = 192;
  // `--victim-at`: the victim held at this point (file units) until the shot, so its body falls
  // from there (over water: the splash a limp body makes); `held` false, where it stands.
  sh::Vec3f victim_at{};
  bool held = false;
  // `--as=<model>@<frame>`: the victim, once dead, drawn as that model from that frame on (its
  // first death frame), ten frames a second: a player model's death on a monster's kill. Empty:
  // as itself.
  std::string as_model;
  int as_frame = 0;
  std::string wear;     // `--wear`: the game whose weapons are fired; empty: Quake's own
  int gib_gun = 3;      // `--gun`: the weapon key of the gibbing's shot
  sh::Vec3f cam{};      // `--cam`: units to the side, up and back from the body
  bool filmed = false;  // from there; else from the player's eyes
  int before = 0;       // `--before`: how many of its kind are gibbed on the spot first
  double seconds = 2.5;
  ge::gpu::Device* device = nullptr;  // null: no pictures
  std::vector<uint8_t> palette;       // the pack's (gfx/palette.lmp)
  ge::particles::Book book;           // the game's effects (particles/*.fx)
  shooters_edge::look::Picture look;
  uint32_t w = 480, h = 300;
};

void shoot(gl::Lab& lab, const Setup& s, Shot& shot) {
  std::string error;
  cl::RemixFiles remix;
  std::unique_ptr<cl::LoadedMap> map;
  const cl::SearchPath* files = s.files;
  if (s.remix.empty()) {
    map = cl::load_named_map(*files, s.map, error);
  } else {
    cl::RemixState state;
    state.on = true;
    state.other = "q2";
    state.other_basedir = s.remix;
    if (cl::open_remix(remix, state, "q1", s.base, s.game, error)) {
      remix.monsters = "q2";
      map = cl::load_remixed_map(*files, s.map, &remix, error);
      files = &remix.files;
    }
  }
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.files = files;
  lo.console.emplace_back("deathmatch 0");  // as NEW GAME starts it: the monsters stay
  if (!s.wear.empty()) {
    const shooters_edge::profiles::RemixArsenal* worn =
        shooters_edge::profiles::remix_arsenal("q1", s.wear);
    if (worn == nullptr) {
      lab.fail("se-deaths: Quake wears no weapons of \"" + s.wear + "\"",
               "Pass --wear=q2 or --wear=q3. Skill: shooter.");
      return;
    }
    lo.arsenal = shooters_edge::profiles::arsenal_lines(worn->arsenal);
  }
  cl::Listen l;
  if (!map || !cl::listen_start(l, *s.progs, std::move(map), lo, error)) {
    lab.fail("se-deaths: " + error, "Read the reason above. Skill: shooter.");
    return;
  }
  const double tic = cl::listen_tic(l);
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});  // the monsters stand
  // The first of them with a clear way to it from `range` units off (or less, down to a half).
  int victim = -1;
  sh::Vec3f at, stand;
  float yaw = 0;
  for (const int e : monsters_of(l, shot.kind)) {
    at = l.server->sv.edicts[size_t(e)].origin;
    for (const float share : {1.f, 0.75f, 0.5f})
      if (victim < 0 && stand_off(l, at, s.range * share, stand, yaw, shot.way)) victim = e;
    if (victim >= 0) break;
  }
  if (s.held) {  // the first of its kind, held where asked, the player off it in the open
    const std::vector<int> all = monsters_of(l, shot.kind);
    victim = all.empty() ? -1 : all.front();
    at = s.victim_at;
    if (victim >= 0 && !stand_off(l, at, s.range, stand, yaw, shot.way)) victim = -1;
  }
  if (victim < 0) {
    lab.note("se-deaths: " + s.map + " has no " + shot.kind + " in the open: skipped");
    return;
  }
  const auto hold = [&] {
    if (!s.held) return;
    sh::Edict& v = l.server->sv.edicts[size_t(victim)];
    v.origin = s.victim_at;
    v.velocity = {};
  };
  const float range = static_cast<float>(ge::core::hypot(stand.x - at.x, stand.y - at.y));
  shot.found = true;
  // The player: unseen, unhurt, the gun the shot needs, the quad for the gibbing. `flags` and
  // `health` are the loop's (the server mirrors them into the program each call): set there.
  sh::Edict& me = l.server->sv.edicts[1];
  me.flags |= static_cast<int>(kFlGod) | static_cast<int>(kFlNoTarget);
  float items = kItShotgun + kItSuperShotgun + kItRocketLauncher;
  if (shot.gib()) items += kItQuad;
  cl::set_field_named(l, 1, "items", items);
  cl::set_field_named(l, 1, "ammo_shells", 50);
  cl::set_field_named(l, 1, "ammo_rockets", 50);
  cl::set_field_named(l, 1, "currentammo", 50);
  const float now = cl::global_named(l, "time");
  if (shot.gib()) cl::set_field_named(l, 1, "super_damage_finished", now + 30);
  if (!shot.gib())
    l.server->sv.edicts[size_t(victim)].health = shot.manner == Manner::rocket ? 90.0f : 1.0f;
  if (s.run == 1)  // one death to draw: no frames of a second
    if (const ge::quakec::Def* d = ge::quakec::find_field(*s.progs, "fr_death2"))
      for (int k = 0; k < 3; k++)
        *ge::quakec::entity_field(*cl::program_vm(l), victim, d->offset + k) = 0;
  // Aim: the eye 22 above the feet, at the body's middle.
  const float dz = at.z - (stand.z + 22);
  const float pitch = -static_cast<float>(ge::core::libm::atan2(dz, range) * 180.0 /
                                          3.14159265358979);  // down positive
  l.view = {pitch, yaw, 0};
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::lround(tic * 1000));
  cmd.angles = {pitch, yaw, 0};
  cmd.impulse = static_cast<uint8_t>(shot.gib()                      ? s.gib_gun
                                     : shot.manner == Manner::rocket ? 7
                                                                     : 2);  // the gun
  cl::ViewState shown;
  cl::FxState fx_state;
  fx_state.on = cl::fx_switches(s.look);  // as the window sets them: pieces stick, blood splashes
  fx_state.palette = s.palette;           // the pack's colours, the game's effects
  fx_state.book = &s.book;
  cl::FxFrame fx;
  double t = 0;
  for (int i = 0; i < 60; i++) {  // the gun comes up; he stays put
    hold();
    me.origin = stand;
    me.velocity = {};
    cl::listen_frame(l, cmd);
    cmd.impulse = 0;
    t += tic;
    cl::frame_view(l, shown, 1, t, tic);
    cl::step_fx(l, shown, fx_state, t, tic, fx);
  }
  cl::WorldDrawPtr drawn;
  ge::gpu::Target out;
  if (s.device != nullptr) {
    drawn =
        cl::create_world_draw(*s.device, *files, *l.map, s.w, s.h, wgpu::TextureFormat::RGBA8Unorm,
                              s.look, {}, error, {l.server->models, {}, {}});
    if (!drawn) lab.note("se-deaths: no pictures: " + error);
    out = ge::gpu::create_target(*s.device, "se-deaths.final", s.w, s.h);
  }
  // The models drawn: what the pieces' trails read their model files' flags from.
  if (drawn) fx_state.models = &cl::world_models(*drawn);
  if (drawn) shot.bones = shooters_edge::labs::makeup_notes(cl::world_models(*drawn));
  // One tic as the window plays it, drawn: a figure killed outright is torn from the pose it was
  // last drawn alive in.
  const auto drawn_tic = [&] {
    me.origin = stand;
    me.velocity = {};
    cl::listen_frame(l, cmd);
    t += tic;
    cl::frame_view(l, shown, 1, t, tic);
    cl::step_fx(l, shown, fx_state, t, tic, fx);
    if (drawn)
      cl::draw_world(*s.device, *drawn, cl::frame_view(l, shown, 0, t, 0), fx, nullptr, tic, {},
                     out.view);
  };
  // Others of its kind gibbed beside the spot first, one after another, while it waits in their
  // place: a body must still burst when the pieces of those before it lie there.
  const auto put = [&](int e, const sh::Vec3f& where) {
    sh::Edict& m = l.server->sv.edicts[size_t(e)];
    m.origin = where;
    m.velocity = {};
    sh::link_edict(l.server->sv, e, false);
  };
  int gone_before = 0;
  for (const int other : monsters_of(l, shot.kind)) {
    if (gone_before >= s.before || !shot.gib()) break;
    if (other == victim) continue;
    put(victim, l.server->sv.edicts[size_t(other)].origin);
    // The left and the right of the spot by turns, and shot there.
    const int pair = gone_before / 2;  // two a pair, one each side
    const float beside = (gone_before % 2 == 0 ? 1.f : -1.f) * (44 + 12 * float(pair));
    put(other,
        {at.x - (at.y - stand.y) / range * beside, at.y + (at.x - stand.x) / range * beside, at.z});
    const double turn = ge::core::libm::atan2(beside, range) * 180.0 / 3.14159265358979;
    cmd.angles.y = l.view.y = yaw + static_cast<float>(turn);
    for (int i = 0; i < 80; i++) {
      cmd.buttons = i == 4 ? sh::kButtonAttack : 0;
      drawn_tic();
    }
    put(victim, at);
    cmd.angles.y = l.view.y = yaw;
    gone_before++;
  }
  cmd.buttons = 0;
  for (int i = 0; i < 3 && drawn; i++) {
    hold();
    drawn_tic();
  }
  // The pieces of bodies seen: the game's own and those of bodies torn apart.
  const auto pieces_seen = [&] {
    int n = 0;
    for (const cl::Placed& p : fx.models)
      n += int(p.entity > 0 && p.modelindex > 0 && size_t(p.modelindex) < l.server->models.size() &&
               is_piece(l.server->models[size_t(p.modelindex)]));
    for (const cl::Fallen& b : cl::world_models(*drawn).fallen.bodies.bodies)
      for (int32_t p = 0; b.used && b.burst && p < b.corpse.parts; p++)
        n += int(b.corpse.island[size_t(p)] == p);
    return n;
  };
  const int seen_before = drawn ? pieces_seen() : 0;
  const sh::Vec3f body = at;
  ge::core::Vec3 look = cl::engine_point(at);
  const sh::Vec3f film_place = camera_place(l, s.cam, at, stand);
  double next_draw = t;
  int as_index = -1;  // the `--as` model's index; -1: not dead yet (or no `--as`)
  double as_since = 0;
  const int steps = static_cast<int>(s.seconds / tic);
  for (int i = 0; i < steps; i++) {
    me.origin = stand;
    me.velocity = {};
    if (i == 0) hold();
    // Another game's gun may take a moment to answer the trigger; one shot either way.
    cmd.buttons = i < (s.wear.empty() ? 1 : 12) ? sh::kButtonAttack : 0;
    // The body, or one still dying, shot apart where it lies: a quad shot down at it.
    if (shot.manner == Manner::apart && i == static_cast<int>(s.again / tic)) {
      const sh::Edict& lies = l.server->sv.edicts[size_t(victim)];
      const float down = stand.z + 22 - (lies.origin.z - 16);
      const float off =
          static_cast<float>(ge::core::hypot(lies.origin.x - stand.x, lies.origin.y - stand.y));
      cmd.angles.x = l.view.x =
          static_cast<float>(ge::core::libm::atan2(down, off) * 180.0 / 3.14159265358979);
      cl::set_field_named(l, 1, "super_damage_finished", cl::global_named(l, "time") + 1);
      cl::set_field_named(l, 1, "items", items + kItQuad);
      cmd.buttons = sh::kButtonAttack;
    }
    cl::listen_frame(l, cmd);
    t += tic;
    if (!s.as_model.empty() && as_index < 0 && cl::field_named(l, victim, "health") <= 0) {
      const auto& names = l.server->models;
      const auto it = std::find(names.begin(), names.end(), s.as_model);
      if (it != names.end()) {
        as_index = int(it - names.begin());
        as_since = t;
        cl::set_field_named(l, victim, "nextthink", 0);  // its own death frames stop
      }
    }
    if (as_index >= 0) {
      sh::Edict& v = l.server->sv.edicts[size_t(victim)];
      v.modelindex = as_index;
      cl::set_field_named(l, victim, "modelindex", float(as_index));
      const int step = std::min(10, int((t - as_since) * 10));
      cl::set_field_named(l, victim, "frame", float(s.as_frame + step));
      cl::set_field_named(l, victim, "nextthink", 0);
    }
    cl::frame_view(l, shown, 1, t, tic);
    cl::step_fx(l, shown, fx_state, t, tic, fx);
    Row r;
    r.t = (i + 1) * tic;
    r.frame = static_cast<int>(cl::field_named(l, victim, "frame"));
    r.model = model_of(l, victim);
    for (int e = sh::kMaxClients + 1; e < l.server->sv.num_edicts; e++) {
      if (!is_piece(model_of(l, e))) continue;
      const sh::Edict& p = l.server->sv.edicts[size_t(e)];
      r.pieces++;
      r.piece_top = std::max(r.piece_top, p.origin.z - body.z);
      r.piece_far =
          std::max(r.piece_far,
                   static_cast<float>(ge::core::hypot(p.origin.x - body.x, p.origin.y - body.y)));
    }
    for (const ge::render::Particle& p : fx.births) {
      r.all_specks++;
      r.specks += int(red(p));
    }
    shot.rows.push_back(r);
    // Drawn on the tic a body bursts too: the pieces torn are made there .
    const bool due = t >= next_draw;
    if (!drawn || (!due && fx.burst_now.empty())) continue;
    if (due) next_draw += 1.0 / 30;
    ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
    if (s.filmed) film_from(film_place, cl::world_models(*drawn).fallen.bodies, look, view);
    cl::draw_world(*s.device, *drawn, view, fx, nullptr, 1.0 / 30, {}, out.view);
    shot.seen = std::max(shot.seen, pieces_seen() - seen_before);
    shooters_edge::labs::note_fallen(cl::world_models(*drawn).fallen.bodies, shot.fallen);
    if (!due) continue;
    const ge::gpu::Image img = ge::gpu::read_now(*s.device, out);
    shot.film.push_back(gl::Picture{int(img.width), int(img.height), img.rgba});
  }
}

void report(gl::Lab& lab, const Shot& shot, const std::string& map) {
  const std::string id = shot.kind + "." + kMannerNames[int(shot.manner)];
  std::set<int> frames;
  int last_frame = -1, changes = 0, pieces = 0, specks = 0, all_specks = 0;
  float top = 0, far = 0;
  double settled = 0;
  for (const Row& r : shot.rows) {
    frames.insert(r.frame);
    if (last_frame >= 0 && r.frame != last_frame) {
      changes++;
      settled = r.t;
    }
    last_frame = r.frame;
    pieces = std::max(pieces, r.pieces);
    top = std::max(top, r.piece_top);
    far = std::max(far, r.piece_far);
    specks += r.specks;
    all_specks += r.all_specks;
  }
  lab.metric(id + ".frame-changes", changes, "count");
  lab.metric(id + ".last-change", settled, "s");
  lab.metric(id + ".pieces", pieces, "count");
  if ((shot.gib() || shot.manner == Manner::apart) && shot.seen >= 0)
    lab.metric(id + ".pieces-seen", shot.seen, "count");
  lab.metric(id + ".piece-top", top, "units");
  lab.metric(id + ".piece-far", far, "units");
  lab.metric(id + ".blood-specks", specks, "count");
  shooters_edge::labs::report_fallen(lab, id, shot.fallen);
  if (shot.manner == Manner::death)
    for (const std::string& b : shot.bones) lab.note(b);
  lab.metric(id + ".specks", all_specks, "count");
  gl::LabTable table{id + ": every tenth of a second after the shot",
                     {"t (s)", "frame", "model", "pieces", "top (u)", "far (u)", "red specks"},
                     {}};
  int specks_tenth = 0;
  for (size_t i = 0; i < shot.rows.size(); i++) {
    const Row& r = shot.rows[i];
    specks_tenth += r.specks;
    if ((i + 1) % 8 != 0 && i + 1 != shot.rows.size()) continue;
    table.rows.push_back({ge::core::num::to_fixed(r.t, 2), std::to_string(r.frame), r.model,
                          std::to_string(r.pieces), ge::core::num::to_fixed(r.piece_top, 0),
                          ge::core::num::to_fixed(r.piece_far, 0), std::to_string(specks_tenth)});
    specks_tenth = 0;
  }
  lab.table(table);

  gl::LineChart ch;
  ch.spikes = false;
  ch.frame = {(shot.kind + (shot.gib()                      ? " GIBBED (QUAD, DOUBLE SHOTGUN)"
                            : shot.manner == Manner::rocket ? " HIT BY A ROCKET"
                                                            : " SHOT DEAD")),
              map + ": the body's frame, its pieces' height and the blood thrown", "t (s)",
              "frame / units / specks"};
  gl::Trace fr{"body frame", {}, {}}, tp{"highest piece / 10 (units)", {}, {}},
      bl{"red specks this frame", {}, {}};
  for (const Row& r : shot.rows) {
    fr.x.push_back(r.t);
    fr.y.push_back(r.frame);
    tp.x.push_back(r.t);
    tp.y.push_back(r.piece_top / 10.0);
    bl.x.push_back(r.t);
    bl.y.push_back(r.specks);
  }
  ch.traces = {fr, tp, bl};
  lab.shot({id + ".chart",
            ch.frame.title,
            "Every server frame for the seconds after the shot: the frame the body shows, the "
            "highest of its flying pieces above where it stood (a tenth), and the red specks the "
            "window's effects threw that frame.",
            shot.gib() ? "the pieces rise and fall, specks all through their flight"
                       : "the frame climbing through the death frames and holding the last",
            {{"map", map}}},
           gl::to_picture(gl::line_chart(ch).plot));

  if (shot.film.empty()) return;
  std::vector<gl::Picture> sheet, gif;
  std::vector<std::string> names;
  const size_t n = shot.film.size();
  for (size_t k = 0; k < 8; k++) {
    const size_t i = std::min(n - 1, k * (n - 1) / 7 / 2 + (k >= 4 ? (k - 3) * (n - 1) / 8 : 0));
    sheet.push_back(gl::shrink(shot.film[i], 320));
    names.push_back(ge::core::num::to_fixed(double(i) / 30.0, 2) + " s");
  }
  for (const gl::Picture& p : shot.film) gif.push_back(gl::shrink(p, std::min(p.width, 960)));
  lab.shot(
      {id + ".sheet",
       id,
       (shot.gib()                      ? "The quad and the double shotgun at a " + shot.kind
        : shot.manner == Manner::rocket ? "One rocket at a " + shot.kind + " on 90 health"
                                        : "One shotgun shot at a " + shot.kind + " on 1 health") +
           ": the moments after the shot.",
       shot.gib() ? "the body gone in a burst of blood, its pieces flying with red trails"
                  : "the body falling through its death frames and lying",
       {{"map", map}}},
      es::sheet_of(sheet, names, 4), gl::Det::measured);
  lab.attach(id + ".gif", gl::encode_gif_frames(gif, 3), gl::Det::measured);
}

// `--blows`: one body's skin swings far from blow to blow (a body falling is chaotic), so
// the death is shot again from the next clear ways round the same monster and the skin's spread
// is reported: the worst stretch and the sink, mean and most over every blow (the first one too).
void report_blows(gl::Lab& lab, const Setup& s, const Shot& first, int blows) {
  std::vector<shooters_edge::labs::FallenNotes> skins{first.fallen};
  for (int way = 1; way < blows; way++) {
    Shot shot;
    shot.kind = first.kind;
    shot.way = way;
    shoot(lab, s, shot);
    if (shot.found) skins.push_back(shot.fallen);
  }
  double stretch_sum = 0, stretch_max = 0, sunk_sum = 0, sunk_max = 0;
  int n = 0;
  std::string each;
  for (const shooters_edge::labs::FallenNotes& k : skins) {
    if (k.body == 0) continue;
    n++;
    stretch_sum += k.stretch;
    stretch_max = std::max(stretch_max, k.stretch);
    sunk_sum += k.sunk;
    sunk_max = std::max(sunk_max, k.sunk);
    char buf[48];
    std::snprintf(buf, sizeof buf, " %.2fx/%.1fcm", k.stretch, k.sunk * 100);
    each += buf;
  }
  if (n == 0) return;
  const std::string id = first.kind + ".death.blows";
  lab.metric(id, n, "count", gl::Det::measured);
  lab.metric(id + ".skin-stretch-mean", stretch_sum / n, "x", gl::Det::measured);
  lab.metric(id + ".skin-stretch-max", stretch_max, "x", gl::Det::measured);
  lab.metric(id + ".skin-under-flesh-mean", sunk_sum / n, "m", gl::Det::measured);
  lab.metric(id + ".skin-under-flesh-max", sunk_max, "m", gl::Det::measured);
  lab.note(id + ": stretch/sink per blow:" + each);
}

void run(gl::Lab& lab) {
  const std::string folder = lab.arg("game");
  std::string error;
  Setup s;
  cl::SearchPath files;
  if (folder.empty()) {
    if (!fixture_files(files, error)) {
      lab.fail("se-deaths: the fixture halls: " + error, "Read the reason above. Skill: bsp.");
      return;
    }
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    s.base = base;
    s.game = game;
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail("se-deaths: " + error, "Pass --game=<base>/<game folder>. Skill: shooter.");
      return;
    }
  }
  ge::quakec::Progs progs;
  if (lab.arg("progs") == "pack") {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
    if (!ge::quakec::load_progs(bytes.data(), bytes.size(), progs, error,
                                ge::quakec::every_form())) {
      lab.fail("se-deaths: the pack's progs.dat: " + error,
               "Pass a game folder whose packs hold a progs.dat. Skill: quakec.");
      return;
    }
  } else {
    if (!shooters_edge::server::campaign_mod(progs, error)) {
      lab.fail("se-deaths: the campaign: " + error, "Fix the campaign's rules. Skill: quakec.");
      return;
    }
  }
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> pal = cl::find_file(files, "gfx/palette.lmp", store);
    s.palette.assign(pal.begin(), pal.end());
    std::vector<std::string> faults;
    cl::load_effects(files, s.book, faults);
    for (const std::string& f : faults) lab.note("particles: " + f);
  }
  s.files = &files;
  s.progs = &progs;
  s.map = folder.empty() ? "halls" : lab.arg("map");
  s.range = static_cast<float>(lab.arg_num("range"));
  s.wear = lab.arg("wear");
  s.remix = lab.arg("remix");
  s.run = static_cast<int>(lab.arg_num("run"));
  s.again = lab.arg_num("again");
  s.gib_gun = static_cast<int>(lab.arg_num("gun"));
  s.filmed = std::sscanf(lab.arg("cam").c_str(), "%f,%f,%f", &s.cam.x, &s.cam.y, &s.cam.z) == 3;
  s.before = static_cast<int>(lab.arg_num("before"));
  s.held = std::sscanf(lab.arg("victim-at").c_str(), "%f,%f,%f", &s.victim_at.x, &s.victim_at.y,
                       &s.victim_at.z) == 3;
  s.seconds = lab.arg_num("seconds");
  if (const std::string as = lab.arg("as"); !as.empty()) {
    const size_t at = as.find('@');
    s.as_model = as.substr(0, at);
    s.as_frame = at == std::string::npos ? 0 : std::atoi(as.c_str() + at + 1);
  }
  if (const auto size = lab.arg_nums("size"); size.size() == 2 && size[0] >= 64 && size[1] >= 64) {
    s.w = static_cast<uint32_t>(size[0]);
    s.h = static_cast<uint32_t>(size[1]);
  }
  std::unique_ptr<ge::gpu::Device> device;
  if (!folder.empty()) {
    device = ge::gpu::create_device({.label = "se-deaths", .validation = 1});
    if (!device) lab.note("no GPU device: no pictures (install Mesa's Vulkan drivers; skill: gpu)");
    s.device = device.get();
    ge::console::Console con;
    shooters_edge::look::add_picture_cvars(con, s.look);
    con.execute(lab.arg("cvars"));
    con.execute(lab.cvars());
  }
  std::vector<std::string> kinds;
  const std::string list = folder.empty() ? "soldier" : lab.arg("kinds");
  for (size_t a = 0; a < list.size();) {
    const size_t b = std::min(list.find(',', a), list.size());
    if (b > a) kinds.push_back(list.substr(a, b - a));
    a = b + 1;
  }
  const int blows = std::max(1, static_cast<int>(lab.arg_num("blows")));
  for (const std::string& kind : kinds)
    for (const Manner manner : {Manner::death, Manner::rocket, Manner::gib, Manner::apart}) {
      if (("," + lab.arg("manners") + ",")
              .find("," + std::string(kMannerNames[int(manner)]) + ",") == std::string::npos)
        continue;
      Shot shot;
      shot.kind = kind;
      shot.manner = manner;
      shoot(lab, s, shot);
      if (shot.found) report(lab, shot, s.map);
      if (manner == Manner::death && shot.found && blows > 1) report_blows(lab, s, shot, blows);
    }
}

const gl::LabSpec kSpec{
    "se-deaths",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "the campaign's monsters' deaths (games/shooters_edge/games/q1/server/rules_campaign_ai.cpp, "
    "monster_die) "
    "and "
    "their gibs and blood as the window draws them (client/effects/world_fx.hpp, world_models.hpp)",
    "shooter",
    "Do monsters die as Quake's do? Each kind shot dead (its death frames) and gibbed "
    "by the quad and the double shotgun (its pieces, their blood trails, the blood), on a real "
    "map, filmed from the player's eyes.",
    {
        {"game", "", "a game folder (<base>/<folder>); empty: the fixture halls and one soldier"},
        {"map", "e1m1", "with --game: the map"},
        {"progs", "", "pack: the packs' own progs.dat; else our campaign program"},
        {"kinds", "soldier,dog", "with --game: the monsters by model name (soldier, dog, ogre...)"},
        {"range", "192", "units from the monster the player stands"},
        {"wear", "", "the game whose weapons the player fires (q2, q3: cr_items); empty: Quake's"},
        {"gun", "3", "the weapon key of the gibbing's shot (2: the single-barrelled shotgun)"},
        {"before", "0", "how many more of its kind are gibbed on the spot, one by one, before it"},
        {"victim-at", "",
         "with --game: x,y,z (map units) the first monster of each kind is held at until the shot, "
         "so its body falls from there (over a pool: the splash a body makes)"},
        {"remix", "",
         "with --game: a Quake II install whose monsters stand in the map (cr_monsters q2), "
         "--kinds "
         "by their folders (soldier, infantry)"},
        {"run", "0", "1: the first of its deaths alone; 0: whichever the game draws"},
        {"again", "1", "seconds after the kill a body is shot apart (--manners=apart)"},
        {"manners", "death,gib",
         "death (one shot), rocket, gib (quad, double shotgun), apart (killed, then the body "
         "shot)"},
        {"cam", "",
         "with --game: side,up,back units from the body the film is taken from; empty: the "
         "player's "
         "eyes"},
        {"seconds", "2.5", "seconds read (and filmed) after the shot"},
        {"blows", "1",
         "with v_ragdoll: each death shot again from this many sides in all, the skin's worst "
         "stretch and sink reported as mean and most (one body's numbers swing by blow)"},
        {"as", "",
         "<model>@<frame>: the victim, once dead, drawn as that model from that frame on (a player "
         "model's death)"},
        {"size", "480,300", "with --game: the film's width and height in pixels"},
        {"cvars", "", "with --game: picture cvars (vid_classic ...)"},
    },
    "--seconds=1.5",
    run,
};
GE_LAB(kSpec);

}  // namespace
