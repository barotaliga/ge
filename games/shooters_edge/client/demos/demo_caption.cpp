// The demo video's upper-left words (demo_caption.hpp).
//
// ge:summary demo_caption's lines from the demo's state, the clock, the notify lines
// ge:keywords demo-video caption team-score clock notices print-join watching-line
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#include "shooters_edge/client/demos/demo_caption.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

namespace shooters_edge::client {

namespace {

constexpr size_t kSlots = 32;

std::string frags_text(int32_t frags) {
  return std::to_string(frags) + (frags == 1 || frags == -1 ? " frag" : " frags");
}

}  // namespace

std::string caption_clock(double t) {
  const auto s = static_cast<long long>(std::floor(std::max(0.0, t) + 1e-6));
  char b[48];
  if (s >= 3600)
    std::snprintf(b, sizeof b, "%lld:%02lld:%02lld", s / 3600, s / 60 % 60, s % 60);
  else
    std::snprintf(b, sizeof b, "%lld:%02lld", s / 60, s % 60);
  return b;
}

namespace {
// Slot `k`'s name as shown: `shown`'s where it has one.
const std::string& name_of(const DemoState& s, std::span<const std::string> shown, size_t k) {
  return k < shown.size() && !shown[k].empty() ? shown[k] : s.names[k];
}
}  // namespace

std::string watching_line(const DemoState& s, std::span<const std::string> shown) {
  // The tracked player: the recording's own (client) or the one the view rides (multiview).
  const auto me = static_cast<size_t>(s.player);
  if (s.format == DemoFormat::single || me >= kSlots || s.names[me].empty()) return {};
  return "watching " + name_of(s, shown, me) + ", " + frags_text(s.frags[me]);
}

std::string match_line(const DemoState& s, std::span<const std::string> shown) {
  if (s.format == DemoFormat::single) return {};
  // The teams' frags summed when two or more teams play, else the leader.
  const auto me = static_cast<size_t>(s.player);
  std::map<std::string, int32_t> teams;
  size_t named = 0;
  size_t leader = kSlots;
  for (size_t k = 0; k < kSlots; k++) {
    if (s.names[k].empty() || s.spectator[k]) continue;  // a watcher is in no team's count
    named++;
    if (!s.teams[k].empty()) teams[s.teams[k]] += s.frags[k];
    if (leader == kSlots || s.frags[k] > s.frags[leader]) leader = k;
  }
  std::string line;
  if (teams.size() >= 2) {
    std::vector<std::pair<std::string, int32_t>> order(teams.begin(), teams.end());
    std::stable_sort(order.begin(), order.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    for (const auto& [team, frags] : order)
      line += (line.empty() ? "" : "  ") + team + " " + std::to_string(frags);
  } else if (named >= 2 && leader != me) {
    line = "leader " + name_of(s, shown, leader) + ", " + frags_text(s.frags[leader]);
  }
  return line;
}

std::vector<CaptionLine> demo_caption(const DemoState& s, std::string_view title, double t,
                                      bool match) {
  std::vector<CaptionLine> out;
  if (!s.map.empty()) {
    std::string line = s.map;
    // A title's line breaks and other control bytes as single spaces, trimmed.
    std::string clean;
    for (const char c : title) {
      const bool space = static_cast<unsigned char>(c) < 32 || c == ' ';
      if (space && (clean.empty() || clean.back() == ' ')) continue;
      clean += space ? ' ' : c;
    }
    while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    if (!clean.empty() && clean != s.map) line += "  " + clean;
    out.push_back({line, true});
  }
  out.push_back({caption_clock(t), false});

  if (s.format == DemoFormat::single) {
    const int32_t monsters = s.stats[kStatTotalMonsters], secrets = s.stats[kStatTotalSecrets];
    std::string line;
    if (monsters > 0)
      line += "kills " + std::to_string(s.stats[kStatMonsters]) + "/" + std::to_string(monsters);
    if (secrets > 0)
      line += (line.empty() ? "" : "  ") + std::string("secrets ") +
              std::to_string(s.stats[kStatSecrets]) + "/" + std::to_string(secrets);
    if (!line.empty()) out.push_back({line, false});
    return out;
  }

  if (!match) return out;  // the HUD's `watching` and `teamscores` say them (hud_overlays.hpp)
  for (std::string line : {watching_line(s), match_line(s)})
    if (!line.empty()) out.push_back({std::move(line), false});
  return out;
}

std::vector<DemoPrint> PrintJoin::feed(const DemoPrint& p) {
  std::vector<DemoPrint> out;
  if (pending.empty()) level = p.level, quiet = p.quiet;
  for (const char c : p.text) {
    if (c != '\n') {
      pending += c;
      continue;
    }
    if (plain_text(pending).find_first_not_of(' ') != std::string::npos)
      out.push_back({level, std::move(pending), quiet});
    pending.clear();
    level = p.level, quiet = p.quiet;
  }
  return out;
}

void DemoNotices::take(const DemoState& s, double t) { take(s.prints, s.centre, t); }

void DemoNotices::take(std::span<const DemoPrint> prints, const std::string& centre_now, double t) {
  for (const DemoPrint& p : prints)
    for (DemoPrint& line : join.feed(p))
      if (!line.quiet) lines.push_back({std::move(line.text), line.level >= 3, t});
  while (lines.size() > kNoticeLines) lines.erase(lines.begin());
  if (!centre_now.empty()) {
    centre = centre_now;
    // Long enough to read: two seconds, or a twentieth of a second a character.
    centre_until = t + std::max(kCentreSeconds, static_cast<double>(centre.size()) / 20.0);
  }
}

std::vector<CaptionLine> DemoNotices::at(double t) {
  std::erase_if(lines, [t](const Notice& n) {
    return t - n.born > (n.chat ? kChatSeconds : kNoticeSeconds) || t < n.born;
  });
  std::vector<CaptionLine> out;
  out.reserve(lines.size());
  for (const Notice& n : lines) out.push_back({n.text, n.chat});
  return out;
}

}  // namespace shooters_edge::client
