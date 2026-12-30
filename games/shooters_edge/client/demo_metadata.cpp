// A recording walked once for its metadata (demo_metadata.hpp): the frames read into people and
// matches. Written out as the standard's document in demo_metadata_write.cpp.
//
// ge:summary The frames of a recording gathered into people, their stays, and the matches played
// ge:keywords demo-metadata demo-gather begin_match end_match seats stretches obituaries warmup
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#include "shooters_edge/client/demo_metadata.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/client_module.hpp"

namespace shooters_edge::client {

namespace {

using ge::classic::plain_text;

constexpr double kClosing = 2;      // scores still settle this long after a match, s
constexpr double kLoading = 30;     // back this soon round a level's load: never left, s
constexpr double kTwice = 15;       // two words of one beginning, s
constexpr double kBlink = 0.5;      // shorter than this is the way in, not a stay, s
constexpr double kNoMatch = 10;     // a match shorter than this with nothing done in it is none, s
constexpr size_t kMostLine = 4096;  // a line never ended

bool idle(const GatherMatch& m) {
  return std::ranges::all_of(m.rows, [](const GatherRow& r) { return r.score.value_or(0) == 0; });
}

}  // namespace

// --- people --------------------------------------------------------------------------------------

void DemoGather::stretch(const Seat& seat) {
  std::vector<md::Stretch>& all = people[static_cast<size_t>(seat.person)].present;
  const auto now = static_cast<int64_t>(std::llround(line_.t * 1000));
  const std::string as = seat.spectator ? "spectator" : "player";
  if (!all.empty()) {
    md::Stretch& last = all.back();
    const bool same = last.as == as && last.team.value_or("") == seat.raw_team;
    const auto level = static_cast<int64_t>(level_s_ * 1000);
    const bool loading = last.to_ms <= level + 1000 && now >= level &&
                         now - last.to_ms <= static_cast<int64_t>(kLoading * 1000);
    if (same && (now - last.to_ms <= 1000 || (level_ > 1 && loading))) {
      last.to_ms = now;
      return;
    }
    if (static_cast<double>(last.to_ms - last.from_ms) < kBlink * 1000 && now - last.to_ms <= 1000)
      all.pop_back();
  }
  md::Stretch& s = all.emplace_back();
  s.from_ms = s.to_ms = now;
  // Two of them in the first moments are one that was there from the start.
  if (static_cast<double>(now) < kBlink * 1000) s.from_ms = 0;
  s.as = as;
  if (!seat.raw_team.empty()) s.team = seat.raw_team;
}

void DemoGather::sit(Seat& seat, size_t slot, const DemoState& s) {
  seat.raw_name = s.names[slot];
  seat.raw_team = s.teams[slot];
  seat.user = s.user[slot];
  seat.spectator = s.spectator[slot];
  seat.person = -1;
  for (size_t i = 0; i < people.size() && seat.person < 0; i++)
    if (people[i].raw_name == seat.raw_name && std::ranges::none_of(seats_, [&](const Seat& o) {
          return o.person == static_cast<int>(i);
        }))
      seat.person = static_cast<int>(i);
  if (seat.person < 0) {
    seat.person = static_cast<int>(people.size());
    people.emplace_back().raw_name = seat.raw_name;
  }
  stretch(seat);
}

void DemoGather::leave(Seat& seat) {
  if (seat.person >= 0)
    people[static_cast<size_t>(seat.person)].present.back().to_ms =
        static_cast<int64_t>(std::llround(line_.t * 1000));
  seat = {};
}

void DemoGather::seats(const DemoState& s) {
  // Those who left first, so that one who comes back in another slot is known again.
  for (size_t k = 0; k < seats_.size(); k++) {
    Seat& seat = seats_[k];
    if (seat.person < 0) continue;
    const bool gone = s.names[k].empty() || words_.nobody(s, k) || seat.user != s.user[k];
    if (gone) leave(seat);
  }
  for (size_t k = 0; k < seats_.size(); k++) {
    Seat& seat = seats_[k];
    if (s.names[k].empty() || words_.nobody(s, k)) continue;
    if (seat.person < 0) {
      sit(seat, k, s);
    } else if (seat.raw_name != s.names[k]) {
      GatherPerson& p = people[static_cast<size_t>(seat.person)];
      if (std::ranges::find(p.other_names, p.raw_name) == p.other_names.end())
        p.other_names.push_back(p.raw_name);
      std::erase(p.other_names, s.names[k]);
      p.raw_name = seat.raw_name = s.names[k];
    }
    GatherPerson& p = people[static_cast<size_t>(seat.person)];
    if (seat.raw_team != s.teams[k] || seat.spectator != s.spectator[k]) {
      p.present.back().to_ms = static_cast<int64_t>(std::llround(line_.t * 1000));
      seat.raw_team = s.teams[k];
      seat.spectator = s.spectator[k];
      stretch(seat);
    }
    p.present.back().to_ms = static_cast<int64_t>(std::llround(line_.t * 1000));
    p.top = s.top[k];
    p.bottom = s.bottom[k];
    p.coloured = true;
  }
}

// --- matches -------------------------------------------------------------------------------------

GatherRow& DemoGather::row_of(GatherMatch& m, size_t person) {
  for (GatherRow& r : m.rows)
    if (r.person == person) return r;
  GatherRow& r = m.rows.emplace_back();
  r.person = person;
  return r;
}

GatherRow* DemoGather::row_named(GatherMatch& m, std::string_view plain, bool make) {
  GatherRow* found = nullptr;
  for (GatherRow& r : m.rows)
    if (plain_text(people[r.person].raw_name) == plain) {
      // One who left and another in the match under his name: the line is of the one who is there.
      if (found == nullptr || found->left) found = &r;
    }
  if (found != nullptr || !make || plain.empty()) return found;
  GatherRow& r = m.rows.emplace_back();
  r.person = people.size();
  r.left = true;
  people.emplace_back().raw_name = std::string(plain);
  return &r;
}

GatherRow& DemoGather::row_raw(GatherMatch& m, std::string_view raw) {
  for (GatherRow& r : m.rows)
    if (people[r.person].raw_name == raw) return r;
  for (size_t i = 0; i < people.size(); i++)
    if (people[i].raw_name == raw ||
        std::ranges::find(people[i].other_names, raw) != people[i].other_names.end())
      return row_of(m, i);
  people.emplace_back().raw_name = std::string(raw);
  GatherRow& r = row_of(m, people.size() - 1);
  r.left = true;
  return r;
}

void DemoGather::team_score(GatherMatch& m, std::string_view plain, int64_t score) {
  for (GatherTeam& t : m.teams)
    if (plain_text(t.raw_name) == plain) {
      t.told_score = score;
      return;
    }
  for (const GatherRow& r : m.rows)
    if (plain_text(r.raw_team) == plain) {
      m.teams.push_back({r.raw_team, score});
      return;
    }
}

void DemoGather::open_match() {
  running_ = true;
  GatherMatch& m = matches_.emplace_back();
  m.map = state_->map;
  m.title = state_->title;
  m.begin_s = m.end_s = line_.t;
}

// The newest match is over, or its level is: kept, unless it was none.
void DemoGather::close_match() {
  running_ = false;
  closing_until_ = -1;
  if (matches_.empty()) return;
  const GatherMatch& m = matches_.back();
  const bool wait = !m.told_begin && !m.told_end && !m.going_already && waited_;
  const bool nothing = m.end_s - m.begin_s < kNoMatch && !m.scored;
  if (wait || nothing) matches_.pop_back();
}

void DemoGather::begin_match() {
  if (running_) {
    GatherMatch& m = matches_.back();
    if (m.told_begin && line_.t - m.begin_s < kTwice) return;
    // What went before: a match that a restart broke off, or the wait for this one.
    if (m.told_begin) m.end = "aborted";
    m.end_s = line_.t;
    if (!m.told_begin && !m.going_already) {
      matches_.pop_back();
      running_ = false;
    }
  }
  if (!matches_.empty() && (running_ || closing_until_ >= 0)) close_match();
  open_match();
  matches_.back().told_begin = true;
}

void DemoGather::going_already() {
  if (!running_) open_match();
  GatherMatch& m = matches_.back();
  if (m.told_begin) return;
  m.going_already = true;
  m.begin_s = level_ <= 1 ? 0 : level_s_;
}

void DemoGather::end_match(std::string_view end) {
  if (!running_) return;
  GatherMatch& m = matches_.back();
  // The end of a wait nobody told of is no match's.
  if (!m.told_begin && !m.going_already && waited_) return;
  m.told_end = true;
  m.end_s = line_.t;
  m.end = end;
  if (m.pause) {
    m.pause->to_ms = static_cast<int64_t>(std::llround(line_.t * 1000));
    m.pauses.push_back(*m.pause);
    m.pause.reset();
  }
  running_ = false;
  closing_until_ = line_.t + kClosing;
  for (GatherRow& r : m.rows)
    r.left = r.left || std::ranges::none_of(seats_, [&](const Seat& s) {
               return s.person == static_cast<int>(r.person) && !s.spectator;
             });
}

void DemoGather::dated(std::string_view date, double at_s, std::string_view source) {
  if (date.empty()) return;
  // A better source stands: the first of its kind.
  const auto rank = [](std::string_view w) { return w == md::kInferred ? 0 : 1; };
  if (!start_.empty() && rank(source) <= rank(start_source_) && start_.size() >= date.size())
    return;
  start_ = date_moved(date, -std::llround(at_s));
  start_source_ = source;
}

void DemoGather::death_seen(size_t slot) {
  if (!running_ || slot >= seats_.size()) return;
  const Seat& s = seats_[slot];
  if (s.person >= 0 && !s.spectator)
    row_of(matches_.back(), static_cast<size_t>(s.person)).counted.deaths_seen++;
}

void DemoGather::levels(const DemoState& s) {
  if (s.levels == level_ || s.map.empty()) return;
  if (running_) {
    GatherMatch& m = matches_.back();
    m.end_s = line_.t;
    // The map changed under a match that was told to begin and not to end.
    if (m.told_begin) m.end = "aborted";
  }
  if (running_ || closing_until_ >= 0) close_match();
  level_ = s.levels;
  level_s_ = line_.t;
  waited_ = false;
  if (std::ranges::find(maps_, s.map) == maps_.end()) maps_.push_back(s.map);
  open_match();
}

// The running match's time and scores.
void DemoGather::play(const DemoState& s, double dt) {
  if (!running_) return;
  GatherMatch& m = matches_.back();
  m.end_s = line_.t;
  const auto now = static_cast<int64_t>(std::llround(line_.t * 1000));
  if (s.paused && !m.pause) m.pause = md::Pause{.from_ms = now, .to_ms = now, .more = {}};
  if (!s.paused && m.pause) {
    m.pause->to_ms = now;
    m.paused_s += static_cast<double>(now - m.pause->from_ms) / 1000;
    m.pauses.push_back(*m.pause);
    m.pause.reset();
  }
  for (GatherRow& r : m.rows) r.left = true;
  for (size_t k = 0; k < seats_.size(); k++) {
    const Seat& seat = seats_[k];
    if (seat.person < 0 || seat.spectator) continue;
    GatherRow& r = row_of(m, static_cast<size_t>(seat.person));
    if (r.score && *r.score != s.frags[k]) m.scored = true;
    // The recording began in the middle of it.
    if (level_ <= 1 && !m.told_begin && line_.t < 1 && s.frags[k] != 0) m.going_already = true;
    r.score = s.frags[k];
    if (s.ping[k] > 0) r.ping = s.ping[k];
    r.raw_team = seat.raw_team;
    r.left = false;
    if (!s.paused) r.played_s += dt;
  }
}

// The match just ended: the last kills still reach the scoreboard, until the server empties it.
void DemoGather::closing(const DemoState& s) {
  if (running_ || closing_until_ < 0 || matches_.empty()) return;
  GatherMatch& m = matches_.back();
  if (s.intermission && m.intermission_s < 0) m.intermission_s = line_.t;
  if (line_.t > closing_until_) return;
  bool any = false;
  for (size_t k = 0; k < seats_.size(); k++)
    any = any || (seats_[k].person >= 0 && !seats_[k].spectator && s.frags[k] != 0);
  if (!any && !idle(m)) {
    closing_until_ = 0;  // emptied: what stands is final, though its closing words may still come
    return;
  }
  for (size_t k = 0; k < seats_.size(); k++)
    for (GatherRow& r : m.rows)
      if (seats_[k].person == static_cast<int>(r.person) && !seats_[k].spectator && !r.left)
        r.score = s.frags[k];
}

// --- lines ---------------------------------------------------------------------------------------

void DemoGather::death(const ge::shooter::Obituary& o) {
  using Kind = ge::shooter::FragKind;
  GatherMatch& m = matches_.back();
  GatherRow* victim = o.victim.empty() ? nullptr : row_named(m, o.victim);
  GatherRow* killer = o.killer.empty() ? nullptr : row_named(m, o.killer);
  const std::string name(o.kind == Kind::world ? "" : words_.weapon(o.weapon));
  const auto weapon = [&](GatherRow& r) -> CountedWeapon* {
    return name.empty() ? nullptr : &r.counted.weapons[name];
  };
  // Some mods word a team mate's death like any other.
  const bool mates =
      o.kind == Kind::teamkill ||
      (m.teamplay && o.kind == Kind::frag && victim != nullptr && killer != nullptr &&
       !victim->raw_team.empty() && victim->raw_team == killer->raw_team);
  if (victim != nullptr) {
    victim->counted.deaths++;
    if (CountedWeapon* w = weapon(*victim); w != nullptr && o.kind == Kind::frag) w->deaths++;
    if (o.kind == Kind::self) {
      victim->counted.suicides++;
      if (CountedWeapon* w = weapon(*victim)) w->suicides++;
    }
    if (o.kind == Kind::world) victim->counted.world_deaths++;
    if (mates && killer == nullptr) m.unnamed_killers.push_back(victim->raw_team);
  }
  if (killer == nullptr) return;
  if (mates) {
    killer->counted.team_kills++;
    if (CountedWeapon* w = weapon(*killer)) w->team_kills++;
    if (victim == nullptr) m.unnamed_victims.push_back(killer->raw_team);
  } else if (o.kind == Kind::frag) {
    killer->counted.kills++;
    if (CountedWeapon* w = weapon(*killer)) w->kills++;
  }
}

void DemoGather::told_line(int level, std::string_view raw) {
  if (raw.empty()) return;
  const std::string plain = plain_text(raw);
  words_.line(*this, level, raw, plain);
  if (!running_ || level == 3 || raw.front() == '\x01') return;
  std::vector<std::string> names;
  for (const Seat& s : seats_)
    if (s.person >= 0 && !s.spectator) names.push_back(plain_text(s.raw_name));
  if (const auto o = words_.book.read(plain, names)) death(*o);
}

// A server prints a line in pieces, a name and then what became of him.
void DemoGather::lines(const DemoState& s) {
  for (const DemoPrint& p : s.prints) {
    std::string& so_far = partial_[static_cast<size_t>(p.level) & 7];
    so_far += p.text;
    size_t at = 0;
    for (size_t end = so_far.find('\n'); end != std::string::npos; end = so_far.find('\n', at)) {
      told_line(p.level, std::string_view(so_far).substr(at, end - at));
      at = end + 1;
    }
    so_far.erase(0, at);
    if (so_far.size() > kMostLine) so_far.clear();
  }
}

// --- the walk ------------------------------------------------------------------------------------

void DemoGather::look(Demo& d) {
  const DemoState& s = d.state;
  state_ = &s;
  const double before = line_.t;
  line_.frame(s, s.levels != level_);
  if (s.map.empty()) return;
  levels(s);
  seats(s);
  play(s, line_.t - before);
  lines(s);
  words_.frame(*this, d);
  if (s.intermission && running_) {
    end_match();
    if (!running_) matches_.back().intermission_s = line_.t;
  }
  closing(s);
}

bool DemoGather::read(Demo& d, md::Demo& out, std::string& error) {
  words_.open(*this, d);
  DemoRead r = DemoRead::frame;
  do {
    look(d);
    r = next_frame(d, error);
  } while (r == DemoRead::frame);
  if (running_) {
    GatherMatch& m = matches_.back();
    m.cut_end = true;
    m.end_s = line_.t;
  }
  words_.close(*this, d);
  if (running_ || closing_until_ >= 0) close_match();
  write(d, out);
  return r == DemoRead::end;
}

bool read_demo_metadata(std::span<const uint8_t> file, DemoWords& words, md::Demo& out,
                        std::string& error) {
  Demo d;
  if (!open_demo({file.begin(), file.end()}, d, error)) return false;
  return DemoGather(words).read(d, out, error);
}

std::vector<md::DemoReader> demo_metadata_readers() {
  std::vector<md::DemoReader> all;
  for (const ClientModule* m : client_modules())
    for (const md::DemoReader* r : m->metadata_readers) all.push_back(*r);
  return all;
}

}  // namespace shooters_edge::client
