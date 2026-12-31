// Return to Castle Wolfenstein's character moods: awareness and its reaction time, who could turn
// hostile, a change of mood with its script events and denials, the query's clock, the look-out
// for enemies, queries and friends, and a query run on.
//
// ge:summary Tests of Return to Castle Wolfenstein's character moods
// ge:keywords rtcw cast mood statechange query look-out test
// ge:skill shooter
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_mood.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
using ge::shooter::Vec3f;
using S = gc::RtcwCastState;
using E = sv::RtcwCastEvent;

constexpr int32_t kNazi = static_cast<int32_t>(gc::RtcwCastTeam::kNazi);
constexpr int32_t kAllies = static_cast<int32_t>(gc::RtcwCastTeam::kAllies);
constexpr int32_t kMonster = static_cast<int32_t>(gc::RtcwCastTeam::kMonster);
constexpr int32_t kNeutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);

struct Said {
  int32_t slot;
  E kind;
  std::string params;
};

// The script and the rest of the host, as a record of what was asked.
struct Script {
  std::vector<Said> said;
  std::vector<E> answers;  // events its script has
  std::vector<E> denies;   // events whose answer denies the action
  int32_t sounds = 0, stills = 0, turns = 0;
  int32_t plays = 0;  // a change's animation length

  static bool has(const std::vector<E>& v, E k) {
    for (E e : v) {
      if (e == k) return true;
    }
    return false;
  }
  static sv::RtcwMoodAnswer event(void* ctx, int32_t slot, E kind, std::string_view params) {
    auto& s = *static_cast<Script*>(ctx);
    s.said.push_back({slot, kind, std::string(params)});
    return {has(s.answers, kind), has(s.denies, kind)};
  }
  static std::string_view name(void*, int32_t slot) { return slot == 0 ? "player" : "hans"; }
  static void sound(void* ctx, int32_t) { ++static_cast<Script*>(ctx)->sounds; }
  static int32_t turned(void* ctx, int32_t, S, S) {
    auto& s = *static_cast<Script*>(ctx);
    ++s.turns;
    return s.plays;
  }
  static void still(void* ctx, int32_t) { ++static_cast<Script*>(ctx)->stills; }

  sv::RtcwMoodHost host() {
    return sv::RtcwMoodHost{this,           &Script::event,  &Script::name,
                            &Script::sound, &Script::turned, &Script::still};
  }
  bool asked(E kind, std::string_view params) const {
    for (const Said& s : said) {
      if (s.kind == kind && s.params == params) return true;
    }
    return false;
  }
};

struct Slots {
  std::array<sv::RtcwWatchBody, sv::kRtcwWatchSlots> bodies{};
  std::array<sv::RtcwWatchMind, sv::kRtcwWatchSlots> minds{};
  sv::RtcwMood mood;
  Script script;

  void stand(int32_t n, Vec3f origin, int32_t team, int32_t health = 100) {
    sv::RtcwWatchBody& b = bodies[static_cast<size_t>(n)];
    b.in_use = true;
    b.thinks = n != 0;
    b.health = health;
    b.team = team;
    b.body.number = n;
    b.body.origin = origin;
  }
  // Slot 1 saw `other` at `at` (directly), never missed since.
  sv::RtcwSeen& saw(int32_t other, int32_t at, uint8_t marks) {
    sv::RtcwSeen& s = minds[1].seen[static_cast<size_t>(other)];
    s.seen_at = s.direct_at = s.checked_at = s.direct_checked_at = at;
    s.seen_pos = s.direct_pos = bodies[static_cast<size_t>(other)].body.origin;
    s.marks = marks;
    return s;
  }
  sv::RtcwLook look(int32_t now) {
    return sv::rtcw_cast_look({1, 0.5f}, bodies, minds, mood, now, script.host());
  }
};

}  // namespace

TEST(rtcw_cast_mood_awareness_waits_the_reaction_time_and_lingers) {
  struct Case {
    int32_t seen, direct, missed;
    int32_t attacks;
    float apart;
    int32_t now;
    bool direct_look, aware;
  };
  // Reaction time 1 s throughout.
  const Case cases[] = {
      {0, 0, 0, 0, 1000, 5000, false, false},           // never seen
      {4000, 4000, 1000, 0, 1000, 5000, false, true},   // missed long ago, seen since
      {4000, 4000, 4500, 0, 1000, 5000, false, true},   // just missed: lingers five seconds
      {4000, 4000, 4500, 0, 1000, 5000, true, false},   // not for a direct look
      {4000, 4000, 9500, 0, 1000, 9600, false, false},  // missed past the linger
      {4000, 4000, 3500, 0, 1000, 4400, false, false},  // missed under a second ago
      {4000, 4000, 3500, 2, 1000, 4400, false, true},   // twice attacking: half a second
      {4000, 4000, 3500, 0, 0, 4400, false, true},      // close up: half the time
      {4000, 4000, 3500, 0, 192, 4200, false, false},   // halfway in: three quarters
      {4000, 2000, 3500, 0, 1000, 5000, true, false},   // not seen directly since the miss
  };
  for (const Case& c : cases) {
    sv::RtcwSeen s;
    s.seen_at = c.seen;
    s.direct_at = c.direct;
    s.missed_at = c.missed;
    CHECK(sv::rtcw_cast_aware(s, 1.0f, c.attacks, c.apart, c.now, c.direct_look) == c.aware);
  }
}

