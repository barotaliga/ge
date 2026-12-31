// Return to Castle Wolfenstein's switches (rtcw_game_switches.hpp).
//
// ge:summary Return to Castle Wolfenstein's switches: relays, delays, triggers, speakers, smoke
// ge:keywords rtcw switch relay delay trigger speaker smoke rumble target use-area
// ge:skill shooter
// ge:test tests/rtcw_game_switches_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_switches.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_doorway.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_wake.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flags.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kSoonMs = 100;  // how long a thing goes on being there once it is done
constexpr int32_t kStepMs = 50;

std::string_view text_of(const RtcwSpEntity& e, std::string_view key) {
  return rtcw_sp_spawn_value(e.pairs, key);
}

float number_of(const RtcwSpEntity& e, std::string_view key, float otherwise) {
  const std::string_view text = text_of(e, key);
  return text.empty() ? otherwise : std::strtof(std::string(text).c_str(), nullptr);
}

int32_t sound_of(RtcwGameRules& r, std::string_view name) {
  return name.empty() ? 0 : rtcw_file_number(r, kRtcwSpTextSounds, name);
}

RtcwSwitch* find(RtcwGameRules& r, int32_t entity) {
  for (RtcwSwitch& s : r.switches.all)
    if (s.entity == entity && !s.spent) return &s;
  return nullptr;
}

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }

void sound_at(RtcwGameRules& r, sh::Vec3f at, int32_t sound) {
  if (sound != 0) rtcw_tell(r, at, kRtcwSpEventSound).s.event_parm = sound;
}

// Level ms the switch acts again: its wait from now, more or less.
int32_t next_time(RtcwGameRules& r, const RtcwSwitch& s) {
  const auto swing = float(ge::core::range(r.dice, -1, 1));
  return r.game.level_time + int32_t((s.wait + s.spread * swing) * 1000.0f);
}

void read_wait(RtcwSwitch& s, const RtcwSpEntity& e, float wait, float spread) {
  constexpr float kOdd = 100;
  s.wait = number_of(e, "wait", wait);
  s.spread = number_of(e, "random", spread);
  if (s.spread >= s.wait && s.wait >= 0) s.spread = s.wait - kOdd;
}

// The entity out of the level: nobody sees, meets or uses it any more.
void take_away(RtcwGameRules& r, int32_t entity) {
  RtcwEnt& e = ent_of(r, entity);
  if (e.r.linked) g3::space_unlink(r.space, e);
  e.s.pos.kind = e.s.apos.kind = gc::kRtcwTrStationary;
  for (RtcwBreakable& b : r.breaks.all)
    if (b.entity == entity) b.state = RtcwBreakState::kGone;
  for (RtcwItemOut& i : r.items.all)
    if (i.entity == entity && !i.dropped) i.there = false, i.back_ms = 0;
  if (RtcwSwitch* s = find(r, entity)) s->spent = true;
  rtcw_door_gone(r.door_parts, entity);
  r.game.sp[size_t(entity)] = {};
}

void use_targets(RtcwGameRules& r, int32_t entity, int32_t user) {
  rtcw_use_named(r, r.game.sp[size_t(entity)].target, entity, user);
}

// A relay: whether `user` may pass, its key taken when the relay takes keys.
bool relay_passes(RtcwGameRules& r, const RtcwSwitch& s, int32_t flags, int32_t user) {
  constexpr int32_t kWithout = 8, kTakes = 16;
  if (s.key == kRtcwDoorKeyNone || !rtcw_is_body(r, user)) return true;
  if (s.key >= kRtcwDoorKeyLocked) return false;
  int32_t& keys = r.game.clients[size_t(user)].stats[gc::kRtcwStatKeys];
  const int32_t bit = 1 << s.key;
  if (((keys & bit) != 0) == ((flags & kWithout) != 0)) return false;
  if ((flags & kTakes) != 0) keys &= ~bit;
  return true;
}

