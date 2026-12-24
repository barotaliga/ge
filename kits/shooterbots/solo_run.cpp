// A level played to its exit (solo_run.hpp).
//
// voice: agent (a run's report is read by who works on the level; docs/architecture.md § Player
// text).
//
// ge:summary The run of a solo player through a level: turns, saves, loads, stuck, the report
// ge:keywords solo run save load death stuck trail-hash report reach
// ge:skill shooterbots bots labs
// ge:test tests/shooterbots_solo_run_test.cpp
#include "shooterbots/solo_run.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ge::shooterbots {

namespace {

constexpr float kOnePlace = 96;  // deaths so near each other are in one place, units
constexpr double kNoFoe = 4;     // s with no foe seen, and it was none that killed him
constexpr float kWonAt = 0.1f;   // of his health: enough to keep a fight that is won
constexpr int kFurther = 4;      // each so many saves given up in vain, one more at a time

struct Saved {
  std::vector<uint8_t> game;
  SoloPlayer player;
  int died = 0;
  size_t trail = 0;      // the trail as long as it was then
  bool in_need = false;  // hardly any health, a fight just won: a chance beside the save before it
};

uint64_t fold(uint64_t h, Vec3f at) {
  for (int k = 0; k < 3; k++) {
    uint32_t bits = 0;
    const float f = at[k];
    std::memcpy(&bits, &f, sizeof bits);
    h = (h ^ bits) * 0x100000001b3ull;
    h ^= h >> 29;
  }
  return h;
}

std::string called(const SoloThing& t) {
  std::string out(t.sort);
  if (!t.name.empty()) out += " " + std::string(t.name);
  if (!t.target.empty()) out += " > " + std::string(t.target);
  return out;
}

struct Run {
  const SoloHost& host;
  const SoloPlan& plan;
  const SoloRules& rules;
  SoloReport out;
  SoloPlayer player;
  std::vector<Saved> saves;
  std::vector<solo_mind::Undoing> undoings;  // what the level itself did to him, for his next tries
  std::vector<float> spent;                  // at each step, s
  bool by_level = false;                     // his last death was the level's doing and no foe's
  size_t furthest = 0;                       // the step of the best save
  int in_vain = 0;                           // saves given up since
  size_t most_got = 0;                       // things set going and taken, the most so far
  double saved_at = 0;
  SoloView view;

  void say(const std::string& line) const {
    if (rules.say != nullptr) rules.say(rules.say_ctx, line);
  }
  [[nodiscard]] std::string fault(const char* what) const {
    const std::string more = host.fault != nullptr ? host.fault(host.ctx) : std::string();
    return std::string(what) + (more.empty() ? "" : ": " + more);
  }

  void save(bool in_need = false) {
    Saved s;
    s.in_need = in_need;
    if (!host.save(host.ctx, s.game)) return;
    s.player = player;
    s.trail = out.trail.size();
    saves.push_back(std::move(s));
    saved_at = view.now;
    out.saves++;
    if (player.step() > furthest) {
      furthest = player.step();
      in_vain = 0;
    }
  }

  // The newest save read back; false when it does not read.
  bool load() {
    Saved& s = saves.back();
    if (!host.load(host.ctx, s.game) || !host.look(host.ctx, view)) return false;
    player = s.player;
    out.trail.resize(s.trail);
    out.loads++;
    player.begin_again(view.now, static_cast<uint32_t>(out.loads));
    player.heed(view.now, undoings);
    saved_at = view.now;
    return true;
  }

  void drop(size_t n) {
    while (n-- > 0 && saves.size() > 1) saves.pop_back();
  }

  // Being cut off is enough once: it took him all the time there is.
  void learn(bool cut_off) {
    solo_mind::Undoing now = player.undoing(view, cut_off);
    now.times = cut_off ? 2 : 1;
    for (solo_mind::Undoing& u : undoings) {
      if (u.leap != now.leap || u.cut_off != now.cut_off || length(u.at - now.at) > kOnePlace / 2)
        continue;
      u.times += now.times;
      u.worked = now.worked;
      u.fetched = now.fetched;
      return;
    }
    undoings.push_back(now);
  }

  void note_death() {
    const SoloThing* foe = view.find(player.foe());
    const std::string by = foe != nullptr ? std::string(foe->sort) : "nobody in sight";
    out.died.push_back(view.me.at);
    say("died: " + player.words(view));
    by_level = view.me.water || view.now - player.foe_seen() > kNoFoe;
    if (by_level) learn(false);
    for (SoloDeaths& d : out.deaths) {
      if (d.step != player.step() || d.by != by || length(d.at - view.me.at) > kOnePlace) continue;
      d.times++;
      return;
    }
    out.deaths.push_back({player.step(), view.me.at, by, 1});
  }

