// ge:summary Drawing the multiplayer scoreboard: the goals' panel, the two sides', the end's
// ge:keywords rtcw multiplayer scoreboard rtcw_match_board side-panel own-row watchers winner-flag
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include "shooters_edge/rtcw/hud/rtcw_match_board.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/rtcw/hud/rtcw_match_letters.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;

namespace {

constexpr size_t kKeptSide = 3;
constexpr float kRow = 16, kFoot = 470;
constexpr RtcwRect kGoals{20, 10, 595, 139};
constexpr float kPanelTop = 155, kPanelWide = 280;
constexpr float kPanelLeft[] = {20, 335};
constexpr int kPanelRows = 20, kPanelRowsUnderLine = 18;

struct Column {
  std::string_view head;
  float at, w;
};
constexpr std::array<Column, 4> kColumns{
    {{"Name", 0, 140}, {"Class", 140, 50}, {"Score", 190, 50}, {"Ping", 240, 40}}};

// The board as it is drawn now.
struct Board {
  const RtcwHudInput& in;
  const RtcwMatchTold& told;
  const RtcwMatchTexts& texts;
  int32_t side;
  float solid;
  RtcwHudOps& out;

  bool over() const { return in.player->move_type == gc::kRtcwMoveIntermission; }
  RtcwTint white() const { return {1, 1, 1, solid}; }
  void write(float x, float y, std::string text) const {
    put_text(out, x, y, kRtcwSmall, std::move(text), white());
  }
  void centred(float middle, float y, std::string text) const {
    put_centred(out, middle, y, kRtcwSmall, std::move(text), white());
  }
  const RtcwMatchPlayerText& player(int32_t client) const {
    static const RtcwMatchPlayerText kNone;
    return client >= 0 && size_t(client) < texts.players.size() ? texts.players[size_t(client)]
                                                                : kNone;
  }
};

// `text` pushed right in `wide` letters.
std::string pushed(std::string text, size_t wide) {
  if (text.size() < wide) text.insert(0, wide - text.size(), ' ');
  return text;
}

void draw_times(const Board& b, float y) {
  constexpr float kWaveAt = 425, kRoundAt = 300;
  constexpr size_t kClockWide = 5;
  const int32_t left = rtcw_match_time_left(b.texts, b.in.time);
  b.write(kGoals.x, y,
          rtcw_say("Mission time:") + (left < 0 ? " " + rtcw_say("Sudden Death")
                                                : "   " + pushed(rtcw_clock(left), kClockWide)));
  if (b.side == kRtcwAxis || b.side == kRtcwAllies) {
    const int32_t wave = b.texts.wave_ms[size_t(b.side - 1)];
    if (wave > 0)
      b.write(kGoals.x + kWaveAt, y,
              rtcw_say("Reinforce time:") + " " +
                  pushed(rtcw_clock(wave - b.in.time % wave), kClockWide));
  }
  if (b.texts.game == gc::kRtcwGameStopwatch)
    b.centred(kGoals.x + kRoundAt, y,
              rtcw_say("Stopwatch Round") + " " + std::to_string(b.texts.round + 1));
}

void draw_goals(const Board& b) {
  constexpr float kHead = 19, kTimes = 6 * kRow, kAside = 12;
  put_picture(b.out, {kGoals.x - 10, kGoals.y, kGoals.w + 20, kGoals.h},
              "ui_mp/assets/mp_score_objectives");
  b.write(kGoals.x, kGoals.y, rtcw_say("Goals"));
  float y = kGoals.y + kHead;
  draw_times(b, y + kTimes);
  const size_t reader = b.side == kRtcwAxis ? 0 : 1;
  int n = 0;
  for (const RtcwGoal& goal : b.texts.goals) {
    ++n;
    const std::string& name = goal.brief[reader];
    b.centred(kGoals.x + kGoals.w / 2 - kAside, y,
              name.empty() ? rtcw_say("Objective") + " " + std::to_string(n) : rtcw_say(name));
    if (goal.holder == 0 || goal.holder == 1)
      put_picture(b.out, {kGoals.x, y + 1, 24, 14}, kRtcwSideFlags[size_t(goal.holder)]);
    y += kRow;
  }
}

// A picture of the winner's banner: its name starts and ends round the side's word.
struct BannerPart {
  std::string_view before, after;
  float left, top, right, foot;
};

// The winner's portrait between two flags, his side's name over the left one.
void draw_winner(const Board& b) {
  static constexpr BannerPart kBanner[] = {
      {"", "_win", 229, 10, 411, 146},
      {"", "_win_flag", 10, 10, 220, 146},
      {"", "_win_flag", 415, 10, 625, 146},
      {"text_", "", 50, 50, 177, 114},
  };
  static constexpr RtcwRect kWins{455, 50, 127, 64};
  if (b.texts.winner < 0) return;
  const std::string folder = "ui_mp/assets/portraits/";
  for (const BannerPart& part : kBanner) {
    std::string name = folder;
    name += part.before;
    name += b.texts.winner == 0 ? "axis" : "allies";
    name += part.after;
    put_picture(b.out, {part.left, part.top, part.right - part.left, part.foot - part.top}, name);
  }
  put_picture(b.out, kWins, folder + "text_win");
}

// What the clock says of a stopwatch round that is over.
std::string round_line(const RtcwMatchTexts& t) {
  constexpr float kMinuteMs = 60000;
  if (t.round != 0)
    return rtcw_say("Clock is now set to %s!",
                    {rtcw_clock(int32_t(t.next_limit_minutes * kMinuteMs))});
  return rtcw_say(
      std::string(t.defender == 0 ? "Allies " : "Axis ") +
      (t.winner != t.defender ? "successfully beat the clock!" : "couldn't beat the clock!"));
}

void draw_player(const Board& b, float x, float y, const RtcwScoreRow& row) {
  constexpr float kEdge = 2;
  constexpr size_t kNameMost = 17;
  if (y + kRow >= kFoot) return;
  const RtcwMatchPlayerText& who = b.player(row.client);
  const bool watches = who.side == kRtcwWatchers;
  if (row.client == b.in.player->client) {
    const RtcwTint lit{0.4452F, 0.1172F, 0.0782F, b.solid * 0.3F};
    for (const Column& c : kColumns) {
      const bool runs_on = watches && c.at > 0 && c.at + c.w < kPanelWide;
      put_fill(b.out, {x + c.at, y + 1, c.w - (runs_on ? 0 : kEdge), kRow - 1}, lit);
    }
  }
  float name_x = x;
  size_t most = kNameMost;
  constexpr uint32_t kCarries =
      1U << uint32_t(gc::kRtcwPowerRedflag) | 1U << uint32_t(gc::kRtcwPowerBlueflag);
  if (!watches && (uint32_t(row.powers) & kCarries) != 0) {
    put_picture(b.out, {x - 4, y - 4, 24, 24}, "models/multiplayer/treasure/treasure");
    name_x += 16;
    most -= 2;
  }
  if (!watches && row.lives == -2) {
    put_picture(b.out, {name_x, y, 18, 18}, "sprites/skull");
    name_x += 18;
    most -= 2;
  }
  std::string name = who.name;
  if (shown_letters(name) > int(most)) name = plain(name, most);
  b.write(name_x, y, std::move(name));
  if (watches) {
    const std::string watcher = rtcw_say("^3SPECTATOR");
    b.write(x + kPanelWide - 8 - float(shown_letters(watcher)) * kRtcwSmall.w, y, watcher);
    return;
  }
  constexpr std::string_view kClasses[] = {"Soldr", "Medic", "Engr", "Lieut"};
  if (who.side == b.side && row.play_as >= 0 && size_t(row.play_as) < std::size(kClasses))
    b.write(x + kColumns[1].at, y, rtcw_say(kClasses[size_t(row.play_as)]));
  b.write(x + kColumns[2].at, y, pushed(std::to_string(row.score), 4));
  b.write(x + kColumns[3].at, y, pushed(std::to_string(row.ping), 4));
}

void draw_panel(const Board& b, int32_t side, float y, int rows) {
  const auto which = size_t(side - 1);
  const float x = kPanelLeft[which];
  put_picture(b.out, {x - 15, y - 4, kPanelWide + 30, kRow * float(rows) + 1},
              "ui_mp/assets/mp_score_team");
  const auto plays_here = [&](const RtcwScoreRow& r) { return b.player(r.client).side == side; };
  const auto many = std::ranges::count_if(b.told.rows, plays_here);
  b.write(x, y,
          rtcw_say(side == kRtcwAxis ? "Axis" : "Allies") + " [" +
              std::to_string(b.told.side_scores[which]) + "] (" + std::to_string(many) + " " +
              rtcw_say("players") + ")");
  y += kRow + 4;
  for (const Column& c : kColumns) b.write(x + c.at, y, rtcw_say(c.head));
  y += kRow;
  for (const RtcwScoreRow& row : b.told.rows) {
    if (!plays_here(row)) continue;
    draw_player(b, x, y, row);
    y += kRow;
  }
  y += kRow;
  // The watchers share the two panels, by their place among the rows.
  for (size_t n = 0; n < b.told.rows.size(); ++n) {
    if (n % 2 != which || b.player(b.told.rows[n].client).side != kRtcwWatchers) continue;
    draw_player(b, x, y, b.told.rows[n]);
    y += kRow;
  }
}

}  // namespace

