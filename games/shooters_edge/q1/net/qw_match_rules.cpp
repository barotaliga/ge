// The lobby's match rules on the QuakeWorld server (qw_match_rules.hpp states them).
//
// ge:summary The QuakeWorld server's overtime frame, the rotation's next map, map repositories
// ge:keywords overtime_frame tally_score sv_overtime timelimit next_map sv_maprotation rotation
// ge:keywords repo_holds repo_game sv_map_repo map-repository
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#include "shooters_edge/q1/net/qw_match_rules.hpp"

#include <filesystem>

namespace shooters_edge::net {

namespace gs = ge::server;
namespace sv = shooters_edge::server;

gs::MatchScore tally_score(const MatchTally& t, bool teams) {
  std::vector<gs::ScoredPlayer> players;
  for (const TallySeat& s : t.seats)
    if (s.on) players.push_back({s.team, s.frags - s.base, true});
  for (const TallySeat& s : t.left) players.push_back({s.team, s.frags - s.base, false});
  return gs::match_score(players, teams);
}

void overtime_frame(OvertimeRun& run, const sv::RulesRunner& rules, const MatchTally& t,
                    QwServer* to, bool in_match) {
  int64_t deaths = 0;
  for (const TallySeat& s : t.seats) deaths += s.on ? s.deaths : 0;
  for (const TallySeat& s : t.left) deaths += s.deaths;
  const ge::console::Cvar* teamplay = rules ? rules->cvars.find("teamplay") : nullptr;
  std::vector<std::string> said;
  sv::overtime_step(run, rules, tally_score(t, teamplay != nullptr && teamplay->number != 0),
                    deaths, in_match && t.counting, said);
  if (to != nullptr)
    for (const std::string& line : said) qw_print_all(*to, line + "\n");
}

// The map after `current` when a match ends: the next in `sv_maprotation` (round to its first
// after its last; a map not in it goes to its first), else the one the mod asked for.
std::string next_map(const gs::ServerConfig& c, const std::string& current,
                     const std::string& asked) {
  std::vector<std::string> rotation;
  size_t at = 0;
  while (at < c.maprotation.size()) {
    const size_t space = c.maprotation.find(' ', at);
    const size_t stop = space == std::string::npos ? c.maprotation.size() : space;
    if (stop > at) rotation.push_back(c.maprotation.substr(at, stop - at));
    at = stop + 1;
  }
  if (rotation.empty()) return asked;
  for (size_t i = 0; i < rotation.size(); i++)
    if (rotation[i] == current) return rotation[(i + 1) % rotation.size()];
  return rotation.front();
}

std::string repo_game(const ge::classic::content::SearchPath& files) {
  return std::filesystem::path(files.folder).filename().string();
}

bool repo_holds(ge::shooter::MapRepoHost& repo, const ge::classic::content::SearchPath& files,
                QwServer* to, const std::string& name, double now_s, std::string& failed) {
  namespace cl = ge::classic::content;
  namespace sh = ge::shooter;
  std::vector<uint8_t> store;
  const std::string file = "maps/" + name + ".bsp";
  if (repo.repos.empty() || files.folder.empty() || name == "arena" ||
      (repo.map.empty() && !cl::find_file(files, file, store).empty()))
    return false;
  const auto say = [to](const std::string& line) {
    if (to != nullptr) qw_print_all(*to, line + "\n");
  };
  std::string kept;
  const sh::MapRepoHold hold =
      sh::map_repo_hold(repo, repo_game(files), name, files.folder, now_s, say, &kept);
  if (hold == sh::MapRepoHold::failed) failed = kept;
  if (hold == sh::MapRepoHold::kept) cl::refresh_map_pack(files, file);
  return hold != sh::MapRepoHold::kept;
}

}  // namespace shooters_edge::net
