// The matches of the recording being watched (demo_matches.hpp).
//
// ge:summary The playing recording read into metadata, a line a match for the console
// ge:keywords demo_match match-line teams score duel mode map
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooters_edge/client/demos/demo_matches.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

// "red 40 - blue 32", the best first; of more than two players, the three best.
std::string score_line(const md::Demo& demo, const md::Match& m) {
  std::vector<std::pair<int64_t, std::string>> sides;
  if (m.teams && !m.teams->empty()) {
    for (const md::Team& t : *m.teams) sides.emplace_back(t.score.value_or(0), t.name);
  } else if (m.players) {
    for (const md::MatchPlayer& p : *m.players)
      if (const md::Player* who = demo.player(p.player))
        sides.emplace_back(p.score.value_or(0), who->name);
  }
  std::ranges::stable_sort(sides, [](const auto& a, const auto& b) { return a.first > b.first; });
  std::string out;
  for (size_t i = 0; i < sides.size() && i < 3; i++) {
    if (i > 0) out += " - ";
    out += sides[i].second + ' ' + std::to_string(sides[i].first);
  }
  return out;
}

}  // namespace

std::vector<ge::shooter::DemoMatch> demo_matches(const Demo& start) {
  std::vector<ge::shooter::DemoMatch> out;
  const ClientModule* module = start.state.module;
  if (module == nullptr || module->metadata_words == nullptr) return out;
  Demo d = start;
  const std::unique_ptr<DemoWords> words = module->metadata_words(d, "");
  md::Demo demo;
  std::string error;
  if (words == nullptr || !read_opened_metadata(d, *words, {}, demo, error) || !demo.matches)
    return out;
  for (const md::Match& m : *demo.matches) {
    if (!m.start_ms) continue;
    std::string line = m.map;
    if (m.mode) line += "  " + *m.mode;
    if (const std::string score = score_line(demo, m); !score.empty()) line += "  " + score;
    out.push_back({static_cast<double>(*m.start_ms) / 1000.0, std::move(line)});
  }
  return out;
}

}  // namespace shooters_edge::client
