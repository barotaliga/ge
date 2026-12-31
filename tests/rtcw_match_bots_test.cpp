// Return to Castle Wolfenstein's multiplayer bots over a bot map built from the test's own field:
// what they go for, and that they get it done.
//
// ge:summary Test: Return to Castle Wolfenstein's bots blow up, carry off, take flags, revive,
// ge:summary fight
// ge:keywords rtcw match bots bot-goal dynamite capture steal revive bot-map trace
// ge:skill bots shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

using namespace rtcw_test;
using Deed = sv::RtcwBotDeed;

constexpr std::string_view kSides = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 -600 24"
}
{
"classname" "team_CTF_redspawn"
"spawnflags" "2"
"origin" "0 -600 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 100 24"
}
{
"classname" "team_CTF_bluespawn"
"spawnflags" "2"
"origin" "-500 0 24"
}
)";
constexpr std::string_view kRadar = R"({
"classname" "trigger_objective_info"
"model" "*1"
"spawnflags" "1"
"track" "the Radar"
"score" "10"
"target" "radar"
}
{
"classname" "target_relay"
"targetname" "radar"
}
)";
constexpr std::string_view kPapers = R"({
"classname" "team_CTF_redflag"
"origin" "0 500 20"
}
{
"classname" "trigger_flagonly"
"model" "*1"
"spawnflags" "1"
"scriptname" "radio"
"score" "15"
}
)";
constexpr std::string_view kPole = R"({
"classname" "team_WOLF_checkpoint"
"origin" "0 400 0"
}
)";

// Papers to lose, and a gun beside them.
constexpr std::string_view kNest = R"({
"classname" "team_CTF_blueflag"
"origin" "-300 500 20"
}
{
"classname" "misc_mg42"
"origin" "-200 700 30"
"angle" "0"
}
)";

// A field nobody but bots plays on: the two first seats watch.
struct Bots : RtcwMatchField {
  std::unique_ptr<sv::RtcwMatchBots> bots = std::make_unique<sv::RtcwMatchBots>();
  ge::ai::Why* why = nullptr;

  explicit Bots(std::string_view things, const std::vector<Block>& blocks = {})
      : RtcwMatchField(
            std::string(kSides) + std::string(things), "s", "s",
            [](sv::RtcwRulesSettings& set) {
              set.max_clients = 6;
              set.wave_ms = {5000, 5000};
            },
            blocks) {
    auto aas = std::make_unique<ge::gen3::Aas>();
    std::string error;
    CHECK_MSG(sv::rtcw_bot_map_build(map, *aas, error), error);
    sv::rtcw_match_bots_level(*bots, std::move(aas));
  }
  sv::RtcwBot& bot(int32_t slot) { return bots->all[size_t(slot)]; }
  void joins(int32_t slot, std::string_view side, int32_t play_as, int32_t skill = 4) {
    CHECK(sv::rtcw_match_bot_joins(
        *rules, *bots, slot,
        {.name = "Bot", .side = std::string(side), .play_as = play_as, .skill = skill}));
    player(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
  }
  Deed wish(int32_t slot) { return sv::rtcw_bot_wish(*rules, *bots, slot).deed; }
  void plays(int32_t ms) {
    std::vector<sv::RtcwBotCommand> commands;
    for (const int32_t until = now + ms; now < until;) {
      frames(50);
      commands.clear();
      rules->out.clear();
      sv::rtcw_match_bots_think(*rules, *bots, commands, why);
      for (const sv::RtcwBotCommand& c : commands) sv::rtcw_rules_move(*rules, c.slot, c.command);
      keep();
    }
  }
};

// A field with one of the enemy on it who falls to nothing and is seen from the first.
struct Range : Bots {
  explicit Range(std::string_view things, float x, float y) : Bots(things) {
    types(0, {"team", "r", "0", "0", "0", "0", "0"});
    stand(0, x, y);
  }
  void lasts(int32_t ms) {
    for (int32_t i = 0; i < ms; i += 100) {
      player(0).stats[gc::kRtcwStatHealth] = 5000;
      player(0).powerups[gc::kRtcwPowerInvulnerable] = 0;
      plays(100);
    }
  }
};

}  // namespace

