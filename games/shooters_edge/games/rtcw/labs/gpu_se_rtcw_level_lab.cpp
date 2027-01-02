// LAB `se-rtcw-level`: A LEVEL AS IT IS PLAYED, DRAWN BY THE WINDOW'S OWN WORLD FRAME. The game's
// rules run the map (the campaign with its characters, or a match with bots a side) for a while;
// then the frame is taken from the player's eye and from before a few of the bodies about, with
// everything the server tells drawn: characters and players by their clips and with what they
// hold, items and guns where they lie, doors where they stand, shots in the air. Both looks.
//
// It answers whether a served level's things reach the picture: each kind the scene holds is
// counted, and each view names the body it stands before and where the eye is (`--angles` and
// `setpos` of the reference take the same numbers).
//
// It needs the player's own packs (`--content`, the folder holding main/); without them it notes
// so and draws nothing.
//
// ge:summary Lab: a served Return to Castle Wolfenstein level with its characters, both looks
// ge:keywords lab se-rtcw-level rtcw rtcw_scene characters figures items doors bots served-level
// ge:keywords world-draw picture escape1 village1 mp_beach
// ge:skill render shooter classic labs

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "bsp/trace.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "gen3/botmap.hpp"
#include "gen3/space.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_fallen.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_view_fog.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_map.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_night.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_zoom.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve_level.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_furniture.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_lights.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_worn_shots.hpp"
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "ui/draw.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace content = ge::classic::content;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace lm = ge::classic::labs;
namespace ls = ge::lab::liquid_scene;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;
using gl::Det;

constexpr float kStandingEye = 40;  // the game's standing eye over the player's origin
constexpr int32_t kStepMs = 50, kStartMs = 1000;
constexpr int32_t kLongestStart = 10000;  // a level that has not begun by then never will
constexpr int32_t kFlownMs = 500;         // how long a missile sent off has flown in the picture
constexpr size_t kLeadIn = 36;            // scenes played before the picture's: clips and fire

// Whether `e` is as near `spot` ("x y z ...") as a picture from there shows; true for no spot.
bool near_spot(const sv::RtcwEnt& e, const std::string& spot) {
  constexpr float kNear = 400;
  std::istringstream words(spot);
  sh::Vec3f at{};
  if (!(words >> at.x >> at.y >> at.z)) return true;
  return sh::length((e.r.absmin + e.r.absmax) * 0.5f - at) < kNear;
}

// A level being played, and what was seen of it last.
// What the last frames kept say that the game did not: client `firing` holds `weapon` and fires it,
// client `burning` is alight, `calling` calls its spirits, `carrying` has the other side's
// documents, `charged`, a loper, is about to let go and `fallen` is dead. The player `stands` at
// the spot, unhurt, when asked.
struct Staged {
  std::string used;       // fired by name as the level begins, a comma between
  std::string broken;     // the fittings of this class are shot to bits a while before the picture
  int32_t broken_ms = 0;  // that while
  std::string spot;       // those near it, when a spot is named
  int firing = 0, burning = 0, calling = 0;
  bool stands = false;
  int32_t weapon = 0;
  size_t lead_in = kLeadIn;
  bool signs = false;  // over everyone's head, each its own
  int carrying = 0, charged = 0;
  std::string wear;      // whose weapons the players' fire as
  std::string monsters;  // whose monsters stand for the campaign's enemies
  int fallen = 0;
  const shooters_edge::net::RtcwServeLevel* other = nullptr;  // another game's map, as it is played
  const std::vector<uint8_t>* file = nullptr;                 // and as its own game ships it
};

struct Level {
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules;
  std::unique_ptr<sv::RtcwMatchBots> bots;
  cl::RtcwSceneBook book;
  std::unique_ptr<cl::RtcwTagModels> tags;
  std::vector<cl::RtcwScene> scenes;  // the last `kept` server frames, oldest first
  size_t kept = kLeadIn, lead_in = kLeadIn;
  int32_t called_ms = -1;    // when `calling` was first told
  gc::RtcwSceneWatch watch;  // the campaign's scripted cameras
  shooters_edge::labs::RtcwLabWatched seen;
  bool in_scene = false;  // the last frame is seen through one
  Staged staged;
  std::string fault;
  int shooter = -1;                     // who fired on the last frame
  int thrower = -1;                     // who was made to send a missile off
  sh::Vec3f sent{};                     // from here
  std::optional<cl::RtcwSceneHit> hit;  // what was waited for
};

// Whether `weapon` fires rounds, rather than something that flies and bursts.
bool fires_rounds(gc::RtcwRelease release, int32_t weapon) {
  return release == gc::RtcwRelease::kMulti ? gc::rtcw_mp_gun(weapon) != nullptr
                                            : gc::rtcw_sp_gun(weapon) != nullptr;
}

// `slot` fires eight rounds of `weapon` at once.
void fire_burst(sv::RtcwGameRules& r, int slot, int32_t weapon) {
  constexpr int32_t kAtOnce = 4, kTimes = 2;
  const int32_t shot = gc::kRtcwSpEventFire + (r.game.single() ? 0 : 1);
  for (int32_t n = 0; n < kTimes; ++n) {
    gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    const auto events = std::to_array(ps.events);
    const int32_t held = std::exchange(ps.weapon, weapon), told = ps.event_sequence;
    for (auto& event : ps.events) event = shot;
    ps.event_sequence += kAtOnce;
    sv::rtcw_fire_events(r, slot, told);
    std::ranges::copy(events, ps.events);
    ps.event_sequence = told, ps.weapon = held;
  }
}

// Another body that is shot at (a client; 0: none), and how far below level, degrees.
struct Aim {
  int body = 0;
  float pitch = 8;
};

