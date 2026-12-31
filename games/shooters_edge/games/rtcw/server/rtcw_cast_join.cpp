// Return to Castle Wolfenstein's character joins (rtcw_cast_join.hpp).
//
// ge:summary Return to Castle Wolfenstein's character joins: the queue's frame
// ge:keywords rtcw cast-join spawn-queue client-slot
// ge:skill shooter
// ge:test tests/rtcw_cast_join_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_join.hpp"

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kFirstWaitFrames = 4;
constexpr int32_t kQueuedPerFrame = 3;  // one more frame of wait for every three queued
constexpr int32_t kJoinsPerTime = 4;
constexpr float kSpawnRise = 9;  // the spawners stand sunk in the floor
constexpr int32_t kCastViewHeight = 40;

void put(const sh::Vec3f& v, float out[3]) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

// The lowest free slot past the player's, taken; -1 when none is.
int32_t take_slot(RtcwCastQueue& q) {
  for (int32_t s = 1; s < kRtcwJoinSlots; ++s) {
    if (q.taken[static_cast<size_t>(s)]) continue;
    q.taken[static_cast<size_t>(s)] = true;
    return s;
  }
  return -1;
}

// Whether one more join fits at `now` under the cap (the try counts either way).
bool under_cap(RtcwCastQueue& q, int32_t now) {
  if (q.joins_at != now) {
    q.joins_at = now;
    q.joins_then = 0;
    return true;
  }
  return q.joins_then++ < kJoinsPerTime - 1;
}

}  // namespace

void rtcw_cast_queue_add(RtcwCastQueue& q, int32_t spawner, int32_t now) {
  const int32_t frames = kFirstWaitFrames + (q.queued + 1) / kQueuedPerFrame;
  q.waiting.push_back({spawner, now + frames * kRtcwJoinFrameMs});
  ++q.queued;
}

void rtcw_cast_queue_frame(RtcwCastQueue& q, int32_t now, bool player_in,
                           std::vector<RtcwCastJoin>& joined) {
  size_t at = 0;
  while (at < q.waiting.size()) {
    RtcwCastWaiting& w = q.waiting[at];
    if (w.try_at > now) {
      ++at;
      continue;
    }
    const bool first_in_line = at == 0;
    if (!first_in_line || !player_in || !under_cap(q, now)) {
      w.try_at = now + kRtcwJoinFrameMs;
      ++at;
      continue;
    }
    joined.push_back({w.spawner, take_slot(q)});
    q.waiting.erase(q.waiting.begin() + static_cast<std::ptrdiff_t>(at));
  }
}

void rtcw_cast_seat(RtcwGame& game, int32_t slot, int32_t spawner, const RtcwCastSetup& setup) {
  RtcwSpEntity& from = game.sp[static_cast<size_t>(spawner)];
  const sh::Vec3f origin = {from.origin[0], from.origin[1], from.origin[2] + kSpawnRise};
  const sh::Vec3f angles = {from.angles[0], from.angles[1], from.angles[2]};
  const sh::Vec3f mins = {setup.mins[0], setup.mins[1], setup.mins[2]};
  const sh::Vec3f maxs = {setup.maxs[0], setup.maxs[1], setup.maxs[2]};

  gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  // The client spawn's speeds, scales and view heights, as every client gets them.
  const gc::RtcwPlayerState spawned = gc::rtcw_spawn_state(origin);
  ps = gc::RtcwPlayerState{};
  ps.command_time = game.level_time;
  ps.gravity = spawned.gravity;
  ps.speed = spawned.speed;
  ps.ground_entity = spawned.ground_entity;
  ps.run_speed_scale = spawned.run_speed_scale;
  ps.sprint_speed_scale = spawned.sprint_speed_scale;
  ps.sprint_time = spawned.sprint_time;
  ps.stand_view_height = spawned.stand_view_height;
  ps.crouch_view_height = spawned.crouch_view_height;
  ps.dead_view_height = spawned.dead_view_height;
  ps.client = slot;
  put(origin, ps.origin);
  put(angles, ps.view_angles);
  ps.view_height = kCastViewHeight;
  put(mins, ps.mins);
  put(maxs, ps.maxs);
  ps.crouch_max_z = setup.crouch_z;
  ps.crouch_speed_scale = setup.crouch_scale;
  ps.friction = setup.friction;
  ps.ai_character = static_cast<int32_t>(setup.character);
  ps.team = setup.team;
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = setup.health;
  for (const RtcwCastWeapon& w : setup.weapons) {
    const auto n = static_cast<int32_t>(w.weapon);
    ps.weapons[n / 32] |= static_cast<int32_t>(1u << (n % 32));
  }

  RtcwEnt& e = game.ents[static_cast<size_t>(slot)];
  e = RtcwEnt{};
  e.s.number = slot;
  e.s.type = gc::kRtcwTypePlayer;
  e.s.client = slot;
  put(origin, e.s.origin);
  put(origin, e.s.pos.base);
  put(angles, e.s.angles);
  put(angles, e.s.apos.base);
  e.r.origin = origin;
  e.r.angles = angles;
  e.r.mins = mins;
  e.r.maxs = maxs;
  e.r.contents = gc::kRtcwBody;
  e.r.sv_flags = kRtcwSvBot | kRtcwSvCast | (setup.quiet_feet ? kRtcwSvNoFootsteps : 0);

  RtcwEnt& old = game.ents[static_cast<size_t>(spawner)];
  if (game.space != nullptr && old.r.linked) ge::gen3::space_unlink(*game.space, old);
  old = RtcwEnt{};
  from = RtcwSpEntity{};
  if (game.space != nullptr && !setup.inactive) ge::gen3::space_link(*game.space, e);
}

}  // namespace shooters_edge::server
