// ge:summary A player's own recordings: won, lost, drawn, by map and by opponent
// ge:keywords my-matches own-matches won lost drawn record by-map by-opponent frags
// ge:skill replay
// ge:test tests/replay_library_record_test.cpp
#include "replay/library_record.hpp"

#include <algorithm>
#include <map>
#include <numeric>

namespace ge::replay {

namespace {

// Where he is among the players, not only watching; -1 not in it.
int my_place(const Recording& r, const std::vector<std::string>& me) {
  const std::vector<std::string_view> names = plain_names(r, kFieldPlayers);
  for (size_t i = 0; i < names.size() && i < r.facts.players.size(); i++)
    if (!r.facts.players[i].spectator && std::find(me.begin(), me.end(), names[i]) != me.end())
      return static_cast<int>(i);
  return -1;
}

// His side among `sides`; -1 when there are none (everybody for himself).
int my_side(const std::vector<MatchSide>& sides, int place) {
  for (size_t s = 0; s < sides.size(); s++)
    if (std::find(sides[s].players.begin(), sides[s].players.end(), place) !=
        sides[s].players.end())
      return static_cast<int>(s);
  return -1;
}

MatchResult against(int32_t mine, int32_t best) {
  if (mine == kNoFigure || best == kNoFigure) return MatchResult::played;
  if (mine == best) return MatchResult::drew;
  return mine > best ? MatchResult::won : MatchResult::lost;
}

struct Mine {
  MatchResult result = MatchResult::not_mine;
  int place = -1;
  std::string opponent, opponent_plain;  // of two sides, the other
};

Mine look(const Recording& r, const std::vector<std::string>& me) {
  Mine out;
  if (me.empty()) return out;
  out.place = my_place(r, me);
  if (out.place < 0) return out;
  const std::vector<MatchSide> sides = match_sides(r);
  const int side = my_side(sides, out.place);
  int32_t best = kNoFigure;
  if (side >= 0) {
    for (size_t s = 0; s < sides.size(); s++)
      if (static_cast<int>(s) != side) best = std::max(best, sides[s].score);
    out.result = against(sides[static_cast<size_t>(side)].score, best);
    if (sides.size() == 2) {
      const MatchSide& other = sides[static_cast<size_t>(1 - side)];
      out.opponent = other.name;
      out.opponent_plain = other.plain;
    }
    return out;
  }
  for (size_t i = 0; i < r.facts.players.size(); i++)
    if (static_cast<int>(i) != out.place && !r.facts.players[i].spectator)
      best = std::max(best, r.facts.players[i].score);
  out.result = against(r.facts.players[static_cast<size_t>(out.place)].score, best);
  return out;
}

void add(RecordLine& to, const Mine& m, const RecordedPlayer& p) {
  to.matches++;
  to.won += m.result == MatchResult::won ? 1 : 0;
  to.lost += m.result == MatchResult::lost ? 1 : 0;
  to.drawn += m.result == MatchResult::drew ? 1 : 0;
  if (p.score != kNoFigure) to.frags += p.score;
  if (p.deaths != kNoFigure) to.deaths += p.deaths;
}

std::vector<RecordLine> most_first(std::map<std::string, RecordLine>& by) {
  std::vector<RecordLine> out;
  out.reserve(by.size());
  for (auto& [plain, line] : by) out.push_back(std::move(line));
  std::stable_sort(out.begin(), out.end(),
                   [](const RecordLine& a, const RecordLine& b) { return a.matches > b.matches; });
  return out;
}

}  // namespace

void MyMatches::set_names(std::span<const std::string> names, const PlainName& plain) {
  names_.clear();
  laid_over_ = nullptr;
  for (const std::string& name : names) {
    std::string s = plain_letters(plain ? plain(name) : name);
    if (!s.empty() && std::find(names_.begin(), names_.end(), s) == names_.end())
      names_.push_back(std::move(s));
  }
}

MatchResult MyMatches::result(const Recording& r) const { return look(r, names_).result; }

std::span<const MatchResult> MyMatches::over(const RecordingRows& rows) const {
  if (names_.empty()) return {};
  if (laid_over_ != &rows || laid_list_ != rows.number || laid_.size() != rows.size()) {
    laid_.clear();
    laid_.reserve(rows.size());
    for (const RecordingRef& r : rows.list) laid_.push_back(result(*r));
    laid_over_ = &rows;
    laid_list_ = rows.number;
  }
  return laid_;
}

MyRecord my_record(const RecordingRows& rows, const MyMatches& me,
                   std::span<const uint32_t> among) {
  MyRecord out;
  std::map<std::string, RecordLine> maps, opponents;
  std::map<std::string, int64_t> named_s;  // when the name an opponent is shown by was last his
  std::vector<uint8_t> counted(rows.groups.all.size(), 0);
  for (const uint32_t row : among) {
    if (const int32_t c = rows.groups.copies_of[row]; c >= 0) {
      if (counted[static_cast<size_t>(c)] != 0) continue;
      counted[static_cast<size_t>(c)] = 1;
    }
    const Recording& r = *rows.list[row];
    const Mine m = look(r, me.names());
    if (m.result == MatchResult::not_mine) continue;
    const RecordedPlayer& p = r.facts.players[static_cast<size_t>(m.place)];
    add(out.total, m, p);
    RecordLine& map = maps[plain_letters(r.facts.map)];
    if (map.name.empty()) map.name = r.facts.map;
    add(map, m, p);
    if (m.opponent_plain.empty()) continue;
    RecordLine& other = opponents[m.opponent_plain];
    int64_t& when = named_s[m.opponent_plain];
    if (other.name.empty() || r.facts.when_s() > when) {
      other.name = m.opponent;
      when = r.facts.when_s();
    }
    add(other, m, p);
  }
  out.maps = most_first(maps);
  out.opponents = most_first(opponents);
  return out;
}

MyRecord my_record(const RecordingRows& rows, const MyMatches& me) {
  std::vector<uint32_t> all(rows.size());
  std::iota(all.begin(), all.end(), 0u);
  return my_record(rows, me, all);
}

}  // namespace ge::replay
