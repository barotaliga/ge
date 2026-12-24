// THE BOT THAT PLAYS A SINGLE-PLAYER LEVEL TO ITS EXIT, in any shooter whose game tells it of its
// level (solo_level.hpp). It finds its ways with no map made for bots (way.hpp), and works out what
// opens what from the level's own links, so that a plan (solo_plan.hpp) holds only what those do
// not say. Each turn it is given how things stand and gives back its keys.
//
// WHAT HE IS AFTER is a list (`aims`): the step first, and after it, each for the sake of the one
// before, what he found he has to do for it. The last is what he goes for. When a search says that
// something shuts him off from it (`way_barred`), he looks for what would open the first such
// thing: the key it asks for; whatever has it for a target, through relays and counters; a foe
// whose death sets it off. That becomes the next aim, and may be shut off in its turn. What he set
// going is given a moment, and then the ways are looked for anew from the step on. Nothing in the
// links: he tries the levers he has not tried, near ones first, then goes for whoever still lives,
// for levels count their dead.
//
// ON THE WAY he takes what he can use, the worse off he is from the further away, and leaves what
// takes too long; opens doors with his hand, shoots what a shot opens, waits for lifts beside and
// not under them, stands still on them. Held up, he does as held_up.hpp says; a place or a leap
// missed twice is left out of his ways for a while. What came to nothing from one place he tries
// from another near by.
//
// FOES: any he has a clear line to. The gun is the one that gives most for that distance; its aim
// allows for the flight of what it throws; and it goes off once his view is close to a point of the
// foe that is in the open. He gives ground to claws and fists, sidesteps over floor he knows,
// reloads between fights, in a long quiet the other guns too, and with little life, nothing to
// shoot or a gun run hot looks for a corner. A foe that takes no harm from him is dropped for a
// time.
//
// He is a plain value: a copy is all of him, so a saved game keeps one beside it and a loaded one
// puts it back. What he learnt of the level's ground is apart (`SoloGround`, solo_mind.hpp) and
// outlives a load.
//
// ge:summary A bot that plays any shooter's single-player level: opens what is shut, heals, fights
// ge:keywords solo player campaign tester bot goals aims what-opens-it key door lever relay counter
// ge:keywords heal reload pickup errand foe lead aim strafe hide lift let-be solo_player solo_aim
// ge:keywords level-links
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ai/why.hpp"
#include "shooterbots/held_up.hpp"
#include "shooterbots/solo_level.hpp"
#include "shooterbots/solo_mind.hpp"
#include "shooterbots/solo_plan.hpp"
#include "shooterbots/way.hpp"

namespace ge::shooterbots {

class SoloPlayer {
 public:
  explicit SoloPlayer(SoloHabits habits = {}) : habits_(habits) {}

  // `plan` must outlive him and his copies.
  void begin(const SoloPlan* plan, size_t step = 0);
  // His keys for the next `seconds`. `why` (may be null) is told what he decides when it changes.
  SoloKeys turn(const SoloView& view, SoloGround& ground, float seconds,
                ge::ai::Why* why = nullptr);
  // After a load, the `turn`th: he waits a little and fights a little otherwise, and never twice
  // alike, so that the same save does not end the same way.
  void begin_again(double now, uint32_t turn);
  // What of the level cost him this game: he is dead with no foe near, or `cut_off`, where he has
  // nothing left to do. `heed` tells him of all of them once an older game is loaded: what did it
  // twice he keeps from for a while where there is another way, and from a leap that cut him off
  // even where there is none, so that he looks about for one.
  [[nodiscard]] solo_mind::Undoing undoing(const SoloView& v, bool cut_off) const;
  void heed(double now, const std::vector<solo_mind::Undoing>& undoings);

  [[nodiscard]] size_t step() const { return step_; }
  [[nodiscard]] const SoloStep* doing() const {
    return plan_ != nullptr && step_ < plan_->steps.size() ? &plan_->steps[step_] : nullptr;
  }
  [[nodiscard]] const std::vector<SoloAim>& aims() const { return aims_; }
  // How far he has got: the things he has set going or taken, each once.
  [[nodiscard]] size_t got() const { return got_.size(); }
  [[nodiscard]] int32_t foe() const { return him_.id; }
  [[nodiscard]] int32_t errand() const { return aside_.thing; }
  [[nodiscard]] double foe_seen() const { return him_.seen; }
  // How long his head has been under water, s.
  [[nodiscard]] float dived(double now) const {
    return dived_ < 0 ? 0 : static_cast<float>(now - dived_);
  }
  [[nodiscard]] const Way& way() const { return legs_.way; }
  // What he is at, for whoever watches: the step, the aims, the foe.
  [[nodiscard]] std::string words(const SoloView& view) const;

