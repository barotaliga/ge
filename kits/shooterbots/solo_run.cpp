// A level played in one call over the engine's level run, and what is in reach (solo_run.hpp).
//
// ge:summary The solo player's run in one call, its report, and the list of what is in reach
// ge:keywords solo run save load death stuck trail-hash report reach
// ge:skill shooterbots bots labs
// ge:test tests/shooterbots_solo_run_test.cpp
#include "shooterbots/solo_run.hpp"

#include <algorithm>
#include <utility>

#include "play/level_run.hpp"
#include "shooterbots/solo_game.hpp"

namespace ge::shooterbots {

namespace {

std::string called(const SoloThing& t) {
  std::string out(t.sort);
  if (!t.name.empty()) out += " " + std::string(t.name);
  if (!t.target.empty()) out += " > " + std::string(t.target);
  return out;
}

}  // namespace

SoloReport solo_run(const SoloHost& host, const SoloPlan& plan, const SoloRules& rules,
                    const SoloHabits& habits) {
  SoloLevelGame game(host, plan, {rules.msec, habits, rules.say, rules.say_ctx});
  ge::play::LevelRules level =
      solo_rules(static_cast<double>(rules.step_s), static_cast<double>(rules.played_s));
  level.saves.every_s = static_cast<double>(rules.saves_every);
  level.saves.quiet_s = static_cast<double>(rules.quiet);
  level.saves.low = level.saves.hurt = static_cast<double>(rules.well);
  level.saves.tries = rules.tries;
  level.most_returns = rules.loads;
  const ge::play::LevelStart start = game.here(static_cast<int>(rules.from_step));
  if (rules.from_step > 0) level.start = &start;
  const ge::play::LevelResult r = ge::play::play_level(game, level);

  SoloReport out;
  out.out = r.end == ge::play::LevelEnd::left;
  out.why_not = r.why;
  out.steps = std::min(static_cast<size_t>(std::max(r.goal, 0)), plan.steps.size());
  out.of = plan.steps.size();
  out.level_s = static_cast<float>(r.level_s);
  out.played_s = static_cast<float>(r.played_s);
  out.loads = r.returns;
  out.saves = r.saves + game.won_fights();
  out.stuck = std::min(r.stuck, level.most_stuck);  // the times it went back for it
  out.health = game.view().me.health;
  out.trail_hash = r.trail;
  for (const SoloKillers& k : game.killers())
    out.deaths.push_back({static_cast<size_t>(k.goal), k.at, k.by, k.times});
  if (rules.trail) out.trail = game.way();
  for (const ge::play::LevelDeath& d : r.deaths)
    out.died.push_back(
        {static_cast<float>(d.at[0]), static_cast<float>(d.at[1]), static_cast<float>(d.at[2])});
  return out;
}

std::vector<SoloReached> solo_reach(const SoloView& view, SoloGround& ground) {
  constexpr float kBesideIt = 24;
  std::vector<SoloReached> out;
  for (const SoloThing& t : view.things) {
    if (t.state == SoloState::gone || t.kind == SoloKind::foe || t.kind == SoloKind::ally) continue;
    SoloReached r;
    r.thing = t.id;
    r.what = called(t);
    const Vec3f by{kBesideIt, kBesideIt, kBesideIt};
    const bool solid =
        t.kind != SoloKind::zone && t.kind != SoloKind::exit && t.kind != SoloKind::prize;
    const WayGoal goal = solid ? way_to_box(t.lo - by, t.hi + by) : way_to_box(t.lo, t.hi);
    const Way& way = ground.search.find(view.way, view.me.at, goal, view.me.health);
    r.found = way.found;
    r.seconds = static_cast<float>(way.seconds);
    if (!way.found)
      for (const int32_t id :
           way_barred(view.way, ground.beyond, view.me.at, goal, view.me.health, {}).things)
        if (const SoloThing* shut = view.find(id)) r.shut_by.push_back(called(*shut));
    out.push_back(std::move(r));
  }
  return out;
}

}  // namespace ge::shooterbots
