// The kept row written and read, a run held against it, and the lab tables.
//
// ge:summary The level report's definitions: rows, the comparison, the tables
// ge:keywords level report row parse compare table
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#include "play/level_report.hpp"

#include <algorithm>
#include <charconv>

#include "core/num_text.hpp"

namespace ge::play {

namespace {

using core::num::to_fixed;

std::string hex(uint64_t v) {
  constexpr char kDigits[] = "0123456789abcdef";
  std::string out(16, '0');
  for (size_t i = 0; i < 16; i++) out[15 - i] = kDigits[(v >> (4 * i)) & 15u];
  return out;
}

template <typename T>
bool number(std::string_view word, T& out, int base = 10) {
  const char* end = word.data() + word.size();
  const auto got = std::from_chars(word.data(), end, out, base);
  return got.ec == std::errc{} && got.ptr == end;
}

std::vector<std::string_view> words_of(std::string_view line) {
  std::vector<std::string_view> out;
  while (!line.empty()) {
    const size_t from = line.find_first_not_of(" \t\r\n");
    if (from == std::string_view::npos) break;
    line.remove_prefix(from);
    const size_t n = std::min(line.find_first_of(" \t\r\n"), line.size());
    out.push_back(line.substr(0, n));
    line.remove_prefix(n);
  }
  return out;
}

std::string at_text(const std::array<double, 3>& at) {
  return to_fixed(at[0], 0) + " " + to_fixed(at[1], 0) + " " + to_fixed(at[2], 0);
}

std::string goal_text(const LevelGame& game, int goal) {
  const std::string name = game.goal_name(goal);
  return name.empty() ? std::to_string(goal) : std::to_string(goal) + " " + name;
}

}  // namespace

std::optional<LevelRow> level_row(std::string_view name, const LevelResult& run) {
  if (!run.whole) return std::nullopt;
  LevelRow row;
  row.name = name;
  row.left = run.end == LevelEnd::left;
  row.end = level_end_name(run.end);
  row.goals_done = row.left ? run.goals : run.goal;
  row.beats = run.beats;
  row.trail = run.trail;
  // The goal it began with says nothing: no beat had been played.
  for (const GoalMark& m : run.marks)
    if (m.trail != Trail{}.value()) row.marks.emplace_back(m.goal, m.trail);
  return row;
}

std::string to_text(const LevelRow& row) {
  std::string out = row.name + " " + row.end + " " + std::to_string(row.goals_done) + " " +
                    std::to_string(row.beats) + " " + hex(row.trail);
  for (const auto& [goal, trail] : row.marks) out += " " + std::to_string(goal) + ":" + hex(trail);
  return out;
}

std::optional<LevelRow> read_level_row(std::string_view line) {
  const std::vector<std::string_view> words = words_of(line);
  if (words.size() < 5 || words[0].front() == '#') return std::nullopt;
  LevelRow row;
  row.name = words[0];
  row.end = words[1];
  row.left = row.end == level_end_name(LevelEnd::left);
  if (!number(words[2], row.goals_done) || !number(words[3], row.beats) ||
      !number(words[4], row.trail, 16)) {
    return std::nullopt;
  }
  for (size_t i = 5; i < words.size(); i++) {
    const size_t colon = words[i].find(':');
    std::pair<int, uint64_t> mark;
    if (colon == std::string_view::npos || !number(words[i].substr(0, colon), mark.first) ||
        !number(words[i].substr(colon + 1), mark.second, 16)) {
      return std::nullopt;
    }
    row.marks.push_back(mark);
  }
  return row;
}

Held hold_level(const LevelRow& kept, const LevelRow& now) {
  Held out;
  if (kept.end == now.end && kept.beats == now.beats && kept.trail == now.trail) {
    out.text = now.name + ": the same run";
    return out;
  }
  const size_t shared = std::min(kept.marks.size(), now.marks.size());
  size_t alike = 0;
  while (alike < shared && kept.marks[alike] == now.marks[alike]) alike++;
  if (alike < shared) out.parted = now.marks[alike].first;
  const std::string where = out.parted >= 0
                                ? "it went another way before goal " + std::to_string(out.parted)
                                : "alike up to the last goal both reached";
  if (kept.left && !now.left) {
    out.hold = Hold::broken;
    out.text = now.name + ": got through before and now ends " + now.end + " with " +
               std::to_string(now.goals_done) + " goals done (" + where +
               "); next: run it alone and read why it stopped";
  } else if (!kept.left && now.left) {
    out.hold = Hold::mended;
    out.text =
        now.name + ": gets through now (it ended " + kept.end + " before); next: keep the new row";
  } else {
    out.hold = Hold::moved;
    out.text = now.name + ": another run than the kept one, " + where + ", and it ends " + now.end +
               " as before; next: when the change was meant to move it, keep the new row";
  }
  return out;
}

lab::LabTable runs_table(const std::vector<std::pair<std::string, LevelResult>>& runs) {
  lab::LabTable t{"runs",
                  {"run", "end", "goals", "level-s", "played-s", "deaths", "stuck", "saves",
                   "given-up", "health", "trail"},
                  {}};
  for (const auto& [name, r] : runs) {
    t.rows.push_back(
        {name, level_end_name(r.end),
         std::to_string(r.end == LevelEnd::left ? r.goals : r.goal) + "/" + std::to_string(r.goals),
         to_fixed(r.level_s, 1), to_fixed(r.played_s, 1), std::to_string(r.deaths.size()),
         std::to_string(r.stuck), std::to_string(r.saves), std::to_string(r.given_up),
         to_fixed(r.health * 100, 0) + "%", r.whole ? hex(r.trail) : "not whole"});
  }
  return t;
}

lab::LabTable deaths_table(const LevelGame& game, const LevelResult& run, double cell,
                           size_t most) {
  lab::LabTable t{"where he died", {"goal", "near", "deaths"}, {}};
  std::vector<DeathSpot> spots = death_spots(run.deaths, cell);
  if (spots.size() > most) spots.resize(most);
  for (const DeathSpot& s : spots)
    t.rows.push_back({goal_text(game, s.goal), at_text(s.at), std::to_string(s.deaths)});
  return t;
}

lab::LabTable goals_table(const LevelGame& game, const LevelResult& run) {
  lab::LabTable t{"goals", {"goal", "reached-s", "deaths"}, {}};
  for (const GoalMark& m : run.marks) {
    if (m.goal >= run.goals) continue;
    const auto deaths = std::count_if(run.deaths.begin(), run.deaths.end(),
                                      [&](const LevelDeath& d) { return d.goal == m.goal; });
    t.rows.push_back({goal_text(game, m.goal), to_fixed(m.level_s, 1), std::to_string(deaths)});
  }
  return t;
}

lab::LabTable reach_table(const Reach& reach) {
  lab::LabTable t{"what can be reached", {"place", "kind", "at", "way", "opens", "shut-by"}, {}};
  for (const ReachPlace& p : by_way(reach)) {
    std::string shut;
    for (const std::string& s : p.shut_by) shut += (shut.empty() ? "" : ", ") + s;
    t.rows.push_back({p.name, p.kind, at_text(p.at),
                      p.way_s >= 0 ? to_fixed(p.way_s, 1) + " s" : "none",
                      p.opens.empty() ? "-" : p.opens, shut.empty() ? "-" : shut});
  }
  return t;
}

}  // namespace ge::play
