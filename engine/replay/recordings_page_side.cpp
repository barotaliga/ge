// The recordings page's panel lists: the moments of the row picked, its players to watch through,
// the player's own matches summed up, what belongs with it, and ways to hand it on. Each row has a
// short lead, words and a name, and one meaning ENTER or a click takes.
//
// ge:summary The recordings page's panel lists: moments, players, own matches, together, share
// ge:keywords recordings-page demos-page panel-lists highlights watch-through-a-player my-matches
// ge:keywords series copies share-a-demo won-lost
// ge:skill ui replay
// ge:test tests/replay_recordings_page_side_test.cpp
#include <algorithm>

#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {

constexpr int64_t kClipAfterMs = 4'000, kClipLeastMs = 8'000;

// A clip's file name: no mark in it that ends or parts a name.
std::string without_marks(std::string s) {
  std::erase_if(s, [](char c) { return c == ',' || c == ':' || c == '.' || c == ';'; });
  return s;
}

}  // namespace

RecordingsSide RecordingsPage::side() const { return st_->side; }
std::string RecordingsPage::side_title() const { return st_->side_title; }
std::string RecordingsPage::side_note() const { return st_->side_note; }
const std::vector<RecordingsPage::SideRow>& RecordingsPage::side_rows() const {
  return st_->side_rows;
}
size_t RecordingsPage::side_selected() const { return st_->side_at; }
int64_t RecordingsPage::moment_picked() const {
  return st_->side_at < st_->side_acts.size() ? st_->side_acts[st_->side_at].moment_ms : -1;
}
const RecordingStory* RecordingsPage::story() const { return st_->told; }

bool RecordingsPage::State::has_side(RecordingsSide s) const {
  switch (s) {
    case RecordingsSide::moments:
    case RecordingsSide::players:
      return setup.story != nullptr;
    case RecordingsSide::record:
      return mine() != nullptr && !mine()->names().empty();
    default:
      return true;
  }
}

void RecordingsPage::State::open_side(RecordingsSide s) {
  if (!has_side(s) || (picked() == nullptr && s != RecordingsSide::record)) return;
  side = s;
  side_who.clear();
  side_opponents = false;
  side_at = side_top = 0;
  side_of.clear();
  build_side();
}

// The panel's list for the row picked as it is now; the row picked in it stays by its place.
void RecordingsPage::State::build_side() {
  const RecordingFacts* f = picked();
  // Another row picked while a list of a file's own stands: one on the net has no such list yet.
  if (f != nullptr && on_the_net(*f) &&
      (side == RecordingsSide::moments || side == RecordingsSide::players ||
       side == RecordingsSide::share))
    side = RecordingsSide::scores;
  told = f != nullptr && setup.story && side != RecordingsSide::scores ? setup.story(*f) : nullptr;
  side_rows.clear();
  side_acts.clear();
  side_note.clear();
  side_title.clear();
  if (side == RecordingsSide::scores) return;
  if (f == nullptr && side != RecordingsSide::record) {
    side = RecordingsSide::scores;
    return;
  }
  const std::string now = side == RecordingsSide::record ? std::string("mine") : f->path;
  const bool begins = now != side_of;
  side_of = now;
  if (begins) {
    side_at = side_top = 0;
    side_who.clear();
  }
  switch (side) {
    case RecordingsSide::moments:
      tell_moments();
      break;
    case RecordingsSide::players:
      tell_players();
      break;
    case RecordingsSide::record:
      tell_record();
      break;
    case RecordingsSide::together:
      tell_together();
      break;
    case RecordingsSide::share:
      tell_share();
      break;
    case RecordingsSide::scores:
      break;
  }
  if (begins && side == RecordingsSide::together)
    for (size_t i = 0; i < side_acts.size(); i++) {  // on the match itself, or a copy of it
      const RecordingRows& rows = rows_of(found[at]);
      const uint32_t a = side_acts[i].found.row, b = found[at].row;
      const std::vector<int32_t>& copies = rows.groups.copies_of;
      if (a != b && (copies[a] < 0 || copies[a] != copies[b])) continue;
      side_at = i;
      break;
    }
  side_at = std::min(side_at, side_rows.empty() ? 0 : side_rows.size() - 1);
}