// Stands the first of the level before another living body, in the clear, and has it look there:
// the first such body from client `aim.body` on.
bool face_a_body(Level& level, Aim aim) {
  constexpr float kNear = 110;
  sv::RtcwGameRules& r = *level.rules;
  auto& clients = r.game.clients;
  const auto alive = [&](int slot) {
    return sv::rtcw_is_body(r, slot) && clients[size_t(slot)].stats[0] > 0;
  };
  for (int slot = aim.body; slot < int(clients.size()); ++slot) {
    if (!alive(slot) || !alive(0)) continue;
    const gc::RtcwPlayerState& to = clients[size_t(slot)];
    const sh::Vec3f at{to.origin[0], to.origin[1], to.origin[2]};
    for (int turn = 0; turn < 8; ++turn) {
      const double way = double(turn) * 0.7853981633974483;
      const sh::Vec3f from =
          at +
          sh::Vec3f{float(ge::core::libm::cos(way)), float(ge::core::libm::sin(way)), 0} * kNear;
      const auto clear = g3::space_trace(r.space, r.game.ents.data(), at, {-15, -15, -10},
                                         {15, 15, 32}, from, slot, gc::rtcw_mask_shot(true));
      if (clear.fraction < 1) continue;
      gc::RtcwPlayerState& ps = clients[0];
      ps.origin[0] = from.x, ps.origin[1] = from.y, ps.origin[2] = from.z;
      sv::rtcw_turn_view(r, 0, {aim.pitch, float(way * 57.29577951308232 + 180), 0});
      sv::rtcw_show_player(r, 0, false);
      level.thrower = 0;
      level.sent = {from.x, from.y, from.z + kStandingEye};
      return true;
    }
  }
  return false;
}

// The living body with the most room before it sends off what `weapon` launches or throws, or
// fires a burst of its rounds.
void launch(Level& level, int32_t weapon, Aim aim) {
  constexpr float kRoom = 1500;
  sv::RtcwGameRules& r = *level.rules;
  float most = -1;
  const bool faced = aim.body > 0 && face_a_body(level, aim);
  for (int slot = 0; !faced && slot < int(r.game.clients.size()); ++slot) {
    const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    if (!sv::rtcw_is_body(r, slot) || ps.stats[0] <= 0) continue;
    if (!level.bots && slot != 0) continue;
    const sh::Vec3f eye{ps.origin[0], ps.origin[1], ps.origin[2] + kStandingEye};
    const sh::ViewAxes look =
        sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
    const float free = g3::space_trace(r.space, r.game.ents.data(), eye, {}, {},
                                       eye + look.forward * kRoom, slot, gc::rtcw_mask_shot(true))
                           .fraction;
    if (free <= most) continue;
    most = free;
    level.thrower = slot;
    level.sent = eye;
  }
  if (level.thrower < 0) return;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(level.thrower)];
  if (!r.set.wear.empty()) {
    const int32_t held = std::exchange(ps.weapon, weapon);
    sv::rtcw_worn_fire(r, level.thrower);
    ps.weapon = held;
    return;
  }
  if (fires_rounds(r.set.release, weapon)) return fire_burst(r, level.thrower, weapon);
  if (r.set.release == gc::RtcwRelease::kMulti) {
    const int32_t held = std::exchange(ps.weapon, weapon);
    sv::rtcw_match_launch(r, level.thrower);
    ps.weapon = held;
  } else if (const gc::RtcwCharge* charge = gc::rtcw_sp_charge(weapon)) {
    sv::rtcw_launch(r, level.thrower, *charge);
  }
}

std::unique_ptr<g3::Aas> bot_map_of(const cl::SearchPath& files, const std::string& name,
                                    const std::string& kept, const std::vector<uint8_t>* other,
                                    std::string& error) {
  const auto read = [&](const std::string& path, std::string& out) {
    if (other != nullptr && path.ends_with(".bsp")) {
      out.assign(other->begin(), other->end());
      return true;
    }
    std::vector<uint8_t> store;
    const auto file = content::find_file(files, path, store);
    out.assign(file.begin(), file.end());
    return !file.empty();
  };
  std::vector<std::string> said;
  auto aas = std::make_unique<g3::Aas>();
  if (sv::rtcw_bot_map_for(name, read, kept, *aas, said, error, nullptr, other != nullptr) ==
      g3::BotMapFrom::none)
    return nullptr;
  return aas;
}

void let_in(sv::RtcwGameRules& r, sv::RtcwMatchBots& bots, int32_t per_side) {
  static constexpr int32_t kClasses[] = {gc::kRtcwMpEngineer, gc::kRtcwMpMedic, gc::kRtcwMpSoldier,
                                         gc::kRtcwMpLieutenant};
  for (int32_t n = 0; n < per_side * 2; ++n) {
    sv::RtcwBotJoin how;
    how.side = n % 2 == 0 ? "r" : "b";
    how.name = std::string(n % 2 == 0 ? "Axis " : "Ally ") + std::to_string(n / 2 + 1);
    how.play_as = kClasses[n / 2 % 4];
    how.gun = n % 2 == 0 ? gc::kRtcwMpGunMp40 : gc::kRtcwMpGunThompson;
    how.skill = 1 + n / 2 % 3;
    sv::rtcw_match_bot_joins(r, bots, n, how);
  }
}

