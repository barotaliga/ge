// The places players named where they stood: the team lines of a recording read with the
// speaker's place, and place-name files built of them (said_places.hpp).
//
// ge:summary Team lines read with where their speaker stood; place-name files built of them
// ge:keywords said-places build_locs names_in_known fold_place status-teamsay locs-store
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_said_places_test.cpp
#include "shooters_edge/client/chat/said_places.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <utility>

#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/client/demos/demo_caption.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// Does a line of this kind name the spot its speaker stands on? A status report ("[tele]
// 0/100/rl"), a place held ("water safe"), an item taken there, a call for help, a place lost
// as he falls in it.
bool says_where_he_is(sb::SayKind k) {
  return k == sb::SayKind::report || k == sb::SayKind::safe || k == sb::SayKind::took ||
         k == sb::SayKind::help || k == sb::SayKind::lost;
}

// Where `name` stands in the frame, false when the recording does not show him: a multiview
// recording sees every player, a client recording its own player always and others in view.
bool speaker_at(const DemoState& s, const std::string& name, sh::Vec3f& at) {
  for (size_t k = 0; k < s.players.size() && k < s.names.size(); ++k) {
    if (!s.players[k].present || plain_text(s.names[k]) != name) continue;
    if (k < s.spectator.size() && s.spectator[k]) return false;
    at = s.players[k].origin;
    return true;
  }
  const size_t me = static_cast<size_t>(s.player);
  if (s.player >= 0 && me < s.names.size() && plain_text(s.names[me]) == name &&
      !(me < s.spectator.size() && s.spectator[me])) {
    at = s.eye - sh::Vec3f{0, 0, s.view_height};
    return true;
  }
  return false;
}

float distance(sh::Vec3f a, sh::Vec3f b) { return sh::length(a - b); }

}  // namespace

std::string fold_place(std::string_view name) {
  std::string out;
  for (const char c : name)
    if (std::isalnum(static_cast<unsigned char>(c)) != 0)
      out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

std::string clean_place(std::string_view name) {
  std::string out, word;
  const auto keep = [&] {
    bool letter = false;
    for (const char c : word) letter = letter || std::isalpha(static_cast<unsigned char>(c)) != 0;
    // A score as "1v0" is digits round one letter.
    const size_t v = word.find('v');
    const bool score = v != std::string::npos && v > 0 && v + 1 < word.size() &&
                       std::isdigit(static_cast<unsigned char>(word[0])) != 0 &&
                       std::isdigit(static_cast<unsigned char>(word.back())) != 0;
    if (letter && !score && word != "awaiting") out += (out.empty() ? "" : " ") + word;
    word.clear();
  };
  for (const char c : name) {
    const auto u = static_cast<unsigned char>(c);
    if (std::isalnum(u) != 0 || ((c == '-' || c == '+') && !word.empty()))
      word += static_cast<char>(std::tolower(u));
    else
      keep();
  }
  keep();
  while (!out.empty() && (out.back() == '-' || out.back() == '+')) out.pop_back();
  return out;
}

namespace {

// Things anyone may pick up anywhere: no place. And the items that stand in one spot for the
// match, an item taken being a place only when it is one of them.
bool anywhere(std::string_view folded) {
  static constexpr std::string_view kThings[] = {"pack",    "backpack", "health", "cells", "rox",
                                                 "rockets", "shells",   "nails",  "armor", "armour",
                                                 "ammo",    "weapon",   "h"};
  for (std::string_view k : kThings)
    if (folded == k) return true;
  return false;
}
bool fixed_item(std::string_view item) {
  static constexpr std::string_view kFixed[] = {"quad", "pent", "ring", "ra",  "ya",
                                                "ga",   "mh",   "mega", "100h"};
  for (std::string_view k : kFixed)
    if (item == k) return true;
  return false;
}

}  // namespace

bool said_places(const Demo& opened, std::vector<SaidPlace>& out, std::string& error) {
  Timedemo t;
  t.demo = opened;
  t.hear = true;
  const DemoState& s = t.demo.state;
  std::vector<std::pair<std::string, std::string>> recent;  // (speaker, text) this frame
  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const double now = t.timeline.t;
    recent.clear();
    for (const DemoPrint& p : t.heard.prints) {
      if (p.level != 3) continue;
      const std::string text = plain_text(p.text);
      size_t at = 0;
      while (at < text.size()) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string name, said;
        const std::string_view line = std::string_view(text).substr(at, end - at);
        at = end + 1;
        if (!shooters_edge::bots::split_team_line(line, name, said)) continue;
        // A line a multiview recording hears once for each of the speaker's mates is one line.
        const std::pair<std::string, std::string> key{name, said};
        if (std::find(recent.begin(), recent.end(), key) != recent.end()) continue;
        recent.push_back(key);
        const sb::Said line_said = shooters_edge::bots::parse_say(said);
        if (!says_where_he_is(line_said.kind)) continue;
        if (line_said.loc.empty() && !fixed_item(line_said.item)) continue;
        const std::string place =
            clean_place(line_said.loc.empty() ? line_said.item : line_said.loc);
        if (fold_place(place).empty() || anywhere(fold_place(place))) continue;
        sh::Vec3f where;
        if (s.map.empty() || s.intermission || !speaker_at(s, name, where)) continue;
        out.push_back({s.map, name, place, where, now, said});
      }
    }
    t.heard.clear();
  }
  return true;
}

