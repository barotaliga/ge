// What the files of rtcw_demo_play.hpp share: the playback's own state. No one else includes it.
//
// ge:summary Return to Castle Wolfenstein's playback: the state its files share between frames
// ge:keywords rtcw demo-play playback-state rtcwplay internal
// ge:skill shooter replay
// ge:test tests/rtcw_demo_play_test.cpp
#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "core/prng.hpp"
#include "gen3/own_events.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_event_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_gun_voices.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_loops_heard.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_scene_watch.hpp"

namespace shooters_edge::client::rtcw_play {

namespace gc = ge::classic;
using Entity = gc::RtcwEntityState;
using Player = gc::RtcwPlayerState;

// The campaign's numbers of the server's texts read here (`text_at` gives the release's).
inline constexpr int32_t kTextServer = 0, kTextMusic = 2, kTextTitle = 3, kTextExit = 23,
                         kTextSwaps = 24, kTextMusicNext = 25, kTextFade = 28, kTextFog = 29,
                         kTextModels = 32, kTextSounds = 288, kTextPlayers = 544, kTextPages = 1008;
inline constexpr int32_t kTextSystem = 1;  // the server's own words, the same in both
inline constexpr int32_t kListed = 256;    // models, and sounds, a server names
inline constexpr int32_t kClients = 64;
inline constexpr int32_t kNowhere = gc::kRtcwEntityWorld;  // who makes a sound of no one's

struct Seen {
  bool here = false;      // in the last snapshot
  int32_t event = 0;      // the single event last taken
  int32_t sequence = 0;   // the ring's count last taken, a byte
  int32_t burned_ms = 0;  // when it last fired a flamethrower, or a worn beam
  int32_t hissed_ms = 0;  // when that beam was heard last
  bool fires = false;     // a worn weapon, by the firing bit
  int32_t speaks_ms = 0;  // when a speaker sounds next on its own
};

// One thing that happened: `event` in the campaign's numbers.
struct Happened {
  const Entity* who = nullptr;
  int32_t event = 0, parm = 0;
  bool own = false;
  bool scripted_gun = false;  // the player's own mounted gun, heard from its script
  float at[3] = {};
  int32_t ahead_ms = 0;  // when, on the run ahead's clock; 0: with the snapshot
};

// What the hands play when the player's own machine works it out, and the shot it was for.
struct HandsPlayed {
  int32_t anim = 0, shot_ms = 0;
  // The change of weapons they are in: the hands' state (-1: none seen yet), since when, how long.
  int32_t state = -1, change_from_ms = 0, change_for_ms = 0;
};

// The player run ahead of the snapshots: the eye is then the run ahead's, stepped at its pace.
struct RunOn {
  bool on = false;
  int32_t eye_ms = 0;  // the eye as it was then
  HandsPlayed hands;
};

// A scripted scene's camera the server asked for: it begins with the snapshot told beside it, and
// is opened then, or when the packs' files come.
struct CameraAsked {
  std::string file;  // empty: none waits
  bool black = false;
  int32_t at_ms = -1;  // -1: with the next snapshot
};

struct Play final : DemoModuleState {
  std::variant<RtcwDemoReader<net::RtcwSpRecords>, RtcwDemoReader<net::RtcwMpRecords>> reader;
  gc::RtcwRelease release = gc::RtcwRelease::kSingle;
  std::string long_string;  // a long text's pieces so far
  std::shared_ptr<const std::vector<std::string>> texts;
  std::shared_ptr<const RtcwSceneBook> book;
  bool book_due = false;
  std::array<Seen, gc::kRtcwMaxEntities> seen;
  std::vector<RtcwPole> poles;  // a match's flags, since when each does what it does
  std::bitset<kClients> torn;   // the players blown apart in this snapshot
  bool own_read = false;        // `own_events` holds a state's count
  int32_t own_client = -1;
  ge::gen3::OwnEvents own_events;  // his own, each heard once: ahead, or as the snapshots tell
  int32_t damage_event = 0;
  RtcwOwnFight fight;
  int32_t shot_ms = 0;  // the own last shot
  bool second_pistol = false;
  HandsPlayed hands;  // the campaign's
  RunOn run_on;
  gc::RtcwMoveKeep keep;
  Entity own;  // the watched player as an entity
  RtcwEye eye;
  float falling =
      0;  // the watched player's speed downward when last off the ground, units a second
  ge::core::Rng rng{1};
  RtcwStepTurn step;
  int32_t own_steps = 0;  // the watched player's, heard or not
  RtcwOwnSounds own_sounds;
  RtcwGunVoices gun_voices;
  RtcwLoopsHeard loops;
  RtcwMatchCalls calls;
  std::shared_ptr<const RtcwPlayFiles> files;
  RtcwSoundBook sounds;  // the files' book with what was played last
  std::shared_ptr<const RtcwPlayMap> map;
  RtcwGroundsTold grounds;  // of its places to read about, those the server tells of
  gc::RtcwFogFade fade;
  gc::RtcwSceneWatch camera;
  CameraAsked asked;
  hud::RtcwHudMemory hud;
  hud::RtcwMatchTold match;  // a multiplayer server's words for the HUD
  bool match_due = false;    // a text of its changed
  std::vector<RtcwDeath> deaths;
  int32_t taken_item = 0;
  RtcwMusicTold music;
  RtcwPagesTold pages;
  bool waits = false;
  const gc::RtcwWorn* worn = nullptr;  // whose weapons the players hold (`sv_wear`)
  bool worn_heard = false;             // and its sounds are in the packs, as `worn_files` were
  const RtcwPlayFiles* worn_files = nullptr;
  std::string swaps;   // surfaces the server had changed by a word of its own, as its text has them
  int32_t starts = 0;  // the levels begun as this playback last looked
  int32_t time_ms = 0;