void keep_scene(Level& level) {
  const sv::RtcwGame& game = level.rules->game;
  std::vector<gc::RtcwEntityState> told;
  for (const sv::RtcwEnt& e : game.ents)
    if (e.r.linked && (e.r.sv_flags & sv::kRtcwSvNoClient) == 0) told.push_back(e.s);
  const Staged& staged = level.staged;
  for (gc::RtcwEntityState& s : told) {
    constexpr int32_t kFires = 0x100, kLongMs = 10000;
    if (s.number > 0 && s.number == staged.firing) {
      constexpr int32_t kOwnFire = 0x10000, kTookIn = 1000;
      if (staged.weapon != 0) {
        s.weapon = staged.weapon, s.flags |= kFires;
        // A shot every tenth of a second; of what takes long to load, one in two seconds.
        const bool multi = level.book.release == gc::RtcwRelease::kMulti;
        const bool slow = s.weapon == (multi ? int32_t{gc::kRtcwMpWeaponPanzerfaust}
                                             : int32_t{gc::kRtcwWeaponPanzerfaust});
        constexpr int32_t kShot = gc::kRtcwSpEventFire;
        s.event_sequence = game.level_time / (slow ? 2000 : 100);
        std::ranges::fill(s.events, multi ? gc::rtcw_mp_event(kShot) : kShot);
      } else {
        s.flags |= kOwnFire, s.frame = 1, s.effect_times[2] = game.level_time - kTookIn;
      }
    }
    if (s.number > 0 && s.number == staged.calling) {
      constexpr int32_t kCalls = 0x8;
      constexpr float kEyes = 40;
      // It began as the frames kept do: what comes with a call has had their time to grow.
      if (level.called_ms < 0) level.called_ms = game.level_time;
      s.flags |= kCalls, s.effect_times[0] = level.called_ms;
      std::copy_n(game.clients[0].origin, 3, s.origin2);
      s.origin2[2] += kEyes;
    }
    if (s.number > 0 && s.number == staged.burning)
      s.fire_start = game.level_time - kLongMs, s.fire_end = game.level_time + kLongMs;
    constexpr int32_t kChargedFlag = 0x10000;
    if (s.number > 0 && s.number == staged.charged) s.flags |= kChargedFlag;
    if (s.number > 0 && s.number == staged.fallen) s.flags |= gc::kRtcwFlagDead;
    if (s.number > 0 && s.number == staged.carrying) s.powerups |= 1 << gc::kRtcwMpPowerRedflag;
  }
  cl::RtcwSceneIn in;
  in.entities = told;
  in.time_ms = game.level_time;
  in.wire = level.book.release == gc::RtcwRelease::kMulti;
  in.tags = level.tags.get();
  in.worn = gc::rtcw_worn(level.staged.wear, level.book.release);
  if (level.scenes.size() >= level.kept) level.scenes.erase(level.scenes.begin());
  level.scenes.emplace_back();
  cl::rtcw_scene(level.book, in, &level.scenes.back());
  if (!level.staged.signs) return;
  const bool alone = level.book.release == gc::RtcwRelease::kSingle;
  for (const cl::RtcwSceneFigure& f : level.scenes.back().figures)
    level.scenes.back().signs.push_back(
        {.entity = f.entity,
         .picture = cl::kRtcwSigns[size_t(f.entity) % cl::kRtcwSignCalls].picture,
         .shape = cl::rtcw_sign_shape(0, alone ? cl::kRtcwLoneSignHalf : cl::kRtcwSignHalf)});
}

// The characters among `names` (a comma between) are up from the start, not asleep.
void wake_named(sv::RtcwGameRules& r, const std::string& names) {
  std::istringstream words(names);
  for (std::string one; std::getline(words, one, ',');)
    for (sv::RtcwCampaignCast& cast : r.campaign.casts)
      if (cast.name == one) cast.setup.inactive = false;
}

// Stands `ps` where an eye at `spot` ("x y z ...") is its own, with all its health.
void stand_at(gc::RtcwPlayerState& ps, const std::string& spot) {
  constexpr float kEyes = 40;
  constexpr int32_t kWhole = 100;
  std::istringstream words(spot);
  sh::Vec3f at{};
  if (!(words >> at.x >> at.y >> at.z)) return;
  ps.origin[0] = at.x, ps.origin[1] = at.y, ps.origin[2] = at.z - kEyes;
  ps.stats[0] = kWhole;
}

// Who but the player fired between the last two frames kept, -1 no one.
int shooter_in(const Level& level) {
  if (level.scenes.size() < 2) return -1;
  const std::vector<cl::RtcwSceneHeld> held = cl::rtcw_scene_held(level.book.release);
  const cl::RtcwScene &before = level.scenes[level.scenes.size() - 2], &last = level.scenes.back();
  for (const cl::RtcwSceneFigure& f : last.figures) {
    if (f.own || f.dead || !held[size_t(f.weapon) % held.size()].flashes) continue;
    for (const cl::RtcwSceneFigure& was : before.figures)
      if (was.entity == f.entity && was.events != f.events &&
          ((f.shots >> ((f.events - 1) & 3)) & 1) != 0)
        return f.entity;
  }
  return -1;
}