TEST(rtcw_cast_mood_who_could_turn_hostile) {
  struct Case {
    int32_t ours, theirs;
    bool may;
  };
  const Case cases[] = {{kNazi, kAllies, true},     {kNazi, kNazi, false},
                        {kMonster, kNeutral, true}, {kNeutral, kMonster, true},
                        {kNazi, kNeutral, false},   {kNeutral, kAllies, false}};
  for (const Case& c : cases) CHECK(sv::rtcw_cast_may_turn(c.ours, c.theirs) == c.may);
}

TEST(rtcw_cast_mood_a_change_asks_the_script_and_may_call_enemysight_once) {
  Slots s;
  s.mood.enemy = 0;
  s.script.plays = 700;
  CHECK(sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kAlert, 1000, s.script.host()));
  CHECK(s.script.asked(E::kStateChange, "relaxed alert"));
  CHECK(s.mood.pause_until == 1700);
  // Into combat with no answer: `enemysight` about the enemy and the sight sound, once.
  CHECK(sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kCombat, 2000, s.script.host()));
  CHECK(s.script.asked(E::kEnemySight, "player"));
  CHECK(s.script.sounds == 1);
  s.minds[1].state = S::kAlert;
  sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kCombat, 3000, s.script.host());
  CHECK(s.script.sounds == 1);
  // The same mood again: nothing asked.
  const size_t asked = s.script.said.size();
  CHECK(sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kCombat, 3100, s.script.host()));
  CHECK(s.script.said.size() == asked);
}

TEST(rtcw_cast_mood_denials_stop_the_rest_but_only_enemysight_refuses) {
  Slots s;
  s.mood.enemy = 0;
  s.script.denies = {E::kStateChange};
  s.script.plays = 500;
  CHECK(sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kCombat, 1000, s.script.host()));
  CHECK(s.minds[1].state == S::kCombat);  // set all the same
  CHECK(s.script.turns == 0);
  CHECK(!s.script.asked(E::kEnemySight, "player"));
  Slots t;
  t.mood.enemy = 0;
  t.script.denies = {E::kEnemySight};
  CHECK(!sv::rtcw_cast_turn(1, t.minds[1], t.mood, S::kCombat, 1000, t.script.host()));
  CHECK(t.script.sounds == 0);
  CHECK(t.script.turns == 0);
}

TEST(rtcw_cast_mood_queries_lock_on_faster_within_a_minute) {
  struct Step {
    int32_t at;
    int32_t lock_at;
  };
  const Step steps[] = {{1000, 2000}, {5000, 5500}, {9000, -1}, {80000, 81000}};
  Slots s;
  for (const Step& st : steps) {
    s.minds[1].state = S::kRelaxed;
    sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kQuery, st.at, s.script.host());
    CHECK(s.mood.query_began == st.at);
    CHECK(s.mood.query_lock_at == st.lock_at);
  }
  // Leaving a query stops its animation.
  sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kAlert, 90000, s.script.host());
  CHECK(s.script.stills == 1);
}

TEST(rtcw_cast_mood_enemies_put_a_calm_character_into_combat) {
  Slots s;
  s.stand(0, {300, 0, 0}, kAllies);
  s.stand(1, {0, 0, 0}, kNazi);
  s.stand(2, {100, 0, 0}, kAllies);
  s.saw(0, 1000, sv::kRtcwSeenEnemy | sv::kRtcwSeenUnhandled);
  s.saw(2, 1000, sv::kRtcwSeenEnemy);
  const sv::RtcwLook l = s.look(3000);
  CHECK(l.out == sv::RtcwLookOut::kEnemies);
  CHECK(l.count == 2);
  CHECK(l.who[0] == 2);  // nearest first
  CHECK(l.who[1] == 0);
  CHECK(s.minds[1].state == S::kCombat);
  CHECK(s.script.asked(E::kEnemySight, "hans"));  // about slot 2, the enemy for the change
  CHECK(s.mood.enemy == -1);                      // put back
  CHECK((s.minds[1].seen[0].marks & sv::kRtcwSeenUnhandled) == 0);
}

