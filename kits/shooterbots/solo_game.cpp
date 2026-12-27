// The solo player's beats, saves and returns under the engine's level run (solo_game.hpp).
//
// voice: agent (a run's report is read by who works on the level; docs/architecture.md § Player
// text).
//
// ge:summary The solo player's level game: a beat, how he stands, the saves he refuses, won fights
// ge:keywords solo level_game beat standing go_back undoing killers won-fight slain reach
// ge:skill shooterbots labs
// ge:test tests/shooterbots_solo_run_test.cpp
#include "shooterbots/solo_game.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <utility>

#include "core/num_text.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kBreath = 0.35f;     // spent more of his breath than that: not safe
constexpr float kOnePlace = 96;      // deaths so near each other are in one place, units
constexpr int kByLevel = 2;          // such deaths from one save, and it is refused
constexpr int kWonTries = 2;         // returns to a won fight before it is fought again
constexpr float kWonAt = 0.1f;       // of his health: enough to keep a fight that is won
constexpr double kNoFoe = 4;         // s with no foe seen, and it was none that killed him
constexpr double kTraceEvery = 0.2;  // s

std::array<double, 3> point(Vec3f p) {
  return {static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z)};
}

}  // namespace

ge::play::LevelRules solo_rules(double goal_s, double most_s) {
  ge::play::LevelRules r;
  r.saves.quiet_s = 1.2;
  r.saves.every_s = 12;
  r.saves.low = r.saves.hurt = 0.3;
  r.saves.tries = 3;
  r.saves.back = 1;
  r.saves.harder_every = 4;
  r.saves.most = 128;
  r.wait_s = 0;
  r.goal_s = r.goal_played_s = goal_s;
  r.most_s = most_s;
  r.most_returns = 300;
  return r;
}

SoloLevelGame::SoloLevelGame(const SoloHost& host, const SoloPlan& plan,
                             const SoloGameOptions& options)
    : host_(host),
      plan_(plan),
      options_(options),
      tick_(static_cast<float>(options.msec) * 0.001f),
      player_(options.habits) {
  if (!host_.look(host_.ctx, view_)) {
    fault_ = failed("the level can not be seen");
    return;
  }
  if (const auto lacks = solo_plan_lacks(plan, view_.things); !lacks.empty())
    fault_ = "the level has nothing called what the plan says at " + lacks[0];
  ground_ = std::make_unique<SoloGround>(view_.body);
  player_.begin(&plan_);
  began_ = told_ = view_.now;
}

bool SoloLevelGame::start_at(const ge::play::LevelStart& start, std::string& error) {
  if (!fault_.empty()) {
    error = fault_;
    return false;
  }
  if (start.goal < 0 || static_cast<size_t>(start.goal) > plan_.steps.size()) {
    error = "the plan has no step " + std::to_string(start.goal) + ": it has " +
            std::to_string(plan_.steps.size());
    return false;
  }
  if (start.at != point(view_.me.at)) {
    if (host_.place == nullptr) {
      error = "this game can not put him anywhere: begin where he stands";
      return false;
    }
    const Vec3f at{static_cast<float>(start.at[0]), static_cast<float>(start.at[1]),
                   static_cast<float>(start.at[2])};
    if (!host_.place(host_.ctx, at) || !host_.look(host_.ctx, view_)) {
      error = failed("he can not be put there");
      return false;
    }
  }
  player_.begin(&plan_, static_cast<size_t>(start.goal));
  return true;
}

ge::play::LevelStart SoloLevelGame::here(int goal) const { return {goal, point(view_.me.at)}; }

void SoloLevelGame::beat() {
  if (!fault_.empty()) return;
  const SoloKeys keys = view_.now < wait_until_ ? SoloKeys{} : player_.turn(view_, *ground_, tick_);
  if (!host_.play(host_.ctx, keys, options_.msec) || !host_.look(host_.ctx, view_)) {
    fault_ = failed("the level stopped");
    return;
  }
  if (view_.now >= traced_ + kTraceEvery) {
    way_.push_back(view_.me.at);
    traced_ = view_.now;
  }
  if (over())
    died();
  else
    keep_won_fight();
  if (options_.say != nullptr && view_.now >= told_ + 1) {
    say(core::num::to_fixed(view_.now - began_, 1) + " " + player_.words(view_));
    told_ = view_.now;
  }
}

bool SoloLevelGame::safe() const {
  return view_.me.ground && !view_.me.held && view_.me.on == kSoloNobody && !view_.doomed &&
         player_.dived(view_.now) < view_.body.air_s * kBreath;
}

ge::play::Standing SoloLevelGame::standing() const {
  ge::play::Standing s;
  const SoloEnd end = host_.end(host_.ctx);
  s.level_s = view_.now - began_;
  s.alive = !view_.me.dead;
  s.left = end == SoloEnd::out;
  s.lost = end == SoloEnd::lost;
  s.threatened = view_.now - player_.foe_seen() < static_cast<double>(tick_) * 1.5;
  s.safe = safe();
  s.health = static_cast<double>(view_.me.health / view_.me.most_health);
  s.goal = static_cast<int>(player_.step());
  s.goals = static_cast<int>(plan_.steps.size());
  s.progress = static_cast<double>(player_.got());
  s.at = point(view_.me.at);
  s.fault = fault_;
  return s;
}

void SoloLevelGame::trail(ge::play::Trail& trail) const {
  for (int k = 0; k < 3; k++) trail.add(view_.me.at[k]);
}