// The campaign's or a match's rules on `map`, run for `seconds` once the level has begun.
Level play(const cl::SearchPath& files, const cl::LoadedMap& map, const std::string& name,
           bool multiplayer, double seconds, int32_t per_side, const std::string& kept,
           double wait_shot, int32_t launched, Aim aim, double after, Staged staged) {
  Level out;
  out.staged = std::move(staged);
  out.kept = out.lead_in = out.staged.lead_in;
  const shooters_edge::net::RtcwServeLevel* other = out.staged.other;
  const ge::bsp::Map& ground = other != nullptr ? other->map : map.bsp.map;
  out.tracer = std::make_unique<ge::bsp::BrushTracer>(ground);
  out.tags =
      std::make_unique<cl::RtcwTagModels>([&files](const std::string& path, std::string& text) {
        std::vector<uint8_t> store;
        const auto file = content::find_file(files, path, store);
        text.assign(file.begin(), file.end());
        return !file.empty();
      });
  out.rules = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwGameRules& r = *out.rules;
  if (multiplayer) {
    r.set.release = gc::RtcwRelease::kMulti;
    shooters_edge::labs::rtcw_lab_match(files, name, gc::kRtcwGameObjective, r.set);
    if (other != nullptr)
      shooters_edge::net::rtcw_match_files(files, *other, gc::kRtcwGameObjective, r.set);
    r.set.max_clients = std::max(per_side * 2, 1);
    r.set.wave_ms = {5000, 5000};
  } else {
    shooters_edge::labs::rtcw_lab_campaign(files, name, r.set);
    r.set.max_clients = 8;
  }
  r.set.wear = out.staged.wear;
  r.set.monsters = out.staged.monsters;
  if (!sv::rtcw_rules_start(r, ground.entity_text, sv::rtcw_brush_collide(*out.tracer), kStartMs,
                            1)) {
    out.fault = r.fault;
    return out;
  }
  wake_named(r, out.staged.used);
  if (multiplayer && per_side > 0) {
    std::unique_ptr<g3::Aas> aas = bot_map_of(files, name, kept, out.staged.file, out.fault);
    if (!aas) return out;
    out.fault.clear();
    out.bots = std::make_unique<sv::RtcwMatchBots>();
    sv::rtcw_match_bots_level(*out.bots, std::move(aas));
    let_in(r, *out.bots, per_side);
  } else {
    sv::rtcw_rules_connect(r, 0, "\\name\\BJ", true);
    sv::rtcw_rules_begin(r, 0);
  }
  std::vector<sv::RtcwBotCommand> commands;
  int32_t now = kStartMs;
  const auto step = [&] {
    if (out.staged.stands) stand_at(r.game.clients[0], out.staged.spot);
    sv::rtcw_rules_frame(r, now += kStepMs);
    if (out.bots) {
      commands.clear();
      sv::rtcw_match_bots_think(r, *out.bots, commands);
      for (const sv::RtcwBotCommand& c : commands) sv::rtcw_rules_move(r, c.slot, c.command);
    } else {
      gc::RtcwCommand still{};
      still.server_time = now;
      sv::rtcw_rules_move(r, 0, still);
    }
    if (!multiplayer)
      out.in_scene = shooters_edge::labs::rtcw_lab_watch(files, r, out.watch, out.seen);
    r.out.clear();
    r.texts_changed.clear();
  };
  while (!multiplayer && r.campaign.gathering && now < kStartMs + kLongestStart) step();
  constexpr int32_t kThingsSetUp = 4;  // frames
  for (int32_t n = out.staged.used.empty() ? kThingsSetUp : 0; n < kThingsSetUp; ++n) step();
  std::istringstream names(out.staged.used);
  for (std::string one; std::getline(names, one, ',');) sv::rtcw_use_named(r, one, -1, 0);
  const auto brushes = int32_t(map.bsp.map.models.size());
  const int32_t until = now + int32_t(seconds * 1000);
  const int32_t sent_before = fires_rounds(r.set.release, launched) ? kStepMs : kFlownMs;
  while (now < until) {
    step();
    if (now + out.staged.broken_ms >= until && !out.staged.broken.empty()) {
      constexpr int32_t kEnough = 1000;
      for (const sv::RtcwSpEntity& e : r.game.sp)
        if (e.number >= 0 && sv::rtcw_sp_spawn_class_name(e.spawn) == out.staged.broken &&
            near_spot(r.game.ents[size_t(e.number)], out.staged.spot) &&
            !sv::rtcw_mounted_harm(r, e.number, kEnough) &&
            !sv::rtcw_fitting_harm(r, e.number, 0, kEnough) &&
            !sv::rtcw_furniture_harm(r, e.number, 0, kEnough))
          sv::rtcw_use_entity(r, e.number, 0);
      out.staged.broken.clear();
    }
    if (launched != 0 && out.thrower < 0 && now + sent_before >= until) launch(out, launched, aim);
    if (now + int32_t(out.lead_in) * kStepMs < until) continue;
    if (out.book.models.empty()) out.book = cl::rtcw_scene_book(r.texts, r.set.release, brushes);
    keep_scene(out);
  }
  // Then on, if asked, until another than the player fires.
  const int32_t latest = now + int32_t(wait_shot * 1000);
  for (out.shooter = shooter_in(out); out.shooter < 0 && now < latest;
       out.shooter = shooter_in(out)) {
    step();
    keep_scene(out);
  }
  // And, if asked, until something strikes and for a while more.
  if (after >= 0) {
    const auto struck = [&] {
      const bool blast = launched != 0 && !fires_rounds(r.set.release, launched);
      const auto body_hit = blast ? cl::RtcwHitKind::kInPieces : cl::RtcwHitKind::kInBody;
      for (const cl::RtcwScene& scene : out.scenes)
        for (const cl::RtcwSceneHit& hit : scene.hits)
          if (aim.body > 0 ? hit.kind == body_hit
                           : (hit.kind < cl::RtcwHitKind::kRound) == blast &&
                                 hit.kind != cl::RtcwHitKind::kInBody)
            return out.hit = hit, true;
      return false;
    };
    constexpr int32_t kLeastWait = 8000;
    const int32_t given_up = now + std::max(kLeastWait, int32_t(wait_shot * 1000));
    while (!struck() && now < given_up) step(), keep_scene(out);
    const auto more = size_t(after * 1000) / size_t(kStepMs);
    out.kept = out.lead_in + more;
    for (size_t n = 0; n < more; ++n) step(), keep_scene(out);
  }
  // Told once more: a figure or a model named meanwhile keeps its number.
  out.book = cl::rtcw_scene_book(r.texts, r.set.release, brushes);
  return out;
}

struct Eye {
  std::string id, before;
  ge::bsp::app::MaterialView view;
  bool own = false;  // through the player's own eye
};

Eye eye_at(std::string id, std::string before, sh::Vec3f at, sh::Vec3f to, float aspect) {
  Eye out{std::move(id), std::move(before), {}, false};
  constexpr double kDegrees = 57.29577951308232;
  const double x = double(to.x - at.x), y = double(to.y - at.y), z = double(to.z - at.z);
  out.view.eye[0] = at.x, out.view.eye[1] = at.y, out.view.eye[2] = at.z;
  out.view.yaw = float(ge::core::libm::atan2(y, x) * kDegrees);
  out.view.pitch = float(-ge::core::libm::atan2(z, std::sqrt(x * x + y * y)) * kDegrees);
  out.view.fov_x = 90;
  out.view.fov_y = float(2 * ge::core::libm::atan(double(aspect)) * kDegrees);
  return out;
}

// `scene` as its player sees it with `weapon` in hand, firing it a shot every tenth of a second,
// the last as the scene `last_ms` is drawn; 0: with no weapon in the picture. A scope is looked
// through, with no gun beside it.
cl::RtcwScene through_own_eye(cl::RtcwScene scene, gc::RtcwRelease release, int32_t weapon,
                              int32_t last_ms) {
  constexpr int32_t kApartMs = 100;
  for (cl::RtcwSceneFigure& f : scene.figures) {
    f.own = f.entity == 0;
    if (f.own) std::copy_n(f.origin, 3, scene.hand.lit_at);
    if (f.own && weapon > 0 && release == gc::RtcwRelease::kSingle) f.weapon = weapon;
  }
  if (weapon <= 0) return scene;
  scene.night = cl::rtcw_sees_by_night(release, weapon, 1);
  if (cl::rtcw_lens(release, weapon) != cl::RtcwLens::kNone) return scene;
  scene.hand.weapon = weapon;
  scene.hand.anim = gc::kRtcwHandsAttack1;
  scene.hand.shown = scene.hand.firing = scene.hand.shooting = true;
  scene.hand.shot_at_ms = last_ms - (last_ms - scene.time_ms + kApartMs - 1) / kApartMs * kApartMs;
  scene.hand.sway.now_ms = scene.time_ms;
  return scene;
}

