// Characters hurt and killed in a level's frames (rtcw_campaign_harm.hpp): the hit that wakes a
// guard, what its script hears, the drop and the targets of a dying one, a zombie down and up
// again, and who may harm whom.
//
// ge:summary Test: a campaign character feels a hit, dies with its script told, or rises again
// ge:keywords test rtcw campaign pain painenemy death fakedeath noaidamage second-life
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_harm.hpp"

namespace {

using namespace rtcw_crowd;
using Fall = sv::RtcwFall;

// A guard with its back to the player, one more of `other`'s kind far off, a door the guard's
// death opens. Counters: 0 pains from the player, 1 pains under half health, 2 deaths by the
// player, 3 seeming deaths.
std::vector<sv::RtcwSpawnPairs> post(const char* kind, const char* other = "ai_soldier") {
  return {{{"classname", "worldspawn"}},
          {{"classname", kind},
           {"ainame", "hans"},
           {"origin", "0 0 0"},
           {"angle", "180"},
           {"target", "gate"}},
          {{"classname", other}, {"ainame", "otto"}, {"origin", "0 3000 0"}, {"angle", "90"}},
          {{"classname", "func_door"}, {"targetname", "gate"}, {"model", "*1"}},
          {{"classname", "info_player_start"}, {"origin", "600 0 0"}}};
}
constexpr const char* kCounts = R"(hans
{
  attributes
  {
    starting_health 100
  }
  painenemy player
  {
    accum 0 inc 1
  }
  pain 50
  {
    accum 1 inc 1
  }
  death player
  {
    accum 2 inc 1
  }
  fakedeath
  {
    accum 3 inc 1
  }
}
)";

struct Post : Crowd {
  explicit Post(const char* kind, const char* script = kCounts, const char* other = "ai_soldier")
      : Crowd(post(kind, other), script, {600, 0, 0}) {}

  int32_t& health() { return game.clients[1].stats[gc::kRtcwStatHealth]; }
  // The player's hit on hans, as the game writes and tells it.
  Fall hit(int32_t take, bool blast = false) {
    health() -= take;
    sv::RtcwHurt h;
    h.slot = 1;
    h.take = take;
    h.blast = blast;
    if (health() <= 0) return sv::rtcw_campaign_died(game, c, h);
    sv::rtcw_campaign_hurt(game, c, h);
    return Fall::kNothing;
  }
  int32_t count(size_t counter) const {
    const auto at = static_cast<size_t>(c.casts[0].script);
    return c.scripts[at].script.counters[counter];
  }
};

}  // namespace

TEST(a_hit_wakes_it_and_its_script_hears) {
  Post w("ai_soldier");
  CHECK(w.c.casts[0].slot == 1 && w.health() == 100);
  CHECK(w.c.minds[1].state == gc::RtcwCastState::kRelaxed);
  w.hit(20);
  CHECK(w.c.minds[1].state >= gc::RtcwCastState::kAlert);
  CHECK(w.c.minds[1].seen[0].direct_at == w.game.level_time);
  CHECK(w.c.fights[1].pain_at == w.game.level_time);
  CHECK(w.count(0) == 1 && w.count(1) == 0);
  w.hit(40);  // through 50
  CHECK(w.count(0) == 2 && w.count(1) == 1);
  w.run(2000);
  CHECK(w.c.moods[1].enemy == 0);
}

TEST(a_neutral_one_holds_who_hurt_it_an_enemy) {
  Post w("ai_civilian");
  w.hit(5);
  CHECK((w.c.minds[1].seen[0].marks & sv::kRtcwSeenEnemy) != 0);
}

TEST(it_dies_once_drops_its_weapon_and_uses_its_targets) {
  Post w("ai_soldier");
  w.run(200);
  const int32_t weapon = w.c.arms[1].weapon;
  CHECK(w.hit(120) == Fall::kLies);
  CHECK(w.count(2) == 1 && w.count(3) == 0 && w.count(0) == 0);
  CHECK(w.c.drops.size() == 1 && w.c.drops[0].slot == 1 && w.c.drops[0].weapon == weapon);
  CHECK(w.c.uses.size() == 1 && w.c.uses[0].user == 1);
  CHECK(w.game.sp[static_cast<size_t>(w.c.uses[0].entity)].target_name == "gate");
  CHECK(w.hit(10) == Fall::kNothing);
  CHECK(w.count(2) == 1 && w.c.drops.size() == 1 && w.c.uses.size() == 1);
  w.run(1500);
  CHECK(!w.c.cast_fresh[1] && w.c.lives[1].down());
}