  std::unique_ptr<DemoModuleState> clone() const override { return std::make_unique<Play>(*this); }
};

// The release's number of a text, an event or a type the campaign numbers `n`; and back, 0 for one
// the campaign has not.
int32_t text_at(const Play& p, int32_t n);
int32_t event_of(gc::RtcwRelease release, int32_t told);
int32_t weapon_of(gc::RtcwRelease release, int32_t told);

const std::string& text_of(const Play& p, int32_t n);

// What `e` fires as, or was sent by, when that is another game's weapon that can be heard; null:
// this game's own.
const RtcwWornLook* worn_by(const Play& p, const Entity& e);

// Kept for the picture the level loads behind.
void greeted(std::string map, JoinGreeting told);

// rtcw_demo_play_state.cpp
void new_level(Demo& d, Play& p, const std::vector<std::string>& strings,
               std::span<const Entity> baselines, int32_t client);
void take_command(Demo& d, Play& p, std::vector<std::string>& strings, std::string text);
// The scene's book made again from the texts, and the lists the shared state has of it.
void write_book(DemoState& s, Play& p);
// The match's texts read again after one changed.
void write_match(Play& p);
// A line of what happened: on the console, and a match's also at the top of the screen.
void notice(DemoState& s, Play& p, std::string line);
// The message in the middle of a match's screen, if none that matters more stands there.
void match_centre(Play& p, std::string text, int32_t rank, bool longer);
// The camera asked for, begun and opened as far as can be now.
void camera_opens(DemoState& s, Play& p);
// The fog the server's words ask for turned to; the map's own while they ask for none.
void fog_told(Play& p);
// A name kept for as long as the program runs, so a started sound may point at it.
const char* kept_name(std::string name);
// The map's moving part `bsp` in the shared model list.
int32_t brush_number(DemoState& s, const Play& p, int32_t brush);

// rtcw_demo_play_events.cpp
void start_sound(DemoState& s, Play& p, std::string_view name, RtcwChannel channel,
                 RtcwCueFrom from, const Happened& h, float ahead = 64);
void take_happened(DemoState& s, Play& p, const Happened& h);
void take_entity_events(DemoState& s, Play& p, const Entity& e, const float (&at)[3]);
void take_own_events(DemoState& s, Play& p, const Player& ps);
// Those the run ahead's state `ps` holds that no snapshot has told of and that were not yet heard.
void hear_own_ahead(DemoState& s, Play& p, const Player& ps);

}  // namespace shooters_edge::client::rtcw_play