  void after_death() {
    // What the level does it does again: luck is for fights.
    if (++saves.back().died >= (by_level ? std::min(rules.tries, 2) : rules.tries)) {
      if (saves.back().in_need) return drop(1);
      drop(1 + static_cast<size_t>(in_vain / kFurther));
      in_vain++;
    }
  }

  // Too long at this step: from before it began.
  bool unstick() {
    say("stuck: " + player.words(view));
    if (out.stuck == 2) return false;
    if (!player.way().found) learn(true);
    out.stuck++;
    const size_t step = player.step(), got = player.got();
    std::fill(spent.begin(), spent.end(), 0.f);
    // Once from before the last thing he got done for it, then from before the step.
    while (saves.size() > 1 && saves.back().player.step() >= step &&
           (out.stuck > 1 || saves.back().player.got() >= got))
      saves.pop_back();
    return true;
  }

  void play();
};

void Run::play() {
  const float tick = static_cast<float>(rules.msec) * 0.001f;
  if (!host.look(host.ctx, view)) {
    out.why_not = fault("the level can not be seen");
    return;
  }
  if (const auto lacks = solo_plan_lacks(plan, view.things); !lacks.empty()) {
    out.why_not = "the level has nothing called what the plan says at " + lacks[0];
    return;
  }
  SoloGround ground(view.body);
  player.begin(&plan, rules.from_step);
  const double began = view.now;
  double dead_since = -1, told = view.now, traced = -1;
  save();
  if (saves.empty()) {
    out.why_not = fault("the level can not be saved as he enters it");
    return;
  }
  while (true) {
    const SoloEnd end = host.end(host.ctx);
    if (end == SoloEnd::out) {
      out.out = true;
      break;
    }
    const bool died = view.me.dead;
    if (died && dead_since < 0) {
      dead_since = view.now;
      note_death();
    }
    if (end == SoloEnd::lost ||
        (died && view.now - dead_since >= static_cast<double>(rules.dead_s))) {
      if (!died) note_death();
      if (out.loads >= rules.loads) {
        out.why_not = "died more often than is allowed";
        break;
      }
      after_death();
      if (!load()) {
        out.why_not = fault("a saved game does not load");
        break;
      }
      dead_since = -1;
      continue;
    }
    const SoloKeys keys = player.turn(view, ground, tick);
    const size_t step = std::min(player.step(), spent.size() - 1);
    if (player.got() > most_got) {
      most_got = player.got();
      spent[step] = 0;
    }
    spent[step] += tick;
    if (spent[step] > rules.step_s) {
      if (!unstick()) {
        out.why_not = "stuck: " + player.words(view);
        break;
      }
      if (!load()) {
        out.why_not = fault("a saved game does not load");
        break;
      }
      continue;
    }
    const bool quiet = view.now - player.foe_seen() > static_cast<double>(rules.quiet);
    // Whoever a step was about is worth a save, though others are still at him.
    const size_t at_step = player.step();
    const bool won =
        at_step > saves.back().player.step() && plan.steps[at_step - 1].what == SoloDo::slay;
    const bool time = quiet && view.now - saved_at >= static_cast<double>(rules.saves_every);
    const bool well = view.me.health >= view.me.most_health * rules.well;
    if (!died && (won || (time && well)) && view.me.ground && !view.me.held &&
        view.me.on == kSoloNobody && !view.doomed &&
        player.dived(view.now) < view.body.air_s * rules.dived &&
        view.me.health >= view.me.most_health * kWonAt)
      save(!well);
    if (!host.play(host.ctx, keys, rules.msec) || !host.look(host.ctx, view)) {
      out.why_not = fault("the level stopped");
      break;
    }
    out.played_s += tick;
    out.trail_hash = fold(out.trail_hash, view.me.at);
    if (rules.trail && (view.now < traced || view.now - traced >= rules.trail_every)) {
      out.trail.push_back(view.me.at);
      traced = view.now;
    }
    if (rules.say != nullptr && (view.now < told || view.now - told >= 1)) {
      char at[24];
      std::snprintf(at, sizeof at, "%7.1f ", view.now - began);
      say(at + player.words(view));
      told = view.now;
    }
    if (out.played_s > rules.played_s) {
      out.why_not = "played longer than is allowed, at " + player.words(view);
      break;
    }
  }
  out.steps = std::min(player.step(), plan.steps.size());
  out.level_s = static_cast<float>(view.now - began);
  out.health = view.me.health;
  out.ways = ground.asked;
  out.places = ground.memory.known();
  std::ranges::stable_sort(out.deaths, std::ranges::greater{}, &SoloDeaths::times);
}

}  // namespace

SoloReport solo_run(const SoloHost& host, const SoloPlan& plan, const SoloRules& rules,
                    const SoloHabits& habits) {
  Run r{host, plan, rules, {}, SoloPlayer(habits), {}, {}, {}, false, rules.from_step, 0, 0, 0, {}};
  r.spent.assign(plan.steps.size() + 1, 0);
  r.out.of = plan.steps.size();
  r.play();
  return std::move(r.out);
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