std::shared_ptr<SoloLevelGame::State> SoloLevelGame::kept_now() const {
  auto s = std::make_shared<State>();
  if (!host_.save(host_.ctx, s->game)) return nullptr;
  s->player = player_;
  s->way = way_.size();
  s->since->step = player_.step();
  return s;
}

std::shared_ptr<const ge::play::Kept> SoloLevelGame::keep() const {
  auto s = kept_now();
  if (s == nullptr) return nullptr;
  s->since->first = newest_ == nullptr;
  newest_ = s->since;
  return s;
}

// The run may not save now: he is hurt, or others are at him. The one the step was about is dead.
void SoloLevelGame::keep_won_fight() {
  const size_t step = player_.step();
  if (newest_ == nullptr || step == 0 || plan_.steps[step - 1].what != SoloDo::slay) return;
  if (step <= newest_->step || (newest_->won != nullptr && newest_->won->since->step >= step))
    return;
  if (!safe() || view_.me.health < view_.me.most_health * kWonAt) return;
  if (auto s = kept_now(); s != nullptr) {
    newest_->won = std::move(s);
    won_fights_++;
  }
}

bool SoloLevelGame::go_back(const ge::play::Kept& kept, double wait_s) {
  const auto* s = static_cast<const State*>(&kept);
  Since& since = *s->since;
  if (!over() && !stuck_) {
    stuck_ = true;
    say("stuck: " + player_.words(view_));
    if (!player_.way().found) learn(true);
  }
  std::shared_ptr<const State> won;  // the last fight won since, of those not lost too often after
  for (auto w = stuck_ ? nullptr : since.won; w != nullptr; w = w->since->won)
    if (w->since->gone_back < kWonTries) won = w;
  if (won != nullptr) {
    s = won.get();
    s->since->gone_back++;
    s->since->won = nullptr;
  } else {
    since.won = nullptr;
    // What the level does it does again: luck is for fights.
    if (!since.first && (since.deaths >= kByLevel || (stuck_ && since.stuck))) return false;
    if (stuck_) since.stuck = true;
  }
  stuck_ = false;
  newest_ = s->since;
  if (!host_.load(host_.ctx, s->game) || !host_.look(host_.ctx, view_)) return false;
  player_ = s->player;
  way_.resize(s->way);
  player_.begin_again(view_.now, ++returns_);
  player_.heed(view_.now, undoings_);
  wait_until_ = view_.now + wait_s;
  traced_ = told_ = view_.now;
  return true;
}

std::string SoloLevelGame::goal_name(int goal) const {
  if (goal < 0 || static_cast<size_t>(goal) >= plan_.steps.size()) return {};
  const SoloStep& s = plan_.steps[static_cast<size_t>(goal)];
  return std::string(solo_do_name(s.what)) + (s.who.empty() ? "" : " " + s.who);
}

ge::play::Reach SoloLevelGame::reach() const {
  static constexpr const char* kStates[] = {"ready", "going", "done", "off", "gone"};
  static constexpr const char* kWorks[] = {"", " by touch", " by hand", " by a shot"};
  ge::play::Reach out;
  SoloGround ground(view_.body);
  for (const SoloReached& r : solo_reach(view_, ground)) {
    const SoloThing* t = view_.find(r.thing);
    if (t == nullptr) continue;
    ge::play::ReachPlace p;
    p.name = r.what;
    p.kind = std::string(kStates[static_cast<size_t>(t->state)]) +
             kWorks[static_cast<size_t>(t->work)] +
             (t->needs.empty() ? "" : ", needs " + std::string(t->needs));
    p.opens = t->target;
    p.at = point(t->middle());
    if (r.found) p.way_s = static_cast<double>(r.seconds);
    p.shut_by = r.shut_by;
    out.places.push_back(std::move(p));
  }
  return out;
}

std::vector<SoloKillers> SoloLevelGame::killers() const {
  std::vector<SoloKillers> out = killers_;
  std::ranges::stable_sort(out, std::ranges::greater{}, &SoloKillers::times);
  return out;
}

std::string SoloLevelGame::failed(const char* what) const {
  const std::string more = host_.fault != nullptr ? host_.fault(host_.ctx) : std::string();
  return std::string(what) + (more.empty() ? "" : ": " + more);
}

void SoloLevelGame::say(const std::string& line) const {
  if (options_.say != nullptr) options_.say(options_.say_ctx, line);
}

void SoloLevelGame::died() {
  say("died: " + player_.words(view_));
  if (view_.me.water || view_.now - player_.foe_seen() > kNoFoe) {
    learn(false);
    if (newest_ != nullptr) newest_->deaths++;
  }
  const SoloThing* foe = view_.find(player_.foe());
  const std::string by = foe != nullptr ? std::string(foe->sort) : "nobody in sight";
  const int goal = static_cast<int>(player_.step());
  for (SoloKillers& k : killers_) {
    if (k.goal != goal || k.by != by || length(k.at - view_.me.at) > kOnePlace) continue;
    k.times++;
    return;
  }
  killers_.push_back({goal, view_.me.at, by, 1});
}

// What the level itself did to him, for his next tries. Being cut off is enough once: it took him
// all the time there is.
void SoloLevelGame::learn(bool cut_off) {
  solo_mind::Undoing now = player_.undoing(view_, cut_off);
  now.times = cut_off ? 2 : 1;
  for (solo_mind::Undoing& u : undoings_) {
    if (u.leap != now.leap || u.cut_off != now.cut_off || length(u.at - now.at) > kOnePlace / 2)
      continue;
    u.times += now.times;
    u.worked = now.worked;
    u.fetched = now.fetched;
    return;
  }
  undoings_.push_back(now);
}

}  // namespace ge::shooterbots