// An engineer lays dynamite by the enemy's ground, arms it and it is blown.
TEST(rtcw_match_bots_blow_up_ground) {
  Bots f(kRadar);
  f.joins(2, "b", gc::kRtcwMpEngineer);
  CHECK(f.wish(2) == Deed::kBlow);
  f.plays(20000);
  CHECK(f.told(-1, "Dynamite planted near the Radar"));
  // While it burns there is nothing more to do to that ground.
  CHECK(f.wish(2) != Deed::kBlow);
  f.plays(32000);
  CHECK(f.rules->match.grounds[0].gone);
}

// Dynamite that its hands reach only from a stoop is armed from one: it stays down until it is
// done.
TEST(rtcw_match_bots_stoop_to_dynamite) {
  Bots f(kRadar);
  f.joins(2, "b", gc::kRtcwMpEngineer);
  f.stand(2, 200, 0);
  f.fire(2, gc::kRtcwMpWeaponDynamite, 70);
  f.frames(1000);
  CHECK(f.rules->missiles.size() == 1);
  const sh::Vec3f lies = f.rules->game.ents[size_t(f.rules->missiles[0].entity)].r.origin;
  const sh::Vec3f eye{lies.x - 50, lies.y, 24 + f.player(2).stand_view_height};
  constexpr float kReachOfPliers = 72;
  CHECK(sh::length(lies - eye) > kReachOfPliers);
  f.stand(2, eye.x, eye.y);
  f.plays(6000);
  CHECK(f.told(-1, "Dynamite planted near the Radar"));
}

// A place from which dynamite falls outside the ground is left for another, and nothing is laid
// there.
TEST(rtcw_match_bots_lay_where_it_counts) {
  Bots f(kRadar, {{{-100, 200, 0}, {-80, 600, 100}}});  // it parts the bot map's floor
  f.joins(2, "b", gc::kRtcwMpEngineer);
  f.plays(1000);
  const int32_t ground = f.rules->match.grounds[0].entity;
  const sv::RtcwBotGoal goal = sv::rtcw_bot_wish(*f.rules, *f.bots, 2);
  CHECK(goal.deed == Deed::kBlow && f.bots->known.size() > 0);
  const auto outside = sv::rtcw_bot_ground(*f.bots->aas, {-300, 0, 24});
  CHECK(outside.area != 0 && outside.area != goal.area);
  for (sv::RtcwBotSpots& s : f.bots->known)
    if (s.entity == ground) s.spots.insert(s.spots.begin(), outside);
  f.bot(2).weighs_ms = 0;
  f.stand(2, -420, 0);
  bool went = false;
  for (int32_t ms = 0; ms < 40000 && !f.told(-1, "Dynamite planted"); ms += 50) {
    f.plays(50);
    went = went || f.bot(2).goal.area == outside.area;
    for (const sv::RtcwMissileInAir& m : f.rules->missiles)
      CHECK(f.rules->game.ents[size_t(m.entity)].r.origin.x > 130);
  }
  CHECK(went);
  CHECK(f.told(-1, "Dynamite planted near the Radar"));
}

// The enemy's objective is carried off to the field that waits for it.
TEST(rtcw_match_bots_carry_off_and_deliver) {
  Bots f(kPapers);
  f.joins(2, "b", gc::kRtcwMpSoldier);
  f.plays(300);  // what the map lays out has come to rest
  CHECK(f.wish(2) == Deed::kSteal);
  for (int i = 0; i < 40 && !f.told(-1, "Allies have stolen"); ++i) f.plays(200);
  CHECK(f.told(-1, "Allies have stolen"));
  CHECK(f.wish(2) == Deed::kDeliver);
  f.plays(8000);
  CHECK(f.score(2) >= 25);  // ten for the theft, the field's fifteen
}