std::vector<BuiltPlace> build_locs(const std::vector<SaidPlace>& said, const std::string& map,
                                   const sh::Locs& known, float radius, int least, int speakers,
                                   float share) {
  struct Cluster {
    std::string folded;
    sh::Vec3f sum;
    int lines = 0;
    std::map<std::string, int> spellings, speakers;
    sh::Vec3f middle() const { return sum * (1.0f / static_cast<float>(lines)); }
  };
  std::vector<Cluster> clusters;
  for (const SaidPlace& p : said) {
    if (p.map != map) continue;
    const std::string folded = fold_place(p.name);
    Cluster* into = nullptr;
    for (Cluster& c : clusters)
      if (c.folded == folded && distance(c.middle(), p.at) <= radius) {
        into = &c;
        break;
      }
    if (into == nullptr) {
      clusters.push_back({folded, {}, 0, {}, {}});
      into = &clusters.back();
    }
    into->sum = into->sum + p.at;
    ++into->lines;
    ++into->spellings[p.name];
    ++into->speakers[p.speaker];
  }
  std::map<std::string, int> biggest;  // a name's most-said spot, lines
  for (const Cluster& c : clusters) biggest[c.folded] = std::max(biggest[c.folded], c.lines);
  std::map<std::string, bool> filed;
  for (const sh::Loc& k : known.points) filed[fold_place(k.name)] = true;
  std::vector<BuiltPlace> out;
  for (const Cluster& c : clusters) {
    if (c.lines < least || static_cast<int>(c.speakers.size()) < speakers) continue;
    // A spot far less said than the name's main one is a line said from elsewhere ("lost ra"
    // as he ran), not a second place of that name.
    if (static_cast<float>(c.lines) < share * static_cast<float>(biggest[c.folded])) continue;
    if (filed.count(c.folded) != 0) continue;  // the known file names it: its points stand
    const sh::Vec3f at = c.middle();
    std::string name;
    int most = 0;
    for (const auto& [spelling, n] : c.spellings)
      if (n > most) {
        most = n;
        name = spelling;
      }
    BuiltPlace b;
    b.loc.name = name;
    b.loc.raw = name;
    b.loc.at = at;
    b.lines = c.lines;
    b.speakers = static_cast<int>(c.speakers.size());
    out.push_back(std::move(b));
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const BuiltPlace& a, const BuiltPlace& b) { return a.lines > b.lines; });
  return out;
}

std::vector<NameInKnown> names_in_known(const std::vector<SaidPlace>& said, const std::string& map,
                                        const sh::Locs& known) {
  std::map<std::string, bool> filed;
  for (const sh::Loc& k : known.points) filed[fold_place(k.name)] = true;
  std::map<std::string, std::map<std::string, int>> nearest;  // folded name -> known -> lines
  std::map<std::string, std::map<std::string, int>> spellings;
  for (const SaidPlace& p : said) {
    if (p.map != map) continue;
    const std::string folded = fold_place(p.name);
    if (filed.count(folded) != 0) continue;
    ++spellings[folded][p.name];
    const std::string in = known.points.empty() ? "" : sh::loc_name_at(known, p.at);
    ++nearest[folded][in];
  }
  std::vector<NameInKnown> out;
  for (const auto& [folded, by] : nearest) {
    NameInKnown n;
    int most = 0;
    for (const auto& [spelling, count] : spellings[folded])
      if (count > most) {
        most = count;
        n.name = spelling;
      }
    for (const auto& [place, count] : by) {
      n.known.emplace_back(place, count);
      n.lines += count;
    }
    std::stable_sort(n.known.begin(), n.known.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    out.push_back(std::move(n));
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const NameInKnown& a, const NameInKnown& b) { return a.lines > b.lines; });
  return out;
}

}  // namespace shooters_edge::client