void use_relay(RtcwGameRules& r, const RtcwSwitch& s, const RtcwSpEntity& e, int32_t user) {
  constexpr int32_t kAxisOnly = 1, kAlliesOnly = 2, kPicks = 4;
  if (rtcw_is_body(r, user)) {
    const int32_t team = r.game.clients[size_t(user)].persistant[kRtcwKeptTeam];
    if ((e.spawnflags & kAxisOnly) != 0 && team != kRtcwTeamAxis) return;
    if ((e.spawnflags & kAlliesOnly) != 0 && team != kRtcwTeamAllies) return;
  }
  if ((e.spawnflags & kPicks) != 0) {
    std::vector<int32_t> named;
    for (const RtcwSpEntity& other : r.game.sp)
      if (other.number >= 0 && !e.target.empty() && g3::same_word(other.target_name, e.target))
        named.push_back(other.number);
    if (!named.empty()) rtcw_use_entity(r, named[ge::core::pick_index(r.dice, named.size())], user);
    return;
  }
  if (!relay_passes(r, s, e.spawnflags, user)) {
    sound_at(r, ent_of(r, s.entity).r.origin, s.sound);
    return;
  }
  use_targets(r, s.entity, user);
}

void use_speaker(RtcwGameRules& r, const RtcwSwitch& s, int32_t flags, int32_t user) {
  constexpr int32_t kLoops = 1 | 2, kEverywhere = 4, kOnUser = 8;
  RtcwEnt& e = ent_of(r, s.entity);
  if ((flags & kLoops) != 0) {
    e.s.loop_sound = e.s.loop_sound != 0 ? 0 : s.sound;
  } else if (s.on || (flags & kOnUser) != 0) {
    if (rtcw_is_body(r, user)) rtcw_tell_player(r, user, kRtcwSpEventSound, s.sound);
  } else {
    rtcw_tell_on(r, e, (flags & kEverywhere) != 0 ? kRtcwSpEventSoundAll : kRtcwSpEventSound,
                 s.sound);
  }
}

// What the kill names goes: characters fall asleep, everything else is taken away.
void use_kill(RtcwGameRules& r, const RtcwSpEntity& e, int32_t user) {
  constexpr int32_t kUserToo = 1;
  const std::string name = e.target;
  if ((e.spawnflags & kUserToo) != 0 && rtcw_is_body(r, user))
    rtcw_kill(r, user, gc::kRtcwDeathTelefrag);
  if (name.empty()) return;
  rtcw_campaign_sleep(r.game, r.campaign, name);
  for (size_t n = 0; n < r.game.sp.size(); ++n)
    if (r.game.sp[n].number >= 0 && g3::same_word(r.game.sp[n].target_name, name))
      take_away(r, r.game.sp[n].number);
}

void use_lock(RtcwGameRules& r, const RtcwSpEntity& e) {
  if (e.target.empty()) return;
  const int32_t key = e.key == -1 ? kRtcwDoorKeyLocked : e.key;
  for (const RtcwSpEntity& other : r.game.sp) {
    if (other.number < 0 || !g3::same_word(other.target_name, e.target)) continue;
    if (RtcwDoorPart* door = rtcw_door_of(r.door_parts, other.number)) door->key = key;
    if (RtcwSwitch* s = find(r, other.number)) s->key = key;
  }
}

void use_fog(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr float kNear = 1, kTime = 0.5f;
  char text[160];
  std::snprintf(text, sizeof text, "%f %f %f %f %f %f %i", double(number_of(e, "near", kNear)),
                double(int32_t(number_of(e, "distance", 0))), 1.0, double(e.color[0]),
                double(e.color[1]), double(e.color[2]),
                int32_t(number_of(e, "time", kTime) * 1000.0f));
  rtcw_say_text(r, kRtcwSpTextFog, text);
}