TEST(a_dead_warrior_sinks_away_where_the_level_says_so) {
  for (const bool sinks : {false, true}) {
    Post w("ai_warzombie");
    w.c.warriors_sink = sinks;
    w.hit(w.health() + 5);
    const int32_t died = w.game.level_time;
    w.run(sv::kRtcwSinksAfterMs + sv::kRtcwSinksMs);
    CHECK(w.c.casts[0].slot == 1 && w.game.ents[1].r.linked);
    CHECK(w.game.ents[1].s.effect_times[2] == (sinks ? died + sv::kRtcwSinksAfterMs : 0));
    w.run(100);
    CHECK(w.c.casts[0].slot == (sinks ? -1 : 1) && w.c.cast_in[1] == (sinks ? -1 : 0));
    CHECK(w.game.ents[1].r.linked == !sinks && w.c.queue.taken[1] == !sinks);
    w.run(1000);  // the level goes on without it
    CHECK(w.c.faults.empty() && w.c.casts[1].slot == 2);
  }
}

TEST(a_zombie_rises_when_its_place_is_free) {
  Post w("ai_zombie");
  w.game.clients[1].move_type = gc::kRtcwMoveDead;
  w.game.clients[1].entity_flags |= gc::kRtcwFlagDead;
  w.game.ents[1].r.contents = gc::kRtcwCorpse;
  w.game.ents[1].r.maxs.z = w.game.clients[1].maxs[2] = -8;
  CHECK(w.hit(101) == Fall::kWaits);
  CHECK(w.count(3) == 1 && w.count(2) == 0 && w.c.drops.empty() && w.c.uses.empty());
  // the player stands on it past its time
  w.place(0, {0, 0, 0});
  w.game.ents[0].r.contents = gc::kRtcwBody;
  ge::gen3::space_link(*w.space, w.game.ents[0]);
  w.run(8000);
  CHECK(w.health() <= 0 && w.c.lives[1].rises_at != 0);
  w.place(0, {600, 0, 0});
  ge::gen3::space_link(*w.space, w.game.ents[0]);
  w.run(100);
  CHECK(w.health() == 50 && w.game.ents[1].r.contents == gc::kRtcwBody);
  CHECK(w.game.clients[1].maxs[2] > 0 && w.game.clients[1].move_type == gc::kRtcwMoveDead);
  CHECK((w.game.clients[1].entity_flags & gc::kRtcwFlagDead) == 0 && !w.c.cast_fresh[1]);
  w.run(3500);
  CHECK(w.game.clients[1].move_type == gc::kRtcwMoveNormal && w.c.cast_fresh[1]);
  CHECK(w.hit(60) == Fall::kBursts);
  CHECK(w.count(2) == 1 && w.health() == -999 && w.c.uses.size() == 1);
}

TEST(who_may_harm_whom) {
  Post soldiers("ai_soldier");
  CHECK(sv::rtcw_campaign_may_harm(soldiers.c, 1, 2) &&
        sv::rtcw_campaign_may_harm(soldiers.c, 1, 0));
  Post lopers("ai_loper", "", "ai_loper");
  CHECK(!sv::rtcw_campaign_may_harm(lopers.c, 1, 2) && sv::rtcw_campaign_may_harm(lopers.c, 0, 1));
  // Both hum from the moment they join; a soldier makes no such sound.
  CHECK(lopers.c.scene.loops.size() == 2 &&
        lopers.c.scene.loops[0].sound == "sound/world/electloop.wav" &&
        soldiers.c.scene.loops.empty());
  Post spared("ai_soldier",
              "hans\n{\nspawn\n{\nnoaidamage on\nwait 1000\nnoaidamage off\nwait 100\n}\n}\n");
  CHECK(!sv::rtcw_campaign_may_harm(spared.c, 1, 2) && sv::rtcw_campaign_may_harm(spared.c, 2, 1));
  CHECK(sv::rtcw_campaign_may_harm(spared.c, 1, 0));
  spared.run(1100);
  CHECK(sv::rtcw_campaign_may_harm(spared.c, 1, 2));
}

TEST(the_player_s_death_and_script) {
  Post w("ai_soldier", "player\n{\ndeath\n{\nwait 500\naccum 0 inc 1\n}\n}\n");
  sv::RtcwHurt h;
  h.attacker = 1;
  h.take = 100;
  w.game.clients[0].stats[gc::kRtcwStatHealth] = 0;
  sv::rtcw_campaign_died(w.game, w.c, h);
  const sv::RtcwScript& s = w.c.scripts[static_cast<size_t>(w.c.script_of[0])].script;
  CHECK(s.counters[0] == 0);
  w.run(700);
  CHECK(s.counters[0] == 1);
}
