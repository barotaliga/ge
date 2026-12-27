// What the DEMOS page says of a recording: its row, how it ended, its board (demos_page.hpp).
//
// ge:summary A recording in words for DEMOS: its day, map, mode, final score, length, board
// ge:keywords demos words ended_words kept_board length_words demo-line final-score day duel teams
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "replay/demo_name.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace {

using ge::classic::plain_text;
using ge::replay::ReadState;
using ge::replay::RecordedPlayer;
using ge::replay::RecordingFacts;

// Two sides, the winner first: "SR vs TST" and "524-345", or no score where none is told.
EndedWords two(const std::string& a, int32_t x, int32_t y, const std::string& b) {
  if (y > x && x != ge::replay::kNoFigure) return two(b, y, x, a);
  EndedWords out{plain_text(a) + " vs " + plain_text(b), {}};
  if (x != ge::replay::kNoFigure && y != ge::replay::kNoFigure)
    out.score = std::to_string(x) + "-" + std::to_string(y);
  return out;
}

// The day a recording was played, on this computer's calendar; the file's own time when it does
// not say.
std::string day_words(const RecordingFacts& f) {
  namespace ch = std::chrono;
  const int64_t t = f.when_s();
  if (t == 0) return {};
  const int64_t wall = t + ge::replay::local_utc_offset(t);
  const ch::year_month_day d{ch::floor<ch::days>(ch::sys_seconds(ch::seconds(wall)))};
  char out[16];
  std::snprintf(out, sizeof out, "%04d-%02u-%02u", static_cast<int>(d.year()) % 10000,
                static_cast<unsigned>(d.month()), static_cast<unsigned>(d.day()));
  return out;
}

}  // namespace

std::string length_words(int64_t duration_ms) {
  if (duration_ms < 0) return {};
  const int64_t s = duration_ms / 1000;
  return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
}

EndedWords ended_words(const RecordingFacts& f) {
  if (f.teamplay && f.teams.size() == 2)
    return two(f.teams[0].name, f.teams[0].score, f.teams[1].score, f.teams[1].name);
  std::vector<const RecordedPlayer*> played;
  for (const RecordedPlayer& p : f.players)
    if (!p.spectator) played.push_back(&p);
  if (played.empty()) return {};
  std::ranges::stable_sort(played, std::ranges::greater{}, &RecordedPlayer::score);
  const RecordedPlayer& best = *played.front();
  if (played.size() == 2) return two(best.name, best.score, played[1]->score, played[1]->name);
  EndedWords out{plain_text(best.name), {}};
  if (played.size() == 1) return out;
  out.who += " and " + std::to_string(played.size() - 1) + " more";
  if (best.score != ge::replay::kNoFigure) out.score = std::to_string(best.score);
  return out;
}

Scoreboard kept_board(const RecordingFacts& f) {
  Scoreboard b;
  b.teamplay = f.teamplay;
  if (f.duration_ms > 0) {
    b.minutes = static_cast<int>(f.duration_ms / 60000);
    b.seconds = static_cast<int>(f.duration_ms / 1000 % 60);
  }
  const auto told = [](int v) { return v == ge::replay::kNoFigure ? 0 : v; };
  for (const RecordedPlayer& p : f.players) {
    ScoreRow r;
    r.name = p.name;
    r.team = f.teamplay ? p.team : std::string();
    r.score = told(p.score);
    r.ping_ms = told(p.ping);
    r.minutes = told(p.minutes);
    r.spectator = p.spectator;
    b.add(std::move(r), {p.top, p.bottom});
  }
  return b;
}

DemoLine DemosPage::line(int i) const {
  DemoLine l;
  const RecordingFacts* f = row(i);
  if (f == nullptr) return l;
  l.refused = f->read == ReadState::refused;
  l.day = day_words(*f);
  l.map = plain_text(f->map);
  l.mode = plain_text(f->mode);
  EndedWords e = ended_words(*f);
  l.named = e.who.empty();
  l.who = l.named ? f->name : e.who;
  l.score = std::move(e.score);
  if (const ge::replay::RecordingMark* m = mark(i); m != nullptr) {
    if (m->favourite) l.who.insert(0, "* ");
    l.watched = m->finished;
  }
  l.ended = l.score.empty() ? l.who : l.who + " " + l.score;
  return l;
}

std::string played_on(const RecordingFacts& f) {
  return plain_text(f.map_title.empty() ? f.map : f.map_title);
}

std::string DemosPage::about() const {
  const RecordingFacts* f = selection();
  if (f == nullptr) return {};
  if (f->read == ReadState::refused) return f->why;
  std::string out;
  const auto add = [&](const std::string& s) {
    if (!s.empty()) out += (out.empty() ? "" : "  ") + s;
  };
  add(day_words(*f));
  if (!board_) add(played_on(*f));
  add(plain_text(f->mode));
  add(length_words(f->duration_ms));
  if (selection_on_net())
    add("on the net" + (f->bytes > 0
                            ? ", " + std::to_string((f->bytes + (uint64_t{1} << 19)) >> 20) + " MB"
                            : std::string()));
  add(belongs_words());
  add(mark_words());
  add(plain_text(f->server));
  return out;
}

}  // namespace shooters_edge::menu
