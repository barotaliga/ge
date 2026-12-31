// The campaign's doors: see rtcw_game_doors.hpp.
//
// ge:summary Return to Castle Wolfenstein's campaign doors: spawn, teams, locks, use, waits, the
// ge:summary blocked turn back
// ge:keywords rtcw door func_door func_door_rotating door-path door-reach door-blocked
// ge:skill shooter
// ge:test tests/rtcw_game_doors_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_doors.hpp"

#include <algorithm>
#include <cstdlib>

#include "gen3/angles.hpp"

namespace shooters_edge::server {
namespace {

constexpr int32_t kStartLate = 50;     // ms: a use's move ran before the clock moved
constexpr int32_t kLeaveAlone = 2000;  // ms: characters leave a blocked swinging door be
constexpr int32_t kKeyBit = 1;         // the one key's stat bit is 1 << its number

// Spawn flags.
constexpr int32_t kStartOpen = 1, kToggle = 2, kCrusher = 4, kSwingRoll = 4, kSwingPitch = 8,
                  kSwingBack = 16, kNoFlipCheck = 32, kStaysOpen = 64;

struct Defaults {
  float push_speed = 40, push_wait_s = 1, push_lip = 4;  // a button's
  float slide_speed = 400, swing_ms = 1000, lip = 8, wait_s = 2, degrees = 90;
};
constexpr Defaults kDefaults;

constexpr int32_t kIronDoor = 5;  // the `type` of a cell's door, whose noise nothing softens

std::string_view value_of(const RtcwSpawnPairs& pairs, std::string_view key) {
  for (const auto& [k, v] : pairs)
    if (k == key) return v;
  return {};
}

float number_of(const RtcwSpawnPairs& pairs, std::string_view key, float otherwise) {
  const std::string_view v = value_of(pairs, key);
  return v.empty() ? otherwise : float(std::atof(std::string(v).c_str()));
}

// A sliding door's way: its angle key, where -1 is up and -2 down.
sh::Vec3f way_of(const RtcwSpawnPairs& pairs) {
  sh::Vec3f angles;
  const std::string_view three = value_of(pairs, "angles");
  if (!three.empty()) {
    std::sscanf(std::string(three).c_str(), "%f %f %f", &angles.x, &angles.y, &angles.z);
  } else {
    angles.y = number_of(pairs, "angle", 0);
  }
  if (angles.x == 0 && angles.y == -1 && angles.z == 0) return {0, 0, 1};
  if (angles.x == 0 && angles.y == -2 && angles.z == 0) return {0, 0, -1};
  return sh::angle_vectors(angles).forward;
}

int32_t ms_over(float distance, float speed) {
  const auto ms = int32_t(distance * 1000 / speed);
  return ms <= 0 ? 1 : ms;
}

void set_stationary(gc::RtcwTrajectory& t, const float at[3], int32_t time) {
  t.kind = gc::kRtcwTrStationary;
  t.time = time;
  for (int i = 0; i < 3; ++i) t.base[i] = at[i];
}

void set_run(gc::RtcwTrajectory& t, const float from[3], const float to[3], int32_t ms,
             int32_t time) {
  t.kind = gc::kRtcwTrLinearStop;
  t.time = time;
  t.duration = ms;
  const float per = 1000.0f / float(ms);
  for (int i = 0; i < 3; ++i) {
    t.base[i] = from[i];
    t.delta[i] = (to[i] - from[i]) * per;
  }
}

// How long a swinging part takes to open (or to shut) by how it was used.
int32_t swing_ms(const RtcwDoorPart& p, bool opening) {
  if (p.manner == RtcwDoorManner::kSoft) return p.open_ms * 2;
  if (p.manner == RtcwDoorManner::kKicked && opening) return std::max(p.open_ms / 2, 1);
  return p.open_ms;
}

// One part put in `state` from `time`: its paths, as the two-position mover rules say.
void put(RtcwDoors& doors, RtcwDoorPart& p, RtcwEnt& e, RtcwDoorState state, int32_t time) {
  p.state = state;
  gc::RtcwTrajectory& pos = e.s.pos;
  gc::RtcwTrajectory& apos = e.s.apos;
  pos.time = apos.time = time;
  if (!p.swings) {
    switch (state) {
      case RtcwDoorState::kShut:
        set_stationary(pos, p.shut, time);
        p.in_use = false;
        break;
      case RtcwDoorState::kOpen:
        set_stationary(pos, p.open, time);
        break;
      case RtcwDoorState::kOpening:
        set_run(pos, p.shut, p.open, p.open_ms, time);
        break;
      case RtcwDoorState::kShutting:
        set_run(pos, p.open, p.shut, p.shut_ms, time);
        break;
    }
  } else {
    const float zero[3] = {};
    float turned[3];
    for (int i = 0; i < 3; ++i) turned[i] = p.axis[i] * p.degrees;
    switch (state) {
      case RtcwDoorState::kShut:
      case RtcwDoorState::kOpen: {
        const float now[3] = {e.r.angles.x, e.r.angles.y, e.r.angles.z};
        set_stationary(apos, now, time);
        break;
      }
      case RtcwDoorState::kOpening:
        set_run(apos, zero, turned, swing_ms(p, true), time);
        break;
      case RtcwDoorState::kShutting:
        set_run(apos, turned, zero, swing_ms(p, false), time);
        p.in_use = false;
        break;
    }
  }
  doors.moved.push_back(p.entity);
}

// Every part of the team led by `lead` put in `state` from `time`.
void put_team(RtcwDoors& doors, RtcwEnt* ents, int32_t lead, RtcwDoorState state, int32_t time) {
  for (RtcwDoorPart* p = rtcw_door_of(doors, lead); p; p = rtcw_door_of(doors, p->next))
    put(doors, *p, ents[p->entity], state, time);
}

// A swinging door opens away from its user: true when the user stands on the side it swings to.
bool swings_into(const RtcwDoorPart& p, const RtcwEnt& e, const float user_at[3]) {
  const sh::Vec3f middle = (e.r.absmin + e.r.absmax) * 0.5f;
  const sh::Vec3f hinge{e.s.origin[0], e.s.origin[1], e.s.origin[2]};
  sh::Vec3f angles = ge::gen3::to_angles(middle - hinge);
  if (p.axis[1] != 0) {
    angles.y += p.degrees;
  } else if (p.axis[0] != 0) {
    angles.x += p.degrees;
  } else if (p.axis[2] != 0) {
    angles.z += p.degrees;
  }
  sh::Vec3f to_user = sh::Vec3f{user_at[0], user_at[1], user_at[2]} - middle;
  sh::normalize(to_user);
  return sh::dot(to_user, sh::angle_vectors(angles).forward) >= 0;
}

// The lead used: a shut door opens (the other way when it would swing into its user), an open
// one starts its wait again.
void use_lead(RtcwDoors& doors, RtcwEnt* ents, RtcwDoorPart& lead, const float user_at[3],
              int32_t now) {
  RtcwEnt& e = ents[lead.entity];
  switch (lead.state) {
    case RtcwDoorState::kShut:
      if (lead.swings && !lead.no_flip && swings_into(lead, e, user_at)) {
        for (RtcwDoorPart* p = &lead; p; p = rtcw_door_of(doors, p->next)) p->degrees = -p->degrees;
      }
      put_team(doors, ents, lead.entity, RtcwDoorState::kOpening, now + kStartLate);
      doors.heard.push_back({lead.entity, RtcwDoorNoise::kOpening, lead.manner});
      doors.portals.push_back({lead.entity, true});
      ++doors.opened;
      break;
    case RtcwDoorState::kOpen:
      if (lead.toggle) {
        lead.shut_at = now + kStartLate;
      } else if (lead.swings || lead.wait_ms != kRtcwDoorStays) {
        lead.shut_at = now + lead.wait_ms;
      }
      break;
    default:
      break;
  }
}

void reach(RtcwDoors& doors, RtcwDoorPart& p, RtcwEnt& e, int32_t now) {
  if (p.state == RtcwDoorState::kOpening) {
    put(doors, p, e, RtcwDoorState::kOpen, now);
    doors.heard.push_back({p.entity, RtcwDoorNoise::kOpen, p.manner});
    // A kick is over once it is open: it shuts as any other.
    if (p.manner == RtcwDoorManner::kKicked) p.manner = RtcwDoorManner::kPlain;
    doors.reached.push_back({p.entity, p.user});
    if (p.toggle) {
      p.in_use = false;
      p.shut_at = 0;
    } else if (p.wait_ms != kRtcwDoorStays) {
      p.shut_at = now + p.wait_ms;
    }
  } else if (p.state == RtcwDoorState::kShutting) {
    put(doors, p, e, RtcwDoorState::kShut, now);
    doors.heard.push_back({p.entity, RtcwDoorNoise::kShut, p.manner});
    if (p.lead == p.entity) doors.portals.push_back({p.entity, false});
  }
}

}  // namespace

RtcwDoorPart* rtcw_door_of(RtcwDoors& doors, int32_t entity) {
  if (entity < 0 || size_t(entity) >= doors.part_of.size()) return nullptr;
  const int32_t at = doors.part_of[size_t(entity)];
  return at < 0 ? nullptr : &doors.parts[size_t(at)];
}

const RtcwDoorPart* rtcw_door_of(const RtcwDoors& doors, int32_t entity) {
  return rtcw_door_of(const_cast<RtcwDoors&>(doors), entity);
}

bool rtcw_door_spawn(RtcwDoors& doors, RtcwEnt& e, const RtcwSpawnPairs& pairs) {
  const std::string_view class_name = value_of(pairs, "classname");
  const bool swings = class_name == "func_door_rotating";
  const bool button = class_name == "func_button";
  if (!swings && !button && class_name != "func_door") return false;
  // A button slides as a door does, with none of a door's flags.
  const int32_t flags = button ? 0 : int32_t(number_of(pairs, "spawnflags", 0));
  RtcwDoorPart p;
  p.entity = e.s.number;
  p.lead = p.entity;
  p.swings = swings;
  p.toggle = (flags & kToggle) != 0;
  p.name = std::string(value_of(pairs, "targetname"));
  p.team = std::string(value_of(pairs, "team"));
  const float wait = number_of(pairs, "wait", 0);
  p.wait_ms = int32_t((wait != 0 ? wait
                       : button  ? kDefaults.push_wait_s
                                 : kDefaults.wait_s) *
                      1000);
  if (button) p.key = kRtcwDoorKeyNone;
  if (!button) p.harm = int32_t(number_of(pairs, "dmg", 2));
  p.noise = button ? kRtcwDoorClicks : int32_t(number_of(pairs, "type", 0));
  const std::string_view key = value_of(pairs, "key");
  if (!key.empty()) {
    const int32_t k = std::atoi(std::string(key).c_str());
    p.key = k == -1 ? kRtcwDoorKeyLocked : (k < 0 || k > kRtcwDoorKeyCount) ? kRtcwDoorKeyUnset : k;
  }
  for (int i = 0; i < 3; ++i) p.shut[i] = e.s.origin[i];
  if (!swings) {
    p.crusher = (flags & kCrusher) != 0;
    float speed = number_of(pairs, "speed", 0);
    if (speed == 0) speed = button ? kDefaults.push_speed : kDefaults.slide_speed;
    float back = number_of(pairs, "closespeed", 0);
    const sh::Vec3f way = way_of(pairs);
    const sh::Vec3f size = e.r.maxs - e.r.mins;
    const float distance = sh::dot({std::abs(way.x), std::abs(way.y), std::abs(way.z)}, size) -
                           number_of(pairs, "lip", button ? kDefaults.push_lip : kDefaults.lip);
    for (int i = 0; i < 3; ++i) p.open[i] = p.shut[i] + way[i] * distance;
    if ((flags & kStartOpen) != 0) {
      p.starts_open = true;
      for (int i = 0; i < 3; ++i) std::swap(p.shut[i], p.open[i]);
      if (back != 0) std::swap(speed, back);
    }
    const float length =
        sh::length(sh::Vec3f{p.open[0] - p.shut[0], p.open[1] - p.shut[1], p.open[2] - p.shut[2]});
    p.open_ms = p.shut_ms = ms_over(length, speed);
    if (back != 0) p.shut_ms = ms_over(length, back);
  } else {
    float speed = number_of(pairs, "speed", 0);
    if (speed == 0) speed = kDefaults.swing_ms;  // a swinging door's speed is its time in ms
    p.open_ms = p.shut_ms = int32_t(speed) <= 0 ? 1 : int32_t(speed);
    p.degrees = number_of(pairs, "degrees", 0);
    if (p.degrees == 0) p.degrees = kDefaults.degrees;
    if ((flags & kSwingBack) != 0) p.degrees = -p.degrees;
    const int axis = (flags & kSwingRoll) != 0 ? 2 : (flags & kSwingPitch) != 0 ? 0 : 1;
    p.axis[axis] = 1;
    p.always_heard = p.noise == kIronDoor;
    p.no_flip = (flags & kNoFlipCheck) != 0;
    p.stays_open = (flags & kStaysOpen) != 0;
  }
  // A door turns and slides from its rest: the map's angles are its way, not where it faces.
  e.r.angles = {};
  for (float& a : e.s.angles) a = 0;
  e.s.pos.kind = e.s.apos.kind = gc::kRtcwTrStationary;
  for (int i = 0; i < 3; ++i) e.s.pos.base[i] = p.shut[i], e.s.apos.base[i] = 0;
  e.r.origin = {p.shut[0], p.shut[1], p.shut[2]};
  if (doors.part_of.size() <= size_t(p.entity)) doors.part_of.resize(size_t(p.entity) + 1, -1);
  doors.part_of[size_t(p.entity)] = int32_t(doors.parts.size());
  doors.parts.push_back(std::move(p));
  return true;
}

void rtcw_doors_finish(RtcwDoors& doors, RtcwEnt* ents,
                       const std::vector<const RtcwSpawnPairs*>& all, int32_t level_ms) {
  // Teams: the lowest number leads; each later one goes in right behind the lead.
  for (RtcwDoorPart& lead : doors.parts) {
    if (lead.team.empty() || lead.lead != lead.entity) continue;
    for (RtcwDoorPart& other : doors.parts) {
      if (other.entity <= lead.entity || other.team != lead.team || other.lead != other.entity)
        continue;
      other.lead = lead.entity;
      other.next = lead.next;
      lead.next = other.entity;
      // The team answers to its name once: a sliding part gives the lead its own. A pair that kept
      // both would open for the first and turn back at once for the second.
      if (other.name.empty()) continue;
      lead.name = other.name;
      if (!other.swings) other.name.clear();
    }
  }
  // Keys: a door named by anything but an AI door trigger or an invisible user is locked to it.
  for (RtcwDoorPart& p : doors.parts) {
    if (p.lead != p.entity || p.key != kRtcwDoorKeyUnset) continue;
    p.key = kRtcwDoorKeyNone;
    if (p.name.empty()) continue;
    for (const RtcwSpawnPairs* pairs : all) {
      if (pairs == nullptr || value_of(*pairs, "target") != p.name) continue;
      const std::string_view by = value_of(*pairs, "classname");
      if (by != "trigger_aidoor" && by != "func_invisible_user") {
        p.key = kRtcwDoorKeyNamed;
        break;
      }
    }
  }
  for (RtcwDoorPart& p : doors.parts) {
    const RtcwDoorPart* lead = rtcw_door_of(doors, p.lead);
    if (lead != &p) p.key = lead->key;
  }
  for (RtcwDoorPart& p : doors.parts)
    if (p.lead == p.entity) put_team(doors, ents, p.entity, RtcwDoorState::kShut, level_ms);
}

void rtcw_door_gone(RtcwDoors& doors, int32_t entity) {
  RtcwDoorPart* gone = rtcw_door_of(doors, entity);
  if (gone == nullptr) return;
  const int32_t next = gone->next, lead = gone->lead;
  gone->shut_at = 0;
  gone->next = -1;
  gone->team.clear();
  doors.part_of[size_t(entity)] = -1;
  int32_t heir = lead;
  if (lead == entity) heir = next;
  for (RtcwDoorPart& p : doors.parts) {
    if (p.next == entity) p.next = next;
    if (p.lead == lead) p.lead = heir;
  }
}

RtcwDoorUse rtcw_door_use(RtcwDoors& doors, RtcwEnt* ents, int32_t entity, const float user_at[3],
                          int32_t keys, RtcwDoorManner manner, int32_t level_ms, RtcwDoorBy by) {
  RtcwDoorPart* p = rtcw_door_of(doors, entity);
  const RtcwEnt& e = ents[entity];
  const bool resting =
      e.s.pos.kind == gc::kRtcwTrStationary && e.s.apos.kind == gc::kRtcwTrStationary;
  if (p == nullptr || !resting || p->in_use) {
    ++doors.refused;
    return RtcwDoorUse::kNothing;
  }
  const bool keyed = p->key > kRtcwDoorKeyNone && p->key < kRtcwDoorKeyCount;
  const int32_t locked = by == RtcwDoorBy::kNamed ? kRtcwDoorKeyLocked : kRtcwDoorKeyNamed;
  const bool barred = p->key >= locked || (keyed && (keys & (kKeyBit << p->key)) == 0);
  if (barred && by != RtcwDoorBy::kNobody) {
    ++doors.refused;
    return RtcwDoorUse::kLocked;
  }
  RtcwDoorPart& lead = *rtcw_door_of(doors, p->lead);
  lead.in_use = true;
  if (lead.state != RtcwDoorState::kShut) {
    use_lead(doors, ents, lead, user_at, level_ms);
    return RtcwDoorUse::kNothing;
  }
  for (RtcwDoorPart* part = &lead; part; part = rtcw_door_of(doors, part->next))
    part->manner = part->always_heard ? RtcwDoorManner::kPlain : manner;
  use_lead(doors, ents, lead, user_at, level_ms);
  return RtcwDoorUse::kOpens;
}

bool rtcw_door_by_map(RtcwDoors& doors, RtcwEnt* ents, int32_t entity, const float from[3],
                      int32_t level_ms) {
  const RtcwDoorPart* p = rtcw_door_of(doors, entity);
  if (p == nullptr) return false;
  RtcwDoorPart& lead = *rtcw_door_of(doors, p->lead);
  const bool opens = lead.state == RtcwDoorState::kShut;
  if (opens || lead.state == RtcwDoorState::kOpen) {
    use_lead(doors, ents, lead, from, level_ms);
  } else {
    doors.heard.push_back(
        {lead.entity,
         lead.state == RtcwDoorState::kOpening ? RtcwDoorNoise::kShutting : RtcwDoorNoise::kOpening,
         lead.manner});
    rtcw_door_blocked(doors, ents, lead.entity, level_ms);
  }
  return opens;
}

void rtcw_doors_frame(RtcwDoors& doors, RtcwEnt* ents, int32_t level_ms) {
  for (RtcwDoorPart& p : doors.parts) {
    const RtcwEnt& e = ents[p.entity];
    const gc::RtcwTrajectory& t = e.s.pos.kind == gc::kRtcwTrLinearStop ? e.s.pos : e.s.apos;
    if (t.kind != gc::kRtcwTrLinearStop || level_ms < t.time + t.duration) continue;
    if (p.stays_open) continue;
    reach(doors, p, ents[p.entity], level_ms);
  }
  for (RtcwDoorPart& p : doors.parts) {
    if (p.lead != p.entity || p.shut_at == 0 || level_ms < p.shut_at) continue;
    p.shut_at = 0;
    put_team(doors, ents, p.entity, RtcwDoorState::kShutting, level_ms);
    doors.heard.push_back({p.entity, RtcwDoorNoise::kShutting, p.manner});
  }
}

void rtcw_door_blocked(RtcwDoors& doors, RtcwEnt* ents, int32_t lead, int32_t level_ms) {
  RtcwDoorPart* head = rtcw_door_of(doors, lead);
  if (head == nullptr || (!head->swings && head->crusher)) return;
  if (head->swings) head->leave_until = level_ms + kLeaveAlone;
  for (RtcwDoorPart* p = head; p; p = rtcw_door_of(doors, p->next)) {
    RtcwEnt& e = ents[p->entity];
    const gc::RtcwTrajectory& t = p->swings ? e.s.apos : e.s.pos;
    // From where it is now: the reversed run has as far to go as this one has come.
    const int32_t from = level_ms - (t.duration - (level_ms - t.time));
    if (p->swings) p->leave_until = level_ms + kLeaveAlone;
    put(doors, *p, e,
        p->state == RtcwDoorState::kOpening ? RtcwDoorState::kShutting : RtcwDoorState::kOpening,
        from);
  }
}

}  // namespace shooters_edge::server