 private:
  static constexpr float kNoDepth = -1e9f;
  // One turn: what he is told, the ground he knows, its length in seconds, and his keys.
  struct Now {
    const SoloView& v;
    SoloGround& g;
    float s;
    SoloKeys& keys;
  };

  // solo_player.cpp: the step, the legs.
  void keep_in(SoloView& v, SoloGround& g) const;
  void settle_steps(const SoloView& v);
  [[nodiscard]] bool step_done(const SoloView& v);
  const SoloThing* step_thing(const SoloView& v);
  void next_step(double now);
  void walk(Now& now);
  void struggle(Now& now) const;
  void to_the_dry(Now& now);
  bool ask(Now& now, const SoloAim& aim, float most_s, bool keep);
  void at_the_end(Now& now, const SoloAim& aim);
  bool lifted(Now& now) const;
  bool carried(const SoloView& v);
  bool opens_ahead(Now& now);
  bool stops_for(const SoloThing& t, double now);
  void held_up(Now& now, bool waits);
  void missed(double now, Vec3f at);
  void keep_depth(Now& now);
  void look_at(const SoloView& v, Vec3f at, float near);
  void look(Now& now);
  [[nodiscard]] bool climbs() const;
  [[nodiscard]] std::vector<WayShun> shunned() const;
  [[nodiscard]] WayGoal goal_of(const SoloView& v, const SoloAim& aim) const;
  void wait_beside(Now& now, const SoloThing& lift) const;

  // solo_seek.cpp: what he goes for.
  void settle_aims(Now& now);
  void open_up(Now& now, const WayGoal& goal);
  [[nodiscard]] const SoloThing* opener(const SoloView& v, const SoloThing& shut) const;
  void got_on(int32_t thing);
  bool stray(Now& now);
  void push(const SoloThing& t, const char* why);
  void wake(Now& now, const SoloThing& sleeper);
  [[nodiscard]] bool ask_bars(Now& now, const WayGoal& goal, size_t& looks);
  void pick_prize(Now& now);
  [[nodiscard]] float wants(const SoloView& v, const SoloThing& t) const;
  [[nodiscard]] bool dear(const SoloView& v, const SoloThing& prize) const;
  [[nodiscard]] bool noted(const std::vector<solo_mind::Noted>& list, int32_t thing,
                           double now) const;

  // solo_fight.cpp: foes.
  void pick_foe(const SoloView& v, double passed);
  void fight(Now& now);
  void legs(Now& now, const SoloThing& foe, float far);
  [[nodiscard]] const SoloGun* best_gun(const SoloView& v, float far, bool blast) const;
  void hide(Now& now);
  void load(Now& now);
  void fill_another(Now& now);

  const SoloPlan* plan_ = nullptr;
  size_t step_ = 0, moved_ = 0;  // `moved_`: what of the level had moved when he last looked
  SoloHabits habits_;
  SoloMood mood_ = SoloMood::loud;
  solo_mind::Step at_;
  solo_mind::Foe him_;
  solo_mind::Look eyes_;
  solo_mind::Aside aside_;
  solo_mind::Legs legs_;
  solo_mind::Filling filling_;
  std::vector<solo_mind::Miss> misses_;
  WayFeet feet_;
  HeldUp held_;
  solo_mind::Dry dry_;
  Vec3f away_;  // the way he gives ground
  std::vector<SoloAim> aims_;
  std::vector<int32_t> got_, cut_off_;  // `cut_off_`: no way to them, until he has got more done
  // The last thing he worked on the way to the step's and the last prize he fetched, and when.
  solo_mind::Noted worked_{kSoloNobody, 0}, fetched_{kSoloNobody, 0};
  Vec3f leapt_;  // where his last leap was to
  bool has_leapt_ = false;
  std::vector<int32_t> strays_;  // what he went to with nothing to go by, once for each time
  // Levers tried, foes and prizes let be, and what stands shut with no getting at its opener.
  std::vector<solo_mind::Noted> tried_, left_, walls_;
  // `strayed_`: not before this; `settling_`: until then what he set going has its time;
  // `shut_since_`: no way to the step, and nothing known that opens one.
  double strayed_ = -1, settling_ = -1, shut_since_ = -1, wait_until_ = -1;
  double hid_ = -100;                      // when he last came out of hiding
  double hide_again_ = 0, looked_ = -100;  // and when he last looked round for foes
  double dived_ = -1;                      // his head under since
  float depth_ = kNoDepth;                 // where he keeps himself in the water while he waits
  uint32_t question_ = 0;   // what he has asked of the ground (`SoloGround::question`)
  bool hemmed_in_ = false;  // the last answer was that no leg leads off from where he is
  int detours_ = 0;         // ways round what he can not open, looked for since
  float my_health_ = 0;
  uint32_t salt_ = 0;
  // `stands_`: the foe has his legs. `used_`: the hand's key was down.
  bool started_ = false, stands_ = false, used_ = false;
};

}  // namespace ge::shooterbots
