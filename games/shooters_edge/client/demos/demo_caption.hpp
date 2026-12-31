// THE WORDS IN A DEMO VIDEO'S CORNER: a few lines in the picture's upper left that say what the
// video shows, drawn over the world and the HUD by `-demovideo` (demo_video.hpp) when
// `demo_video_text` is on (video_cfg.hpp).
//
// THE LINES (`demo_caption`), each from the demo as it stands at the picture's time:
// - the map: its name, and its title (worldspawn's `message`) when it has one, in the gold half of
//   the glyph sheet;
// - the clock: the picture's time on the play bar's timeline (timedemo.hpp's), `m:ss`;
// - whose eyes: a client or multiview recording's tracked player and their frags; a single-player
//   recording's kills and secrets out of the level's totals, when it has any;
// - the match: in a team game the teams' frags summed, best first (`red 23  blue 19`); in a
//   free-for-all of two or more the leader and their frags.
// A line with nothing to say is left out, so a short recording shows only the map and the clock.
//
// THE MESSAGES (`DemoNotices`): what the recorded player read, as the classic client showed it.
// Every print the demo carries for them (the pickups, the deaths, the server's words, and the chat:
// `say` and `say_team` alike, a team's lines only in its own players' recordings) goes under the
// words above as a notify line, the newest last, `kNoticeLines` at most, each for
// `kNoticeSeconds` (a chat line `kChatSeconds`, long enough to read), the chat in the gold half; a
// centre print (and the episode's closing text) is drawn in the middle of the picture for
// `kCentreSeconds`, longer for a long text. The text keeps the font's own bytes (its gold half,
// its brackets and rules), which the charset, lacking them, draws as plain ASCII (`plain_text`).
//
// THE TYPE is the packs' own console font when the game reads one off them (its client row's
// `caption_glyphs`, caption_glyphs.hpp; Quake's 128 x 128 sheet:
// games/q1/client/q1_caption_glyphs.hpp), or classic-enhance's copy of it in the pack's cache
// (`pictures/enhanced/conchars.png`, upscaled, or `pictures/conchars.png`), which wins when it is
// there, so an enhanced sheet is what a video shows. With neither it is the engine's rounded
// charset, the gold lines tinted; the drawing is every classic game's (classic/glyph_caption.hpp).
//
// ge:summary The demo video's upper-left words: the map, the clock, whose eyes, the match's score
// ge:keywords demo-video caption overlay text upper-left conchars glyph-sheet charset
// ge:keywords demo_video_text map-title clock team-score frags pov watermark
// ge:keywords notify chat say say_team teamsay print centerprint centre-print finale messages
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/caption_glyphs.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// The words drawn in a classic game's glyph sheet (classic/glyph_caption.hpp).
using ge::classic::caption_bottom;
using ge::classic::caption_glyphs_from_png;
using ge::classic::caption_size;
using ge::classic::CaptionLine;
using ge::classic::draw_caption;
using ge::classic::draw_centre;
using ge::classic::plain_text;

inline constexpr size_t kNoticeLines = 4;
inline constexpr double kNoticeSeconds = 4;  // a notify line's life, s
inline constexpr double kChatSeconds = 6;    // a chat line's
inline constexpr double kCentreSeconds = 2;  // a centre print's, at the least

struct Notice {
  std::string text;  // one line, the font's bytes
  bool chat = false;
  double born = 0;  // s on the demo's timeline
};

// Prints joined into lines: the game prints a line in pieces ("You got the ", "Nailgun", "\n"),
// so a line is shown once its `\n` comes, at the level of its first piece (and `quiet` as it is).
struct PrintJoin {
  std::string pending;
  int level = 0;
  bool quiet = false;
  // The whole lines `p` finishes (each with nothing to read left out); the rest kept.
  std::vector<DemoPrint> feed(const DemoPrint& p);
};

// The messages on screen, fed each demo frame and read at each picture's time.
struct DemoNotices {
  PrintJoin join;
  std::vector<Notice> lines;  // oldest first
  std::string centre;         // "" none
  double centre_until = 0;
  // This frame's prints and centre print from `s`, at `t` s.
  void take(const DemoState& s, double t);
  // The same from `prints` and `centre` alone (a caller that keeps some lines out: the frag
  // feed's).
  void take(std::span<const DemoPrint> prints, const std::string& centre, double t);
  // The lines still on screen at `t` (the old ones dropped), as caption lines.
  std::vector<CaptionLine> at(double t);
};

// The lines for `s` at `t` s on the demo's timeline; `title` the map's title ("": none).
std::vector<CaptionLine> demo_caption(const DemoState& s, std::string_view title, double t,
                                      bool match = true);
// The two lines of the match alone, "" when there is nothing to say: whose eyes ("watching anna,
// 3 frags"; none in a single-player recording) and the teams' frags or the leader. `match` false
// above leaves them out of the corner (the HUD draws them).
// `shown`, where given, is each slot's name as the HUD shows it ("": the name itself).
std::string watching_line(const DemoState& s, std::span<const std::string> shown = {});
std::string match_line(const DemoState& s, std::span<const std::string> shown = {});

// `t` s as `m:ss` (`h:mm:ss` from an hour).
std::string caption_clock(double t);

}  // namespace shooters_edge::client
