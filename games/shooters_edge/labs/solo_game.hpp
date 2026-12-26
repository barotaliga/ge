// THE SOLO PLAYER AS A GAME OF THE ENGINE'S LEVEL RUN (engine/play/level_run.hpp), for the labs
// that play a classic game's own campaign: any `SoloHost` (a game's rules, read and driven) with
// the bot of kits/shooterbots in it, handed in as one `LevelGame`. The engine keeps the saves,
// counts the deaths and the time at a goal, and hashes the trail; what is here is what only the bot
// knows:
//
// - a goal is a step of the plan, and he gets on when he sets a thing going or takes one;
// - a moment is safe on firm ground that does not carry him, with breath to spare, in no scene, and
//   while the level is not as good as lost;
// - set back, he is the player he was then, but told of what the level itself has cost him since
//   (`SoloPlayer::heed`), and he fights a little otherwise each time (`begin_again`), with a wait
//   of his own that is never the same twice, so the rules ask for none (`wait_s` 0);
// - luck is for fights: what the level does, it does again. A save after which it has killed him
//   twice with no foe about, or after which he was stuck before, he will not go back to (`go_back`
//   is false), and the run takes the one before it. The first save is never refused.
//
// `solo_rules` are the numbers the classic campaigns are played with.
//
// Header-only, beside the labs (a lab's helper never goes into a library: the labs skill).
//
// ge:summary The solo player over any game's host as the engine's LevelGame, and the rules' numbers
// ge:keywords solo level_game level_run campaign-play saves deaths killed-by trail reach plan
// ge:keywords solo_level_game solo_rules solo_trail solo_killers
// ge:skill shooterbots labs
// ge:test tests/shooters_edge_solo_game_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "play/level_run.hpp"
#include "shooterbots/solo_player.hpp"
#include "shooterbots/solo_run.hpp"

namespace shooters_edge::labs {

namespace sb = ge::shooterbots;

// The numbers the campaigns are played with. `goal_s` and `most_s`: the level's own seconds.
inline ge::play::LevelRules solo_rules(double goal_s = 400, double most_s = 3600) {
  ge::play::LevelRules r;
  r.saves.quiet_s = 1.2;
  r.saves.every_s = 12;
  r.saves.low = r.saves.hurt = 0.3;
  r.saves.tries = 3;
  r.saves.back = 1;
  r.saves.harder_every = 4;
  r.saves.most = 128;
  r.wait_s = 0;
  r.goal_s = goal_s;
  r.most_s = most_s;
  r.most_returns = 300;
  return r;
}

// Who or what killed him in one place at one step.
struct SoloKillers {
  int goal = 0;
  sb::Vec3f at;
  std::string by;  // the class of the foe he was at, or "nobody in sight"
  int times = 0;
};

class SoloLevelGame final : public ge::play::LevelGame {
 public:
  using Say = void (*)(const std::string& line);

  // `host` and `plan` outlive it. `say` (may be null): what he does, a line a second.
  SoloLevelGame(const sb::SoloHost& host, const sb::SoloPlan& plan, Say say = nullptr,
                const sb::SoloHabits& habits = {})
      : host_(host), plan_(plan), say_(say), player_(habits) {
    if (!host_.look(host_.ctx, view_)) {
      fault_ = failed("the level can not be seen");
      return;
    }
    if (const auto lacks = sb::solo_plan_lacks(plan, view_.things); !lacks.empty())
      fault_ = "the level has nothing called what the plan says at " + lacks[0];
    ground_ = std::make_unique<sb::SoloGround>(view_.body);
    player_.begin(&plan_);
    began_ = told_ = view_.now;
  }

  void beat() override {
    if (!fault_.empty()) return;
    const sb::SoloKeys keys =
        view_.now < wait_until_ ? sb::SoloKeys{} : player_.turn(view_, *ground_, kTick);
    if (!host_.play(host_.ctx, keys, kMsec) || !host_.look(host_.ctx, view_)) {
      fault_ = failed("the level stopped");
      return;
    }
    if (view_.now >= traced_ + kTraceEvery) {
      way_.push_back(view_.me.at);
      traced_ = view_.now;
    }
    if (over()) died();
    if (say_ != nullptr && view_.now >= told_ + 1) {
      say_(ge::core::num::to_fixed(view_.now - began_, 1) + " " + player_.words(view_));
      told_ = view_.now;
    }
  }

  ge::play::Standing standing() const override {
    ge::play::Standing s;
    const sb::SoloEnd end = host_.end(host_.ctx);
    s.level_s = view_.now - began_;
    s.alive = !view_.me.dead;
    s.left = end == sb::SoloEnd::out;
    s.lost = end == sb::SoloEnd::lost;
    s.threatened = view_.now - player_.foe_seen() < static_cast<double>(kTick) * 1.5;
    s.safe = view_.me.ground && !view_.me.held && view_.me.on == sb::kSoloNobody && !view_.doomed &&
             player_.dived(view_.now) < view_.body.air_s * kBreath;
    s.health = static_cast<double>(view_.me.health / view_.me.most_health);
    s.goal = static_cast<int>(player_.step());
    s.goals = static_cast<int>(plan_.steps.size());
    s.progress = static_cast<double>(player_.got());
    s.at = point(view_.me.at);
    s.fault = fault_;
    return s;
  }

  void trail(ge::play::Trail& trail) const override {
    for (int k = 0; k < 3; k++) trail.add(view_.me.at[k]);
  }

  std::shared_ptr<const ge::play::Kept> keep() const override {
    auto s = std::make_shared<State>();
    if (!host_.save(host_.ctx, s->game)) return nullptr;
    s->player = player_;
    s->way = way_.size();
    if (newest_ == nullptr) s->cost->first = true;
    newest_ = s->cost;
    return s;
  }

