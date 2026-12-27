// WHAT HAPPENED IN A MATCH: the moments worth jumping to, the players whose eyes it can be watched
// through, each side's score over time and who held a power when. A game feeds a match as it reads
// one, frame by frame, and gets the story; a page lists it and match_timeline.hpp draws it.
//
//   PowerRuns powers;                      // each frame: what each player holds
//   powers.holds(slot, "quad", now);       //   nullptr for nothing
//   LeadWatch lead;                        // as often as the scores are looked at
//   lead.look(sides, now);                 //   plain names and scores
//   powers.finish();
//   lead.finish(story);                    // the sides, and a moment each time the lead changed
//   tell_powers(powers.runs, kills, side_of, name_of, story);  // the bars, and the runs' moments
//   settle_moments(story);                 // the best kept, in time order
//
// - A POWER RUN is a power held from taking it to losing it; out of a recording's sight for a
//   moment is no loss. One with `kRunKills` kills or more is a moment ("quad, 5 kills").
// - A LEAD CHANGE is the side in front passed by another that is still in front `kLeadHeldS`
//   later, so a lead swapped back and forth over one kill is one change at most.
//
// ge:summary A match's moments, players, scores over time and power runs; lead changes found
// ge:keywords match-story moments highlights lead-change power-run quad score-over-time players
// ge:keywords eyes watch-from takes-the-lead story
// ge:skill shooter replay
// ge:test tests/shooter_match_story_test.cpp
#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ge::shooter {

inline constexpr double kLeadHeldS = 10;  // a new lead held this long is a change, s
inline constexpr int kRunKills = 2;       // a power run's kills, at least
inline constexpr int kMostMoments = 60;   // the best so many are kept
inline constexpr int kMostSides = 4;      // whose scores are kept

struct StoryMoment {
  double at_s = 0;    // on the match's timeline
  double from_s = 0;  // where watching it begins
  int slot = -1;      // whose moment; -1: nobody's in particular
  double worth = 0;   // the more, the better
  std::string who;    // plain letters; "" nobody
  std::string what;   // "double kill", "quad, 5 kills", "takes the lead 20-19"
};

struct StoryPlayer {
  int slot = 0;
  std::string name, team;  // plain letters
  int score = 0;
};

struct StoryScore {
  double at_s = 0;
  int score = 0;
};
struct StorySide {
  std::string name;                // a team's or, without teams, a player's; plain letters
  std::vector<StoryScore> scores;  // each time it changed
};
struct StoryPower {
  double from_s = 0, to_s = 0;
  int slot = -1;
  int side = -1;     // an index into `sides`; -1 none of them
  std::string what;  // "quad"
};

struct MatchStory {
  enum class State : unsigned char { reading, ready, failed } state = State::reading;
  double length_s = 0;
  std::vector<StoryMoment> moments;  // in time order
  std::vector<StoryPlayer> players;  // the best first; empty: it has one player's eyes alone
  std::vector<StorySide> sides;      // the best first, `kMostSides` at most
  std::vector<StoryPower> powers;    // in time order
};

// Each player's power, from taking it to losing it.
class PowerRuns {
 public:
  struct Run {
    int slot = -1;
    const char* power = nullptr;
    double from_s = 0, to_s = 0;
  };
  void holds(int slot, const char* power, double now);
  void finish();
  std::vector<Run> runs;  // those over

 private:
  std::vector<Run> held_;  // a slot
};

// Each side's score as it changes, and who leads.
class LeadWatch {
 public:
  struct Side {
    std::string name;
    int score = 0;
  };
  void look(std::span<const Side> sides, double now);
  void new_level();  // the scores begin again; the changes found stay
  // The best sides into `out`, and the changes as moments of nobody's slot.
  void finish(MatchStory& out);

 private:
  void take(const std::string& first, int best, int second, double now);
  std::vector<StorySide> sides_;
  std::string leader_;
  std::optional<StoryMoment> waits_;
  std::vector<StoryMoment> changes_;
};

struct StoryKill {
  double at_s = 0;
  int killer = -1, victim = -1;
};

// `out.sides` is filled first (`LeadWatch::finish`).
void tell_powers(std::span<const PowerRuns::Run> runs, std::span<const StoryKill> kills,
                 const std::function<std::string(int slot)>& side_of,
                 const std::function<std::string(int slot)>& name_of, MatchStory& out);

void settle_moments(MatchStory& story);

}  // namespace ge::shooter