// A trigger set off: its targets used, then it rests, or is done for good.
void set_off(RtcwGameRules& r, int32_t entity, int32_t user) {
  RtcwSwitch* s = find(r, entity);
  if (!s || r.game.level_time < s->rest_ms) return;
  ++r.switches.touched;
  // It rests before what it names is used, which may come back round to it.
  if (s->wait > 0) {
    s->rest_ms = next_time(r, *s);
  } else {
    s->rest_ms = s->due_ms = r.game.level_time + kSoonMs;
  }
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  if (e.spawn == kRtcwSpawnAiTrigger) {
    r.campaign.calls.push_back({e.ai_name, e.target});
  } else {
    use_targets(r, entity, user);
  }
}

// The dead character a trigger waits for: whether its body lies in the trigger's brushes.
void look_for_dead(RtcwGameRules& r, int32_t entity) {
  constexpr int32_t kWholeOnly = 2, kGibbed = -40;
  constexpr float kPush = 32;
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  const int32_t slot = rtcw_campaign_slot_named(r.campaign, e.ai_name);
  if (slot < 0) return;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.stats[gc::kRtcwStatHealth] <= kGibbed && (e.spawnflags & kWholeOnly) != 0) return;
  const RtcwEnt& body = ent_of(r, slot);
  const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
  if (!g3::space_contact(r.space, at + body.r.mins, at + body.r.maxs, ent_of(r, entity))) return;
  const float yaw = e.angles[1];
  set_off(r, entity, slot);
  if (yaw == 0) return;
  const sh::Vec3f push = sh::angle_vectors({0, yaw, 0}).forward * kPush;
  for (int i = 0; i < 3; ++i) ps.velocity[i] = push[i];
}

void hurt(RtcwGameRules& r, RtcwSwitch& s, int32_t slot) {
  constexpr int32_t kPlayerOnly = 2, kSilent = 4, kSlow = 16, kOnce = 32;
  constexpr int32_t kDamage = 5, kSlowMs = 1000;
  const RtcwSpEntity& e = r.game.sp[size_t(s.entity)];
  if (!s.on || r.game.level_time < s.rest_ms) return;
  if ((e.spawnflags & kPlayerOnly) != 0 && slot != 0) return;
  s.rest_ms = r.game.level_time + ((e.spawnflags & kSlow) != 0 ? kSlowMs : kSoonMs);
  if ((e.spawnflags & kSilent) == 0) sound_at(r, ent_of(r, slot).r.origin, s.sound);
  if ((e.spawnflags & kOnce) != 0) s.on = false;
  rtcw_harm(r, {.target = slot,
                .attacker = s.entity,
                .damage = e.damage != 0 ? e.damage : kDamage,
                .cause = gc::kRtcwDeathTriggerHurt});
}

void throw_body(RtcwGameRules& r, RtcwSwitch& s, int32_t slot) {
  constexpr int32_t kOnce = 2, kNoCharacters = 4;
  const int32_t flags = r.game.sp[size_t(s.entity)].spawnflags;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (!s.on || ((flags & kNoCharacters) != 0 && slot != 0)) return;
  if (ps.move_type != gc::kRtcwMoveNormal) return;
  sh::Vec3f speed;
  if (!rtcw_throw_to(r, s.entity, speed)) return;
  for (int i = 0; i < 3; ++i) ps.velocity[i] = speed[i];
  if ((flags & kOnce) != 0) take_away(r, s.entity);
}

// A body in a doorway: the open door it names stays so for its wait and three seconds more; a
// character uses the door, and waits beside it when it does not open for it.
void hold_door(RtcwGameRules& r, const RtcwSpEntity& e, int32_t slot) {
  constexpr int32_t kLongerMs = 3000;
  if (e.target.empty()) return;
  for (const RtcwSpEntity& other : r.game.sp) {
    if (other.number < 0 || !g3::same_word(other.target_name, e.target)) continue;
    RtcwDoorPart* door = rtcw_door_of(r.door_parts, other.number);
    if (door && door->state == RtcwDoorState::kOpen && door->wait_ms != kRtcwDoorStays)
      door->shut_at = r.game.level_time + door->wait_ms + kLongerMs;
    if (door && slot != 0 && door->key == kRtcwDoorKeyNone) {
      const bool ready = door->state == RtcwDoorState::kShut || door->state == RtcwDoorState::kOpen;
      rtcw_campaign_at_door(r.game, r.campaign, slot,
                            {.door = door->entity,
                             .area = e.target_name,
                             .ready = ready,
                             .left_alone = door->leave_until > r.game.level_time,
                             .user = door->user});
    }
    return;
  }
}

