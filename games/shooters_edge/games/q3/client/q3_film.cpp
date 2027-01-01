// WHO CAN BE IN A FILM MADE IN QUAKE III ARENA (client/movie/film_cast.hpp): every player figure
// in its files, by its folder's name, the weapons, and what the game shows at a place. Its figures
// are three models whose clips are listed in a table beside them (defs/q3_figure.hpp), and its
// pictures are drawn off a scene of its own (q3_scene.hpp), so it reads the figures and puts the
// film's scene into the frame itself.
//
// ge:summary Quake III Arena's figures, weapons and effects for films, put into its own scene
// ge:keywords q3 film cast q3_film_cast movie figures legs torso clips gesture put-scene
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/figure_parts.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/figures/moved_body.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/client/q3_film.hpp"
#include "shooters_edge/games/q3/client/q3_front_faces.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {
namespace {
namespace gc = ge::classic;
using ge::shooter::Vec3f;

// The clips by the names a film calls them, in the table's own order.
constexpr std::string_view kClips[] = {
    "death1",    "dead1",       "death2",        "dead2", "death3",   "dead3",  "gesture",
    "attack",    "attack2",     "drop",          "raise", "stand",    "stand2", "crwalk",
    "walk",      "run",         "back",          "swim",  "jump",     "land",   "jump_back",
    "land_back", "idle",        "idle_crouched", "turn",  "get_flag", "guard",  "patrol",
    "follow_me", "affirmative", "negative"};
static_assert(std::size(kClips) == size_t(gc::kQ3AnimFileCount));

constexpr int kFirstBody = 512;           // the entity numbers the film's own figures take
constexpr double kBurstNewS = 0.1;        // a burst come to later than this has thrown its blood
constexpr int kLiesFlat = 255;            // a direction byte that names no wall
constexpr float kWalk = 150, kRun = 320;  // units a second

struct Weapon {
  std::string_view name;
  int32_t number;
};
constexpr Weapon kWeapons[] = {
    {"gauntlet", gc::kQ3Gauntlet},
    {"machinegun", gc::kQ3Machinegun},
    {"shotgun", gc::kQ3Shotgun},
    {"grenadelauncher", gc::kQ3GrenadeLauncher},
    {"rocketlauncher", gc::kQ3RocketLauncher},
    {"lightning", gc::kQ3LightningGun},
    {"railgun", gc::kQ3Railgun},
    {"plasmagun", gc::kQ3PlasmaGun},
    {"bfg", gc::kQ3Bfg},
};

int32_t weapon_of(const FilmShot* shot) {
  if (shot == nullptr) return gc::kQ3WeaponNone;
  const auto it = std::ranges::find(kWeapons, std::string_view(shot->name), &Weapon::name);
  return it != std::end(kWeapons) ? it->number : int32_t{gc::kQ3WeaponNone};
}

void read(const gc::content::SearchPath& files, std::vector<FilmFigure>& figures,
          std::vector<std::vector<FilmClip>>& clips) {
  for (const std::string& name : gc::content::folders_in(files, "models/players/")) {
    gc::Q3AnimTable table;
    std::string why;
    if (!gc::content::open_q3_anim_table(files, name, table, why)) continue;
    std::vector<FilmClip> own;
    for (size_t i = 0; i < std::size(kClips); i++) {
      const gc::Q3Clip& c = table.clips[i];
      own.push_back({.name = std::string(kClips[i]),
                     .first = c.first,
                     .count = std::max(1, c.count),
                     .seconds = std::max(0.05, c.count * c.frame_ms / 1000.0),
                     .loops = c.repeat > 0});
    }
    clips.push_back(std::move(own));
    figures.push_back({.name = name,
                       .model = "models/players/" + name + "/lower.md3",
                       .player = true,
                       .walk = kWalk,
                       .run = kRun,
                       .eyes = 26,
                       .idle = "idle",
                       .holds = "machinegun",
                       .arms_hang = true,
                       .upper_free = true,
                       .limp = true,
                       .gibs = true,
                       .face = q3_front_face("models/players/" + name + "/head.md3") != nullptr,
                       .torn = "player/gibsplt1.wav"});
  }
}

// The same figures for another game's window: each baked into one model (q3_open_guest), its runs
// whole-body clips.
void lend(const gc::content::SearchPath& files, std::vector<FilmFigure>& figures,
          std::vector<std::vector<FilmClip>>& clips) {
  for (const std::string& name : gc::content::folders_in(files, "models/players/")) {
    gc::Q3AnimTable table;
    std::string why;
    if (!gc::content::open_q3_anim_table(files, name, table, why)) continue;
    std::vector<FilmClip> own;
    for (const gc::FilmRun& r : gc::figure_runs(table))
      own.push_back({.name = r.name,
                     .first = r.first,
                     .count = r.count,
                     .seconds = r.seconds,
                     .loops = r.loops});
    clips.push_back(std::move(own));
    figures.push_back({.name = name,
                       .model = "models/players/" + name + "/lower.md3",
                       .player = true,
                       .walk = kWalk,
                       .run = kRun,
                       .eyes = 26,
                       .idle = "stand",
                       .holds = "machinegun",
                       .arms_hang = true,
                       .torn = "player/gibsplt1.wav"});
  }
}

// The colour numbers of `colours` ("5 3": his first and his second).
void colours_of(const std::string& colours, int32_t& first, int32_t& second) {
  if (colours.empty()) return;
  char* rest = nullptr;
  first = int32_t(std::strtol(colours.c_str(), &rest, 10)) & 7;
  second = rest != nullptr && *rest != '\0' ? std::atoi(rest) & 7 : first;
}

Q3SceneFigure figure(const FilmBody& b, bool own, int32_t now) {
  Q3SceneFigure f;
  f.entity = b.slot;
  f.client = b.slot;
  f.origin = b.origin;
  f.pose.view = {-b.look_pitch, b.look_yaw, 0};
  f.pose.velocity = {b.velocity.x, b.velocity.y, b.velocity.z};
  f.pose.now_ms = now;
  f.weapon = weapon_of(b.held);
  const bool fist = f.weapon == gc::kQ3Gauntlet;
  f.death = b.death;
  f.moved = b.moved;
  if (b.death.told()) f.weapon = gc::kQ3WeaponNone;  // let go of
  int32_t legs = b.legs >= 0 ? b.legs : int32_t{gc::kQ3LegsIdle};
  int32_t torso = b.upper;
  if (torso >= 0 && torso <= gc::kQ3AnimDead3) {  // a death is the whole body's
    legs = torso;
    f.pose.dead = true;
    f.weapon = gc::kQ3WeaponNone;
  } else if (torso < gc::kQ3TorsoGesture ||
             (torso >= gc::kQ3LegsWalkCrouched && torso <= gc::kQ3LegsTurn)) {
    // The legs' own clip, so the body does nothing of its own: it holds its weapon, or fires it.
    // One the film carries (a jump, a lift) walks no way of its own, so it takes the clip too.
    if (torso >= gc::kQ3LegsWalkCrouched && (!b.moving || legs == gc::kQ3LegsIdle)) legs = torso;
    constexpr double kAttackS = 0.4;
    const bool fires = b.fired_s >= 0 && b.fired_s < kAttackS;
    // With nothing in his hands he stands the same and his arms are let down (`arms_hang`).
    torso = fires && f.weapon != gc::kQ3WeaponNone
                ? (fist ? gc::kQ3TorsoAttack2 : gc::kQ3TorsoAttack)
                : (fist ? gc::kQ3TorsoStand2 : gc::kQ3TorsoStand);
    if (fires && b.fires % 2 != 0) torso |= gc::kQ3AnimToggle;
  }
  f.pose.legs_anim = legs, f.pose.torso_anim = torso;
  if (b.fired_s >= 0 && f.weapon != gc::kQ3WeaponNone) {
    f.fired_ms = f.flash_ms = int32_t(b.fired_s * 1000);
    f.shot_stamp = now - f.fired_ms;
    f.firing = f.weapon == gc::kQ3LightningGun && b.fired_s < 0.4;
  }
  if (own) {
    constexpr double kStrideRate = 0.4;  // of the stride's 256 steps, a millisecond
    f.own = true;
    f.bob_cycle = b.moving ? static_cast<int32_t>(now * kStrideRate) & 255 : 0;
  }
  int32_t first = 7, second = 7;
  colours_of(b.colours, first, second);
  for (size_t c = 0; c < 3; c++) f.glow[c] = uint8_t((first >> c & 1) * 255);
  return f;
}

// What `shown` leaves where it lands, as the game's own event of it.
void landing(const FilmShown& shown, const FilmScene& film, int32_t now,
             std::vector<Q3LiveEffect>& live) {
  const double since = shown.age_s - shown.flight_s;
  if (since < 0) return;
  const int32_t born = now - int32_t(since * 1000);
  Q3EffectAsk ask;
  ask.at = shown.to, ask.far = shown.from;
  ask.parm = kLiesFlat;
  const size_t had = live.size();
  if (shown.shot != nullptr) {
    ask.weapon = weapon_of(shown.shot);
    for (const FilmBody& b : film.bodies)
      if (b.id == shown.by) {
        ask.client = b.slot;
        colours_of(b.colours, ask.colour, ask.colour2);
      }
    ask.other = ask.client;
    switch (ask.weapon) {
      case gc::kQ3Machinegun:
        ask.event = gc::kQ3EvBulletHitWall;
        ask.has_muzzle = true, ask.muzzle = shown.from;
        break;
      case gc::kQ3Shotgun:
        ask.event = gc::kQ3EvShotgun;
        ask.at = shown.from, ask.far = shown.to;
        ask.parm = shown.id & 255;
        break;
      case gc::kQ3Railgun:
        ask.event = gc::kQ3EvRailTrail;
        break;
      case gc::kQ3GrenadeLauncher:
      case gc::kQ3RocketLauncher:
      case gc::kQ3PlasmaGun:
      case gc::kQ3Bfg:
        ask.event = gc::kQ3EvMissileMiss;
        break;
      default:
        return;
    }
  } else if (shown.effect != nullptr && shown.flight_s <= 0) {
    ask.event = shown.effect->shows.code;
    ask.weapon = shown.effect->shows.count;
  }
  q3_effects_start(ask, born, live);
  for (size_t i = had; i < live.size(); i++) live[i].listed = !shown.landed_new;
}

void put(const FilmScene& film, DemoState& s) {
  const Q3DemoView* const was = q3_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<Q3DemoView>(*was);
  Q3Scene& scene = view->scene;
  scene.figures.clear(), scene.shots.clear(), scene.effects.clear(), scene.lines.clear();
  scene.returning.clear();
  if (film.bare)
    scene.items.clear(), scene.props.clear(), scene.bases.clear(), scene.beams.clear(),
        scene.lights.clear();
  // The lights the level's own things carry stay; the film's are given anew.
  scene.time_ms += int32_t(film.t * 1000);
  view->server_time = scene.time_ms;
  for (size_t k = 0; k < s.figure_keys.size(); k++) s.names[k].clear(), s.figure_keys[k].clear();
  for (const FilmBody& b : film.bodies) {
    if (b.figure == nullptr && b.model > 0)
      scene.props.push_back({.entity = kFirstBody + b.id,
                             .model = b.model,
                             .origin = b.origin,
                             .angles = {0, b.yaw, 0}});
    if (size_t(b.slot) >= s.figure_keys.size() || b.figure == nullptr) continue;
    const size_t k = size_t(b.slot);
    gc::content::Q3FigureAsk ask;
    ask.model = b.figure->name;
    if (!b.skin.empty()) ask.skin = ask.head_skin = b.skin;
    s.names[k] = b.name;
    s.figures[k] = ask.model, s.skins[k] = ask.skin;
    s.figure_keys[k] = gc::content::q3_figure_key(ask);
    scene.figures.push_back(figure(b, b.id == film.eyes, scene.time_ms));
  }
  std::vector<Q3LiveEffect> live;
  for (const FilmBody& b : film.bodies) {  // the blood of whoever is blown apart
    if (!b.death.told() || !b.death.gibbed || b.figure == nullptr) continue;
    Q3EffectAsk ask;
    ask.event = gc::kQ3EvGibPlayer;
    ask.at = b.origin;
    const size_t had = live.size();
    q3_effects_start(ask, scene.time_ms - int32_t(b.death.since_s * 1000), live);
    for (size_t i = had; i < live.size(); i++) live[i].listed = b.death.since_s > kBurstNewS;
  }
  for (const FilmShown& w : film.shown) {
    if (w.age_s >= 0 && w.age_s < w.flight_s) {
      const Vec3f way = w.vel;
      const float flat = std::hypot(way.x, way.y);
      constexpr float kDegrees = 57.29577951f;
      scene.shots.push_back(
          {.entity = kFirstBody + w.id,
           .weapon = w.shot != nullptr ? weapon_of(w.shot) : w.effect->shows.count,
           .origin = w.at,
           .angles = {-std::atan2(way.z, flat) * kDegrees, std::atan2(way.y, way.x) * kDegrees, 0},
           .velocity = way,
           .launch = way});
    }
    landing(w, film, scene.time_ms, live);
  }
  q3_effects_show(live, scene.time_ms, scene);
  q3_scene_lines(scene);
  s.module_view = std::move(view);
}

void outside(DemoState& s) {
  const Q3DemoView* const was = q3_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<Q3DemoView>(*was);
  for (Q3SceneFigure& f : view->scene.figures) f.own = false;
  s.module_view = std::move(view);
}

void face(DemoState& s, int slot, const sh::Vec3f& look) {
  const Q3DemoView* const was = q3_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<Q3DemoView>(*was);
  for (Q3SceneFigure& f : view->scene.figures) {
    const int32_t legs = f.pose.legs_anim & ~gc::kQ3AnimToggle;
    const bool fallen = f.pose.dead || (legs >= gc::kQ3AnimDeath1 && legs <= gc::kQ3AnimDead3);
    if (f.client == slot && f.entity == slot && !fallen)
      f.pose.view = {look.x, look.y, f.pose.view[2]};
  }
  view->scene.lines.clear();  // a bolt leaves where he now looks
  q3_scene_lines(view->scene);
  s.module_view = std::move(view);
}

// A player of the recording whose face or limbs the film moves.
void move(DemoState& s, int slot, const std::shared_ptr<const MovedBody>& moved) {
  const Q3DemoView* const was = q3_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<Q3DemoView>(*was);
  for (Q3SceneFigure& f : view->scene.figures)
    if (f.client == slot && f.entity == slot) f.moved = moved;
  s.module_view = std::move(view);
}

// A figure's parts posed as the drawer poses them, by a memory of the trace's own.
struct Told {
  struct Figure {
    gc::Q3FigureMemory memory;
    int32_t at_ms = 0;
    bool jump_mark = false;
    int32_t legs = 0, torso = 0;  // the clips their frames are of
  };
  std::map<int32_t, Figure> figures;
  std::map<std::string, gc::Q3AnimTable> tables;
};

// The clip `frame` is of: the one that plays, once the last frame of the one before has shown.
std::string clip_name(const gc::Q3AnimTable& table, int32_t anim, int32_t frame, int32_t& of) {
  const auto n = size_t(anim & ~gc::kQ3AnimToggle);
  if (n < table.clips.size() && frame >= table.clips[n].first &&
      frame < table.clips[n].first + table.clips[n].count)
    of = int32_t(n);
  return size_t(of) < std::size(kClips) ? std::string(kClips[size_t(of)]) : "";
}

FilmPart part(const Q3SceneFigure& f, const std::string& who, const std::string& figure,
              const char* piece, const char* file, const gc::Q3Axes& axes) {
  constexpr float kDegrees = 57.29577951f;
  FilmPart p;
  p.name = who + " " + piece;
  p.model = "models/players/" + figure + "/" + file;
  p.origin = f.origin;
  const auto& ahead = axes[0];
  p.angles = {-std::asin(std::clamp(ahead[2], -1.0f, 1.0f)) * kDegrees,
              std::atan2(ahead[1], ahead[0]) * kDegrees, 0};
  return p;
}

void tell(const DemoState& s, const gc::content::SearchPath& files, std::shared_ptr<void>& memory,
          std::vector<FilmPart>& out) {
  const Q3DemoView* const view = q3_demo_view(s);
  if (view == nullptr) return;
  if (memory == nullptr) memory = std::make_shared<Told>();
  Told& told = *static_cast<Told*>(memory.get());
  const int32_t now = view->scene.time_ms;
  for (const Q3SceneFigure& f : view->scene.figures) {
    const auto k = size_t(f.client);
    std::string figure = k < s.figures.size() ? s.figures[k] : "";
    figure = figure.substr(0, figure.find('/'));
    if (figure.empty()) figure = "sarge";
    const auto [table, unread] = told.tables.try_emplace(figure);
    std::string why;
    if (unread) gc::content::open_q3_anim_table(files, figure, table->second, why);
    const auto [was, fresh] = told.figures.try_emplace(f.entity);
    gc::Q3FigureInput in = f.pose;
    in.now_ms = now;
    in.frame_ms = fresh ? 0 : std::max(0, now - was->second.at_ms);
    // One that is new to the picture starts as the drawer starts it.
    const bool moved = fresh || was->second.jump_mark != f.jump_mark;
    if (fresh) {
      gc::Q3FigureMemory& memory_of = was->second.memory;
      memory_of = {};
      gc::q3_reset_part(table->second, memory_of.legs, in.legs_anim, now);
      gc::q3_reset_part(table->second, memory_of.torso, in.torso_anim, now);
      memory_of.legs_yaw.angle = memory_of.torso_yaw.angle = in.view[1];
      memory_of.torso_pitch.angle = in.view[0];
    }
    const gc::Q3FigurePose pose = gc::q3_pose_figure(table->second, in, was->second.memory);
    const std::string said = player_name(s.names, f.client);
    // A body left behind keeps its player's look under a number of its own.
    const std::string who = f.entity == f.client
                                ? "player " + std::to_string(f.client + 1) + " " + said
                                : "body " + std::to_string(f.entity) + " of " + said;
    FilmPart legs = part(f, who, figure, "legs", "lower.md3", pose.legs);
    legs.animation = clip_name(table->second, in.legs_anim, pose.legs_frame, was->second.legs);
    legs.frame = pose.legs_frame, legs.last_frame = pose.legs_before;
    legs.mix = double(pose.legs_back), legs.moved = moved;
    legs.carried = f.death.told();  // thrown: no feet on the ground
    FilmPart torso = part(f, who, figure, "torso", "upper.md3", pose.torso);
    torso.animation = clip_name(table->second, in.torso_anim, pose.torso_frame, was->second.torso);
    torso.frame = pose.torso_frame, torso.last_frame = pose.torso_before;
    torso.mix = double(pose.torso_back), torso.moved = moved;
    torso.carried = true;
    out.push_back(std::move(legs)), out.push_back(std::move(torso));
    was->second.at_ms = now, was->second.jump_mark = f.jump_mark;
  }
  for (const Q3SceneShot& shot : view->scene.shots)
    out.push_back({.name = "#" + std::to_string(shot.entity) + " shot",
                   .origin = shot.origin,
                   .angles = shot.angles});
}

FilmEffect effect(const char* name, double seconds, int32_t event, int32_t weapon,
                  const char* sound) {
  FilmEffect e;
  e.name = name, e.seconds = seconds, e.sound = sound;
  e.shows.code = event, e.shows.count = weapon;
  return e;
}

// What flies to where the film sends it, drawn as `weapon` throws it; it lands without a word.
FilmEffect missile(const char* name, float speed, int32_t weapon) {
  FilmEffect e;
  e.name = name, e.speed = speed, e.shows.count = weapon;
  return e;
}

// `flies`: what another game's window draws of it in the air; its own draws the missile itself.
FilmShot shot(const char* name, float speed, const char* sound, const char* lands,
              const char* flies = "") {
  FilmShot s;
  s.name = name, s.speed = speed, s.sound = sound, s.lands_sound = lands;
  s.missile = flies;
  s.carried = gc::q3_items()[size_t(gc::q3_find_item(gc::kQ3ItemWeapon, weapon_of(&s)))].models[0];
  s.lands.kind = *flies != 0 ? DemoEffectKind::explosion : DemoEffectKind::gunshot;
  s.lands.count = 1;
  return s;
}

}  // namespace

