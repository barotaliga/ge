// QUAKE III ARENA'S SCREEN AFTER A SINGLE-PLAYER ARENA: the rules' report on the person's match
// (`postgame <players> <you> <accuracy> <impressive> <excellent> <gauntlet> <frags> <perfect>`
// and a placing for each player: client, rank, score) shown over the winners' stand, in the
// packs' letters and pictures on the 640 x 480 screen.
//
// - **The words** (`q3_report_read`): the report as the server sent it, then the level's map and
//   each placed player's name in quotes, so the screen needs nothing else of the match. The
//   joined window's console runs `menu_own` with them (games/q3/net/q3_remote.hpp's
//   `q3_report_line`, menu/own_screen.hpp).
// - **What it earned** (`q3_report_awards`): accuracy at half the shots or better; each impressive,
//   excellent and gauntlet kill counted; a medal for every hundred frags reached over all arenas
//   played (`g_spAwards` keeps the counts, `a<medal>` each); a perfect match. The person's place is
//   kept for the level at the skill played, in `g_spScores<skill>` (`l<level>`), when it is better
//   (`q3_keep_place`).
// - **The ladder** (`q3_ladder`): the single-player arenas numbered as the levels are, whole tiers
//   of four in the lists' order, then the training arena and the final. A tier is won when each of
//   its levels was won at some skill (`q3_tier_won`); NEXT plays the following level, the first
//   tier's first after the training, never past the furthest level not yet won.
// - **The screen** (`Q3PostgameScreen`): the first three's names on the stand all along. For 5 s
//   the stand alone, the winner's announcement after 1 s (a key goes on, and cuts the stand short
//   on the server: `abort_podium`). Then each award for 2 s, its name fading over it and its
//   medal joining the row along the top with its count (at least 5 s in all; a key goes on). Then
//   the row of medals and three buttons along the bottom: MENU (the level picker), REPLAY (the
//   arena again) and NEXT (the following level); NEXT has the focus after a win, else REPLAY.
//   Keys count only 1.5 s after it opens and 0.25 s after each step on; ESCAPE does nothing on
//   the buttons. A win that closes a tier plays its film in place of the buttons, the first time
//   (`q3_tier_film`). With `ui_spScoreboard` the placings run down the top right three at a
//   time, turning every 1.5 s when there are more than three.
//
// ge:summary Quake III Arena's screen after a single-player arena: the report, awards, the buttons
// ge:keywords q3 single-player postgame report awards medals accuracy impressive excellent
// ge:keywords gauntlet frags perfect g_spscores g_spawards ui_spscoreboard podium-names ladder
// ge:keywords tier next-level replay menu abort_podium q3_report_read q3_postgame_screen
// ge:keywords newgame iamacheater iamamonkey g_spvideos access-denied q3_current_level
// ge:keywords tier-film cinematic end-film q3_tier_film
// ge:skill ui
// ge:test tests/shooters_edge_q3_postgame_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/menu/q3_arenas.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/menu/own_screen.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

enum class Q3Medal : uint8_t { accuracy, impressive, excellent, gauntlet, frags, perfect };
inline constexpr size_t kQ3MedalKinds = 6;
inline constexpr int kQ3TiedRank = 0x4000;  // a rank shared with another player
inline constexpr size_t kQ3MostPlacings = 8;
inline constexpr int kQ3TierSize = 4;
inline constexpr int kQ3Skills = 5;
inline constexpr int kQ3Films = 8;  // the tiers' films: seven tiers and the final

struct Q3Placing {
  int client = 0;
  int rank = 0;  // 0 first; kQ3TiedRank set when shared
  int score = 0;
  std::string name;  // as read, colours and quotes taken out
};

struct Q3Report {
  int you = -1;  // the person's client
  // Accuracy (percent), impressive, excellent and gauntlet kills, frags, perfect (0 or 1).
  std::array<int, kQ3MedalKinds> counts{};
  std::vector<Q3Placing> placings;  // at most kQ3MostPlacings
  std::string map;
  // The person's place, 1 first; 8 when they are not among the placings.
  int place() const;
};

// `menu_own`'s words read; false when they are not a report.
bool q3_report_read(std::string_view words, Q3Report& out);

struct Q3Award {
  Q3Medal medal = Q3Medal::accuracy;
  int amount = 0;  // what is written under its medal (accuracy in percent; 1 is not written)
};
// The awards shown, in order, with `tally` (g_spAwards' text) counting them on.
std::vector<Q3Award> q3_report_awards(const Q3Report& r, std::string& tally);
// `scores` (g_spScores of one skill) with `place` kept for `level` when better; true when kept.
bool q3_keep_place(std::string& scores, int level, int place);
// The best place for `level` over every skill's scores (index 0 the first skill); 0: never played.
int q3_best_place(std::span<const std::string> scores, int level);
// The skill (1 to 5) `level` was won at, the hardest when at several; 0: never won.
int q3_won_at(std::span<const std::string> scores, int level);