void touch(RtcwGameRules& r, int32_t entity, int32_t slot) {
  constexpr int32_t kCharacters = 1;
  if (rtcw_flag_field_touched(r, entity, slot)) return;
  RtcwSwitch* s = find(r, entity);
  if (!s) return;
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  const bool player = slot == 0;
  switch (e.spawn) {
    case kRtcwSpawnTriggerMultiple:
    case kRtcwSpawnTriggerOnce:
      if (!player && (e.spawnflags & kCharacters) == 0) return;
      return set_off(r, entity, slot);
    case kRtcwSpawnAiTrigger:
      if (!player) return;
      return set_off(r, entity, slot);
    case kRtcwSpawnTriggerHurt:
      return hurt(r, *s, slot);
    case kRtcwSpawnTriggerPush:
      return throw_body(r, *s, slot);
    case kRtcwSpawnTriggerAidoor:
      return hold_door(r, e, slot);
    default:
      return;
  }
}

// One puff of smoke told where the thing stands.
void puff(RtcwGameRules& r, const RtcwSwitch& s) {
  constexpr int32_t kDense = 2, kFalls = 8, kSteam = 16;
  constexpr int32_t kLives = 5000, kGrows = 2000, kStart = 24, kEnd = 96, kSpeed = 50;
  const RtcwSpEntity& e = r.game.sp[size_t(s.entity)];
  const auto or_else = [](int32_t value, int32_t otherwise) {
    return value != 0 ? value : otherwise;
  };
  const int32_t grows = or_else(int32_t(e.duration), kGrows);
  const int32_t lives = or_else(int32_t(number_of(e, "time", 0)), kLives);
  sh::Vec3f way{0, 0, 1};
  for (const RtcwSpEntity& to : r.game.sp) {
    if (to.number < 0 || e.target.empty() || !g3::same_word(to.target_name, e.target)) continue;
    way = {to.origin[0] - e.origin[0], to.origin[1] - e.origin[1], to.origin[2] - e.origin[2]};
    break;
  }
  RtcwEnt& p = rtcw_tell(r, {e.origin[0], e.origin[1], e.origin[2]}, kRtcwSpEventSmoke);
  for (int i = 0; i < 3; ++i) p.s.origin[i] = e.origin[i], p.s.origin2[i] = way[i];
  p.s.time = lives < grows ? grows + 100 : lives;
  p.s.time2 = grows;
  p.s.density = (e.spawnflags & kDense) != 0 ? 4 : (e.spawnflags & kSteam) != 0 ? 7 : 0;
  p.s.angles2[0] = float(or_else(e.start_size, kStart));
  p.s.angles2[1] = float(or_else(e.end_size, kEnd));
  p.s.angles2[2] = e.wait != 0 ? e.wait : float(kSpeed);
  if ((e.spawnflags & kFalls) != 0) p.s.frame = 1;
}

// Smoke's turn: a puff while it is on, until its last.
void smoke(RtcwGameRules& r, RtcwSwitch& s) {
  constexpr int32_t kEvery = 100;
  const float every = r.game.sp[size_t(s.entity)].delay;
  s.due_ms = r.game.level_time + (every != 0 ? int32_t(every) : kEvery);
  if (!s.on) return;
  puff(r, s);
  if (s.left <= 0) return;
  --s.left;
  if (s.left == 0) take_away(r, s.entity);
}