bool q3_open_guest(const gc::content::SearchPath& files, const GuestLook& look,
                   const std::string& file, gc::content::OpenedModel& out, std::string& error) {
  constexpr std::string_view kPlayers = "models/players/";
  if (!file.starts_with(kPlayers)) return gc::content::open_model(files, file, out, error);
  const gc::content::MaterialSet materials = gc::content::open_materials(files);
  return gc::figure_parts(
      files,
      gc::FigureBake{.model = file.substr(kPlayers.size(), file.rfind('/') - kPlayers.size()),
                     .skin = look.skin,
                     .weapon = look.held,
                     .film = true},
      out, error, &materials.book);
}

void q3_film_cast(FilmCast& cast) {
  cast.read = &read;
  cast.put = &put;
  cast.lend = &lend;
  cast.outside = &outside;
  cast.face = &face;
  cast.moved = &move;
  cast.tell = &tell;
  constexpr const char* kBlast = "weapons/rocket/rocklx1a.wav";
  constexpr const char* kFizz = "weapons/plasma/plasmx1a.wav";
  cast.shots = {
      shot("gauntlet", 0, "weapons/melee/fstatck.wav", nullptr),
      shot("machinegun", 0, "weapons/machinegun/machgf1b.wav", nullptr),
      shot("shotgun", 0, "weapons/shotgun/sshotf1b.wav", nullptr),
      shot("grenadelauncher", 700, "weapons/grenade/grenlf1a.wav", kBlast,
           "models/ammo/grenade1.md3"),
      shot("rocketlauncher", 900, "weapons/rocket/rocklf1a.wav", kBlast,
           "models/ammo/rocket/rocket.md3"),
      shot("lightning", 0, "weapons/lightning/lg_fire.wav", nullptr),
      shot("railgun", 0, "weapons/railgun/railgf1a.wav", kFizz),
      shot("plasmagun", 2000, "weapons/plasma/hyprbf1a.wav", kFizz),
      shot("bfg", 2000, "weapons/bfg/bfg_fire.wav", kBlast, "models/weaphits/bfg.md3"),
  };
  cast.effects = {
      missile("rocket", 900, gc::kQ3RocketLauncher),
      missile("grenade", 700, gc::kQ3GrenadeLauncher),
      effect("explosion", 1, gc::kQ3EvMissileMiss, gc::kQ3RocketLauncher, kBlast),
      effect("plasma", 0.6, gc::kQ3EvMissileMiss, gc::kQ3PlasmaGun, kFizz),
      effect("bfg", 0.6, gc::kQ3EvMissileMiss, gc::kQ3Bfg, kBlast),
      effect("blood", 0.5, gc::kQ3EvBulletHitFlesh, 0, nullptr),
      effect("gibs", 5, gc::kQ3EvGibPlayer, 0, "player/gibsplt1.wav"),
      effect("teleport", 0.5, gc::kQ3EvPlayerTeleportIn, 0, "world/telein.wav"),
      effect("teleport_out", 0.5, gc::kQ3EvPlayerTeleportOut, 0, "world/teleout.wav"),
  };
}

}  // namespace shooters_edge::client