// The single-player levels by number (null where a number has no arena), and how many tiers.
struct Q3Ladder {
  std::vector<const Q3Arena*> levels;
  int tiers = 0;  // the whole tiers, the training and the final apart
  int training = -1, final = -1;
  int level_of(std::string_view map) const;  // -1: not a level
};
Q3Ladder q3_ladder(const std::vector<Q3Arena>& arenas);
// The tier `level` closed when won: 0 the training, 1.. a tier (the final: the tiers' count and
// one); -1 when it closed none.
int q3_tier_won(const Q3Ladder& ladder, int level, std::span<const std::string> scores);
// The level NEXT plays after `level`, where `won` is what winning it closed.
int q3_next_level(const Q3Ladder& ladder, int level, int won, std::span<const std::string> scores);
// The first level not yet won at any skill: the training, then the tiers in order, then the
// final; -1 when every one was won and there is no final. CHOOSE LEVEL opens there, and every
// tier past this level's is shut (`ACCESS DENIED`).
int q3_current_level(const Q3Ladder& ladder, std::span<const std::string> scores);
// The tier CHOOSE LEVEL shows `level` in: -1 the training, the tiers' count the final.
int q3_tier_of(const Q3Ladder& ladder, int level);
// The level `ui_spSelection` names (the tier times four plus the arena's place in it; the training
// is -4): the training, a tier's arena or the final; -1 when it names none of the ladder's.
int q3_selected_level(const Q3Ladder& ladder, std::string_view selection);

// THE LADDER'S OWN COMMANDS, which change the record kept between sessions (each the setting's
// text after): `newgame` forgets every place, medal and film; `iamacheater` marks each of
// `levels` won at the first skill and every film seen; `iamamonkey` puts a hundred on every medal.
struct Q3Record {
  std::array<std::string, kQ3Skills> scores;  // g_spScores1 to g_spScores5
  std::string awards;                         // g_spAwards
  std::string videos;                         // g_spVideos
};
// `word` run on `record`; false when it is none of the three.
bool q3_ladder_command(std::string_view word, Q3Record& record, int levels);

// THE TIER'S FILM after a win that closed tier `won` (q3_tier_won), once ever: `videos`
// (g_spVideos) marked `tier<won + 1>` and the lines that leave the arena and play it, then
// CHOOSE LEVEL open on the tier after (`tier<n>.roq`); the closing film (`end.roq`) after the
// last tier. None when it was seen or nothing was closed.
std::vector<std::string> q3_tier_film(const Q3Ladder& ladder, int won, std::string& videos);

// The line that starts `map` as a single-player arena on this machine's own server at the skill
// picked (`g_spSkill`), and joins it: CHOOSE LEVEL's FIGHT and the screen's NEXT.
std::string q3_arena_line(std::string_view map);

enum class Q3PostgameButton : uint8_t { menu, replay, next };

struct Q3PostgameScreen {
  double clock = 0, phase_from = 0, keys_from = 1.5;  // s since it opened
  size_t awards_said = 0;
  std::vector<Q3Award> awards;
  std::vector<std::string> sounds;  // started, by their names in the sound folder; taken
  std::vector<std::string> lines;   // console lines to run; taken
  std::string next_line;            // the console line NEXT runs ("" none: it does nothing)
  std::string replay_line;          // and REPLAY
  std::string music;  // the console line of the result's tune ("music music/win.wav"); taken
  // Run in place of the buttons once the awards are done (a tier's film); empty: the buttons.
  std::vector<std::string> film_lines;
  Q3Report report;
  int phase = 1;           // 1 the stand, 2 the awards, 3 the buttons
  bool scoreboard = true;  // ui_spScoreboard
  bool winner_said = false;
  Q3PostgameButton focus = Q3PostgameButton::replay;
  bool closed = false;
};
Q3PostgameScreen q3_postgame_open(Q3Report report, std::vector<Q3Award> awards);
// A frame of input after `dt` s; false once a button closed it.
bool q3_postgame_step(Q3PostgameScreen& s, const ge::ui::MenuInput& in, double dt,
                      const OwnLookFrame& frame);

// What it draws with: the look's letters and the buttons' and medals' pictures.
struct Q3PostgameArt {
  std::shared_ptr<const Q3MenuArt> look;
  std::map<std::string, ge::ui::Image, std::less<>> pictures;  // by path, ending dropped
  const ge::ui::Image* find(std::string_view path) const;
};
Q3PostgameArt q3_postgame_art(const FindFile& find, const PictureUpgrade& upgrade = {});
void q3_postgame_draw(const Q3PostgameScreen& s, const Q3PostgameArt& art, ge::ui::DrawList& list,
                      const OwnLookFrame& frame);

// The hooks Quake III Arena's menu table carries for `menu_own`.
const OwnScreen& q3_postgame_screen();

}  // namespace shooters_edge::menu