// A rumble's turn: how hard it shakes now, rising, then falling away; its sounds.
void rumble(RtcwGameRules& r, RtcwSwitch& s) {
  constexpr float kPitch = 5, kScale = 24;
  const RtcwSpEntity& e = r.game.sp[size_t(s.entity)];
  RtcwEnt& ent = ent_of(r, s.entity);
  const int32_t now = r.game.level_time;
  const auto seconds = [&](std::string_view key) {
    const auto whole = int32_t(number_of(e, key, 0));
    return whole != 0 ? whole * 1000 : 1000;
  };
  if (s.left == 0) {
    s.left = 1;
    s.began_ms = now;
    if (s.start_sound != 0) rtcw_tell_on(r, ent, kRtcwSpEventSound, s.start_sound);
  } else {
    ent.s.loop_sound = s.sound;
  }
  const int32_t rises = seconds("rampup"), falls = seconds("rampdown"), gone = now - s.began_ms;
  const float pitch = number_of(e, "pitch", 0);
  // Past its height it goes by the whole time over the time gone, which starts above one.
  const float share = gone < rises           ? float(gone) / float(rises)
                      : gone < rises + falls ? float(rises + falls) / float(gone)
                                             : 0.0f;
  ent.s.angles[0] = ent.s.angles[1] = 0;
  ent.s.angles[2] = share * (pitch != 0 ? pitch : kPitch) / kScale;
  const int32_t lasts = e.duration != 0 ? int32_t(e.duration * 1000.0f) : 1000;
  if (gone <= lasts) {
    s.due_ms = now + kStepMs;
    return;
  }
  s.due_ms = -1;
  if (s.end_sound == 0) return;
  rtcw_tell_on(r, ent, kRtcwSpEventSound, s.end_sound);
  ent.s.loop_sound = 0;
}

void start_or_stop_rumble(RtcwGameRules& r, RtcwSwitch& s) {
  RtcwEnt& e = ent_of(r, s.entity);
  s.on = !s.on;
  s.left = 0;
  s.due_ms = s.on ? r.game.level_time + kStepMs : -1;
  e.r.sv_flags = s.on ? e.r.sv_flags | kRtcwSvBroadcast : e.r.sv_flags & ~kRtcwSvBroadcast;
}

void set_up_speaker(RtcwGameRules& r, RtcwSwitch& s, const RtcwSpEntity& e) {
  constexpr int32_t kLoopsAtOnce = 1, kEverywhere = 4, kAnswers = 16, kAlways = 32;
  const std::string_view noise = text_of(e, "noise");
  s.sound = sound_of(r, noise);
  s.on = !noise.empty() && noise[0] == '*';  // a voice of whoever uses it
  RtcwEnt& ent = ent_of(r, e.number);
  ent.s.type = rtcw_type_of(r, kRtcwTypeSpeaker);
  ent.s.event_parm = s.sound;
  ent.s.frame = int32_t(number_of(e, "wait", 0) * 10);
  ent.s.client = int32_t(number_of(e, "random", 0) * 10);
  if ((e.spawnflags & kLoopsAtOnce) != 0) ent.s.loop_sound = s.sound;
  if ((e.spawnflags & (kEverywhere | kAlways)) != 0) ent.r.sv_flags |= kRtcwSvBroadcast;
  ent.s.density = (e.spawnflags & kAlways) != 0 ? 1 : 0;
  ent.s.damage_flags = e.radius;
  if ((e.spawnflags & kAnswers) != 0) s.due_ms = r.game.level_time + kStepMs;
  g3::space_link(r.space, ent);
}

// A speaker heard from more than one place says which thing holds the rest of them.
void find_places(RtcwGameRules& r, RtcwSwitch& s) {
  s.due_ms = -1;
  const std::string_view name = r.game.sp[size_t(s.entity)].target;
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.number < 0 || name.empty() || !g3::same_word(e.target_name, name)) continue;
    ent_of(r, s.entity).s.other_entity = e.number;
    return;
  }
}