float rtcw_match_board_solid(const RtcwHudInput& in) {
  constexpr int32_t kFadeMs = 200;
  if (in.match->board || in.player->move_type == gc::kRtcwMoveIntermission) return 1;
  return rtcw_hud_fresh(in.time, in.match->board_let_go, kFadeMs);
}

void rtcw_match_board(const RtcwHudInput& in, float solid, RtcwHudOps& out) {
  const RtcwMatchTold& told = *in.match->told;
  const Board b{in, told, *told.texts, in.player->persistant[kKeptSide], solid, out};
  // A death while the board is up is told on it, until it is let go.
  if (!told.killed_by.empty() && told.killed_at >= in.match->board_since && in.match->board)
    put_centred(out, 320, 40, kRtcwBigShaded, "Killed by " + told.killed_by, b.white());
  float top = kPanelTop;
  int rows = kPanelRows;
  if (!b.over()) {
    draw_goals(b);
  } else {
    draw_winner(b);
    if (b.texts.game == gc::kRtcwGameStopwatch) {
      constexpr RtcwRect kLine{170, kPanelTop, 300, 30};
      put_picture(out, kLine, "ui_mp/assets/mp_line_strip");
      b.centred(320, kLine.y + (kLine.h - kRow) / 2, round_line(b.texts));
      top += kLine.h + 10;
      rows = kPanelRowsUnderLine;
    }
  }
  draw_panel(b, kRtcwAxis, top, rows);
  draw_panel(b, kRtcwAllies, top, rows);
}

}  // namespace shooters_edge::hud
