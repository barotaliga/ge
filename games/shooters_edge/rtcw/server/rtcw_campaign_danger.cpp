// A single player character in danger (rtcw_campaign_danger.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters in danger: frightened, and running from it
// ge:keywords rtcw cast avoid-danger avoiddanger danger missile grenade flamethrower on-fire
// ge:skill shooter
// ge:test tests/rtcw_campaign_danger_test.cpp
#include "shooters_edge/rtcw/server/rtcw_campaign_danger.hpp"

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_danger.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;

const RtcwCampaignCast* cast_in(const RtcwCampaign& c, int32_t slot) {
  const int32_t at = c.cast_in[static_cast<size_t>(slot)];
  return at < 0 ? nullptr : &c.casts[static_cast<size_t>(at)];
}

float attribute_of(const RtcwCampaignCast& cast, A a) {
  return cast.setup.attributes[static_cast<size_t>(a)];
}

// The character in `slot` as one who may fear the client in `from` (or an entity that is none).
RtcwWary wary(const RtcwCampaign& c, const RtcwCampaignCast& cast, const RtcwWatchBody& me,
              int32_t slot, const RtcwWatchBody* from) {
  const RtcwWatchMind& mind = c.minds[static_cast<size_t>(slot)];
  RtcwWary w;
  w.origin = me.body.origin;
  w.view = me.view;
  w.fov = attribute_of(cast, A::kFov);
  w.tactical = attribute_of(cast, A::kTactical);
  w.aggression = attribute_of(cast, A::kAggression);
  w.state = mind.state;
  w.flame_proof = (cast.setup.flags & gc::kRtcwCastFlameProof) != 0;
  if (from == nullptr) return w;
  const RtcwSeen& seen = mind.seen[static_cast<size_t>(from->body.number)];
  w.of_client = true;
  w.seen_at = seen.seen_at;
  w.friends = rtcw_cast_same_side(me.team, from->team, (seen.marks & kRtcwSeenEnemy) != 0);
  return w;
}

// Everyone `threat` frightens, unless its script says no.
void frighten(RtcwCampaign& c, const RtcwCastEar& ear, const RtcwThreat& threat,
              std::string_view name, int32_t now) {
  const RtcwWatchBody* from =
      threat.entity < kRtcwWatchSlots ? &ear.bodies[static_cast<size_t>(threat.entity)] : nullptr;
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const RtcwWatchBody& me = ear.bodies[static_cast<size_t>(s)];
    const RtcwCampaignCast* cast = cast_in(c, s);
    if (cast == nullptr || s == threat.entity || me.health <= 0 || me.inactive ||
        me.blind_until >= now)
      continue;
    RtcwDanger& danger = c.dangers[static_cast<size_t>(s)];
    if (!rtcw_cast_fears(threat, wary(c, *cast, me, s, from), danger, now)) continue;
    if (!ear.event(ear.ctx, s, RtcwCastEvent::kAvoidDanger, name).denied)
      rtcw_cast_danger_of(threat, danger);
  }
}

// What the client in `slot` carries.
RtcwCarried carried(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  constexpr int32_t kEffect = 0x8;
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const int32_t buttons =
      slot == 0 ? c.player_buttons : c.cast_commands[static_cast<size_t>(slot)].buttons;
  RtcwCarried held;
  held.weapon = ps.weapon;
  held.fuse_ms = ps.grenade_time_left;
  held.trigger = (buttons & gc::kRtcwButtonAttack) != 0;
  held.effect = (ps.entity_flags & kEffect) != 0;
  if (const RtcwCampaignCast* cast = cast_in(c, slot); cast != nullptr)
    held.character = cast->setup.character;
  return held;
}

std::string_view class_of(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  const RtcwCampaignCast* cast = cast_in(c, slot);
  if (cast == nullptr) return "player";
  return game.sp[static_cast<size_t>(cast->spawner)].class_name;
}

// A character on fire runs from everyone it saw this frame.
void burns(const RtcwGame& game, RtcwCampaign& c, int32_t slot,
           std::span<const RtcwWatchBody> bodies) {
  const RtcwCampaignCast* cast = cast_in(c, slot);
  if (cast == nullptr || game.ents[static_cast<size_t>(slot)].s.fire_end <= game.level_time ||
      attribute_of(*cast, A::kAggression) >= 1 ||
      (cast->setup.flags & gc::kRtcwCastFlameProof) != 0)
    return;
  for (const RtcwWatchBody& b : bodies) {
    if (!b.in_use || b.body.number == slot) continue;
    const auto of = static_cast<size_t>(b.body.number);
    if (c.minds[static_cast<size_t>(slot)].seen[of].seen_at == game.level_time)
      rtcw_cast_burning(c.dangers[static_cast<size_t>(slot)], b.body.number, b.body.origin,
                        game.level_time);
  }
}

RtcwDanger& danger_of(const RtcwThinker& t) { return t.c.dangers[t.at()]; }

bool on_fire(const RtcwThinker& t) { return t.game.ents[t.at()].s.fire_end > t.now(); }

// Whether what it runs from is still in the level.
bool there_still(const RtcwThinker& t) {
  const int32_t e = danger_of(t).entity;
  if (e < kRtcwWatchSlots) return t.ear.bodies[static_cast<size_t>(e)].in_use;
  return t.game.ents[static_cast<size_t>(e)].r.linked;
}

bool search(const RtcwThinker& t) {
  return rtcw_campaign_find_cover(t, danger_of(t).entity, danger_of(t).at);
}

// Whether the danger can reach its place.
bool place_is_bad(const RtcwThinker& t) {
  const RtcwDanger& d = danger_of(t);
  const sh::Vec3f place = t.cover().place;
  return sh::length(place - d.at) < d.keep_away &&
         rtcw_campaign_sees_from(t, {d.entity, d.at}, {t.slot, place});
}