void RecordingsPage::State::tell_moments() {
  side_title = side_who.empty() ? "MOMENTS" : "MOMENTS OF " + side_who;
  if (told == nullptr || told->state == RecordingStory::State::reading) {
    side_note = "Reading the demo ...";
    return;
  }
  if (told->state == RecordingStory::State::failed) {
    side_note = "This demo could not be read.";
    return;
  }
  for (const RecordingMoment& m : told->moments) {
    if (!side_who.empty() && m.who != side_who) continue;
    side_rows.push_back({clock_text(m.at_ms), m.what, plain ? plain(m.who) : m.who});
    side_acts.push_back(
        {.kind = Act::Kind::from, .from_ms = m.from_ms, .moment_ms = m.at_ms, .found = found[at]});
  }
  if (side_rows.empty()) side_note = "No highlights in this one.";
}

void RecordingsPage::State::tell_players() {
  side_title = "WATCH THROUGH A PLAYER";
  if (tell_recorders()) return;
  if (told == nullptr || told->state == RecordingStory::State::reading) {
    side_note = "Reading the demo ...";
    return;
  }
  if (told->state == RecordingStory::State::failed) {
    side_note = "This demo could not be read.";
    return;
  }
  if (told->one_view) {
    side_note = "One player's view.";
    return;
  }
  for (const RecordingEyes& e : told->players) {
    side_rows.push_back({e.score == kNoFigure ? "" : std::to_string(e.score),
                         plain ? plain(e.name) : e.name, plain ? plain(e.team) : e.team});
    side_acts.push_back(
        own_view(e.name, {.kind = Act::Kind::eyes, .eyes = e.number, .found = found[at]}));
  }
}

// His matches in all, then by map or by opponent. The game's own files are counted only while he
// has none.
void RecordingsPage::State::tell_record() {
  side_title = side_opponents ? "MY MATCHES BY OPPONENT" : "MY MATCHES BY MAP";
  const RecordingRows& rows = read->size() > 0 ? *read : *shipped;
  const MyRecord all = my_record(rows, *mine());
  std::string names;
  for (const std::string& n : mine()->names()) names += (names.empty() ? "" : ", ") + n;
  side_note = "Matches of " + names + ".";
  const auto line = [&](const RecordLine& r, const std::string& name, std::string ask) {
    side_rows.push_back(
        {std::to_string(r.matches), name, std::to_string(r.won) + "-" + std::to_string(r.lost)});
    side_acts.push_back({.kind = Act::Kind::ask, .words = std::move(ask)});
  };
  line(all.total, "ALL", "is:mine");
  if (!side_opponents) {
    for (const RecordLine& r : all.maps) line(r, r.name, "is:mine map:" + r.name);
    return;
  }
  // An opponent alone is asked for in a duel's own mode: he may have been in a team game too.
  const std::span<const MatchResult> mine_in = mine()->over(rows);
  const auto ask_for = [&](const std::string& opponent) {
    const std::string sought = plain_letters(plain ? plain(opponent) : opponent);
    for (size_t i = 0; i < rows.size() && i < mine_in.size(); i++) {
      if (mine_in[i] == MatchResult::not_mine) continue;
      for (const MatchSide& s : match_sides(*rows.list[i]))
        if (s.plain == sought)
          return rows[i].teams.empty()
                     ? "is:mine player:\"" + sought + '"' +
                           (rows[i].mode.empty() ? "" : " mode:\"" + rows[i].mode + '"')
                     : "is:mine team:\"" + sought + '"';
    }
    return "is:mine \"" + sought + '"';
  };
  for (const RecordLine& r : all.opponents)
    line(r, plain ? plain(r.name) : r.name, ask_for(r.name));
}

// The maps of its series, then the other recordings of the same match.
void RecordingsPage::State::tell_together() {
  side_title = "WHAT BELONGS TOGETHER";
  const Found here = found[at];
  const RecordingRows& rows = rows_of(here);
  const auto add = [&](SideRow row, uint32_t of) {
    side_rows.push_back(std::move(row));
    side_acts.push_back({.kind = Act::Kind::play, .found = {of, here.in}});
  };
  if (const int32_t s = rows.groups.series_of[here.row]; s >= 0) {
    const RecordingGroup& series = rows.groups.all[static_cast<size_t>(s)];
    for (size_t i = 0; i < series.rows.size(); i++) {
      const RecordingFacts& f = rows[series.rows[i]];
      const std::vector<std::string> who = who_played(f, plain);
      const std::string score = score_text(f);
      add({std::to_string(i + 1), f.map + (score.empty() ? "" : " " + score),
           who.empty() ? std::string() : who[0]},
          series.rows[i]);
    }
  }
  if (const int32_t c = rows.groups.copies_of[here.row]; c >= 0) {
    std::vector<std::string> said;
    for (const uint32_t row : rows.groups.all[static_cast<size_t>(c)].rows) {
      if (row == here.row) continue;
      const RecordingFacts& f = rows[row];
      std::string whose = f.recorder.empty() ? std::string("everyone's view")
                                             : (plain ? plain(f.recorder) : f.recorder) + "'s view";
      if (std::find(said.begin(), said.end(), whose) != said.end()) whose = f.name;
      said.push_back(whose);
      add({"", whose, length_text(f)}, row);
    }
  }
  if (side_rows.empty()) side_note = "This demo stands alone: no series, no other recording.";
}

