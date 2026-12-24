// THE SET OF THE `se-team` LAB (se_team_lab.cpp): the A/B a bot change is judged by, every
// variant's match on every seed in parallel and one table of means. Beside the lab, compiled into
// the `labs` executable.
//
// ge:summary The se-team lab's set: variants on seeds in parallel, their means, the A/B table
// ge:keywords lab se-team set seeds variants a-b means parse_seeds parse_flags run_set jobs
// ge:skill bots labs
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "lab/lab.hpp"

namespace shooters_edge::labs::se_team {

using SetFlags = std::vector<std::pair<std::string, std::string>>;

// The row files a set gathers from its matches (each row behind its variant and seed).
inline constexpr const char* kRowFiles[2] = {"deaths.tsv", "shows.tsv"};

struct SetRun {
  std::string variant;
  int seed = 0;
  SetFlags args;
  std::vector<ge::lab::Metric> metrics;
  std::vector<std::string> failures;
  // The match's row files (deaths.tsv, shows.tsv), each with its header line left out, and those
  // lines, by the file's place in kRowFiles.
  std::string rows[2];
  std::string header[2];
};

// "1-6", "1,3,5" or "7-9,12" as the seeds, in order; empty when it does not read.
std::vector<int> parse_seeds(const std::string& text);
// One match to play: `lab`'s own flags, the variant's `flags` over them, on `seed`.
SetRun set_run_of(const ge::lab::Lab& lab, const std::string& name, const SetFlags& flags,
                  int seed);
// Plays every match on `--jobs` threads, filling each one's metrics; their failures are `lab`'s.
void play_set(ge::lab::Lab& lab, void (*run)(ge::lab::Lab&), std::vector<SetRun>& runs);
// A match's metric by its key; false when it reports none.
bool set_value(const SetRun& s, const std::string& key, double& out);

// The set (`--seeds`, `--variants`; team_set.cpp): every variant's match on every seed, each a
// child run of `run` with its own flags, their means and the A/B table reported on `lab`.
void run_set(ge::lab::Lab& lab, void (*run)(ge::lab::Lab&));

}  // namespace shooters_edge::labs::se_team