// On its way it looks for enemies: true when there is one to shoot at.
bool finds_a_shot(const RtcwThinker& t) {
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out != RtcwLookOut::kEnemies) return false;
  t.mood().enemy = look.who[0];
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (!rtcw_campaign_can_hit(t, e) && !rtcw_campaign_can_hit(rtcw_campaign_other(t, e), t.slot))
      continue;
    t.mood().enemy = e;
    return true;
  }
  return false;
}

// The enemy it saw not long ago stays in its mind as if it saw it still.
void remembers(const RtcwThinker& t) {
  constexpr int32_t kLatelyMs = 10000;
  const int32_t e = t.mood().enemy;
  if (e < 0) return;
  const RtcwSeen& seen = t.seen(e);
  if (seen.direct_at != 0 && seen.direct_at > t.now() - kLatelyMs) t.ear.sees(t.ear.ctx, t.slot, e);
}

void run_there(const RtcwThinker& t, float left) {
  const bool moved = rtcw_campaign_move_to(t, t.cover().place, -1);
  if (!moved || t.c.moves[t.at()].blocked) {
    ge::gen3::bot_reset_avoid_ways(t.c.moves[t.at()].ms);
    search(t);
  }
  if (on_fire(t)) return;
  rtcw_campaign_slow_for(t, left, 0);
  remembers(t);
}

// In its place, or with none to go to.
void stay(const RtcwThinker& t) {
  constexpr int32_t kMoreMs = 10000;
  rtcw_campaign_take_place(t, t.origin());
  rtcw_campaign_move_aside(t);
  if (!on_fire(t)) return;
  danger_of(t).at = t.origin();
  danger_of(t).until = t.now() + kMoreMs;
}

// Whether it does what only somewhere to hide turns it from.
bool busy(RtcwCastFunc f) {
  switch (f) {
    case RtcwCastFunc::kChase:
    case RtcwCastFunc::kChaseIdle:
    case RtcwCastFunc::kInspectFriend:
    case RtcwCastFunc::kInspectImpact:
    case RtcwCastFunc::kInspectNoise:
    case RtcwCastFunc::kAmbush:
      return true;
    default:
      return false;
  }
}

}  // namespace

void rtcw_campaign_dangers(RtcwGame& game, RtcwCampaign& c, const RtcwCastEar& ear) {
  constexpr int32_t kLastsMs = 1000;
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s) {
    const RtcwWatchBody& b = ear.bodies[static_cast<size_t>(s)];
    if (!b.in_use || b.inactive || b.health <= 0) continue;
    burns(game, c, s, ear.bodies);
    RtcwThreat threat;
    if (!rtcw_cast_carried(carried(game, c, s), threat)) continue;
    threat.entity = s;
    threat.place = threat.at = b.body.origin;
    threat.aim = sh::angle_vectors(b.view).forward;
    threat.until = game.level_time + kLastsMs;
    frighten(c, ear, threat, class_of(game, c, s), game.level_time);
  }
}

bool rtcw_campaign_turns_from_danger(const RtcwThinker& t) {
  constexpr int32_t kAfterMs = 1000;
  const RtcwCastFunc func = t.think().func;
  if (func == RtcwCastFunc::kAvoidDanger || !danger_of(t).on(t.now())) return false;
  if (!search(t)) {
    if (busy(func)) return false;
    rtcw_campaign_take_place(t, t.origin());
  }
  t.fight().cover_at = danger_of(t).until + kAfterMs;
  t.fight().crouch_until = 0;
  t.c.holds[t.at()].still_until = 0;
  if (t.cast.script >= 0)
    t.c.scripts[static_cast<size_t>(t.cast.script)].script.status.goto_id = -1;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kAvoidDanger);
  return true;
}

void rtcw_campaign_avoid_danger(const RtcwThinker& t) {
  constexpr float kThere = 8, kSafe = 1.5F;
  constexpr int32_t kLatelyMs = 20000;
  RtcwDanger& d = danger_of(t);
  if (d.until >= t.now() && !there_still(t)) d.until = kRtcwNever;
  if (!d.on(t.now())) return rtcw_campaign_fight_or_idle(t);
  if (place_is_bad(t)) search(t);
  const float left = rtcw_cast_cover_left(t.cover(), t.origin());
  const bool shoots = !on_fire(t) && finds_a_shot(t);
  const bool missile = d.entity >= kRtcwWatchSlots;
  if (!missile || sh::length(d.at - t.origin()) <= d.keep_away * kSafe) {
    if (left > kThere)
      run_there(t, left);
    else
      stay(t);
  }
  if (shoots) {
    rtcw_campaign_attack(t);
  } else if (const int32_t last = t.mood().last_enemy;
             last >= 0 && t.seen(last).seen_at > t.now() - kLatelyMs) {
    t.drive().ideal = ge::gen3::to_angles(t.seen(last).seen_pos - t.origin());
  }
  rtcw_campaign_idle_reload(t);
}

void rtcw_campaign_missile_seen(RtcwGame& game, RtcwCampaign& c, const RtcwMissile& m,
                                const RtcwCastEar& ear) {
  constexpr float kTactical = 0.1F;
  RtcwThreat threat;
  threat.entity = m.entity;
  threat.place = m.at;
  threat.at = m.bursts_at;
  threat.until = m.bursts_ms;
  threat.range = m.range;
  threat.tactical = kTactical;
  threat.boldness = 1;
  threat.hurts_friends = true;
  frighten(c, ear, threat, m.name, game.level_time);
}

}  // namespace shooters_edge::server