// `eye` through the scope of `weapon`, if it has one, opened as far as it is at first.
Eye through_scope(Eye eye, gc::RtcwRelease release, int32_t weapon, float aspect) {
  constexpr float kRadians = 0.0174532925f;
  const cl::RtcwLens lens = cl::rtcw_lens(release, weapon);
  if (!eye.own || weapon <= 0 || lens == cl::RtcwLens::kNone) return eye;
  eye.view.fov_x = cl::RtcwZoomSettings{}.open[size_t(lens)];
  eye.view.fov_y =
      float(2 * ge::core::libm::atan(ge::core::libm::tan(eye.view.fov_x * kRadians / 2) * aspect) /
            kRadians);
  return eye;
}

// The player's own eye, then one before each of `most` living bodies from
// client `first` on: `far` units off, on the
// floor, on the side they look to where there is room.
// An eye at `spot` ("x y z pitch yaw"); nothing for a text that gives fewer numbers.
std::vector<Eye> eye_from(const std::string& spot, float aspect) {
  std::istringstream words(spot);
  sh::Vec3f at{};
  float pitch = 0, yaw = 0;
  if (!(words >> at.x >> at.y >> at.z >> pitch >> yaw)) return {};
  Eye out = eye_at("spot", "the place asked for", at, at + sh::Vec3f{1, 0, 0}, aspect);
  out.view.pitch = pitch, out.view.yaw = yaw;
  return {out};
}

std::vector<Eye> eyes_of(const Level& level, int most, int first, float far, float aspect) {
  sv::RtcwGameRules& r = *level.rules;
  std::vector<Eye> out;
  const auto trace = [&](sh::Vec3f from, sh::Vec3f to, int pass) {
    const sh::Vec3f lo{-6, -6, -6}, hi{6, 6, 6};
    return g3::space_trace(r.space, r.game.ents.data(), from, lo, hi, to, pass,
                           gc::rtcw_mask_shot(true));
  };
  if (!level.bots) {
    const gc::RtcwPlayerState& ps = r.game.clients[0];
    const float turn = ps.view_angles[1] * 0.017453293f;
    const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2] + kStandingEye};
    const sh::Vec3f to{at.x + 100 * float(ge::core::libm::cos(turn)),
                       at.y + 100 * float(ge::core::libm::sin(turn)), at.z};
    out.push_back(eye_at("start", "nobody: the player's own eye", at, to, aspect));
    out.back().own = true;
  }
  if (level.in_scene) {
    const gc::RtcwCameraView& v = level.seen.view;
    Eye scene{"scene", "the level's scripted camera", {}, false};
    scene.view.eye[0] = v.at.x, scene.view.eye[1] = v.at.y, scene.view.eye[2] = v.at.z;
    scene.view.pitch = v.angles.x, scene.view.yaw = v.angles.y;
    scene.view.fov_x = v.fov;
    const double across = ge::core::libm::tan(double(v.fov) / 2 * 0.017453292519943295);
    scene.view.fov_y = float(2 * ge::core::libm::atan(across * double(aspect)) * 57.29577951308232);
    out.push_back(std::move(scene));
  }
  // What struck is seen from the way it came, or from over it.
  if (level.hit) {
    const cl::RtcwSceneHit& hit = *level.hit;
    const bool blast = hit.kind < cl::RtcwHitKind::kRound;
    const sh::Vec3f at{hit.at[0], hit.at[1], hit.at[2]}, off{hit.way[0], hit.way[1], hit.way[2]};
    const bool body = hit.kind >= cl::RtcwHitKind::kInBody;
    sh::Vec3f back = blast || body ? level.sent - at : off;
    if (body) back = {back.x + back.y, back.y - back.x, 0};  // from beside the shot
    sh::normalize(back);
    back = back + sh::Vec3f{0, 0, 0.3f};
    const sh::Vec3f from = body ? at : at + off * 8.0f;
    const auto met = trace(from,
                           from + back * (blast  ? 350.0f
                                          : body ? 130.0f
                                                 : 70.0f),
                           gc::kRtcwEntityNone);
    out.push_back(eye_at("hit", "where something struck", met.end, at, aspect));
  }
  // A missile sent off is seen from the side, where there is room.
  for (const cl::RtcwSceneFlight& f : level.scenes.back().flights) {
    if (level.thrower < 0) break;
    const sh::Vec3f now{f.origin[0], f.origin[1], f.origin[2]};
    const sh::Vec3f middle = (level.sent + now) * 0.5f, way = now - level.sent;
    const float flat = std::sqrt(way.x * way.x + way.y * way.y);
    if (flat < 1) continue;
    float room = -1;
    sh::Vec3f best{};
    for (const float side : {1.0f, -1.0f}) {
      const float off = std::max(flat, 200.0f) * 0.6f * side / flat;
      const sh::Vec3f to{middle.x - way.y * off, middle.y + way.x * off, middle.z + 30};
      const auto met = trace(middle, to, level.thrower);
      if (met.fraction <= room) continue;
      room = met.fraction;
      best = met.end;
    }
    out.push_back(eye_at("flight", "beside a missile in the air", best, middle, aspect));
    break;
  }
  constexpr int kTurns = 8;
  static constexpr float kAway[kTurns] = {20, -20, 50, -50, 90, -90, 135, 180};
  std::vector<int> slots;
  if (level.shooter >= 0) slots.push_back(level.shooter);
  for (int slot = std::max(first, level.bots ? 0 : 1); slot < int(r.game.clients.size()); ++slot)
    if (slot != level.shooter) slots.push_back(slot);
  for (const int slot : slots) {
    if (int(out.size()) > most) break;
    const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    if (!sv::rtcw_is_body(r, slot) || ps.stats[0] <= 0) continue;
    const sh::Vec3f body{ps.origin[0], ps.origin[1], ps.origin[2] + 12};
    for (const float away : kAway) {
      const float turn = (ps.view_angles[1] + away) * 0.017453293f;
      const sh::Vec3f eye{body.x + far * float(ge::core::libm::cos(turn)),
                          body.y + far * float(ge::core::libm::sin(turn)), body.z + 24};
      if (trace(body, eye, slot).fraction < 1) continue;
      const auto look =
          size_t(slot) < level.book.look_of.size() ? size_t(level.book.look_of[size_t(slot)]) : 0;
      std::string what = look == 0 ? "a body" : level.book.figures[look];
      out.push_back(eye_at("body-" + std::to_string(slot), std::move(what), eye, body, aspect));
      break;
    }
  }
  return out;
}