// A flag is taken by whoever does not fly it.
TEST(rtcw_match_bots_take_a_flag) {
  Bots f(kPole);
  f.joins(2, "r", gc::kRtcwMpSoldier);
  CHECK(f.wish(2) == Deed::kCapture);
  f.plays(9000);
  CHECK(f.rules->match.flags[0].side == sv::kRtcwTeamAxis);
  CHECK(f.wish(2) == Deed::kGuard);
}

// A medic goes to its dead teammate and brings them back.
TEST(rtcw_match_bots_revive) {
  Bots f(kPole);
  f.joins(2, "b", gc::kRtcwMpMedic);
  f.joins(3, "b", gc::kRtcwMpSoldier);
  f.plays(300);
  f.stand(2, -500, 300);
  f.stand(3, -500, 700);
  sv::RtcwBlow blow;
  blow.target = blow.attacker = 3;
  blow.damage = 120;
  sv::rtcw_match_harm(*f.rules, blow);
  CHECK(f.wish(2) == Deed::kRevive);
  f.plays(5000);
  CHECK(f.player(3).stats[gc::kRtcwStatHealth] > 0);
}

// Two sides fight, and a trace of why changes nothing.
TEST(rtcw_match_bots_fight_the_same_traced) {
  struct Told {
    int32_t deaths = 0;
    std::vector<float> places;
  };
  const auto play = [](ge::ai::Why* why) {
    Bots f(kPole);
    f.why = why;
    f.joins(2, "r", gc::kRtcwMpSoldier, 3);
    f.joins(3, "b", gc::kRtcwMpSoldier, 1);
    f.plays(30000);
    Told t;
    for (const int slot : {2, 3}) {
      t.deaths += f.player(slot).persistant[8];
      for (const float v : f.player(slot).origin) t.places.push_back(v);
    }
    return t;
  };
  ge::ai::Why why;
  const Told plain = play(nullptr), traced = play(&why);
  CHECK(plain.deaths > 0);
  CHECK(plain.deaths == traced.deaths);
  CHECK(plain.places == traced.places);
  CHECK(!why.decisions().empty());
}

// A way that is given up on is left for a while.
TEST(rtcw_match_bots_give_up_for_a_while) {
  Bots f(kPapers);
  f.joins(2, "b", gc::kRtcwMpSoldier);
  f.frames(300);
  const sv::RtcwBotGoal goal = sv::rtcw_bot_wish(*f.rules, *f.bots, 2);
  f.bot(2).goals.leave_goal(goal.entity, float(f.now + 1000) / 1000);
  CHECK(f.wish(2) != Deed::kSteal);
  f.frames(1100);
  CHECK(f.wish(2) == Deed::kSteal);
}

// What it blows up and calls down, by its class and how far off the enemy is.
TEST(rtcw_match_bots_blast_the_enemy) {
  struct Row {
    int32_t play_as;
    float away;
    bool tosses, calls;
  };
  static constexpr Row kRows[] = {{gc::kRtcwMpSoldier, 600, true, false},
                                  {gc::kRtcwMpLieutenant, 700, true, false},
                                  {gc::kRtcwMpLieutenant, 1500, false, true}};
  for (const Row& row : kRows) {
    Range f(kPole, -500, 800);
    f.joins(2, "b", row.play_as);
    f.plays(200);
    int32_t tossed = 0, called = 0;
    for (int i = 0; i < 100 && tossed + called == 0; ++i) {
      f.stand(2, -500, 800 - row.away);
      f.lasts(500);
      tossed = f.bot(2).tossed;
      called = f.bot(2).called;
    }
    CHECK((tossed > 0) == row.tosses);
    CHECK((called > 0) == row.calls);
  }
}

// One of those who guard mans the gun beside what its side has to lose.
TEST(rtcw_match_bots_man_a_gun) {
  Bots f(kNest);
  f.joins(4, "b", gc::kRtcwMpSoldier);
  f.plays(12000);
  CHECK(f.bot(4).manned == 1);
  // One that a bot found no way to is nobody's wish any more.
  CHECK(f.wish(4) == Deed::kMan);
  f.bots->vain.push_back(f.bot(4).goal.entity);
  CHECK(f.wish(4) != Deed::kMan);
}