// What is due of `s` done.
void act(RtcwGameRules& r, RtcwSwitch& s) {
  const int32_t entity = s.entity, user = s.user;
  switch (r.game.sp[size_t(entity)].spawn) {
    case kRtcwSpawnTargetSpeaker:
      return find_places(r, s);
    case kRtcwSpawnTargetSmoke:
      return smoke(r, s);
    case kRtcwSpawnTargetRumble:
      return rumble(r, s);
    case kRtcwSpawnTargetDelay:
      s.due_ms = -1;
      return use_targets(r, entity, user);
    case kRtcwSpawnFuncTimer:
      s.due_ms = next_time(r, s);
      return use_targets(r, entity, user);
    case kRtcwSpawnTriggerAlways:
      use_targets(r, entity, -1);
      return take_away(r, entity);
    default:  // a trigger that is done
      return take_away(r, entity);
  }
}

// A thing a script called.
void called(RtcwGameRules& r, const RtcwAlert& a) {
  const RtcwSpEntity& e = r.game.sp[size_t(a.entity)];
  if (e.number < 0) return;
  if (e.spawn == kRtcwSpawnTriggerDeathCheck) return look_for_dead(r, a.entity);
  const bool answers = e.spawn == kRtcwSpawnAiTrigger || e.spawn == kRtcwSpawnTargetRelay ||
                       e.spawn == kRtcwSpawnFuncExplosive;
  if (!a.by_cast || answers) rtcw_use_entity(r, a.entity, -1);
}

bool somebody_plays(const RtcwGameRules& r) {
  return !r.seats.empty() && r.seats[0].state == RtcwSeatState::kPlaying;
}

}  // namespace

bool rtcw_throw_to(const RtcwGameRules& r, int32_t entity, sh::Vec3f& speed) {
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  const RtcwEnt& from = r.game.ents[size_t(entity)];
  const sh::Vec3f middle = (from.r.absmin + from.r.absmax) * 0.5f;
  for (const RtcwSpEntity& to : r.game.sp) {
    if (to.number < 0 || e.target.empty() || !g3::same_word(to.target_name, e.target)) continue;
    const float gravity = r.level.gravity;
    const float time = std::sqrt(std::fabs((to.origin[2] - middle.z) / (0.5f * gravity)));
    if (time == 0) return false;
    speed = {(to.origin[0] - middle.x) / time, (to.origin[1] - middle.y) / time, time * gravity};
    return true;
  }
  return false;
}

