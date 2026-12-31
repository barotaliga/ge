// A single player character's mood (rtcw_cast_mood.hpp).
//
// ge:summary Return to Castle Wolfenstein's character moods: awareness, changes, the look-out
// ge:keywords rtcw cast mood statechange query look-out
// ge:skill shooter
// ge:test tests/rtcw_cast_mood_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_mood.hpp"

#include <algorithm>
#include <string>

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
using S = gc::RtcwCastState;

constexpr int32_t kAfterglowMs = 5000;  // a body just out of sight stays in mind this long
constexpr int32_t kQueryMemoryMs = 60000;
constexpr int32_t kHeardWindowMs = 2000;
constexpr int32_t kImpactWindowMs = 1000;
constexpr float kNoDistance = 999998;  // a body at no distance sorts last

float apart(ge::shooter::Vec3f a, ge::shooter::Vec3f b) { return ge::shooter::length(a - b); }

// A recent moment strictly inside (now - window, now).
bool lately(int32_t at, int32_t now, int32_t window) {
  return at != 0 && at < now && at > now - window;
}

// The lock-on time of the query numbered `count` this minute (-1: at once).
int32_t lock_on_after(int32_t count) {
  constexpr std::array<int32_t, 2> kAfter = {1000, 500};
  return count < static_cast<int32_t>(kAfter.size()) ? kAfter[static_cast<size_t>(count)] : -1;
}

// The bodies the look chose, sorted nearest first.
struct Chosen {
  std::array<int32_t, kRtcwWatchSlots> who{};
  int32_t count = 0;
  void add(int32_t slot) { who[static_cast<size_t>(count++)] = slot; }
};

void nearest_first(Chosen& c, ge::shooter::Vec3f from, std::span<const RtcwWatchBody> bodies,
                   RtcwLook& look) {
  std::array<float, kRtcwWatchSlots> far{};
  for (int32_t i = 0; i < c.count; ++i) {
    const float d =
        apart(from, bodies[static_cast<size_t>(c.who[static_cast<size_t>(i)])].body.origin);
    far[static_cast<size_t>(c.who[static_cast<size_t>(i)])] = d == 0 ? kNoDistance : d;
  }
  auto first = c.who.begin();
  std::stable_sort(first, first + c.count, [&](int32_t a, int32_t b) {
    return far[static_cast<size_t>(a)] < far[static_cast<size_t>(b)];
  });
  look.who = c.who;
  look.count = c.count;
}

}  // namespace

std::string_view rtcw_mood_name(S s) {
  constexpr std::array<std::string_view, 4> kNames = {"relaxed", "query", "alert", "combat"};
  return kNames[static_cast<size_t>(s)];
}

bool rtcw_cast_aware(const RtcwSeen& s, float reaction_s, int32_t attack_count, float apart_,
                     int32_t now, bool direct) {
  if (s.seen_at == 0 && s.direct_at == 0) return false;
  const int32_t last = direct ? s.direct_at : s.seen_at;
  int32_t react = static_cast<int32_t>(1000 * reaction_s);
  if (attack_count > 1) react /= 2;
  if (apart_ < kRtcwAwareNear)
    react =
        static_cast<int32_t>(static_cast<float>(react) * (0.5f + 0.5f * (apart_ / kRtcwAwareNear)));
  const bool reacted = s.missed_at < now - react;
  if (reacted && s.missed_at < last) return true;
  const bool afterglow =
      !direct && last != 0 && s.missed_at > last && s.missed_at < last + kAfterglowMs;
  return afterglow;
}

bool rtcw_cast_may_turn(int32_t ours, int32_t theirs) {
  if (ours == theirs) return false;
  constexpr int32_t kMonster = static_cast<int32_t>(gc::RtcwCastTeam::kMonster);
  constexpr int32_t kNeutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
  if (ours == kMonster || theirs == kMonster) return true;
  return ours != kNeutral && theirs != kNeutral;
}

bool rtcw_cast_turn(int32_t slot, RtcwWatchMind& mind, RtcwMood& mood, S to, int32_t now,
                    const RtcwMoodHost& host) {
  const S from = mind.state;
  mind.state = to;
  if (from == to) return true;
  if (from == S::kQuery) {
    host.still(host.ctx, slot);
    mood.pause_until = 0;
  }
  const std::string params =
      std::string(rtcw_mood_name(from)) + " " + std::string(rtcw_mood_name(to));
  const RtcwMoodAnswer change = host.event(host.ctx, slot, RtcwCastEvent::kStateChange, params);
  if (!change.denied) {
    const bool fallback = to == S::kCombat && !change.found && mood.enemy >= 0 &&
                          rtcw_seen_say_enemy(mind.seen[static_cast<size_t>(mood.enemy)]);
    if (fallback) {
      const RtcwMoodAnswer sight =
          host.event(host.ctx, slot, RtcwCastEvent::kEnemySight, host.name(host.ctx, mood.enemy));
      if (sight.denied) return false;
      host.sight_sound(host.ctx, slot);
    }
    const int32_t plays = host.turned(host.ctx, slot, to, from);
    if (plays > 0) mood.pause_until = now + plays;
  }
  if (to != S::kQuery) return true;
  mood.query_began = now;
  mood.query_count = mood.query_count_until < now ? 0 : mood.query_count + 1;
  mood.query_count_until = now + kQueryMemoryMs;
  const int32_t after = lock_on_after(mood.query_count);
  mood.query_lock_at = after < 0 ? -1 : now + after;
  return true;
}

