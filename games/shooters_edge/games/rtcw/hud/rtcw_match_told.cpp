// ge:summary Reading a match's texts, its server words and its lines of chat for the HUD
// ge:keywords rtcw multiplayer rtcw_match_texts rtcw_match_word rtcw_match_say word-wrap
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"

#include <algorithm>
#include <cstdlib>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"

namespace shooters_edge::hud {

namespace {

namespace g3 = ge::gen3;

// The texts' numbers in the multiplayer release.
struct TextNumbers {
  size_t server = 0, count = 5, vote = 8, begun = 13, match = 15, winner = 16, about = 17,
         goals = 18, held = 24, stage = 36, players = 576, places = 640, spawns = 832;
};
constexpr TextNumbers kText;
constexpr size_t kMostGoals = 6, kPlaces = 192;
constexpr int32_t kMostSpawns = 16;

struct Texts {
  std::span<const std::string> all;
  const std::string& at(size_t n) const {
    static const std::string kNone;
    return n < all.size() ? all[n] : kNone;
  }
  int32_t whole(size_t n) const { return g3::packet_number(at(n)); }
  int32_t whole(size_t n, std::string_view key) const {
    return g3::packet_number(g3::packet_info_value(at(n), key));
  }
  float real(size_t n, std::string_view key) const {
    return std::strtof(g3::packet_info_value(at(n), key).c_str(), nullptr);
  }
  std::string text(size_t n, std::string_view key) const {
    return g3::packet_info_value(at(n), key);
  }
};

RtcwMatchStage stage_of(int32_t told) {
  constexpr int32_t kLast = int32_t(RtcwMatchStage::waiting);
  return told > 0 && told <= kLast ? RtcwMatchStage(told) : RtcwMatchStage::fought;
}

using Words = std::span<const std::string>;
int32_t number(Words w, size_t n) { return n < w.size() ? g3::packet_number(w[n]) : 0; }
bool a_client(int32_t n) { return n >= 0 && size_t(n) < kRtcwMatchPlayers; }

// Rows of `Fields` numbers each from `w[first]` on, `told` of them, as many as came whole.
template <size_t kFields, class F>
void each_row(Words w, size_t first, int32_t told, F&& take) {
  for (int32_t n = 0; n < told && first + kFields <= w.size(); ++n, first += kFields) {
    std::array<int32_t, kFields> row;
    for (size_t k = 0; k < kFields; ++k) row[k] = number(w, first + k);
    if (a_client(row[0])) take(row);
  }
}

void take_side(RtcwMatchTold& m, Words w, int32_t /*time*/) {
  m.looked_client = number(w, 1);
  m.looked_health = number(w, 2);
  m.mates.clear();
  each_row<5>(w, 4, number(w, 3), [&m](const std::array<int32_t, 5>& r) {
    m.mates.push_back(
        {.client = r[0], .place = r[1], .health = r[2], .powers = r[3], .play_as = r[4]});
  });
}

void take_scores(RtcwMatchTold& m, Words w, int32_t /*time*/) {
  m.side_scores = {number(w, 2), number(w, 3)};
  m.rows.clear();
  each_row<8>(w, 4, number(w, 1), [&m](const std::array<int32_t, 8>& r) {
    m.rows.push_back({.client = r[0],
                      .score = r[1],
                      .ping = r[2],
                      .minutes = r[3],
                      .flags = r[4],
                      .powers = r[5],
                      .play_as = r[6],
                      .lives = r[7]});
  });
}

void take_complaint(RtcwMatchTold& m, Words w, int32_t time) {
  constexpr int32_t kAskedMs = 20000, kAnsweredMs = 10000;
  m.complaint_about = number(w, 1);
  m.complaint_until = time + (m.complaint_about < 0 ? kAnsweredMs : kAskedMs);
}

struct Answer {
  std::string_view word;
  void (*take)(RtcwMatchTold&, Words, int32_t);
};
constexpr Answer kAnswers[] = {
    {"tinfo", take_side}, {"scores", take_scores}, {"complaint", take_complaint}};

}  // namespace

RtcwMatchTexts rtcw_match_texts(std::span<const std::string> texts) {
  const Texts t{texts};
  RtcwMatchTexts m;
  m.game = t.whole(kText.server, "g_gametype");
  m.limit_minutes = t.real(kText.server, "timelimit");
  m.least_players = t.whole(kText.server, "g_minGameClients");
  if (!t.text(kText.server, "g_voteFlags").empty())
    m.votable = t.whole(kText.server, "g_voteFlags");
  m.wave_ms = {t.whole(kText.server, "g_redlimbotime"), t.whole(kText.server, "g_bluelimbotime")};
  constexpr std::string_view kCharges[] = {"g_soldierChargeTime", "g_medicChargeTime",
                                           "g_engineerChargeTime", "g_LTChargeTime"};
  for (size_t k = 0; k < std::size(kCharges); ++k)
    m.charge_ms[k] = t.whole(kText.server, kCharges[k]);
  m.begun = t.whole(kText.begun);
  m.counts_to = t.whole(kText.count);
  m.stage = stage_of(t.whole(kText.stage, "gamestate"));
  m.round = t.whole(kText.stage, "g_currentRound");
  m.next_limit_minutes = t.real(kText.stage, "g_nextTimeLimit");
  if (const std::string won = t.text(kText.winner, "winner"); !won.empty())
    m.winner = g3::packet_number(won);
  m.defender = t.whole(kText.match, "defender");
  m.vote = {.since = t.whole(kText.vote),
            .yes = t.whole(kText.vote + 2),
            .no = t.whole(kText.vote + 3),
            .on = t.at(kText.vote + 1)};
  const auto goals =
      size_t(std::clamp(t.whole(kText.match, "numobjectives"), 0, int32_t(kMostGoals)));
  for (size_t n = 0; n < goals; ++n) {
    RtcwGoal& goal = m.goals.emplace_back();
    const size_t at = kText.goals + n;
    goal.full[0] = t.text(at, "axis_desc");
    goal.full[1] = t.text(at, "allied_desc");
    goal.brief[0] = t.text(at, "short_axis_desc");
    goal.brief[1] = t.text(at, "short_allied_desc");
    goal.picture = t.text(at, "image");
    if (const std::string held = t.text(kText.held + n, "status"); !held.empty())
      goal.holder = g3::packet_number(held);
  }
  m.about = t.at(kText.about);
  m.picture = t.text(kText.match, "overviewimage");
  const int32_t spawns = std::clamp(t.whole(kText.match, "numspawntargets"), 0, kMostSpawns);
  for (size_t n = 0; n < size_t(spawns); ++n)
    m.spawns.push_back(t.text(kText.spawns + n, "spawn_targ"));
  m.players.resize(kRtcwMatchPlayers);
  for (size_t n = 0; n < kRtcwMatchPlayers; ++n)
    m.players[n] = {t.text(kText.players + n, "n"), t.whole(kText.players + n, "t")};
  for (size_t n = 0; n < kPlaces; ++n) m.places.push_back(t.at(kText.places + n));
  return m;
}

bool rtcw_match_word(RtcwMatchTold& m, std::span<const std::string> words, int32_t time) {
  if (words.empty()) return false;
  for (const Answer& a : kAnswers) {
    if (a.word != words[0]) continue;
    a.take(m, words, time);
    return true;
  }
  return false;
}

void rtcw_match_say(std::vector<RtcwSaidLine>& lines, std::string_view text, size_t kept,
                    int32_t time) {
  std::string line, colour;
  int wide = 0;
  const auto ends = [&](std::string rest) {
    lines.push_back({std::move(line), time});
    line = colour + std::move(rest);
    wide = shown_letters(line);
  };
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\n') {
      if (wide > 0) ends({});
      continue;
    }
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^') {
      colour = text.substr(i, 2);
      line += colour;
      ++i;
      continue;
    }
    if (wide == kRtcwSayWide - 1) {
      const size_t blank = line.rfind(' ');
      std::string rest;
      if (blank != std::string::npos) {
        rest = line.substr(blank + 1);
        line.resize(blank);
      }
      ends(std::move(rest));
    }
    line += text[i];
    ++wide;
  }
  if (wide > 0) lines.push_back({std::move(line), time});
  if (lines.size() > kept) lines.erase(lines.begin(), lines.end() - std::ptrdiff_t(kept));
}

}  // namespace shooters_edge::hud