  bool go_back(const ge::play::Kept& kept, double wait_s) override {
    const auto& s = static_cast<const State&>(kept);
    if (!over() && !stuck_) {
      stuck_ = true;
      if (say_ != nullptr) say_("stuck: " + player_.words(view_));
      if (!player_.way().found) learn(true);
    }
    // What the level does it does again: luck is for fights.
    if (!s.cost->first && (s.cost->deaths >= kByLevel || (stuck_ && s.cost->stuck))) return false;
    if (stuck_) s.cost->stuck = true;
    stuck_ = false;
    newest_ = s.cost;
    if (!host_.load(host_.ctx, s.game) || !host_.look(host_.ctx, view_)) return false;
    player_ = s.player;
    way_.resize(s.way);
    player_.begin_again(view_.now, ++returns_);
    player_.heed(view_.now, undoings_);
    wait_until_ = view_.now + wait_s;
    traced_ = told_ = view_.now;
    return true;
  }

  std::string goal_name(int goal) const override {
    if (goal < 0 || static_cast<size_t>(goal) >= plan_.steps.size()) return {};
    const sb::SoloStep& s = plan_.steps[static_cast<size_t>(goal)];
    return std::string(sb::solo_do_name(s.what)) + (s.who.empty() ? "" : " " + s.who);
  }

  ge::play::Reach reach() const override {
    static constexpr const char* kStates[] = {"ready", "going", "done", "off", "gone"};
    static constexpr const char* kWorks[] = {"", " by touch", " by hand", " by a shot"};
    ge::play::Reach out;
    sb::SoloGround ground(view_.body);
    for (const sb::SoloReached& r : sb::solo_reach(view_, ground)) {
      const sb::SoloThing* t = view_.find(r.thing);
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

  // The way he got through by, a place each fifth of a second: a return takes back what it undid.
  const std::vector<sb::Vec3f>& way() const { return way_; }
  // The most first.
  std::vector<SoloKillers> killers() const {
    std::vector<SoloKillers> out = killers_;
    std::ranges::stable_sort(out, std::ranges::greater{}, &SoloKillers::times);
    return out;
  }
  const sb::SoloView& view() const { return view_; }

 private:
  static constexpr int kMsec = 14;
  static constexpr float kTick = static_cast<float>(kMsec) * 0.001f;
  static constexpr float kBreath = 0.35f;     // spent more of his breath than that: not safe
  static constexpr float kOnePlace = 96;      // deaths so near each other are in one place, units
  static constexpr int kByLevel = 2;          // such deaths from one save, and it is refused
  static constexpr double kNoFoe = 4;         // s with no foe seen, and it was none that killed him
  static constexpr double kTraceEvery = 0.2;  // s

  // What going on from a save has come to. The first is never refused.
  struct Cost {
    int deaths = 0;  // by the level itself and no foe
    bool stuck = false, first = false;
  };
  struct State : ge::play::Kept {
    std::shared_ptr<Cost> cost = std::make_shared<Cost>();
    std::vector<uint8_t> game;
    sb::SoloPlayer player;
    size_t way = 0;
  };

  static std::array<double, 3> point(sb::Vec3f p) {
    return {static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z)};
  }
  std::string failed(const char* what) const {
    const std::string more = host_.fault != nullptr ? host_.fault(host_.ctx) : std::string();
    return std::string(what) + (more.empty() ? "" : ": " + more);
  }
  bool over() const { return view_.me.dead || host_.end(host_.ctx) == sb::SoloEnd::lost; }

  void died() {
    if (say_ != nullptr) say_("died: " + player_.words(view_));
    if (view_.me.water || view_.now - player_.foe_seen() > kNoFoe) {
      learn(false);
      newest_->deaths++;
    }
    const sb::SoloThing* foe = view_.find(player_.foe());
    const std::string by = foe != nullptr ? std::string(foe->sort) : "nobody in sight";
    const int goal = static_cast<int>(player_.step());
    for (SoloKillers& k : killers_) {
      if (k.goal != goal || k.by != by || ge::shooter::length(k.at - view_.me.at) > kOnePlace)
        continue;
      k.times++;
      return;
    }
    killers_.push_back({goal, view_.me.at, by, 1});
  }

  // What the level itself did to him, for his next tries. Being cut off is enough once: it took him
  // all the time there is.
  void learn(bool cut_off) {
    sb::solo_mind::Undoing now = player_.undoing(view_, cut_off);
    now.times = cut_off ? 2 : 1;
    for (sb::solo_mind::Undoing& u : undoings_) {
      if (u.leap != now.leap || u.cut_off != now.cut_off ||
          ge::shooter::length(u.at - now.at) > kOnePlace / 2)
        continue;
      u.times += now.times;
      u.worked = now.worked;
      u.fetched = now.fetched;
      return;
    }
    undoings_.push_back(now);
  }

  const sb::SoloHost& host_;
  const sb::SoloPlan& plan_;
  Say say_ = nullptr;
  sb::SoloPlayer player_;
  std::unique_ptr<sb::SoloGround> ground_;  // what he knows of the ground outlives every return
  sb::SoloView view_;
  std::vector<sb::solo_mind::Undoing> undoings_;
  std::vector<SoloKillers> killers_;
  std::vector<sb::Vec3f> way_;
  std::string fault_;
  mutable std::shared_ptr<Cost> newest_;  // of the save he goes on from
  bool stuck_ = false;
  uint32_t returns_ = 0;
  double began_ = 0, told_ = 0, traced_ = -1, wait_until_ = -1;
};

}  // namespace shooters_edge::labs
