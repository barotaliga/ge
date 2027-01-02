// A snapshot of Return to Castle Wolfenstein's made into the drawn state, and what is drawn
// between two of them (rtcw_demo_play.hpp).
//
// ge:summary Return to Castle Wolfenstein's playback: snapshots read, the eye, frames between
// ge:keywords rtcw demo-play snapshot rtcw_play_begin rtcw_play_next interpolation view-between
// ge:keywords rtcw_view_between rtcw_view_late rtcw_frame_things
// ge:skill shooter replay
// ge:test tests/rtcw_demo_play_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"

#include <algorithm>
#include <atomic>
#include <bitset>
#include <cmath>
#include <cstdlib>
#include <format>
#include <mutex>
#include <optional>
#include <utility>

#include "gen3/oob.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play_internal.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_moments.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_night.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_gun.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_hints.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_switches.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"
#include "shooters_edge/net/gen3_voice.hpp"

namespace shooters_edge::client {

extern const ClientModule rtcw_client_module;  // rtcw_module.cpp

namespace {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
using namespace rtcw_play;

constexpr int32_t kTypeMissile = 3;
constexpr int32_t kFiringBit = 0x100;
constexpr int32_t kJumpedBit = 0x4;  // of an entity's flags: turned when it is put elsewhere
constexpr int32_t kFirstFrameMs = 50;

// What is shared with every playback, read on one thread and set on another.
template <class T>
class Shared {
 public:
  std::shared_ptr<const T> held() const {
    const std::lock_guard<std::mutex> hold(lock_);
    return now_;
  }
  void set(std::shared_ptr<const T> next) {
    const std::lock_guard<std::mutex> hold(lock_);
    now_ = std::move(next);
  }

