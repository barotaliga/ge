// What a row of the recordings page says: its date, who played and the score, in the columns the
// player arranged, and whether it is a favourite, watched, or one of a series.
//
// ge:summary The recordings page's row texts and columns: who played, the score,
// ge:summary dates, the board's order
// ge:keywords recordings-page demos-page row-texts columns board-order winner-first series-line
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#include <algorithm>
#include <array>
#include <numeric>

#include "replay/demo_name.hpp"
#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {

constexpr std::array<std::string_view, 5> kNames{"date", "who", "score", "mode", "map"};

std::string two(int64_t n) { return (n < 10 ? "0" : "") + std::to_string(n); }

// The teams that have a score to tell, best first; else those who played, best first.
std::vector<RecordedTeam> sides_of(const RecordingFacts& f) {
  std::vector<RecordedTeam> out = f.teams;
  if (out.empty()) {
    for (const size_t i : board_order(f))
      if (!f.players[i].spectator) out.push_back({f.players[i].name, f.players[i].score});
    return out;
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const RecordedTeam& a, const RecordedTeam& b) { return a.score > b.score; });
  return out;
}

}  // namespace

std::string_view column_name(RecordingColumn column) { return kNames[static_cast<size_t>(column)]; }

std::vector<RecordingsPage::ColumnRow> read_columns(std::string_view setting) {
  std::vector<RecordingsPage::ColumnRow> out;
  std::array<bool, kNames.size()> met{};
  while (!setting.empty()) {
    const size_t end = std::min(setting.find(' '), setting.size());
    const std::string_view word = setting.substr(0, end);
    setting.remove_prefix(std::min(end + 1, setting.size()));
    const auto at = std::find(kNames.begin(), kNames.end(), word);
    if (at == kNames.end()) continue;
    const auto i = static_cast<size_t>(at - kNames.begin());
    if (met[i]) continue;
    met[i] = true;
    out.push_back({static_cast<RecordingColumn>(i), true, false});
  }
  const bool none = out.empty();  // nothing it knows: all of them
  for (size_t i = 0; i < kNames.size(); i++)
    if (!met[i]) out.push_back({static_cast<RecordingColumn>(i), none, false});
  return out;
}

std::string write_columns(const std::vector<RecordingsPage::ColumnRow>& rows) {
  std::string out;
  for (const RecordingsPage::ColumnRow& c : rows)
    if (c.shown) out.append(out.empty() ? "" : " ").append(column_name(c.column));
  return out;
}

const std::vector<RecordingColumn>& RecordingsPage::columns() const { return st_->columns; }

std::string RecordingsPage::cell(size_t i, RecordingColumn column) const {
  const RecordingFacts& f = row(i);
  switch (column) {
    case RecordingColumn::date:
      return when_text(f).substr(0, 10);
    case RecordingColumn::who: {
      std::string who = who_text(f, st_->plain);
      return who.empty() ? f.name : who;
    }
    case RecordingColumn::score:
      return score_text(f);
    case RecordingColumn::mode:
      return f.mode;
    case RecordingColumn::map:
      return f.map;
  }
  return {};
}

std::string RecordingsPage::label(size_t i) const {
  const RecordingFacts& f = row(i);
  return f.read != ReadState::ok ? f.name : std::string();
}

bool RecordingsPage::favourite(size_t i) const {
  const RecordingMark* m = st_->mark(row(i));
  return m != nullptr && m->favourite;
}

bool RecordingsPage::faded(size_t i) const {
  if (row(i).read == ReadState::refused) return true;
  const RecordingMark* m = st_->mark(row(i));
  return m != nullptr && m->finished;
}

bool RecordingsPage::tied_to_next(size_t i) const {
  if (i + 1 >= count()) return false;
  const State::Found &a = st_->found[i], &b = st_->found[i + 1];
  const std::vector<int32_t>& of = st_->rows_of(a).groups.series_of;
  return a.in == b.in && a.row < of.size() && b.row < of.size() && of[a.row] >= 0 &&
         of[a.row] == of[b.row];
}

std::vector<size_t> board_order(const RecordingFacts& f) {
  std::vector<size_t> out(f.players.size());
  std::iota(out.begin(), out.end(), size_t{0});
  const auto team_rank = [&](const RecordedPlayer& p) {
    if (!f.teamplay) return size_t{0};
    size_t ahead = 0;
    const auto mine = std::find_if(f.teams.begin(), f.teams.end(),
                                   [&](const RecordedTeam& t) { return t.name == p.team; });
    if (mine == f.teams.end()) return f.teams.size();
    for (auto t = f.teams.begin(); t != f.teams.end(); ++t)
      if (t->score > mine->score || (t->score == mine->score && t < mine)) ahead++;
    return ahead;
  };
  std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t b) {
    const RecordedPlayer &x = f.players[a], &y = f.players[b];
    if (x.spectator != y.spectator) return y.spectator;
    const size_t tx = team_rank(x), ty = team_rank(y);
    return tx != ty ? tx < ty : x.score > y.score;
  });
  return out;
}

std::string when_text(const RecordingFacts& f) {
  if (f.when_s() == 0) return {};  // a site that does not say
  const DemoClock at = demo_clock(f.when_s(), local_utc_offset(f.when_s()));
  return std::to_string(at.year) + '-' + two(at.month) + '-' + two(at.day) + ' ' + two(at.hour) +
         ':' + two(at.minute);
}

std::string clock_text(int64_t ms) {
  const int64_t s = std::max<int64_t>(0, ms) / 1000;
  return std::to_string(s / 60) + ':' + two(s % 60);
}

std::string length_text(const RecordingFacts& f) {
  return f.duration_ms < 0 ? std::string() : clock_text(f.duration_ms);
}

std::vector<std::string> who_played(const RecordingFacts& f, const PlainName& plain) {
  std::vector<std::string> out;
  for (const RecordedTeam& s : sides_of(f)) out.push_back(plain ? plain(s.name) : s.name);
  return out;
}

std::string who_text(const RecordingFacts& f, const PlainName& plain) {
  const std::vector<std::string> who = who_played(f, plain);
  if (who.empty()) return {};
  if (who.size() == 1) return who[0];
  if (who.size() == 2) return who[0] + " vs " + who[1];
  return who[0] + " and " + std::to_string(who.size() - 1) + " more";
}

std::string score_text(const RecordingFacts& f) {
  const std::vector<RecordedTeam> sides = sides_of(f);
  // One alone played against nobody: what he has is no result.
  if (sides.size() < 2 || sides[0].score == kNoFigure) return {};
  if (sides.size() == 2 && sides[1].score != kNoFigure)
    return std::to_string(sides[0].score) + '-' + std::to_string(sides[1].score);
  return std::to_string(sides[0].score);
}

}  // namespace ge::replay