void RecordingsPage::State::tell_share() {
  side_title = "SHARE";
  const RecordingFacts& f = facts(found[at]);
  const std::string name = shared_name(f, plain, setup.cvars);
  side_rows.push_back({"copy", name + whole_ending(f.name), ""});
  side_acts.push_back(
      {.kind = Act::Kind::copy, .words = name + whole_ending(f.name), .found = found[at]});
  if (!setup.story || !setup.films.make) return;
  if (told == nullptr || told->state == RecordingStory::State::reading) {
    side_rows.push_back({"clip", "looking for the best moment ...", ""});
    side_acts.push_back({.kind = Act::Kind::clip, .from_ms = -1, .found = found[at]});
    return;
  }
  const auto best = std::max_element(
      told->moments.begin(), told->moments.end(),
      [](const RecordingMoment& a, const RecordingMoment& b) { return a.worth < b.worth; });
  if (best == told->moments.end()) return;
  const std::string who = plain ? plain(best->who) : best->who;
  side_rows.push_back({"clip", best->what, who + " " + clock_text(best->at_ms)});
  side_acts.push_back({.kind = Act::Kind::clip,
                       .from_ms = best->from_ms,
                       .to_ms = std::max(best->at_ms + kClipAfterMs, best->from_ms + kClipLeastMs),
                       .eyes = best->player,
                       .words = without_marks(name + " " + who + " " + best->what),
                       .found = found[at]});
}

void RecordingsPage::State::turn_side(int by) {
  if (side == RecordingsSide::record) {
    side_opponents = !side_opponents;
    side_at = side_top = 0;
    return;
  }
  if (side != RecordingsSide::moments || told == nullptr) return;
  std::vector<std::string> who{""};
  for (const RecordingMoment& m : told->moments)
    if (!m.who.empty() && std::find(who.begin(), who.end(), m.who) == who.end())
      who.push_back(m.who);
  const auto now = static_cast<size_t>(std::find(who.begin(), who.end(), side_who) - who.begin());
  side_who =
      who[(now + who.size() + static_cast<size_t>(by + static_cast<int>(who.size()))) % who.size()];
  side_at = side_top = 0;
}

RecordingsResult RecordingsPage::State::press_side(const RecordingsInput& in) {
  if (in.left || in.right) {
    turn_side(in.right ? 1 : -1);
    return RecordingsResult::none;
  }
  if (in.click && boxes.graph.w > 0 && boxes.graph.contains(in.pointer.x, in.pointer.y) &&
      told != nullptr && told->graph_time) {
    const int64_t at_ms = told->graph_time(boxes.graph, in.pointer);
    if (at_ms >= 0) return play(found[at], {.from_ms = at_ms});
  }
  side_at = stepped(side_at, side_rows.size(), in, side_fits);
  bool on = false;
  if (in.pointer_moved || in.click)
    for (size_t k = 0; k < boxes.side.size(); k++)
      if (boxes.side[k].contains(in.pointer.x, in.pointer.y) && k + side_top < side_rows.size()) {
        side_at = k + side_top;
        on = true;
      }
  if (side_at >= side_acts.size() || !(in.accept || (in.click && on)))
    return RecordingsResult::none;
  return act(Act(side_acts[side_at]));
}

RecordingsResult RecordingsPage::State::act(const Act& a) {
  switch (a.kind) {
    case Act::Kind::from:
      return play(a.found, {.from_ms = a.from_ms});
    case Act::Kind::eyes:
      return play(a.found, {.from_ms = 0, .eyes = a.eyes, .who = a.who});
    case Act::Kind::play:
      return play(a.found, {.from_ms = goes_on_at(facts(a.found))});
    case Act::Kind::ask:
      words = a.words;
      side = RecordingsSide::scores;
      place_at = 0;
      find_again();
      break;
    case Act::Kind::copy:
      copy_out(a.found, a.words);
      break;
    case Act::Kind::clip:
      if (a.from_ms >= 0) make_film(facts(a.found), a);
      break;
  }
  return RecordingsResult::none;
}

}  // namespace ge::replay