RtcwLook rtcw_cast_look(const RtcwLookFrom& self, std::span<const RtcwWatchBody> bodies,
                        std::span<RtcwWatchMind> minds, RtcwMood& mood, int32_t now,
                        const RtcwMoodHost& host) {
  RtcwLook look;
  RtcwWatchMind& mind = minds[static_cast<size_t>(self.slot)];
  const RtcwWatchBody& me = bodies[static_cast<size_t>(self.slot)];

  // an `attack` action's target first
  if (mood.script_target >= 0) {
    if (bodies[static_cast<size_t>(mood.script_target)].health > 0) {
      if (mind.state < S::kCombat) rtcw_cast_turn(self.slot, mind, mood, S::kCombat, now, host);
      look.out = RtcwLookOut::kEnemies;
      look.count = 1;
      look.who[0] = mood.script_target;
      return look;
    }
    mood.script_target = -1;
  }
  const bool holding = mood.script_hold_fire_until >= now || mood.hold_fire_until >= now ||
                       mood.script_blind_until >= now || mood.pause_until > now;
  if (holding) return look;

  // what it is aware of, by rank
  Chosen foes, queries, friends;
  for (int32_t i = 0; i < static_cast<int32_t>(bodies.size()); ++i) {
    const RtcwWatchBody& b = bodies[static_cast<size_t>(i)];
    if (!b.in_use || i == self.slot) continue;
    RtcwSeen& s = mind.seen[static_cast<size_t>(i)];
    const float d =
        i == mood.enemy ? apart(me.body.origin, b.body.origin) : apart(me.body.origin, s.seen_pos);
    if (!rtcw_cast_aware(s, self.reaction_s, mood.attack_count, d, now, false)) continue;
    const bool alive = b.health > 0;
    if (alive && (s.marks & kRtcwSeenEnemy) != 0) {
      foes.add(i);
    } else if (alive && rtcw_cast_may_turn(me.team, b.team) &&
               (s.marks & kRtcwSeenUnhandled) != 0) {
      queries.add(i);
    } else if ((s.marks & kRtcwSeenInspect) != 0) {
      friends.add(i);
    }
    s.marks &= ~kRtcwSeenUnhandled;
  }

  if (foes.count > 0) {
    nearest_first(foes, me.body.origin, bodies, look);
    look.out = RtcwLookOut::kEnemies;
    if (mind.state < S::kCombat) {
      const int32_t held = mood.enemy;
      mood.enemy = look.who[0];
      rtcw_cast_turn(self.slot, mind, mood, S::kCombat, now, host);
      mood.enemy = held;
    }
    return look;
  }
  if (queries.count > 0) {
    nearest_first(queries, me.body.origin, bodies, look);
    if (mind.state == S::kRelaxed && rtcw_cast_turn(self.slot, mind, mood, S::kQuery, now, host)) {
      mood.enemy = look.who[0];
      look.out = RtcwLookOut::kQuery;
      return look;
    }
    look.count = 0;
    return look;
  }
  if (friends.count > 0) {
    nearest_first(friends, me.body.origin, bodies, look);
    look.count = 0;
    const int32_t first = look.who[0];
    const bool dead = bodies[static_cast<size_t>(first)].health <= 0;
    if (dead) {
      const RtcwMoodAnswer a = host.event(host.ctx, self.slot, RtcwCastEvent::kInspectBodyStart,
                                          host.name(host.ctx, first));
      if (a.denied) {
        RtcwSeen& s = mind.seen[static_cast<size_t>(first)];
        s.marks = static_cast<uint8_t>((s.marks | kRtcwSeenInspected) & ~kRtcwSeenInspect);
        return look;
      }
    }
    if (mind.state >= S::kCombat) return look;
    const bool alert =
        mind.state == S::kAlert || rtcw_cast_turn(self.slot, mind, mood, S::kAlert, now, host);
    const bool worth = dead || minds[static_cast<size_t>(first)].state >= S::kCombat;
    if (alert && worth) {
      look.out = RtcwLookOut::kInspect;
      look.count = 1;
    }
    return look;
  }
  if (lately(mood.heard_at, now, kHeardWindowMs)) {
    look.out = RtcwLookOut::kHeard;
  } else if (lately(mood.impact_at, now, kImpactWindowMs)) {
    look.out = RtcwLookOut::kImpact;
  }
  return look;
}

bool rtcw_cast_query(int32_t slot, RtcwWatchMind& mind, RtcwMood& mood, const RtcwQueryNow& q,
                     int32_t now, const RtcwMoodHost& host) {
  if (mood.enemy < 0) return false;
  RtcwSeen& s = mind.seen[static_cast<size_t>(mood.enemy)];
  s.marks &= ~kRtcwSeenUnhandled;
  const bool locked = mood.query_lock_at < 0 || (mood.query_lock_at < now && q.in_sight);
  if (locked || q.enemy_fired) {
    rtcw_cast_turn(slot, mind, mood, S::kCombat, now, host);
    return true;
  }
  if (mood.query_lock_at > 0 && !q.in_sight) mood.query_lock_at = 0;
  if (q.legs_timer == 0) rtcw_cast_turn(slot, mind, mood, S::kRelaxed, now, host);
  return false;
}

}  // namespace shooters_edge::server
