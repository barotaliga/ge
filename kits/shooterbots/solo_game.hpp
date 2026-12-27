// THE SOLO PLAYER AS A GAME OF THE ENGINE'S LEVEL RUN (engine/play/level_run.hpp): any `SoloHost`
// (solo_run.hpp: a game's rules, read and driven) with the bot of solo_player.hpp in it, handed in
// as one `LevelGame`. The engine keeps the saves, counts the deaths and the time at a goal, and
// hashes the trail; what is here is what only the bot knows:
//
// - a goal is a step of the plan, and he gets on when he sets a thing going or takes one;
// - a moment is safe on firm ground that does not carry him, with breath to spare, in no scene, and
//   while the level is not as good as lost;
// - set back, he is the player he was then, but told of what the level itself has cost him since
//   (`SoloPlayer::heed`), and he fights a little otherwise each time (`begin_again`), with a wait
//   of his own that is never the same twice, so the rules ask for none (`wait_s` 0);
// - luck is for fights: what the level does, it does again. A save after which it has killed him
//   twice with no foe about, or after which he was stuck before, he will not go back to (`go_back`
//   is false), and the run takes the one before it. The first save is never refused;
// - A FIGHT THAT IS WON STAYS WON. The run saves when all is quiet and he is well, and the one a
//   `slay` step was about often falls with his friends still there and hardly any health left. That
//   moment is kept beside the save before it: going back to that save, he goes back to the won
//   fight instead, twice, before the fight is his to fight again.
//
// BEGUN PART WAY IN (`start_at`): at any step of the plan, where he stands or, when the host can
// place him (`SoloHost::place`), anywhere.
//
// `solo_rules` are the numbers the classic campaigns are played with.
//
// ge:summary The solo player over any game's host as the engine's LevelGame, and the rules' numbers
// ge:keywords solo level_game level_run campaign-play saves deaths killed-by trail reach plan
// ge:keywords solo_level_game solo_rules solo_killers solo_game_options start_at part-way slain
// ge:keywords command-length
// ge:skill shooterbots labs
// ge:test tests/shooterbots_solo_run_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "play/level_run.hpp"
#include "shooterbots/solo_player.hpp"
#include "shooterbots/solo_run.hpp"

namespace ge::shooterbots {

// The numbers the campaigns are played with. `goal_s`: at one goal with nothing new set going, on
// the level's own clock, and as much again of what is played there, every return counted. `most_s`:
// of the level's own seconds.
ge::play::LevelRules solo_rules(double goal_s = 400, double most_s = 3600);

// Who or what killed him in one place at one step.
struct SoloKillers {
  int goal = 0;
  Vec3f at;
  std::string by;  // the class of the foe he was at, or "nobody in sight"
  int times = 0;
};

struct SoloGameOptions {
  int msec = 14;  // a command's length: the game's own frame
  SoloHabits habits;
  // Told what he does, a line a second, and at every turn of events (may be null).
  void (*say)(void* ctx, const std::string& line) = nullptr;
  void* say_ctx = nullptr;
};

class SoloLevelGame final : public ge::play::LevelGame {
 public:
  // `host` and `plan` outlive it.
  SoloLevelGame(const SoloHost& host, const SoloPlan& plan, const SoloGameOptions& options = {});

  void beat() override;
  ge::play::Standing standing() const override;
  void trail(ge::play::Trail& trail) const override;
  std::shared_ptr<const ge::play::Kept> keep() const override;
  bool go_back(const ge::play::Kept& kept, double wait_s) override;
  std::string goal_name(int goal) const override;
  bool start_at(const ge::play::LevelStart& start, std::string& error) override;
  ge::play::Reach reach() const override;

  // Where he stands now, as `start_at` takes it: a run begun at another step in the same place.
  ge::play::LevelStart here(int goal) const;
  // The way he got through by, a place each fifth of a second: a return takes back what it undid.
  const std::vector<Vec3f>& way() const { return way_; }
  std::vector<SoloKillers> killers() const;       // the most first
  int won_fights() const { return won_fights_; }  // kept beside the run's own saves
  const SoloView& view() const { return view_; }
  const SoloPlayer& player() const { return player_; }

 private:
  struct State;
  // What going on from a save has come to, and the fight won since.
  struct Since {
    int deaths = 0;      // by the level itself and no foe
    int gone_back = 0;   // to it, when it is a won fight
    size_t step = 0;     // the step he was at
    bool stuck = false;  // before
    bool first = false;  // never refused
    std::shared_ptr<const State> won;
  };
  struct State : ge::play::Kept {
    std::shared_ptr<Since> since = std::make_shared<Since>();
    std::vector<uint8_t> game;
    SoloPlayer player;
    size_t way = 0;
  };

  bool over() const { return view_.me.dead || host_.end(host_.ctx) == SoloEnd::lost; }
  bool safe() const;
  std::string failed(const char* what) const;
  void say(const std::string& line) const;
  std::shared_ptr<State> kept_now() const;
  void keep_won_fight();
  void died();
  void learn(bool cut_off);

  const SoloHost& host_;
  const SoloPlan& plan_;
  SoloGameOptions options_;
  float tick_ = 0;  // a command's length, s
  SoloPlayer player_;
  std::unique_ptr<SoloGround> ground_;  // what he knows of the ground outlives every return
  SoloView view_;
  std::vector<solo_mind::Undoing> undoings_;
  std::vector<SoloKillers> killers_;
  std::vector<Vec3f> way_;
  std::string fault_;
  mutable std::shared_ptr<Since> newest_;  // of the save he goes on from
  bool stuck_ = false;
  int won_fights_ = 0;
  uint32_t returns_ = 0;
  double began_ = 0, told_ = 0, traced_ = -1, wait_until_ = -1;
};

}  // namespace ge::shooterbots
