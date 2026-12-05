// CLASSIC REMIX'S VOICE (`cr_announcer q3`): Quake III Arena's announcer speaking in a game that
// has none, at every moment it speaks in its own game, by its own rules (q3/defs/q3_voice.hpp):
//
// - the match's count down: "prepare to fight", "three", "two", "one", "fight";
// - the lead taken, tied or lost in a game of no teams;
// - the time left (five minutes, one, sudden death) and the frags left (three, two, one);
// - the awards (`cr_awards q3`): a word for each medal the player is given. With `cr_awards` off
//   the awards are not given, so no word is said of them; with `cr_announcer` off the awards are
//   still given (their medals shown) and nothing is said.
//
// Every mode tells the voice the same few numbers each frame (`VoiceStanding`): the match hosted
// here (`listen_voice_standing`), a server joined and a demo played. `remix_voice_frame` holds them
// against the frame before and gives the words to say now, one at a time on the announcer's line.
// The words are Quake III Arena's own recordings, read from its install (`open_voice_files`) and
// played at the listener's head.
//
// ge:summary Classic remix's voice: Quake III Arena's announcer in every game
// ge:summary from any mode's scores
// ge:keywords cr_announcer cr_awards remix-voice announcer voice lead-change frag-limit time-limit
// ge:keywords count-down prepare fight award medal voice_standing listen_voice_standing
// ge:keywords open_voice_files remix_voice_frame
// ge:skill shooter audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "audio/synth.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/installs.hpp"
#include "shooters_edge/client/menu_sound.hpp"
#include "shooters_edge/client/remix_medals.hpp"
#include "shooters_edge/q3/defs/q3_awards.hpp"
#include "shooters_edge/q3/defs/q3_voice.hpp"

namespace shooters_edge::client {

struct DemoState;
struct Listen;
struct RemixFiles;

// What a mode tells the voice of the player it follows, each frame.
struct VoiceStanding {
  bool in_game = false;    // a match the voice follows
  int level = 0;           // the level now: a new one starts the voice afresh
  int32_t time_ms = 0;     // the match's clock (the server's time)
  int32_t played_ms = 0;   // since the level began
  int32_t starts_ms = 0;   // a count down: the clock's time the match starts at; 0 none
  bool warm_up = false;    // the match has not begun
  bool ending = false;     // the match is over (the intermission)
  bool teams = false;      // a team game
  bool flags = false;      // a game of flags (no frag limit speaks)
  int32_t time_limit = 0;  // minutes, 0 none
  int32_t frag_limit = 0;  // 0 none
  int32_t score = 0;       // the player's own
  int32_t best_other = 0;  // the best of the others' (`others` false: none)
  bool others = false;
  ge::classic::Q3AwardCounts awards = {};  // the player's medals (`cr_awards`)
  // What the awards are judged by (`remix_awards_frame`): the weapon in hand a close-combat one
  // (Quake's axe) or the precise one (Quake II's railgun), the precise weapon's rounds (-1 not
  // known) and the hits the player has dealt (the rules' hit reports).
  bool melee = false, precise = false;
  int32_t precise_rounds = -1;
  int64_t hits = 0;
};

// The awards as the player earns them, judged from their own numbers frame by frame by Quake III
// Arena's rules (q3/defs/q3_awards.hpp): a frag is a kill (excellent within three seconds of the
// last, humiliation with a close-combat weapon in hand); a round of the precise weapon spent is a
// shot, a hit when the hits rose in the same frame (impressive at two in a row).
struct RemixAwards {
  ge::classic::Q3AwardJudge judge;
  ge::classic::Q3AwardCounts counts = {};
  VoiceStanding before;
  bool heard = false;
};

// `now.awards` set to the awards earned up to `now`; a new level, or a frame out of a match,
// starts afresh.
void remix_awards_frame(RemixAwards& a, VoiceStanding& now);

// The voice as it last heard.
struct RemixVoice {
  VoiceStanding before;
  bool heard = false;  // `before` holds a frame of this level
  ge::classic::Q3VoiceSaid said;
  ge::classic::Q3CountDown count_down;
  ge::classic::Q3Line<ge::classic::Q3Word> line;
};

// The words to say this frame for `now`, added to `out`; `awards` whether the awards speak
// (`cr_awards` names Quake III Arena's). A frame out of a match, a new level or the first frame
// heard says nothing and starts the voice afresh.
void remix_voice_frame(RemixVoice& v, const VoiceStanding& now, bool awards,
                       std::vector<ge::classic::Q3Word>& out);

// What the match the window hosts tells the voice of its own player (slot 0): the frags off the
// rules' world, the limits off the server's settings, the lobby's count down or the phase the
// rules keep. `in_game` false when no match is hosted.
VoiceStanding listen_voice_standing(const Listen& l);

// When a demo's or a joined server's level (or its match) began on its clock, and its count down,
// kept from frame to frame.
inline constexpr double kCountDownLostS = 2.5;  // a count down silent this long was stopped
struct DemoVoiceClock {
  int levels = -1;  // the level starts read when it was set
  double start = 0;
  double starts = 0;   // when the match counted down to starts (0 none, -1 stopped)
  double counted = 0;  // when its last centre print came
};

// What a demo watched or a server joined tells the voice of the player it follows: that player's
// frags (QuakeWorld's and Quake's scores of every slot; Quake II's own frags stat, the others
// unknown on a stock server; every player's on ours), the limits off the server's info, the time
// since the level (or the match) began (`clock`), the count down a match server prints in the
// centre ("Countdown: 9"), the axe or the railgun in hand, its slugs and the damage dealt.
VoiceStanding demo_voice_standing(const DemoState& ds, DemoVoiceClock& clock);

// Quake III Arena's install opened into `out` for its recordings (the games the window knows in
// `base`, `played` at `basedir`). False with the reason in the game's words when it is not there.
bool open_voice_files(SearchPath& out, const BaseGame& base, std::string_view played,
                      const std::string& basedir, std::string& why);

// The voice the window hears and the medals it shows: each frame's words played from Quake III
// Arena's install, opened the first time either is on for the played game's install; the awards
// judged while `cr_awards` names Quake III Arena's, their medals drawn by `draw`. `base`, `played`
// and `basedir` are the window's own, read each frame (another game may be loaded); why the install
// does not open is printed on `console`, once an install.
class VoiceSpeaker {
 public:
  VoiceSpeaker(ge::audio::Synth& synth, const BaseGame& base, const std::string& played,
               const std::string& basedir, ge::console::Console& console)
      : out_(synth), base_(base), played_(played), basedir_(basedir), console_(console) {}
  // `now` judged for its awards while `r` names them (`RemixFiles::awards`) and told to the voice
  // while `r` names one (`RemixFiles::voice`), its words played; each forgotten while off.
  void frame(const RemixFiles& r, const VoiceStanding& now);
  // The medal on show over a `w` by `h` screen (none while the awards are off).
  void draw(ge::ui::DrawList& dl, int w, int h) const { draw_remix_medal(dl, w, h, medals_); }

  DemoVoiceClock clock;  // a demo's or a joined server's level start (demo_voice_standing)

 private:
  MenuSounds out_;
  const BaseGame& base_;
  const std::string& played_;
  const std::string& basedir_;
  ge::console::Console& console_;
  RemixVoice voice_;
  RemixAwards awards_;
  RemixMedals medals_;
  SearchPath files_;
  std::string opened_for_;  // the played game's install the files were opened for
};

}  // namespace shooters_edge::client