bool rtcw_switch_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kStarts = 1;
  RtcwSwitch s;
  s.entity = e.number;
  RtcwEnt& ent = ent_of(r, e.number);
  const bool first = (e.spawnflags & kStarts) != 0;
  switch (e.spawn) {
    case kRtcwSpawnTargetDelay:
      s.wait = text_of(e, "delay").empty() ? number_of(e, "wait", 1) : e.delay;
      if (s.wait == 0) s.wait = 1;
      s.spread = e.random;
      break;
    case kRtcwSpawnTargetRelay: {
      constexpr int32_t kNoNoise = 32;
      const std::string_view noise = text_of(e, "lockednoise");
      s.key = e.key == -1 ? kRtcwDoorKeyLocked : e.key;
      if ((e.spawnflags & kNoNoise) == 0)
        s.sound = sound_of(r, noise.empty() ? "sound/movers/doors/default_door_locked.wav" : noise);
      break;
    }
    case kRtcwSpawnTargetSpeaker:
      set_up_speaker(r, s, e);
      break;
    case kRtcwSpawnTargetCounter:
      s.left = e.count;
      break;
    case kRtcwSpawnTargetSmoke:
      s.on = (e.spawnflags & 4) != 0;
      s.left = e.health;
      s.due_ms = r.game.level_time + kSoonMs;
      break;
    case kRtcwSpawnTargetRumble:
      s.sound = sound_of(r, text_of(e, "noise"));
      s.start_sound = sound_of(r, text_of(e, "startnoise"));
      s.end_sound = sound_of(r, text_of(e, "endnoise"));
      s.on = !first;
      ent.s.type = rtcw_type_of(r, kRtcwTypeRumble);
      g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnFuncStatic:
      if (first) g3::space_unlink(r.space, ent);
      break;
    case kRtcwSpawnFuncTimer:
      read_wait(s, e, 1, 1);
      if (first) s.due_ms = r.game.level_time + kSoonMs;
      break;
    case kRtcwSpawnTriggerAlways: {
      constexpr int32_t kAfterMs = 300;
      s.due_ms = r.game.level_time + kAfterMs;
      break;
    }
    case kRtcwSpawnTriggerMultiple:
      read_wait(s, e, 0.5f, 0);
      break;
    case kRtcwSpawnAiTrigger:
      s.wait = number_of(e, "wait", -1);
      s.spread = e.random;
      break;
    case kRtcwSpawnTriggerOnce:
    case kRtcwSpawnTriggerDeathCheck:
      s.wait = -1;
      break;
    case kRtcwSpawnTriggerHurt:
      s.sound = sound_of(r, r.game.single()
                                ? std::string_view("sound/world/hurt_me.wav")
                                : rtcw_sp_spawn_value(e.pairs, "sound", "sound/world/electro.wav"));
      s.on = !first;
      break;
    case kRtcwSpawnTriggerPush:
      s.on = !first;
      if (first) g3::space_unlink(r.space, ent);
      break;
    case kRtcwSpawnFuncInvisibleUser: {
      constexpr int32_t kNoNoise = 4;
      const std::string_view noise = text_of(e, "offnoise");
      s.on = !first;
      if ((e.spawnflags & kNoNoise) == 0)
        s.sound = sound_of(r, noise.empty() ? "sound/movers/invis_user_off.wav" : noise);
      break;
    }
    case kRtcwSpawnTargetKill:
    case kRtcwSpawnTargetLock:
    case kRtcwSpawnTargetScriptTrigger:
    case kRtcwSpawnTargetScore:
    case kRtcwSpawnTargetAlarm:
    case kRtcwSpawnTargetFog:
    case kRtcwSpawnTriggerAidoor:
      break;
    default:
      return false;
  }
  r.switches.all.push_back(s);
  return true;
}

bool rtcw_switch_use(RtcwGameRules& r, int32_t entity, int32_t user) {
  RtcwSwitch* s = find(r, entity);
  if (!s) return false;
  ++r.switches.used;
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  RtcwEnt& ent = ent_of(r, entity);
  s->user = user;
  switch (e.spawn) {
    case kRtcwSpawnTargetDelay:
      s->due_ms = next_time(r, *s);
      break;
    case kRtcwSpawnTargetRelay:
      use_relay(r, *s, e, user);
      break;
    case kRtcwSpawnTargetSpeaker:
      use_speaker(r, *s, e.spawnflags, user);
      break;
    case kRtcwSpawnTargetCounter:
      // Once past its count it stays so.
      if (s->left < 0) break;
      --s->left;
      if (s->left == 0) use_targets(r, entity, user);
      break;
    case kRtcwSpawnTargetKill:
      use_kill(r, e, user);
      break;
    case kRtcwSpawnTargetLock:
      use_lock(r, e);
      break;
    case kRtcwSpawnTargetScriptTrigger:
      // What goes off while the level settles, nobody in it yet, tells no one: an alarm does so.
      if (!e.ai_name.empty() && somebody_plays(r)) r.campaign.calls.push_back({"player", e.target});
      if (!r.game.single() && !e.script_name.empty())
        r.campaign.things.push_back({entity, RtcwEntityEvent::kTrigger, e.target});
      use_targets(r, entity, user);
      break;
    case kRtcwSpawnTargetScore: {
      const int32_t worth = std::atoi(std::string(text_of(e, "count")).c_str());
      if (!r.game.single() && user >= 0 && user < int32_t(r.seats.size()))
        rtcw_match_score(r, user, worth != 0 ? worth : 1);
      break;
    }
    case kRtcwSpawnTargetAlarm:
      use_targets(r, entity, user);
      break;
    case kRtcwSpawnTargetFog:
      use_fog(r, e);
      break;
    case kRtcwSpawnTargetSmoke:
      s->on = !s->on;
      break;
    case kRtcwSpawnTargetRumble:
      start_or_stop_rumble(r, *s);
      break;
    case kRtcwSpawnFuncStatic:
      if (ent.r.linked)
        g3::space_unlink(r.space, ent);
      else
        g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnFuncTimer:
      if (s->due_ms >= 0) {
        s->due_ms = -1;
      } else {
        s->due_ms = next_time(r, *s);
        use_targets(r, entity, user);
      }
      break;
    case kRtcwSpawnTriggerMultiple:
    case kRtcwSpawnTriggerOnce:
    case kRtcwSpawnTriggerDeathCheck:
      set_off(r, entity, user);
      break;
    case kRtcwSpawnAiTrigger:
      // One that waited is there from now on.
      if (!ent.r.linked) g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnTriggerPush:
      s->on = true;
      if (!ent.r.linked) g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnTriggerHurt: {
      const float life = number_of(e, "life", 0);
      s->on = !s->on;
      if (life != 0) s->due_ms = r.game.level_time + int32_t(life * 1000.0f) + kStepMs;
      break;
    }
    case kRtcwSpawnFuncInvisibleUser: {
      constexpr int32_t kFiresOn = 2;
      if (r.game.level_time <= s->rest_ms) break;
      s->rest_ms = r.game.level_time + int32_t(e.delay * 1000.0f);
      s->on = !s->on;
      if (!s->on || (e.spawnflags & kFiresOn) == 0) break;
      // What goes off while the level settles, nobody in it yet, tells no one: an alarm does so.
      if (!e.ai_name.empty() && somebody_plays(r)) r.campaign.calls.push_back({"player", e.target});
      use_targets(r, entity, user);
      break;
    }
    default:
      break;
  }
  return true;
}