 private:
  mutable std::mutex lock_;
  std::shared_ptr<const T> now_;
};
Shared<RtcwPlayFiles>& shared_files() {
  static Shared<RtcwPlayFiles> files;
  return files;
}
Shared<RtcwPlayMap>& shared_map() {
  static Shared<RtcwPlayMap> map;
  return map;
}

struct Greeting {
  std::string map;
  JoinGreeting told;
};
Shared<Greeting>& shared_greeting() {
  static Shared<Greeting> greeting;
  return greeting;
}

std::atomic<int32_t>& shared_starts() {
  static std::atomic<int32_t> starts{0};
  return starts;
}
constexpr int32_t kStartsOverMs = 3000;

Play* play_of(Demo& d) { return dynamic_cast<Play*>(d.module_state.state.get()); }

// What both releases' snapshots hold.
struct Shot {
  int32_t time_ms = 0;
  int32_t message = 0, command = 0;
  uint8_t flags = 0;
  std::span<const uint8_t> hidden;  // a bit for each area not seen
  Player player;
  std::vector<Entity> entities;
};

template <class R>
Shot shot_of(const g3::ServerStream<R>& stream) {
  const g3::Snapshot<R>& snap = stream.newest;
  Shot out{.time_ms = snap.server_time,
           .message = snap.message,
           .command = snap.command_sequence,
           .flags = snap.flags,
           .hidden = {snap.areas, snap.area_bytes},
           .player = snap.player,
           .entities = {}};
  out.entities.reserve(size_t(snap.entity_count) + 1);
  for (int32_t n = 0; n < snap.entity_count; ++n) out.entities.push_back(stream.entity(snap, n));
  return out;
}

void place(DemoState& s, const Play& p, const Shot& shot) {
  const Player& ps = shot.player;
  s.time = double(p.time_ms) / 1000;
  s.areas.assign(shot.hidden.begin(), shot.hidden.end());
  for (uint8_t& bits : s.areas) bits = uint8_t(~bits);
  s.player = ps.client;
  s.view_height = float(ps.view_height);
  s.eye = {ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
  s.eye_unset = false;
  s.angles = {ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  s.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]};
  s.velocity_read = true;
  s.intermission = ps.move_type == gc::kRtcwMoveIntermission;
  s.following = (ps.move_flags & gc::kRtcwFlagFollow) != 0;
  s.teleport_bit = (ps.entity_flags & kJumpedBit) != 0;
  s.stats[kStatHealth] = ps.stats[gc::kRtcwStatHealth];
  s.stats[kStatArmour] = ps.stats[gc::kRtcwStatArmor];
  s.stats[kStatActiveWeapon] = ps.weapon;
  const bool armed = ps.weapon > 0 && ps.weapon < gc::kRtcwMaxWeapons;
  s.stats[kStatAmmo] = armed ? ps.ammo_clip[ps.weapon] : 0;
}

void place_at(const Entity& e, int32_t ms, float (&at)[3], float (&turn)[3]) {
  server::rtcw_path_at(e.pos, ms, at);
  server::rtcw_path_at(e.apos, ms, turn);
}

RtcwSceneIn scene_ask(const RtcwDemoView& v, int32_t time_ms, float between) {
  return {.entities = v.entities,
          .time_ms = time_ms,
          .own_client = v.player.client,
          .between = between,
          .wire = v.release == gc::RtcwRelease::kMulti,
          .worn = v.worn,
          .tags = v.tags.get(),
          .poles = v.poles};
}

// A file's number in the shared list, put there when it is new; 0: none.
int32_t listed_sound(DemoState& s, std::string_view name) {
  constexpr std::string_view kFolder = "sound/";
  if (name.starts_with(kFolder)) name.remove_prefix(kFolder.size());
  if (name.empty()) return 0;
  const auto at = std::find(s.sounds.begin() + 1, s.sounds.end(), name);
  const auto n = int32_t(at - s.sounds.begin());
  if (at == s.sounds.end()) s.sounds.emplace_back(name);
  return n;
}

// The sound a missile makes as it flies, or a match's dynamite once it is armed, by its number in
// the shared list; 0: none.
int32_t flight_sound(DemoState& s, const Play& p, const Entity& e) {
  constexpr int32_t kUnarmed = 4;  // added to the side of a stick only laid down
  // What an older game's monster sends flies without a sound.
  if (gc::rtcw_guest_sender(e.damage_flags) != nullptr) return 0;
  if (const RtcwWornLook* worn = worn_by(p, e))
    return listed_sound(s, rtcw_guest_sound(worn->flight));
  const int32_t weapon = weapon_of(p.release, e.weapon);
  std::string_view name = rtcw_weapon_sounds(weapon).flight;
  if (p.release == gc::RtcwRelease::kMulti && weapon == gc::kRtcwWeaponDynamite &&
      e.team < kUnarmed)
    name = kRtcwDynamiteTicks;
  return listed_sound(s, name);
}

// What drawn effects are heard as, and the darkness when a ghost reaches the player.
void effects_heard(DemoState& s, Play& p) {
  const RtcwEffectsTold told = rtcw_take_effects_told();
  s.takes_drawn_once = true;
  for (const DemoSound& sound : drawn_sounds().take_once()) {
    Entity who;
    who.number = sound.entity;
    Happened h;
    h.who = sound.entity >= 0 ? &who : nullptr;
    h.at[0] = sound.origin.x, h.at[1] = sound.origin.y, h.at[2] = sound.origin.z;
    start_sound(s, p, sound.name, RtcwChannel::kAuto, RtcwCueFrom::kEntity, h);
  }
  if (p.release == gc::RtcwRelease::kSingle)
    for (const RtcwEffectHurt& h : told.hurts)
      p.camera.words.push_back(std::format("cld {} {} {}", h.whom, h.by, int32_t(h.what)));
  if (told.dark_ms < 0) return;
  p.hud.dark_from = hud::rtcw_hud_dark(p.hud, p.time_ms);
  p.hud.dark_since = p.time_ms;
}

// Where stones that fall in the campaign find the player: the top of the box alone.
RtcwHead head_of(const Play& p, const Player& ps) {
  if (p.release != gc::RtcwRelease::kSingle) return {};
  constexpr float kDeep = 32;
  RtcwHead head{.entity = ps.client};
  for (size_t i = 0; i < 3; ++i) {
    head.least[i] = ps.origin[i] + ps.mins[i];
    head.most[i] = ps.origin[i] + ps.maxs[i];
  }
  head.least[2] = head.most[2] - kDeep;
  return head;
}

// The signs over the heads of those a snapshot tells of, as the one who watches is to see them.
std::vector<RtcwSign> signs_of(const Play& p, const RtcwDemoView& view) {
  constexpr size_t kSide = 3;
  const Player& ps = view.player;
  const RtcwSignEye looking{.release = p.release,
                            .side = ps.persistant[kSide],
                            .play_as = ps.stats[gc::kRtcwStatPlayerClass],
                            .health = ps.stats[gc::kRtcwStatHealth]};
  std::vector<RtcwSign> signs;
  for (const Entity& e : view.entities) {
    if (e.type != gc::kRtcwTypePlayer || e.client < 0) continue;
    const auto who = size_t(e.client);
    const bool known = p.match.texts && who < p.match.texts->players.size();
    RtcwSignCall call;
    if (who < p.match.spoke.size())
      call = {.until_ms = p.match.spoke[who].until, .picture = p.match.spoke[who].sign};
    const RtcwSign sign =
        rtcw_sign_over(e, known ? p.match.texts->players[who].side : 0, call, looking, p.time_ms);
    if (sign.picture != nullptr) signs.push_back(sign);
  }
  return signs;
}

RtcwBreath breath_told(const DemoState& s) {
  const auto rule = std::ranges::find(s.serverinfo, "g_enableBreath",
                                      &std::pair<std::string, std::string>::first);
  if (rule == s.serverinfo.end()) return RtcwBreath::kInTheCold;
  const int32_t told = g3::packet_number(rule->second);
  return told == 0 ? RtcwBreath::kNone : told == 1 ? RtcwBreath::kInTheCold : RtcwBreath::kAll;
}

// The shared state's entities off the snapshot: the map's moving parts are its to draw.
void list_entities(DemoState& s, Play& p, const RtcwDemoView& v) {
  for (DemoEntity& e : s.entities) e = {};
  for (DemoEntity& e : s.players) e = {};
  for (const Entity& e : v.entities) {
    DemoEntity& x = s.entities[size_t(e.number)];
    float at[3], turn[3];
    place_at(e, v.time_ms, at, turn);
    x.origin = {at[0], at[1], at[2]};
    x.angles = {turn[0], turn[1], turn[2]};
    x.frame = e.frame;
    x.effects = e.flags;
    x.solid = e.solid;
    x.present = true;
    x.own_drawn = true;
    x.dead = (e.flags & gc::kRtcwFlagDead) != 0;
    if (p.release == gc::RtcwRelease::kMulti) x.shot = rtcw_moment_shot(e, p.worn);
    if (e.type != gc::kRtcwTypePlayer || size_t(e.number) >= s.players.size()) continue;
    s.players[size_t(e.number)] = x;
    s.players[size_t(e.number)].vwep = e.weapon;
  }
  for (size_t n = 0; n < s.players.size(); ++n) s.players[n].gib = p.torn[n];
  p.torn.reset();
  for (const RtcwSceneBrush& b : v.scene.brushes) {
    DemoEntity& x = s.entities[size_t(b.entity)];
    x.model = brush_number(s, p, b.brush);
    x.origin = {b.origin[0], b.origin[1], b.origin[2]};
    x.angles = {b.angles[0], b.angles[1], b.angles[2]};
    x.own_drawn = false;
  }
}

// What the eye of `v`'s player is worked out from at `now_ms`; `held` and `turned` keep the place
// of the gun that holds it.
RtcwEyeNow eye_now(const RtcwDemoView& v, int32_t now_ms, int32_t frame_ms, float (&held)[3],
                   float (&turned)[3]) {
  RtcwEyeNow now{.ps = &v.player, .now_ms = now_ms, .frame_ms = frame_ms};
  now.jolted = view_jolt_strength() > 0;
  for (const Entity& e : v.entities) {
    if (v.player.view_locked != 0 && e.number == v.player.view_locked_entity) {
      place_at(e, now_ms, held, turned);
      now.holder_at = held, now.holder_angles = turned;
    }
    // Only the campaign has things that rumble.
    if (v.release == gc::RtcwRelease::kSingle && e.type == server::kRtcwTypeRumble)
      now.rumble = std::max(now.rumble, e.angles[2]);
  }
  return now;
}

// The eye through its kicks, dips and shakes, or the scene's camera.
void look(DemoState& s, Play& p, RtcwDemoView& v, int32_t frame_ms) {
  float held[3], turned[3];
  const RtcwEyeNow now = eye_now(v, p.time_ms, frame_ms, held, turned);
  RtcwEye copy = p.eye;  // of a player run on, whose own eye is further
  RtcwEye& own = p.run_on.on ? copy : p.eye;
  const RtcwEyeView eye = rtcw_eye_view(own, rtcw_own_view().stride, now, p.rng);
  if (v.player.damage_event != p.damage_event && own.blow_ms == p.time_ms) {
    constexpr int32_t kRedMs = 500;
    p.hud.hurt_until = p.time_ms + kRedMs;
    p.hud.hurt_pitch = own.blow_pitch;
    if (float way[3]; rtcw_blow_way(v.player, way))
      knock_blow(s.knocks, {way[0], way[1], way[2]}, float(v.player.damage_count));
  }
  p.damage_event = v.player.damage_event;
  v.sway = eye.weapon;
  s.eye = {eye.origin[0], eye.origin[1], eye.origin[2]};
  s.kick = {eye.angles[0] - s.angles.x, eye.angles[1] - s.angles.y, eye.angles[2] - s.angles.z};
  gc::RtcwCameraView seen;
  if (!gc::rtcw_scene_frame(p.camera, p.time_ms, seen)) return;
  v.camera = true;
  v.fov = seen.fov;
  v.camera_at = seen.at;
  v.camera_angles = seen.angles;
  s.eye = seen.at;
  s.angles = seen.angles;
  s.kick = {};
}

// The objective a match's player stands beside, said for as long as they do.
void near_told(Play& p, const RtcwDemoView& v) {
  if (p.release != gc::RtcwRelease::kMulti || !p.map || !p.texts) return;
  p.grounds.take(p.map->grounds, v.entities, *p.texts);
  const ge::shooter::PlaceHere here = p.grounds.near(v.player);
  if (!here.in) return;
  p.hud.objective.assign("You are near ").append(here.name).append("\n");
  p.hud.objective_since = p.time_ms;
}

void fades_of_camera(Play& p) {
  auto& fades = p.camera.fades;
  while (!fades.empty() && fades.front().at_ms <= p.time_ms) {
    const gc::RtcwCameraFade f = fades.front();
    fades.erase(fades.begin());
    p.hud.fade_from = hud::rtcw_hud_fade(p.hud, p.time_ms);
    p.hud.fade_to = f.to_black ? 1.0f : 0.0f;
    p.hud.fade_since = f.at_ms;
    p.hud.fade_ms = f.over_ms;
  }
}

// The sounds of the player's own state, which no event tells.
void own_state_heard(DemoState& s, Play& p, const Player& ps) {
  const bool match = p.release == gc::RtcwRelease::kMulti;
  const int32_t weapon = weapon_of(p.release, ps.weapon);
  const int32_t shooting =
      match ? int32_t{gc::kRtcwMpHandsFiring} : int32_t{gc::kRtcwSpHandsFiring};
  Happened h;
  h.who = &p.own;
  h.own = true;
  std::copy_n(ps.origin, 3, h.at);
  const RtcwOwnAsk ask{.time_ms = p.time_ms,
                       .match = match,
                       .firing_state = ps.weapon_state == shooting,
                       .big_gun = weapon == gc::kRtcwWeaponVenom && worn_by(p, p.own) == nullptr,
                       .dynamite = weapon == gc::kRtcwWeaponDynamite};
  for (const RtcwCue& c : rtcw_own_heard(p.own_sounds, ps, ask))
    start_sound(s, p, c.name, c.channel, c.from, h);
  if (!match || !p.match.texts) return;
  constexpr size_t kSide = 3;
  const hud::RtcwMatchTexts& t = *p.match.texts;
  const std::string_view called =
      rtcw_match_called(p.calls, {.time_ms = p.time_ms - t.begun,
                                  .limit_minutes = t.limit_minutes,
                                  .side = ps.persistant[kSide],
                                  .over = ps.move_type == gc::kRtcwMoveIntermission,
                                  .winner = t.winner});
  if (!called.empty()) start_sound(s, p, called, RtcwChannel::kAnnouncer, RtcwCueFrom::kEars, h);
}

// What the hands play in the campaign, whose snapshots leave it to the player's own machine: told
// by the state of the hands, each shot and each change starting its clip anew.
int32_t hands_play(const Play& p, const Player& ps, HandsPlayed& was) {
  int32_t clip = gc::kRtcwHandsIdle1;
  switch (ps.weapon_state) {
    case gc::kRtcwSpHandsRaising:
    case gc::kRtcwSpHandsRaisingToReload:
      clip = gc::kRtcwHandsRaise;
      break;
    case gc::kRtcwSpHandsDropping:
    case gc::kRtcwSpHandsDroppingToReload:
      clip = gc::kRtcwHandsDrop;
      break;
    case gc::kRtcwSpHandsFiring:
    case gc::kRtcwSpHandsFiringAlt: {
      const bool dry = ps.weapon > 0 && ps.ammo_clip[ps.weapon] == 0;
      const bool left = ps.weapon == gc::kRtcwWeaponAkimbo && !p.second_pistol;
      clip = left ? gc::kRtcwHandsAttack2 : dry ? gc::kRtcwHandsAttackLast : gc::kRtcwHandsAttack1;
      break;
    }
    case gc::kRtcwSpHandsReloading:
      clip = gc::kRtcwHandsReload1;
      break;
    default:
      break;
  }
  const bool shot = was.shot_ms != p.shot_ms && clip != gc::kRtcwHandsIdle1;
  was.shot_ms = p.shot_ms;
  if (shot || (was.anim & ~gc::kRtcwAnimToggle) != clip)
    was.anim = ((was.anim & gc::kRtcwAnimToggle) ^ gc::kRtcwAnimToggle) | clip;
  return was.anim;
}

// Whether the hands are putting a weapon away or taking one out, and since when: a change is timed
// from where it is first seen. One already under way when the level opens is not shown.
void change_told(const Play& p, const Player& ps, int32_t now_ms, HandsPlayed& was,
                 RtcwHeldTold& told) {
  const int32_t state = ps.weapon_state;
  const bool single = p.release == gc::RtcwRelease::kSingle;
  const bool raising =
      single ? state == gc::kRtcwSpHandsRaising || state == gc::kRtcwSpHandsRaisingToReload
             : state == gc::kRtcwMpHandsRaising;
  const bool dropping =
      single ? state == gc::kRtcwSpHandsDropping || state == gc::kRtcwSpHandsDroppingToReload
             : state == gc::kRtcwMpHandsDropping;
  const int32_t before = std::exchange(was.state, state);
  if (before != state || now_ms < was.change_from_ms) {
    was.change_from_ms = now_ms;
    was.change_for_ms = before < 0 ? 0 : ps.weapon_time;
  }
  if ((!raising && !dropping) || was.change_for_ms <= 0) return;
  told.change_from_ms = was.change_from_ms;
  told.change_for_ms = was.change_for_ms;
  told.raising = raising;
}

// The weapon in the player's hand, for the frame's things to draw.
RtcwHeldTold hand_of(const Play& p, const RtcwDemoView& v, HandsPlayed& played) {
  const Player& ps = v.player;
  constexpr size_t kKeptSide = 3;
  const bool match = p.release == gc::RtcwRelease::kMulti;
  const int32_t scope =
      match ? int32_t{gc::kRtcwMpWeaponSniperrifle} : int32_t{gc::kRtcwWeaponSniperrifle};
  const int32_t shooting = p.release == gc::RtcwRelease::kSingle ? int32_t{gc::kRtcwSpHandsFiring}
                                                                 : int32_t{gc::kRtcwMpHandsFiring};
  RtcwHeldTold told;
  told.weapon = rtcw_play_held(p.release, ps.weapon);
  told.axis = match && ps.persistant[kKeptSide] == hud::kRtcwAxis;
  told.anim = p.release == gc::RtcwRelease::kSingle ? hands_play(p, ps, played) : ps.weapon_anim;
  told.shot_at_ms = p.shot_ms;
  Player hands = ps;
  hands.weapon = told.weapon;
  told.shown = !rtcw_held_hidden(hands, {.chosen = told.weapon, .scene = v.camera});
  told.firing = (ps.entity_flags & kFiringBit) != 0;
  told.shooting = ps.weapon_state == shooting;
  told.owns_scope = (uint32_t(ps.weapons[scope / 32]) >> (scope % 32) & 1) != 0;
  told.second_pistol = p.second_pistol;
  std::copy_n(ps.origin, 3, told.lit_at);
  rtcw_reload_told(p.release, ps, told);
  change_told(p, ps, v.time_ms, played, told);
  std::copy_n(ps.velocity, 3, told.velocity);
  told.grounded = ps.ground_entity != gc::kRtcwEntityNone;
  told.quad = ps.powerups[gc::kRtcwPowerQuad] != 0;
  told.suit = ps.powerups[gc::kRtcwPowerBattlesuit] != 0;
  told.unseen = ps.powerups[gc::kRtcwPowerInvis] != 0;
  told.sway = v.sway;
  return told;
}

// The step's swing and the landing's dip between two frames; a new step or landing is taken whole.
void sway_between(const RtcwHeldSway& from, const RtcwHeldSway& to, float f, RtcwHeldSway& out) {
  out = from;
  const auto mix = [f](float a, float b) { return a + (b - a) * f; };
  out.lean = mix(from.lean, to.lean);
  out.speed = mix(from.speed, to.speed);
  if (from.odd_step == to.odd_step) out.bob = mix(from.bob, to.bob);
  for (size_t k = 0; k < 3; ++k) out.kick[k] = mix(from.kick[k], to.kick[k]);
}

// The fog at the view's own moment.
void view_fog_now(RtcwDemoView& v) {
  v.fog = {};
  if (!v.map) return;
  v.fog = rtcw_frame_fog(v.fade.at(v.time_ms), v.map->sky);
  v.fog.scene = v.map->scene;
  if (v.scene.night) rtcw_night_fog(v.fog);
}

// What the guns sound like as long as they are held or fire, and as they start and stop.
void guns_heard(DemoState& s, Play& p, const RtcwDemoView& v) {
  constexpr float kEyes = 40;
  std::vector<RtcwGunHolder> who;
  for (const Entity& e : v.entities) {
    const bool body = e.type == gc::kRtcwTypePlayer;
    if (!body && e.type != gc::kRtcwTypeFireTrap && e.type != gc::kRtcwTypeFireEmitter) continue;
    RtcwGunHolder& g = who.emplace_back(RtcwGunHolder{
        .told = &e,
        .weapon = body && worn_by(p, e) == nullptr ? weapon_of(p.release, e.weapon) : 0,
        .body = body});
    float at[3], turn[3];
    place_at(e, v.time_ms, at, turn);
    std::ranges::copy(at, g.at.begin());
    std::ranges::copy(turn, g.angles.begin());
    if (body) g.at[2] += kEyes;
  }
  step_rtcw_gun_voices(p.gun_voices, who, v.time_ms, p.rng);
  for (const RtcwGunCue& c : p.gun_voices.cues) {
    const bool own = c.entity >= 0;
    const auto e = std::ranges::find(v.entities, c.entity, &Entity::number);
    // The player's own barrels are heard with its other sounds (rtcw_own_sounds.hpp).
    if (own && (e == v.entities.end() || c.entity == v.player.client)) continue;
    Happened h{.who = own ? &*e : &p.own};
    std::ranges::copy(c.at, std::begin(h.at));
    start_sound(s, p, c.name, RtcwChannel::kWeapon,
                own ? RtcwCueFrom::kEntity : RtcwCueFrom::kPlace, h);
  }
}

// The sound `e` makes for as long as it does, by its number in the shared list; 0: none.
int32_t lasting_sound(DemoState& s, Play& p, const Entity& e) {
  if (e.loop_sound <= 0 || e.loop_sound >= kListed)
    return e.type == kTypeMissile ? flight_sound(s, p, e) : 0;
  const std::string& name = text_of(p, kTextSounds + e.loop_sound);
  if (rtcw_sound_is_file(name)) return e.loop_sound;
  const RtcwSoundScript* script = p.sounds.find(name);
  const bool named = script != nullptr && !script->recordings.empty();
  return named ? listed_sound(s, script->recordings.front().file) : e.loop_sound;
}

// What a worn weapon hums with, as it is held or only while it fires.
int32_t worn_hum(DemoState& s, const Play& p, const Entity& e) {
  const RtcwWornLook* worn = e.type == gc::kRtcwTypePlayer ? worn_by(p, e) : nullptr;
  if (worn == nullptr || (e.flags & gc::kRtcwFlagDead) != 0) return 0;
  const bool hums = worn->hums_held || (e.flags & kFiringBit) != 0;
  return listed_sound(s, rtcw_guest_sound(hums ? worn->hum : worn->rest_hum));
}

// A worn weapon whose fire is begun or let go: barrels that turn up and run down.
void worn_turns_heard(DemoState& s, Play& p, const Entity& e, const float (&at)[3]) {
  const RtcwWornLook* worn = e.type == gc::kRtcwTypePlayer ? worn_by(p, e) : nullptr;
  Seen& was = p.seen[size_t(e.number)];
  const bool fires = worn != nullptr && (e.flags & kFiringBit) != 0;
  if (std::exchange(was.fires, fires) == fires || worn == nullptr) return;
  const std::string file = rtcw_guest_sound(fires ? worn->starts : worn->stops);
  if (file.empty()) return;
  Happened h;
  h.who = &e;
  std::copy_n(at, 3, h.at);
  start_sound(s, p, file, RtcwChannel::kAuto, RtcwCueFrom::kEntity, h);
}

// Which game's weapons are worn, off the server's words, and whether they can be heard.
void worn_told(Play& p) {
  const gc::RtcwWorn* worn =
      gc::rtcw_worn(g3::packet_info_value(text_of(p, kTextSystem), "sv_wear"), p.release);
  if (worn == p.worn && p.files.get() == p.worn_files) return;
  p.worn = worn;
  p.worn_files = p.files.get();
  p.worn_heard = worn != nullptr && p.files && p.files->has &&
                 std::ranges::all_of(rtcw_worn_looks(gc::rtcw_worn_id(*worn)), [&p](const auto& l) {
                   return l.fire.empty() || p.files->has(l.fire);
                 });
}

// Everything that lasts, as it reaches the eye: a voice a recording, on the slots past the
// snapshot's entities.
void loops_heard(DemoState& s, Play& p, const RtcwDemoView& v) {
  constexpr int32_t kSpeaker = 7, kBrushSolid = 0xffffff;
  constexpr float kLoudest = 255;
  std::vector<RtcwLoop> loops;
  for (const Entity& e : v.entities) {
    const int32_t sound = lasting_sound(s, p, e);
    if (sound == 0) continue;
    float at[3], turn[3];
    place_at(e, v.time_ms, at, turn);
    RtcwLoop& l = loops.emplace_back(RtcwLoop{.sound = sound, .at = {at[0], at[1], at[2]}});
    if (e.type == kSpeaker) {
      if (e.damage_flags > 0) l.reach = float(e.damage_flags);
    } else if (e.solid == kBrushSolid && p.map && size_t(e.model) < p.map->middles.size()) {
      l.at = l.at + p.map->middles[size_t(e.model)];  // a part of the map is built in its place
    }
  }
  for (const Entity& e : v.entities) {
    if (e.type != gc::kRtcwTypePlayer) continue;
    float at[3], turn[3];
    place_at(e, v.time_ms, at, turn);
    worn_turns_heard(s, p, e, at);
    const int32_t hum = worn_hum(s, p, e);
    if (hum == 0) continue;
    loops.push_back({.sound = hum, .at = {at[0], at[1], at[2]}});
  }
  for (const RtcwGunLoop& l : p.gun_voices.loops)
    loops.push_back(
        {.sound = listed_sound(s, l.file), .at = {l.at[0], l.at[1], l.at[2]}, .volume = l.volume});
  rtcw_hear_loops(p.loops, loops, s.eye);
  for (size_t n = 0; n < kRtcwLoopSeats; ++n) {
    DemoEntity& x = s.entities[size_t(gc::kRtcwMaxEntities) + n];
    x = {};
    const RtcwLoopHeard& l = p.loops.seats[n];
    if (l.sound == 0) continue;
    x.origin = l.at;
    x.loop = l.sound;
    x.loop_volume = int(std::lround(l.volume * kLoudest));
    x.loop_attenuation = 0;  // the distance is in its loudness
    x.present = x.own_drawn = true;
  }
}

// How fast he falls, for when he lands: the state that tells the landing stands on the ground.
void fall_seen(Play& p, const Player& ps) {
  if (ps.ground_entity == gc::kRtcwEntityNone) p.falling = std::max(0.0F, -ps.velocity[2]);
}

void read_shot(DemoState& s, Play& p, const Shot& shot) {
  const int32_t frame_ms = p.time_ms > 0 ? shot.time_ms - p.time_ms : kFirstFrameMs;
  p.time_ms = shot.time_ms;
  camera_opens(s, p);
  worn_told(p);
  if (p.book_due) write_book(s, p);
  if (p.match_due) write_match(p);
  if (auto map = shared_map().held(); map != p.map) {
    p.map = std::move(map);
    p.grounds = {};
    p.fade = {};
    fog_told(p);
  }
  place(s, p, shot);

  // The watched player is in no snapshot: an entity is made of their state.
  const Player& ps = shot.player;
  const int32_t told = p.fight.told;
  rtcw_own_fight_state(p.fight, ps, p.release);
  s.hits += p.fight.told - told;
  if (p.own_client != ps.client || p.keep.old_event_sequence > ps.event_sequence) {
    p.own = {};
    p.keep = {};
    p.keep.old_event_sequence = p.keep.entity_event_sequence = ps.event_sequence;
  }
  Player copy = ps;
  gc::rtcw_player_to_entity(copy, p.keep, p.own, p.release, false);
  if (p.release == gc::RtcwRelease::kMulti)
    copy.cursor_hint = int32_t(gc::rtcw_mp_hint_of(copy.cursor_hint));

  for (const Entity& e : shot.entities) {
    float at[3], turn[3];
    place_at(e, p.time_ms, at, turn);
    take_entity_events(s, p, e, at);
  }
  take_own_events(s, p, ps);
  fall_seen(p, ps);
  own_state_heard(s, p, ps);
  effects_heard(s, p);
  std::bitset<gc::kRtcwMaxEntities> here;
  auto view = std::make_shared<RtcwDemoView>();
  for (const Entity& e : shot.entities) {
    here.set(size_t(e.number));
    if (e.number != ps.client) view->entities.push_back(e);
  }
  view->entities.push_back(p.own);
  for (size_t n = 0; n < p.seen.size(); ++n) {
    p.seen[n].here = here[n];
    if (!here[n]) p.seen[n].event = 0;  // back again, its single event is news
  }
  view->release = p.release;
  view->time_ms = p.time_ms;
  view->texts = p.texts;
  view->worn = p.worn;
  view->swaps = text_of(p, kTextSwaps) + p.swaps;
  view->message = shot.message;
  view->command = shot.command;
  view->held_back = (shot.flags & ge::gen3::kSnapRateDelayed) != 0;
  view->book = p.book;
  view->tags = p.files ? p.files->tags : nullptr;
  view->player = copy;
  // A jump takes more of his breath at once than any sprint does, and says nothing of it.
  constexpr int32_t kJumpTakes = 1000;
  if (const RtcwDemoView* const was = rtcw_demo_view(s);
      was != nullptr && was->player.client == copy.client) {
    const int32_t spent = was->player.sprint_time - copy.sprint_time;
    view->sprints = spent >= kJumpTakes ? was->sprints : spent > 0;
    view->sprinted = was->sprints;
  }
  view->own_steps = p.own_steps;
  if (p.release == gc::RtcwRelease::kMulti) rtcw_poles_seen(view->entities, p.time_ms, p.poles);
  view->poles = p.poles;
  rtcw_scene(*p.book, scene_ask(*view, p.time_ms, 1), &view->scene);
  list_entities(s, p, *view);
  guns_heard(s, p, *view);

  look(s, p, *view, std::max(frame_ms, 0));
  loops_heard(s, p, *view);
  near_told(p, *view);
  view->scene.hand = hand_of(p, *view, p.hands);
  view->scene.head = head_of(p, copy);
  view->scene.night = rtcw_sees_by_night(p.release, copy.weapon, copy.stats[gc::kRtcwStatHealth]);
  view->scene.breath = breath_told(s);
  view->scene.signs = signs_of(p, *view);
  fades_of_camera(p);
  hud::rtcw_hud_watch(copy, p.time_ms, p.hud);
  p.hud.chosen = ps.weapon;
  view->hud = p.hud;
  view->match = p.match;
  view->deaths = std::exchange(p.deaths, {});
  view->taken_item = p.taken_item;
  view->music = p.music;
  view->pages = p.pages;
  view->fight = p.fight;
  view->map = p.map;
  p.fade.at(p.time_ms);  // the next turn starts from the fog seen now
  view->fade = p.fade;
  view_fog_now(*view);
  view->waits = p.waits;
  view->to_server = std::exchange(p.camera.words, {});
  s.module_view = std::move(view);
  rtcw_tell_own_hand(s);
  rtcw_tell_own_shot(s, p.shot_ms);
  ++s.frames;
}

// The next message of whichever release into the state: a frame, the end, or null for more.
template <class R>
std::optional<DemoRead> read_message(Demo& d, Play& p, RtcwDemoReader<R>& r, std::string& error) {
  r.file = d.bytes;
  r.at = d.pos;
  const size_t block = d.pos;
  const RtcwDemoRead got = rtcw_demo_next(r, error);
  d.pos = r.at;
  if (got == RtcwDemoRead::error) return DemoRead::error;
  if (got == RtcwDemoRead::end) {
    if (d.growing && !r.marked) {  // the stream's next block is still on its way
      r.cut = false;
      return DemoRead::end;
    }
    d.truncated |= r.cut;
    d.ended = true;
    return DemoRead::end;
  }
  std::vector<std::string>& strings = r.stream.game.strings;
  // A hub's seat is shown an empty match while its server still lets it in: no level yet.
  const bool in_level = !strings[size_t(kTextServer)].empty();
  if (r.news.game_state && in_level) {
    new_level(d, p, strings, r.stream.game.baselines, r.stream.game.client);
    rtcw_demo_began(r.file.subspan(block, r.at - block), d.state.recorded_start);
  }
  if (!r.news.watched.empty()) d.state.watched.take(r.news.watched);
  for (int32_t n = r.news.first_command; n <= r.news.last_command; ++n)
    take_command(d, p, strings, r.stream.command(n));
  net::gen3_voice_read(r.news.tail, d.state.voice);
  const bool drawn = r.news.snapshot_valid && in_level && d.state.levels > 0 &&
                     (r.stream.newest.flags & g3::kSnapNotActive) == 0;
  if (!drawn) return std::nullopt;
  read_shot(d.state, p, shot_of(r.stream));
  return DemoRead::frame;
}

// Whether `bytes` are a recording of `release`: the first level that names its protocol says so.
// One that names none (a level not told yet) is the release whose messages after it read.
template <class R>
bool opens_as(std::span<const uint8_t> bytes, gc::RtcwRelease release) {
  RtcwDemoReader<R> r;
  r.file = bytes;
  std::string why;
  bool levels = false;
  for (;;) {
    const RtcwDemoRead got = rtcw_demo_next(r, why);
    if (got == RtcwDemoRead::end) return levels;
    if (got == RtcwDemoRead::error) return false;
    levels = levels || r.news.game_state;
    if (!levels) return false;
    if (!r.news.game_state) continue;
    const std::string named =
        g3::packet_info_value(r.stream.game.strings[size_t(kTextServer)], "protocol");
    if (!named.empty()) return g3::packet_number(named) == gc::rtcw_protocol(release);
  }
}

void glide(gc::RtcwTrajectory& to, const gc::RtcwTrajectory& from, float f, bool turns) {
  if (to.kind != gc::kRtcwTrInterpolate || from.kind != gc::kRtcwTrInterpolate) return;
  constexpr float kRound = 360;
  for (size_t k = 0; k < 3; ++k) {
    float way = to.base[k] - from.base[k];
    if (turns) way -= kRound * std::round(way / kRound);
    to.base[k] = from.base[k] + way * f;
  }
}

// A scene's camera on its way; one that jumped (a cut) is where it was until it is there.
void camera_between(const RtcwDemoView& a, const RtcwDemoView& b, float f, RtcwDemoView& out) {
  constexpr float kCut = 128, kRound = 360;
  const ge::shooter::Vec3f way = b.camera_at - a.camera_at;
  if (std::abs(way.x) > kCut || std::abs(way.y) > kCut || std::abs(way.z) > kCut) {
    out.camera_at = a.camera_at;
    out.camera_angles = a.camera_angles;
    out.fov = a.fov;
    return;
  }
  const auto turn = [f](float from, float to) {
    const float by = to - from;
    return from + (by - kRound * std::round(by / kRound)) * f;
  };
  out.camera_at = a.camera_at + way * f;
  out.camera_angles = {turn(a.camera_angles.x, b.camera_angles.x),
                       turn(a.camera_angles.y, b.camera_angles.y),
                       turn(a.camera_angles.z, b.camera_angles.z)};
  out.fov = a.fov + (b.fov - a.fov) * f;
}

RtcwDemoView& own_copy(std::shared_ptr<DemoModuleView>& drawn, const RtcwDemoView& of) {
  auto* held = drawn.use_count() == 1 ? dynamic_cast<RtcwDemoView*>(drawn.get()) : nullptr;
  if (held == nullptr) {
    auto made = std::make_shared<RtcwDemoView>(of);
    held = made.get();
    drawn = std::move(made);
  } else {
    *held = of;
  }
  return *held;
}

}  // namespace

void rtcw_play_files(std::shared_ptr<const RtcwPlayFiles> files) {
  shared_files().set(std::move(files));
}

void rtcw_play_map(std::shared_ptr<const RtcwPlayMap> map) { shared_map().set(std::move(map)); }

void rtcw_play::greeted(std::string map, JoinGreeting told) {
  shared_greeting().set(
      std::make_shared<const Greeting>(Greeting{std::move(map), std::move(told)}));
}

JoinGreeting rtcw_play_greeting(std::string_view map) {
  const auto held = shared_greeting().held();
  return held && held->map == map ? held->told : JoinGreeting{};
}

void rtcw_play_starts() { ++shared_starts(); }
int32_t rtcw_play_started() { return shared_starts(); }

std::optional<gc::RtcwRelease> rtcw_recording_release(std::span<const uint8_t> bytes) {
  if (opens_as<net::RtcwSpRecords>(bytes, gc::RtcwRelease::kSingle))
    return gc::RtcwRelease::kSingle;
  if (opens_as<net::RtcwMpRecords>(bytes, gc::RtcwRelease::kMulti)) return gc::RtcwRelease::kMulti;
  return std::nullopt;
}

bool rtcw_play_open(std::span<const uint8_t> bytes, Demo& d) {
  const std::optional<gc::RtcwRelease> release = rtcw_recording_release(bytes);
  if (release) rtcw_play_begin(d, *release);
  return release.has_value();
}

void rtcw_play_begin(Demo& d, gc::RtcwRelease release) {
  auto p = std::make_unique<Play>();
  p->release = release;
  p->starts = shared_starts();
  if (release == gc::RtcwRelease::kMulti) p->reader.emplace<1>();
  d.state.format = DemoFormat::q3;  // the engine generation's; `module` says whose
  d.state.module = &rtcw_client_module;
  d.state.protocol = gc::rtcw_protocol(release);
  d.state.view_height = 40;
  d.pos = 0;
  d.module_state.state = std::move(p);
}

void rtcw_play_begin(Demo& d) {
  rtcw_play_begin(d, rtcw_recording_release(d.bytes).value_or(gc::RtcwRelease::kSingle));
}

const g3::ServerStream<net::RtcwMpRecords>* rtcw_match_stream(const Demo& d) {
  const auto* p = dynamic_cast<const Play*>(d.module_state.state.get());
  const auto* match = p ? std::get_if<1>(&p->reader) : nullptr;
  return match ? &match->stream : nullptr;
}

DemoRead rtcw_play_next(Demo& d, std::string& error) {
  Play* p = play_of(d);
  if (p == nullptr) {
    error = "the recording was not begun as Return to Castle Wolfenstein's";
    return DemoRead::error;
  }
  if (auto files = shared_files().held(); files != p->files) {
    p->files = std::move(files);
    p->sounds = p->files ? p->files->sounds : RtcwSoundBook{};
  }
  if (const int32_t starts = shared_starts();
      std::exchange(p->starts, starts) != starts && p->waits) {
    p->waits = false;
    p->hud.fade_from = 1;
    p->hud.fade_to = 0;
    p->hud.fade_since = p->time_ms;
    p->hud.fade_ms = kStartsOverMs;
  }
  for (;;) {
    const std::optional<DemoRead> read =
        std::visit([&](auto& r) { return read_message(d, *p, r, error); }, p->reader);
    if (read) return *read;
  }
}

const RtcwDemoView* rtcw_demo_view(const DemoState& s) {
  return s.module == &rtcw_client_module ? dynamic_cast<const RtcwDemoView*>(s.module_view.get())
                                         : nullptr;
}

void rtcw_look_ahead(Demo& d, const gc::RtcwPlayerState& ahead, ge::shooter::Vec3f at,
                     RtcwDemoView& v) {
  Play* p = play_of(d);
  if (p == nullptr) return;
  v.player = ahead;
  v.player.origin[0] = at.x, v.player.origin[1] = at.y, v.player.origin[2] = at.z;
  hear_own_ahead(d.state, *p, ahead);
  v.own_steps = p->own_steps;
  fall_seen(*p, ahead);
  RunOn& run = p->run_on;
  if (!std::exchange(run.on, true)) run.eye_ms = p->time_ms;
  const int32_t now_ms = std::max(ahead.command_time, run.eye_ms);
  float held[3], turned[3];
  const RtcwEyeNow now =
      eye_now(v, now_ms, now_ms - std::exchange(run.eye_ms, now_ms), held, turned);
  const RtcwEyeView seen = rtcw_eye_view(p->eye, rtcw_own_view().stride, now, p->rng);
  DemoState& s = d.state;
  s.eye = {seen.origin[0], seen.origin[1], seen.origin[2]};
  s.kick = {seen.angles[0] - ahead.view_angles[0], seen.angles[1] - ahead.view_angles[1],
            seen.angles[2] - ahead.view_angles[2]};
  s.velocity = {ahead.velocity[0], ahead.velocity[1], ahead.velocity[2]};
  // The hand is drawn on the picture's clock, which the run ahead is in front of.
  v.sway = seen.weapon;
  v.sway.now_ms = v.time_ms;
  v.scene.hand = hand_of(*p, v, run.hands);
  if (p->shot_ms != 0) v.scene.hand.shot_at_ms = p->shot_ms - (now_ms - v.time_ms);
  v.scene.hand.reloaded_at_ms -= now_ms - v.time_ms;
  rtcw_tell_own_shot(s, p->shot_ms);
}

void rtcw_look_told(Demo& d) {
  Play* p = play_of(d);
  if (p == nullptr || !std::exchange(p->run_on.on, false)) return;
  p->shot_ms = std::min(p->shot_ms, p->time_ms);
}

void rtcw_switch_heard(DemoState& s, const RtcwSwitch& change) {
  constexpr const char* kSounds[] = {"weapons/change.wav", "weapons/luger/silencerattatch.wav",
                                     "weapons/luger/silencerremove.wav"};
  DemoSound sound;
  sound.entity = s.player;
  sound.channel = int(RtcwChannel::kWeapon);
  sound.name = kSounds[size_t(change.sound)];
  // Of the games worn, only Quake III Arena's players hear their own change.
  if (const RtcwDemoView* v = rtcw_demo_view(s); v != nullptr && v->worn != nullptr) {
    if (gc::rtcw_worn_id(*v->worn) != "q3") return;
    sound.name = "worn:weapons/change.wav";
  }
  sound.attenuation = 0;
  sound.origin = s.eye;
  s.started.push_back(sound);
}

FrameThings rtcw_frame_things(const DemoState& s) {
  const RtcwDemoView* v = rtcw_demo_view(s);
  if (v == nullptr) return {};
  FrameThings things;
  things.scene = &v->scene;
  things.figures = s.figure_keys;
  if (v->map && rtcw_own_view().fog) things.distance_fog = &v->fog;
  things.material_swaps = v->swaps;
  things.unlit = v->scene.night;
  things.own_steps = v->own_steps;
  return things;
}

void rtcw_view_between(const DemoModuleView& from, const DemoModuleView& to, float f,
                       std::shared_ptr<DemoModuleView>& drawn, const DemoViewAround& /*around*/) {
  const auto& a = static_cast<const RtcwDemoView&>(from);
  const auto& b = static_cast<const RtcwDemoView&>(to);
  RtcwDemoView& out = own_copy(drawn, b);
  if (!out.book || a.time_ms > b.time_ms) return;
  constexpr int32_t kPlayers = 64;  // the numbers of theirs
  // Both lists are in the order of the entities' numbers but for the player's own, the last.
  size_t at = 0;
  for (Entity& e : out.entities) {
    if (at < a.entities.size() && &e == &out.entities.back()) at = a.entities.size() - 1;
    while (at + 1 < a.entities.size() && a.entities[at].number < e.number) ++at;
    if (at >= a.entities.size() || a.entities[at].number != e.number) continue;
    const Entity& was = a.entities[at];
    if (((was.flags ^ e.flags) & kJumpedBit) != 0) continue;
    gc::RtcwTrajectory from_there = was.pos;
    if (e.number < kPlayers && e.pos.kind == gc::kRtcwTrLinearStop &&
        was.pos.kind == gc::kRtcwTrLinearStop)  // a player told with its way ahead
      e.pos.kind = from_there.kind = gc::kRtcwTrInterpolate;
    glide(e.pos, from_there, f, false);
    glide(e.apos, was.apos, f, true);
  }
  // What the hands do is the earlier frame's until the later one is reached.
  out.scene.hand = a.scene.hand;
  out.scene.head = a.scene.head;
  out.scene.night = a.scene.night;
  out.scene.breath = a.scene.breath;
  sway_between(a.scene.hand.sway, b.scene.hand.sway, f, out.scene.hand.sway);
  out.time_ms = a.time_ms + int32_t(float(b.time_ms - a.time_ms) * f);
  if (a.camera && b.camera) camera_between(a, b, f, out);
  rtcw_scene(*out.book, scene_ask(out, out.time_ms, f), &out.scene);
  view_fog_now(out);
}

void rtcw_view_late(const DemoModuleView& to, float late_s,
                    std::shared_ptr<DemoModuleView>& drawn) {
  RtcwDemoView& out = own_copy(drawn, static_cast<const RtcwDemoView&>(to));
  if (!out.book) return;
  out.time_ms += int32_t(late_s * 1000);
  rtcw_scene(*out.book, scene_ask(out, out.time_ms, 1), &out.scene);
  view_fog_now(out);
}

}  // namespace shooters_edge::client