// The game `--remix` holds: the one whose map it is, whose weapons are worn, or whose figure.
std::string other_game(gl::Lab& lab) {
  for (const char* by : {"map-of", "wear", "figures", "monsters"})
    if (!lab.arg(by).empty()) return lab.arg(by);
  return {};
}

// The figure of game `id` every player is drawn as.
std::string figure_of(std::string_view id) {
  return id == "q2" ? "male" : id == "q3" ? "sarge" : std::string(id);
}

void run(gl::Lab& lab) {
  cl::own_maps_at_once(true);  // a player's textures drawn whole in the first picture
  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("se-rtcw-level: no --content, so no level of the game's is drawn");
    return;
  }
  const std::string name = lab.arg("map");
  const bool theirs = !lab.arg("map-of").empty();
  const bool multiplayer = theirs || name.rfind("mp_", 0) == 0;
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  cl::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(root, multiplayer, files, error)) {
    lab.fail("se-rtcw-level: the packs did not mount: " + error,
             "next: point --content at the folder that holds main/");
    return;
  }
  // The packs the pictures are read from: with `--remix`, the game's whose weapons are worn too.
  cl::RemixFiles remix;
  if (const std::string other = lab.arg("remix"); !other.empty()) {
    cl::RemixState asked;
    asked.on = true, asked.other = other_game(lab), asked.other_basedir = other;
    if (!cl::open_remix(remix, asked, "rtcw", root, "main", error, multiplayer)) {
      lab.fail("se-rtcw-level: " + error,
               "next: point --remix at the folder that holds the packs folder of --wear's game");
      return;
    }
  }
  if (remix.state.on) {
    gl::LabTable lacks{"What the worn weapons name and the packs lack", {"weapon", "file"}, {}};
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(lab.arg("wear")))
      for (const std::string& file :
           {look.view, look.held, look.missile, look.icon, look.fire, look.again, look.hum,
            look.flight, look.bounce, look.blast, look.piece, look.body, look.rest_hum, look.starts,
            look.stops, look.empty}) {
        std::vector<uint8_t> store;
        const std::string of = file.substr(0, file.find(':'));
        if (!of.empty() && content::find_file(remix.files, of, store).empty() &&
            !content::open_picture(remix.files, of))
          lacks.rows.push_back({std::string(look.arm), file});
      }
    lab.table(lacks);
  }
  const cl::SearchPath& drawn = remix.state.on ? remix.files : files;
  const std::unique_ptr<cl::LoadedMap> map = theirs
                                                 ? cl::load_remixed_map(files, name, &remix, error)
                                                 : cl::load_named_map(files, name, error);
  if (!map) {
    lab.fail("se-rtcw-level: " + error, "next: name a map the packs hold (--map=escape1)");
    return;
  }
  std::vector<uint8_t> file;
  std::unique_ptr<shooters_edge::net::RtcwServeLevel> other;
  if (theirs) {
    std::vector<uint8_t> store;
    const auto bytes = content::find_file(remix.files, "maps/" + name + ".bsp", store);
    file.assign(bytes.begin(), bytes.end());
    other = shooters_edge::net::rtcw_read_foreign_level(file, name, error);
    if (!other) {
      lab.fail("se-rtcw-level: " + error, "next: name a map with a place to start from");
      return;
    }
  }
  Level level =
      play(files, *map, name, multiplayer, lab.arg_num("seconds"),
           std::clamp(int32_t(lab.arg_num("bots")), 0, 16), lab.arg("bot-maps"),
           lab.arg_num("wait-shot"), int32_t(lab.arg_num("launch")),
           {int(lab.arg_num("at-body")), float(lab.arg_num("aim-pitch"))}, lab.arg_num("after"),
           {lab.arg("use"), lab.arg("break"), int32_t(lab.arg_num("broken-for") * 1000),
            lab.arg("spot"), int(lab.arg_num("firing")), int(lab.arg_num("burning")),
            int(lab.arg_num("calling")), lab.arg_num("stands") != 0, int32_t(lab.arg_num("holds")),
            std::max(kLeadIn, size_t(lab.arg_num("lead-in") * 1000) / size_t(kStepMs)),
            lab.arg_num("signs") != 0, int(lab.arg_num("carrying")), int(lab.arg_num("charged")),
            lab.arg("wear"), lab.arg("monsters"), int(lab.arg_num("fallen")), other.get(),
            theirs ? &file : nullptr});
  const auto back = std::min(size_t(std::max(lab.arg_num("back"), 0.0) * 1000) / size_t(kStepMs),
                             std::max(level.scenes.size(), size_t(1)) - 1);
  level.scenes.resize(level.scenes.size() - back);
  if (!level.fault.empty() || level.scenes.empty()) {
    lab.fail("se-rtcw-level: " + name + " did not play: " + level.fault,
             "next: run the rtcw-levels lab on the map alone");
    return;
  }
  const cl::RtcwScene& last = level.scenes.back();
  lab.metric("figures", double(last.figures.size()), "count", Det::measured);
  lab.metric("models", double(last.models.size()), "count", Det::measured);
  lab.metric("movers", double(last.brushes.size()), "count", Det::measured);
  std::vector<Eye> eyes = eyes_of(level, int(lab.arg_num("views")), int(lab.arg_num("at-body")),
                                  float(lab.arg_num("far")), float(h) / float(w));
  const auto held = int32_t(lab.arg_num("hand"));
  for (Eye& e : eye_from(lab.arg("spot"), float(h) / float(w))) {
    e.own = held > 0;
    eyes.push_back(std::move(e));
  }
  gl::LabTable stood{"Where each view stands", {"view", "before", "eye", "pitch yaw"}, {}};
  for (const Eye& e : eyes)
    stood.rows.push_back(
        {e.id, e.before,
         to_fixed(double(e.view.eye[0]), 0) + " " + to_fixed(double(e.view.eye[1]), 0) + " " +
             to_fixed(double(e.view.eye[2]), 0),
         to_fixed(double(e.view.pitch), 1) + " " + to_fixed(double(e.view.yaw), 1)});
  lab.table(stood);

  auto device = ge::gpu::create_device({.label = "se-rtcw-level", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "se-rtcw-level.final", w, h);

  ge::bsp::MaterialOptions options;
  if (const content::Profile* row = content::find_profile("rtcw"))
    options.rules = content::material_rules_of(*row, multiplayer);
  cl::rtcw_adapter().material_options(cl::rtcw_adapter(), files, name, options);
  const content::MaterialSet set = content::open_materials(files, options, name);
  const cl::RtcwMapFogs fogs = cl::rtcw_map_fogs(map->bsp.map, set.book);
  ge::bsp::app::FrameFog fog =
      cl::rtcw_frame_fog(gc::rtcw_map_fog(fogs.air).fog, ge::bsp::app::distance_fog(fogs.sky));
  fog.scene = cl::rtcw_sky_scene(map->bsp.map);

  const std::string looks = lab.arg("looks");
  for (const bool classic : {true, false}) {
    const std::string look = classic ? "classic" : "modern";
    if (looks != "both" && looks != look) continue;
    shooters_edge::look::Picture picture;
    picture.classic = classic;
    picture.all_figures = figure_of(lab.arg("figures"));
    picture.own_things = lab.arg("items") == "se";
    ge::console::Console con;
    cl::add_rtcw_map_cvars(con.cvars(), picture.q3fx);
    cl::add_rtcw_blood_cvar(con.cvars(), picture.q3fx);
    cl::add_rtcw_effect_cvars(con.cvars(), cl::rtcw_effects());
    if (!classic) {
      shooters_edge::look::add_picture_cvars(con, picture);
      shooters_edge::menu::add_quality(con);
    }
    con.execute(lab.cvars());
    cl::ModelLoad models;
    models.names = level.book.brushes;
    models.listed = level.book.models;
    models.figures = level.book.figures;
    cl::WorldDrawPtr world =
        cl::create_world_draw(d, drawn, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                              error, models, cl::rtcw_adapter());
    if (!world) {
      std::string what = "se-rtcw-level: no world of ";
      what.append(name).append(" in the ").append(look).append(" look: ").append(error);
      lab.fail(what,
               "Read the gpu: lines above (games/shooters_edge/client/world/world_materials.cpp). "
               "Skill: render.");
      return;
    }
    for (const std::string& who : cl::wait_rtcw_makeups())
      lab.note(who + " has no bones: it keeps the game's own death.");
    // The fights of one eye's frames in the shared effects, as the window steps them.
    struct Fights {
      cl::FxState state;
      cl::DemoFx told;
      cl::OwnHandFire own_hand;
      double drawn_s = -1;
    };
    const std::vector<cl::RtcwSceneHeld> guns = cl::rtcw_scene_held(level.book.release);
    const auto draw = [&](Fights& fights, const Eye& eye, const cl::RtcwScene& scene) {
      cl::FxFrame fx;
      const double now_s = double(scene.time_ms) * 0.001;
      const ge::render::FrameView view = lm::frame_view(eye.view, now_s);
      cl::rtcw_scene_fx(scene,
                        {.release = level.book.release, .held = guns, .on = cl::rtcw_effects()},
                        fights.told);
      cl::FxScene staged;
      staged.map = map.get();
      staged.pose.eye = {view.eye[0], view.eye[1], view.eye[2]};
      staged.pose.yaw = view.heading, staged.pose.pitch = view.pitch;
      staged.pose.fov_y = view.fov_y;
      staged.missiles = fights.told.missiles;
      staged.explosions = fights.told.explosions;
      staged.explosion_codes = fights.told.explosion_codes;
      staged.effects = fights.told.effects;
      staged.game_fx = staged.arms_fx = &cl::fx_of("rtcw");
      fights.state.on = cl::fx_switches(picture);
      fights.state.models = &cl::world_models(*world);
      const double since_s = fights.drawn_s < 0 ? 0 : now_s - fights.drawn_s;
      fights.drawn_s = now_s;
      cl::step_fx(staged, fights.state, now_s, since_s, fx);
      fights.told.missiles.clear();
      cl::own_muzzle_fx(fights.own_hand, cl::fx_of("rtcw"), cl::world_own_muzzle(world.get()), view,
                        fights.state, fx);
      ge::bsp::app::FrameFog air = fog;
      if (scene.night) cl::rtcw_night_fog(air);
      fx.distance_fog = &air;
      fx.unlit = scene.night;
      fx.scene = &scene;
      for (const cl::RtcwSceneBrush& b : scene.brushes) {
        cl::Placed p;
        p.entity = b.entity;
        p.modelindex = b.brush;
        p.origin = {b.origin[0], b.origin[1], b.origin[2]};
        p.angles = {b.angles[0], b.angles[1], b.angles[2]};
        fx.models.push_back(p);
      }
      ge::ui::DrawList overlay;
      overlay.begin(int(w), int(h));
      cl::draw_world(d, *world, view, fx, nullptr, double(kStepMs) * 0.001, overlay, out.view);
    };
    for (const Eye& bare : eyes) {
      const Eye eye = through_scope(bare, level.book.release, held, float(h) / float(w));
      // The last moments are played before each eye: blends and lamps' glows are under way.
      // The viewer's own body shows only in mirrors.
      const auto as_seen = [&](const cl::RtcwScene& scene) {
        return eye.own ? through_own_eye(scene, level.book.release, held, last.time_ms) : scene;
      };
      Fights fights;
      for (const cl::RtcwScene& scene : level.scenes)
        draw(fights, eye, held > 0 ? as_seen(scene) : scene);
      cl::RtcwScene seen = as_seen(last);
      // Twice in the modern look: its history (the exposure, the temporal filter) settles. A gun
      // fired has two more a little later each: its fire starts a frame after it is seen to shoot.
      constexpr int32_t kLaterMs = 5;
      for (int pass = 0; pass < (classic ? 1 : 2); ++pass) draw(fights, eye, seen);
      for (int pass = 0; !classic && held > 0 && pass < 2; ++pass) {
        seen.time_ms += kLaterMs;
        draw(fights, eye, seen);
      }
      ge::gpu::Image img = ge::gpu::read_now(d, out);
      const gl::Picture ours{int(img.width), int(img.height), std::move(img.rgba)};
      std::string id = name, title = name, words = "The level as it is played, seen from before ";
      id.append("-").append(eye.id).append("-").append(look);
      title.append(classic ? ": THE CLASSIC PICTURE" : ": THE MODERN LOOK");
      words.append(eye.before).append(".");
      lab.shot({std::move(id),
                std::move(title),
                std::move(words),
                "bodies stand on the floor in a clip's pose with their gun in hand; items lie "
                "where the map puts them; doors fill their frames",
                {}},
               ours, Det::measured);
      // The film: its last moments again from there, each played moment drawn twice.
      const auto film = size_t(std::max(lab.arg_num("film"), 0.0) * 1000) / size_t(kStepMs);
      if (film == 0) continue;
      Fights again;
      std::vector<gl::Picture> frames;
      const size_t from = level.scenes.size() - std::min(film, level.scenes.size());
      for (size_t n = 0; n < level.scenes.size(); ++n) {
        cl::RtcwScene moment = as_seen(level.scenes[n]);
        draw(again, eye, moment);
        for (int half = 0; n >= from && half < 2; ++half) {
          if (half > 0) moment.time_ms += kStepMs / 2, draw(again, eye, moment);
          ge::gpu::Image shown = ge::gpu::read_now(d, out);
          frames.push_back({int(shown.width), int(shown.height), std::move(shown.rgba)});
        }
      }
      constexpr int kFrameCs = 3;  // a little slower than it was
      lab.attach("film-" + eye.id + "-" + look + ".gif", gl::encode_gif_frames(frames, kFrameCs),
                 Det::measured);
    }
  }
}

