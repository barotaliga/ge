// What a team's config and report are read by, apart from the bots themselves (team.hpp): a skill
// by its name, the player's place names, the most experienced seat, the score.
//
// ge:summary A bot team's small readings: a skill by name, place names, its leader, the score
// ge:keywords aim_skill_named bot_team_locs_from bot_team_most_experienced team_score locs skill
// ge:skill bots net
// ge:test tests/shooters_edge_bot_team_test.cpp
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bot/squad/team.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::net {

namespace cl = ge::classic::content;

void team_score(const SquadClient& c, int& ours, int& theirs) {
  ours = theirs = 0;
  const std::string team = c.team();
  for (int i = 0; i < 32; i++) {
    if (!c.present(i) || c.spectator(i)) continue;
    (c.team_of(i) == team ? ours : theirs) += c.frags(i);
  }
}

bool bot_team_locs_from(BotTeamConfig& cfg, const std::string& folder) {
  auto files = std::make_shared<cl::SearchPath>();
  std::string why;
  const cl::Profile* row = cfg.game != nullptr ? cl::find_profile(cfg.game->content) : nullptr;
  if (folder.empty() || cfg.basedir.empty() ||
      !cl::open_game_dir(cfg.basedir, folder, *files, why,
                         row != nullptr ? *row : cl::q1_profile()))
    return false;
  cfg.locs = [files](const std::string& map) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> f = cl::find_file(*files, "locs/" + map + ".loc", store);
    return std::string(f.begin(), f.end());
  };
  return true;
}

bool aim_skill_named(std::string_view name, sb::AimSkill& out) {
  if (name == "expert" || name == "e")
    out = sb::AimSkill::expert;
  else if (name == "average" || name == "a")
    out = sb::AimSkill::average;
  else if (name == "novice" || name == "n")
    out = sb::AimSkill::novice;
  else if (name == "perfect" || name == "p")
    out = sb::AimSkill::perfect;
  else
    return false;
  return true;
}

int bot_team_most_experienced(const BotTeam& t) {
  int best = 0;
  int best_score = -1;
  for (size_t k = 0; k < t.seats.size(); k++) {
    const BotSeat& s = *t.seats[k];
    const int rank = s.skill == sb::AimSkill::perfect   ? 3
                     : s.skill == sb::AimSkill::expert  ? 2
                     : s.skill == sb::AimSkill::average ? 1
                                                        : 0;
    int score = rank * 1000;
    for (const uint8_t v : s.traits.v) score += v;
    if (score > best_score) best_score = score, best = static_cast<int>(k);
  }
  return best;
}

}  // namespace shooters_edge::net
