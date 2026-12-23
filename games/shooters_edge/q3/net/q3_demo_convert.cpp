// Quake III Arena's recordings converted (q3_demo_convert.hpp): the shared conversion made for its
// records.
//
// ge:summary Quake III Arena's client recording to and from the server's replay file: its names
// ge:keywords q3 demo-convert dm_68 ged replay-file scores-line eye live-eye
// ge:skill net replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#include "shooters_edge/q3/net/q3_demo_convert.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/tv_demo_impl.hpp"
#include "shooters_edge/client/gen3_live_eye.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;

// What the shared conversion asks of the game (gen3/tv_demo.hpp).
struct Q3Convert {
  using Tv = Q3TvGame;
  static constexpr std::string_view kTitle = "Quake III Arena", kEnding = ".dm_68", kNameKey = "n";
  static constexpr int kPlayerStrings = server::kQ3CsPlayers;
  static const ge::server::ServerGame& program() { return q3_dedicated_game(); }
  static std::string scores_line(std::vector<std::pair<int32_t, int32_t>>& told,
                                 const Q3TvState& s);
};

// THE SCOREBOARD FOR AN EYE. A server tells a player the scores when he asks or dies, so one
// player's lines seldom hold them; the file holds every player's state, so the eye is told
// them whenever a score moves: best first, each row a slot, its score and its awards, in the
// form the game's scores line has. Empty while nothing moved, or with one player in the match
// (a client recording brought in has only its own).
std::string Q3Convert::scores_line(std::vector<std::pair<int32_t, int32_t>>& told,
                                   const Q3TvState& s) {
  std::vector<std::pair<int32_t, int32_t>> now;  // score, slot
  for (size_t p = 0; p < s.players.size(); p++)
    if (s.players[p].present)
      now.emplace_back(s.players[p].state.persistant[gc::kQ3PersScore], int32_t(p));
  std::sort(now.begin(), now.end(), [](const auto& a, const auto& b) {
    return a.first != b.first ? a.first > b.first : a.second < b.second;
  });
  if (now.size() < 2 || now == told) return {};
  told = now;
  const auto number = [&](int index) { return std::atoi(s.strings[size_t(index)].c_str()); };
  std::string line = "scores " + std::to_string(now.size()) + " " + std::to_string(number(6)) +
                     " " + std::to_string(number(7));
  for (const auto& [score, slot] : now) {
    const int32_t* const kept = s.players[size_t(slot)].state.persistant;
    const int32_t row[] = {slot,
                           score,
                           0,
                           0,
                           0,
                           0,
                           0,
                           kept[gc::kQ3PersImpressive],
                           kept[gc::kQ3PersExcellent],
                           kept[gc::kQ3PersGauntletFrag],
                           kept[gc::kQ3PersDefend],
                           kept[gc::kQ3PersAssist],
                           0,
                           kept[gc::kQ3PersCaptures]};
    for (const int32_t v : row) line += " " + std::to_string(v);
  }
  return line.size() <= ge::gen3::tv_demo_detail::kLongestCommand ? line : std::string();
}

}  // namespace

void q3_tv_from_eye(const Q3ServerStream& stream, const Q3Snapshot& snap, int player,
                    Q3TvState& out) {
  ge::gen3::tv_from_eye<Q3Convert>(stream, snap, player, out);
}
bool q3_demo_to_replay(std::span<const uint8_t> recording, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error) {
  return ge::gen3::tv_from_demo<Q3Convert>(recording, out, notes, error);
}
bool q3_replay_to_demo(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error) {
  return ge::gen3::tv_to_demo<Q3Convert>(replay, player, out, notes, error);
}
bool q3_replay_export(std::span<const uint8_t> replay, int player, std::vector<Q3Exported>& out,
                      std::string& error) {
  return ge::gen3::tv_demo_export<Q3Convert>(replay, player, out, error);
}
bool q3_replay_players(std::span<const uint8_t> replay, std::vector<int>& out, std::string& error) {
  return ge::gen3::tv_demo_players<Q3Convert>(replay, out, error);
}
std::unique_ptr<client::LiveEye> q3_live_eye(std::span<const uint8_t> stream) {
  return client::gen3_live_eye<Q3Convert>(stream, "q3");
}

}  // namespace shooters_edge::net
