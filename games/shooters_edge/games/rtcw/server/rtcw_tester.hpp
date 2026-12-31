// THE TESTER: a campaign's level handed to the shared campaign player
// (kits/shooterbots/solo_run.hpp), who plays it from its start to its exit in the player's own
// slot, by commands alone. Who he is, where he goes and whom he fights is the shared player's; here
// is what only this game knows.
//
// - **The level** as he sees it: its geometry (rtcw_tester_way.hpp), what is in it
//   (rtcw_tester_things.hpp), his guns (rtcw_tester_guns.hpp) and his own state.
// - **His keys** become this game's command (rtcw_tester_keys.cpp). A run's shares become a run's
//   or a sprint's; a jump waits till the last one is 850 ms behind him; he hops standing and stoops
//   in the air; he rises for a breath, and steps out of a door's swing, a rocket's path and what
//   hurts now and then. From far off he kneels and shoots only once his aim has settled.
// - **Scenes** hold him: he watches a moment, as what a scene sets up is done by then, and asks for
//   its end till the level lets him go.
// - **Saves** are the game's own (rtcw_save.hpp). Loading starts the level anew, which only whoever
//   read its files can do: `starts`.
//
// The steps of each level's play are text (rtcw_tester_plans.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign as a host for the shared campaign player
// ge:keywords rtcw tester solo_host campaign bot playthrough scene save load keys command
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooterbots/solo_run.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_guns.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_things.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_way.hpp"

namespace shooters_edge::server {

inline constexpr int kRtcwTesterStepMs = 50;  // a command of his

// The runner's rules and the player's habits in this game: what its men, guns and doors ask for.
sb::SoloRules rtcw_tester_rules();
sb::SoloHabits rtcw_tester_habits();

class RtcwTester {
 public:
  // The level as its files start it, nobody in it; null and `error` when it does not start.
  using Starts = std::function<std::unique_ptr<RtcwGameRules>(std::string& error)>;

  // `rules`: the level under way, the player of slot 0 in it.
  RtcwTester(std::unique_ptr<RtcwGameRules> rules, Starts starts);
  RtcwTester(const RtcwTester&) = delete;
  RtcwTester& operator=(const RtcwTester&) = delete;

  // How long the scene of that name runs, in milliseconds; unset, half a minute.
  std::function<int32_t(std::string_view)> scene_ms;
  // Whether nothing hurts him: to write a level's steps by.
  bool hale = false;
  // Whether nobody sees or hears him, and he fights nobody: for a level that one alarm or one dead
  // guard loses, as he cannot sneak.
  bool unseen = false;

  // Goes on with the level until the player's turn comes and it can be saved: at the start he waits
  // for his cast.
  void settle();
  // What the shared runner plays through. It points at this tester.
  sb::SoloHost host();

  [[nodiscard]] RtcwGameRules& rules() { return *rules_; }
  [[nodiscard]] const RtcwGameRules& rules() const { return *rules_; }

  // The host's parts, for a test that goes a step at a time.
  void look(sb::SoloView& out);
  void play(const sb::SoloKeys& keys, int msec);
  bool save(std::vector<uint8_t>& out);
  bool load(const std::vector<uint8_t>& from);
  [[nodiscard]] sb::SoloEnd end() const;

 private:
  void scenes();
  ge::classic::RtcwCommand command(const sb::SoloKeys& keys);
  void walks(const sb::SoloKeys& keys, ge::classic::RtcwCommand& cmd);
  void waits_or_shies(sh::Vec3f& dir, ge::classic::RtcwCommand& cmd);
  [[nodiscard]] bool fires(const sb::SoloKeys& keys) const;
  void read_self(sb::SoloSelf& me);

  std::unique_ptr<RtcwGameRules> rules_;
  Starts starts_;
  RtcwWayLevel level_;
  RtcwTesterMemory memory_;
  std::vector<sb::SoloThing> things_;
  std::vector<sb::SoloGun> guns_;
  RtcwTesterFoe foe_;
  std::string fault_;
  sh::Vec3f view_;          // where he looks, pitch and yaw
  int32_t chosen_ = 0;      // the gun for what is before him
  int32_t scene_ends_ = 0;  // level ms
  int32_t watched_ = 0;     // since when he has watched a scene, and when he asks for its end anew
  int32_t cut_again_ = 0;
  int32_t breathed_ = 0,
          hovers_ = 0;        // when he last had air; since when he holds still under water
  int32_t hung_ = 0;          // when he last had a floor under him, or a way to go
  int32_t pushed_ = 0;        // when he last got anywhere, or had no wish to
  sh::Vec3f pushed_at_;       // where that was
  int32_t met_ = 0;           // when he last knew of one to fight
  int32_t health_ = 0;        // his health a moment ago
  int32_t hosed_ = -1000;     // when a big gun last hit him
  int32_t cools_ = 0;         // until then the big gun, run hot, is put away
  uint32_t loads_ = 0;        // how often he has gone back to a save
  int32_t saved_ = 0;         // when he last saved, or went on from there
  int32_t won_ = 0;           // when the giant he fought last fell
  int32_t holds_since_ = -1;  // he waits before what hurts now and then
  struct Hurt {
    int32_t entity = 0, at = 0;  // last seen on, level ms
    bool goes_off = false;
  };
  std::vector<Hurt> hurts_;
};

}  // namespace shooters_edge::server
