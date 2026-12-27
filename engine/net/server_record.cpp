// ge:summary The server record's making: phase words, teams summed and coloured, players flagged
// ge:keywords server-record status_of phase teams roster
// ge:skill net
// ge:test tests/hub_browse_test.cpp
#include "net/server_record.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

namespace ge::net {

StatusPhase phase_of(std::string_view state) {
  std::string s(state);
  for (char& c : s) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  if (s.find("countdown") != std::string::npos) return StatusPhase::countdown;
  if (s.find("standby") != std::string::npos || s.find("warmup") != std::string::npos) {
    return StatusPhase::lobby;
  }
  if (s.find("intermission") != std::string::npos || s.find("ended") != std::string::npos) {
    return StatusPhase::intermission;
  }
  return StatusPhase::playing;
}

uint32_t team_rgb(std::string_view team, size_t order) {
  std::string t(team);
  for (char& c : t) {
    c = static_cast<char>(c & 0x7f);  // a classic charset's second, coloured half
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  constexpr std::pair<std::string_view, uint32_t> kNamed[] = {
      {"red", 0xd8402f},    {"blue", 0x3a74e0}, {"blu", 0x3a74e0},  {"yell", 0xe0b02c},
      {"yellow", 0xe0b02c}, {"gren", 0x3fa34d}, {"green", 0x3fa34d}};
  for (const auto& [name, rgb] : kNamed)
    if (t == name) return rgb;
  constexpr uint32_t kOther[] = {0xe07b28, 0x2aa7b8, 0x9a62d6, 0xc7517e};
  return kOther[order % std::size(kOther)];
}

Status status_of(const ServerInfo& info) {
  Status s;
  s.name = info.name;
  s.map = info.map;
  s.mode = info.mode;
  s.phase = phase_of(info.state);
  s.max_players = info.max_players;
  s.max_spectators = info.max_spectators;
  s.locked = info.locked;
  s.time_left_s = info.time_left_s;
  if (info.country.size() == 2) std::copy_n(info.country.data(), 2, s.country);
  s.players.reserve(info.roster.size());
  for (const ServerPlayer& p : info.roster) {
    StatusPlayer sp;
    sp.name = p.name;
    sp.team = p.team;
    sp.score = p.frags;
    sp.ping_ms = static_cast<uint16_t>(std::clamp(p.ping_ms, 0, 65535));
    sp.flags =
        static_cast<uint8_t>((p.spectator ? kPlayerSpectator : 0) | (p.bot ? kPlayerBot : 0));
    sp.minutes = static_cast<uint16_t>(std::clamp(p.minutes, 0, 65535));
    sp.top = p.top;
    sp.bottom = p.bottom;
    s.players.push_back(sp);
    if (p.spectator || p.team.empty()) continue;
    auto t = std::find_if(s.teams.begin(), s.teams.end(),
                          [&](const StatusTeam& x) { return x.name == p.team; });
    if (t == s.teams.end())
      t = s.teams.insert(s.teams.end(), StatusTeam{p.team, 0, team_rgb(p.team, s.teams.size())});
    t->score += p.frags;
  }
  if (!info.team_scores.empty()) {
    s.teams = info.team_scores;
    for (size_t i = 0; i < s.teams.size(); i++)
      if (s.teams[i].colour == 0) s.teams[i].colour = team_rgb(s.teams[i].name, i);
  }
  if (s.teams.size() < 2) s.teams.clear();  // one team named is no team game
  std::sort(s.teams.begin(), s.teams.end(),
            [](const StatusTeam& a, const StatusTeam& b) { return a.score > b.score; });
  for (const auto& [k, v] : info.keys) {
    if (s.keys.size() >= 24) break;
    s.keys.emplace_back(k, v);
  }
  return s;
}

}  // namespace ge::net