const gl::LabSpec kSpec{
    "se-rtcw-level",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/client/rtcw_scene.hpp, gpu_rtcw_things.cpp (what a served "
    "level "
    "draws), games/shooters_edge/client/world/world_draw.hpp",
    "render",
    "Are a served level's characters, players, items, guns and doors in the picture, where the "
    "server has them and in the pose it tells?",
    {
        {"content", "", "the folder that holds the game's main/; empty: nothing is drawn"},
        {"map", "escape1", "the level played (mp_* is a match with bots)"},
        {"seconds", "3", "how long it is played before the picture"},
        {"views", "3", "how many bodies are looked at, besides the player's own eye"},
        {"spot", "", "one more eye, \"x y z pitch yaw\" (the eye's own place, not the feet's)"},
        {"far", "130", "how far from a body the eye stands, units"},
        {"bots", "4", "a match's bots a side"},
        {"bot-maps", "build/botmaps-rtcw", "where the game's maps' bot maps are kept once built"},
        {"wait-shot", "0", "then played on for at most this long until a body fires, seconds"},
        {"launch", "0",
         "half a second before the end a missile of this weapon number is sent off, or eight "
         "rounds"},
        {"wear", "", "whose weapons the players' fire as: q1, q2 or q3; empty: their own"},
        {"items", "", "se: weapons and items look as Shooter's Edge's own (`cr_items se`)"},
        {"figures", "", "who every player is drawn as: q1, q2 or q3 (with --remix)"},
        {"map-of", "", "the game --map is of: q1, q2 or q3 (with --remix); empty: this one"},
        {"monsters", "", "whose monsters stand for the enemies: q1 or q2; empty: its own"},
        {"remix", "",
         "the install of --wear's, --figures' or --monsters' game; empty: not in the picture"},
        {"at-body", "0",
         "N: that is done to another body, client N or after, from close by; the bodies looked at "
         "begin there too"},
        {"aim-pitch", "8", "at how many degrees below level; 1 is at a standing body's head"},
        {"after", "-1",
         "then played on until that missile bursts (or, with none, a round strikes) and for this "
         "long after, seconds; -1: not"},
        {"film", "0",
         "the last moments each eye saw are kept as a moving picture too, this long, seconds"},
        {"back", "0", "and the picture is of this long before the last moment played, seconds"},
        {"break", "",
         "every one of this class (misc_spotlight, misc_mg42, func_explosive, props_*) is broken "
         "(near "
         "--spot, if given)"},
        {"broken-for", "1.2", "seconds from then to the picture"},
        {"lead-in", "1.8",
         "seconds played on the client first: smoke that hangs needs its whole life"},
        {"use", "", "what the map names so is fired as the level begins, a comma between names"},
        {"firing", "0", "N: client N is drawn firing the weapon of number --holds"},
        {"hand", "0", "the weapon the player's own eye and the one at --spot see in hand, firing"},
        {"holds", "0", "the weapon --firing fires (0: what a monster has of its own)"},
        {"burning", "0", "N: client N is drawn on fire"},
        {"carrying", "0", "N: client N has the other side's documents"},
        {"charged", "0", "N: client N, a loper, is charged"},
        {"fallen", "0", "N: client N lies dead"},
        {"signs", "0", "1: a sign hangs over everyone's head, each its own"},
        {"calling", "0", "N: client N, a zombie or Helga, sends its spirits after the player"},
        {"stands", "0", "1: the player stands at --spot, unhurt, for what hunts them to come"},
        {"looks", "both", "both | classic | modern"},
        {"width", "640", "the frame's width"},
        {"height", "480", "the frame's height"},
        {"cvars", "",
         "console lines: the game's settings, and the modern look's (\"r_quality 5\")"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
