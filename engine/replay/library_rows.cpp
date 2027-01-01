// The recordings' rows, made: words folded to plain letters, a recording's fields written one after
// another, all rows' texts joined, and the five orders.
//
// ge:summary Recordings' words folded to plain letters, joined for the search, and put in order
// ge:keywords recording rows fold plain-letters accents orders date-words score-pairs
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#include "replay/library_rows.hpp"

#include <algorithm>
#include <numeric>
#include <utility>

#include "replay/demo_name.hpp"

namespace ge::replay {

namespace {

std::string two(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

// "2004-03-19 19 march 2004": both ways a date is asked for.
std::string date_words(const DemoClock& c) {
  constexpr std::string_view kMonths[] = {"january",   "february", "march",    "april",
                                          "may",       "june",     "july",     "august",
                                          "september", "october",  "november", "december"};
  const std::string year = std::to_string(c.year);
  return year + '-' + two(c.month) + '-' + two(c.day) + ' ' + std::to_string(c.day) + ' ' +
         std::string(kMonths[static_cast<size_t>(std::clamp(c.month, 1, 12) - 1)]) + ' ' + year;
}

// Each score between spaces, then each pair that is a result, both ways round: two teams', or the
// two players' of a duel.
void put_scores(const RecordingFacts& f, Recording& out) {
  std::vector<int32_t> sides, all;
  for (const RecordedTeam& t : f.teams)
    if (t.score != kNoFigure) sides.push_back(t.score);
  all = sides;
  std::vector<int32_t> played;
  for (const RecordedPlayer& p : f.players)
    if (!p.spectator && p.score != kNoFigure) played.push_back(p.score);
  all.insert(all.end(), played.begin(), played.end());
  if (sides.empty() && played.size() == 2) sides = played;
  out.text += ' ';
  for (const int32_t s : all) {
    out.text += std::to_string(s) + ' ';
    out.least = out.least == kNoFigure ? s : std::min(out.least, s);
    out.most = std::max(out.most, s);
  }
  for (size_t a = 0; a < sides.size() && sides.size() <= 8; a++)
    for (size_t b = 0; b < sides.size(); b++)
      if (a != b) out.text += std::to_string(sides[a]) + '-' + std::to_string(sides[b]) + ' ';
}

}  // namespace

std::vector<std::string_view> plain_names(const Recording& r, RecordingField field) {
  std::vector<std::string_view> out;
  std::string_view all(r.text);
  const uint32_t from = field == 0 ? 0 : r.ends[static_cast<size_t>(field) - 1];
  all = all.substr(from, r.ends[field] - from);
  for (size_t end = all.find('\n'); end != std::string_view::npos; end = all.find('\n')) {
    out.push_back(all.substr(0, end));
    all.remove_prefix(end + 1);
  }
  return out;
}

std::vector<MatchSide> match_sides(const Recording& r) {
  std::vector<MatchSide> out;
  const RecordingFacts& f = r.facts;
  std::vector<int> playing;
  for (size_t i = 0; i < f.players.size(); i++)
    if (!f.players[i].spectator) playing.push_back(static_cast<int>(i));
  if (playing.size() == 2 && !f.teamplay) {
    const std::vector<std::string_view> names = plain_names(r, kFieldPlayers);
    for (const int i : playing) {
      const RecordedPlayer& p = f.players[static_cast<size_t>(i)];
      out.push_back({p.name, std::string(names[static_cast<size_t>(i)]), p.score, {i}});
    }
    return out;
  }
  const std::vector<std::string_view> names = plain_names(r, kFieldTeams);
  std::vector<MatchSide> all(names.size());
  for (size_t t = 0; t < names.size(); t++) all[t].plain = names[t];
  for (size_t t = 0; t < f.teams.size(); t++) {
    if (r.team_of[t] < 0) continue;
    MatchSide& side = all[static_cast<size_t>(r.team_of[t])];
    side.name = f.teams[t].name;
    side.score = f.teams[t].score;
  }
  for (const int i : playing) {
    const int16_t t = r.team_of[f.teams.size() + static_cast<size_t>(i)];
    if (t < 0) continue;
    MatchSide& side = all[static_cast<size_t>(t)];
    if (side.name.empty()) side.name = f.players[static_cast<size_t>(i)].team;
    side.players.push_back(i);
  }
  for (MatchSide& side : all) {
    if (side.name.empty()) continue;  // a watcher's
    for (const int i : side.players) {
      const int32_t s = f.players[static_cast<size_t>(i)].score;
      if (!f.teams.empty() || s == kNoFigure) continue;
      side.score = side.score == kNoFigure ? s : side.score + s;
    }
    out.push_back(std::move(side));
  }
  if (out.size() < 2) out.clear();
  return out;
}

RecordingRef make_recording(RecordingFacts facts, const PlainName& plain, int64_t utc_offset_s) {
  auto out = std::make_shared<Recording>();
  const auto named = [&](const std::string& s) { return plain_letters(plain ? plain(s) : s); };
  std::string& text = out->text;
  const auto end = [&](RecordingField f) {
    text += '\0';
    out->ends[f] = static_cast<uint32_t>(text.size());
  };
  text += plain_letters(facts.name);
  end(kFieldName);
  text += plain_letters(facts.map);
  end(kFieldMap);
  text += plain_letters(facts.map_title);
  end(kFieldTitle);
  for (const RecordedPlayer& p : facts.players) text += named(p.name) + '\n';
  end(kFieldPlayers);
  std::vector<std::string> teams;
  const auto team = [&](const std::string& name) {
    std::string plain_name = named(name);
    const auto at = std::find(teams.begin(), teams.end(), plain_name);
    const auto place = static_cast<int16_t>(at - teams.begin());
    if (plain_name.empty()) return int16_t{-1};
    if (at == teams.end()) {
      text += plain_name + '\n';
      teams.push_back(std::move(plain_name));
    }
    return place;
  };
  for (const RecordedTeam& t : facts.teams) out->team_of.push_back(team(t.name));
  for (const RecordedPlayer& p : facts.players) out->team_of.push_back(team(p.team));
  end(kFieldTeams);
  text += named(facts.server);
  end(kFieldServer);
  text += plain_letters(facts.mode);
  end(kFieldMode);
  text += plain_letters(facts.event);
  end(kFieldEvent);
  text += plain_letters(facts.folder);
  end(kFieldFolder);
  text += date_words(demo_clock(facts.when_s(), utc_offset_s));
  end(kFieldDate);
  put_scores(facts, *out);
  end(kFieldScores);
  const int64_t local = facts.when_s() + utc_offset_s;
  out->day = (local >= 0 ? local : local - 86399) / 86400;
  out->recorder = named(facts.recorder);
  out->facts = std::move(facts);
  out->key = match_key(*out);
  return out;
}

std::shared_ptr<const RecordingRows> make_rows(std::vector<RecordingRef> list, uint64_t number) {
  auto out = std::make_shared<RecordingRows>();
  out->number = number;
  size_t bytes = 0;
  for (const RecordingRef& r : list) bytes += r->text.size();
  out->text.reserve(bytes);
  out->begin.reserve(list.size() + 1);
  for (const RecordingRef& r : list) {
    out->begin.push_back(static_cast<uint32_t>(out->text.size()));
    out->text += r->text;
  }
  out->begin.push_back(static_cast<uint32_t>(out->text.size()));
  for (const char c : out->text) out->often[static_cast<unsigned char>(c)]++;

  const auto field = [&](uint32_t row, RecordingField f) {
    const Recording& r = *list[row];
    const uint32_t from = f == 0 ? 0 : r.ends[static_cast<size_t>(f) - 1];
    return std::string_view(r.text).substr(from, r.ends[f] - from);
  };
  std::vector<uint32_t> by_name(list.size());
  std::iota(by_name.begin(), by_name.end(), 0u);
  std::stable_sort(by_name.begin(), by_name.end(), [&](uint32_t a, uint32_t b) {
    return field(a, kFieldName) < field(b, kFieldName);
  });
  // The others from there, so equals stand by name.
  const auto order = [&](RecordingOrder o, const auto& less) {
    std::vector<uint32_t>& to = out->orders[static_cast<size_t>(o) - 1];
    to = by_name;
    std::stable_sort(to.begin(), to.end(), less);
  };
  const auto by = [&](const auto& of) {
    return [&list, of](uint32_t a, uint32_t b) { return of(list[a]->facts) < of(list[b]->facts); };
  };
  order(kByDate, by([](const RecordingFacts& f) { return f.when_s(); }));
  order(kBySize, by([](const RecordingFacts& f) { return f.bytes; }));
  order(kByLength, by([](const RecordingFacts& f) { return f.duration_ms; }));
  order(kByMap, [&](uint32_t a, uint32_t b) { return field(a, kFieldMap) < field(b, kFieldMap); });
  out->orders[kByName - 1] = std::move(by_name);
  out->groups = group_recordings(list);
  out->list = std::move(list);
  return out;
}

}  // namespace ge::replay