TEST(rtcw_cast_mood_look_out_steps) {
  // Each step a fresh character in a mood looking at one body; what it makes of it.
  struct Step {
    int32_t team, health, pause_until;
    S state;
    uint8_t marks;
    sv::RtcwLookOut out;
    S after;
  };
  constexpr uint8_t kNew = sv::kRtcwSeenUnhandled;
  const Step steps[] = {
      {kAllies, 100, 0, S::kRelaxed, kNew, sv::RtcwLookOut::kQuery, S::kQuery},
      {kAllies, 100, 0, S::kAlert, kNew, sv::RtcwLookOut::kNothing, S::kAlert},
      {kAllies, 100, 0, S::kRelaxed, 0, sv::RtcwLookOut::kNothing, S::kRelaxed},        // acted on
      {kAllies, 100, 9000, S::kRelaxed, kNew, sv::RtcwLookOut::kNothing, S::kRelaxed},  // pausing
      {kNazi, 0, 0, S::kRelaxed, sv::kRtcwSeenInspect, sv::RtcwLookOut::kInspect, S::kAlert},
      {kNazi, 100, 0, S::kRelaxed, sv::kRtcwSeenInspect, sv::RtcwLookOut::kNothing, S::kAlert},
      {kNazi, 0, 0, S::kCombat, sv::kRtcwSeenInspect, sv::RtcwLookOut::kNothing, S::kCombat},
  };
  for (const Step& st : steps) {
    Slots s;
    s.stand(1, {0, 0, 0}, kNazi);
    s.stand(2, {200, 0, 0}, st.team, st.health);
    s.saw(2, 1000, st.marks);
    s.minds[1].state = st.state;
    s.mood.pause_until = st.pause_until;
    const sv::RtcwLook l = s.look(3000);
    CHECK(l.out == st.out);
    CHECK(s.minds[1].state == st.after);
    if (st.out == sv::RtcwLookOut::kQuery) CHECK(s.mood.enemy == 2);
  }
}

TEST(rtcw_cast_mood_a_denied_body_inspection_marks_it_inspected) {
  Slots s;
  s.stand(1, {0, 0, 0}, kNazi);
  s.stand(2, {200, 0, 0}, kNazi, 0);
  s.saw(2, 1000, sv::kRtcwSeenInspect);
  s.script.denies = {E::kInspectBodyStart};
  CHECK(s.look(3000).out == sv::RtcwLookOut::kNothing);
  CHECK(s.script.asked(E::kInspectBodyStart, "hans"));
  CHECK(s.minds[1].state == S::kRelaxed);
  CHECK(s.minds[1].seen[2].marks == sv::kRtcwSeenInspected);
}

TEST(rtcw_cast_mood_sounds_and_impacts_are_looked_into_while_fresh) {
  struct Step {
    int32_t heard, impact, now;
    sv::RtcwLookOut out;
  };
  const Step steps[] = {{2500, 0, 3000, sv::RtcwLookOut::kHeard},
                        {900, 2500, 3000, sv::RtcwLookOut::kImpact},
                        {900, 1900, 3000, sv::RtcwLookOut::kNothing},
                        {3000, 0, 3000, sv::RtcwLookOut::kNothing}};
  for (const Step& st : steps) {
    Slots s;
    s.stand(1, {0, 0, 0}, kNazi);
    s.mood.heard_at = st.heard;
    s.mood.impact_at = st.impact;
    CHECK(s.look(st.now).out == st.out);
  }
}

TEST(rtcw_cast_mood_a_query_locks_on_or_relaxes) {
  struct Step {
    int32_t now;
    bool in_sight;
    int32_t legs;
    bool combat;
    int32_t lock_at;
    S state;
  };
  // Query began at 1000, lock-on at 2000.
  const Step steps[] = {
      {1500, true, 400, false, 2000, S::kQuery},  // in sight, not yet
      {1600, false, 300, false, 0, S::kQuery},    // out of sight: the wait is dropped
      {1700, true, 200, true, 0, S::kCombat},     // back in sight: combat at once
  };
  Slots s;
  s.mood.enemy = 0;
  sv::rtcw_cast_turn(1, s.minds[1], s.mood, S::kQuery, 1000, s.script.host());
  for (const Step& st : steps) {
    sv::RtcwQueryNow q;
    q.in_sight = st.in_sight;
    q.legs_timer = st.legs;
    CHECK(sv::rtcw_cast_query(1, s.minds[1], s.mood, q, st.now, s.script.host()) == st.combat);
    CHECK(s.mood.query_lock_at == st.lock_at);
    CHECK(s.minds[1].state == st.state);
  }
  Slots t;
  t.mood.enemy = 0;
  sv::rtcw_cast_turn(1, t.minds[1], t.mood, S::kQuery, 1000, t.script.host());
  sv::RtcwQueryNow q;
  q.in_sight = true;
  q.legs_timer = 100;
  CHECK(sv::rtcw_cast_query(1, t.minds[1], t.mood, q, 2100, t.script.host()));
  CHECK(t.minds[1].state == S::kCombat);
  // Out of sight with its animation over, it relaxes.
  Slots u;
  u.mood.enemy = 0;
  sv::rtcw_cast_turn(1, u.minds[1], u.mood, S::kQuery, 1000, u.script.host());
  CHECK(!sv::rtcw_cast_query(1, u.minds[1], u.mood, sv::RtcwQueryNow{}, 1200, u.script.host()));
  CHECK(u.minds[1].state == S::kRelaxed);
}