bool rtcw_switch_ahead(RtcwGameRules& r, int32_t entity, int32_t slot) {
  RtcwSwitch* s = find(r, entity);
  if (!s) return false;
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  if (e.spawn != kRtcwSpawnFuncInvisibleUser) return false;
  if (r.game.level_time <= s->rest_ms) return true;
  s->rest_ms = r.game.level_time + int32_t(e.delay * 1000.0f);
  if (!s->on) {
    sound_at(r, ent_of(r, entity).r.origin, s->sound);
    return true;
  }
  ++r.switches.used;
  if (!e.ai_name.empty()) r.campaign.calls.push_back({"player", e.target});
  use_targets(r, entity, slot);
  return true;
}

void rtcw_switches_touched(RtcwGameRules& r, int32_t slot) {
  constexpr int kMost = 256;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.stats[gc::kRtcwStatHealth] <= 0) return;
  const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]}, around{40, 40, 52};
  int32_t found[kMost];
  const int n = g3::space_entities_in_box(r.space, r.game.ents.data(), at - around, at + around,
                                          found, kMost);
  const RtcwEnt& body = ent_of(r, slot);
  const sh::Vec3f mins = at + body.r.mins, maxs = at + body.r.maxs;
  for (int i = 0; i < n; ++i) {
    const RtcwEnt& e = ent_of(r, found[i]);
    if (!e.r.linked || (e.r.contents & gc::kRtcwTrigger) == 0) continue;
    if (g3::space_contact_capsule(r.space, mins, maxs, e)) touch(r, found[i], slot);
  }
}

void rtcw_switches_frame(RtcwGameRules& r) {
  for (const RtcwAlert& a : std::exchange(r.campaign.alerts, {})) called(r, a);
  // By number: nothing joins the list after the start.
  for (size_t i = 0; i < r.switches.all.size(); ++i) {
    RtcwSwitch& s = r.switches.all[i];
    if (s.spent) continue;
    const RtcwSpawnClass spawn = r.game.sp[size_t(s.entity)].spawn;
    if (spawn == kRtcwSpawnTargetSpeaker || spawn == kRtcwSpawnTargetRumble)
      rtcw_hush(r, ent_of(r, s.entity));
    if (s.due_ms >= 0 && r.game.level_time >= s.due_ms) act(r, s);
  }
}

}  // namespace shooters_edge::server
