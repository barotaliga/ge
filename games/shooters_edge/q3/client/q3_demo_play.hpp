// QUAKE III ARENA'S RECORDING FOR THE SHARED DEMO READER (client/demo.hpp): `open_demo` begins one
// through the game's client module (q3_module.cpp) and `next_frame` reads it here, so what a
// player does with any demo (pause, speed, skips, a seek; demo_playback.hpp) works on it.
//
// A FRAME is a snapshot the reader could use, of a player in the game. What each puts in the
// shared state (`DemoState`):
//
//   the level     `map` and `title` off the config strings, `levels` up at each game state,
//                 the server's info keys, the sound list, the model list (below)
//   the clock     the snapshot's server time, s
//   the eye       the player state's origin plus its view height, its view angles, velocity
//   the status    health, armour, the weapon held and its ammunition (`stats`)
//   the players   each slot's name, team, look and colours off its config string; its score and
//                 ping off the `scores` command (the recording player's own score off his state);
//                 the first 32 slots (the shared state's room)
//   entities      by number, each at its place and angles on its path at the snapshot's time
//                 (games/shooters_edge/q3/defs/q3_trajectory.hpp), its frame, flags and looping
//                 sound
//   lines         `print` and `chat` and `tchat` as prints, `cp` as the centre message; the
//                 last `tchat` lines kept for the team chat box too; `tinfo` as the team mates'
//                 places, health, armour, weapons and powers
//   sounds        an entity's sound events (a named sound at it; one heard everywhere)
//   its own view  the whole player state and the match's words, for the game's own HUD
//                 (`Q3DemoView`, the state's `module_view`)
//
// THE MODEL LIST. The protocol names models three ways and the shared state has one list, so
// the list is built: the level's named models keep their indexes (1 to 255), then come the
// item table's world models (an item entity carries its item's number,
// games/shooters_edge/q3/defs/q3_items.hpp) and the map's own inline models as `*<n>` (a mover's),
// each appended the first time it is met. A player's body and a missile carry no model here (their
// looks are the game's own drawing's, which reads the whole stream: `q3_demo_stream`).
//
// WHAT THE READER KEEPS between frames (the stream, the long string in pieces, each entity's
// last event) rides the demo as its module state, so a copy of the demo plays on alone.
//
// ge:summary Quake III Arena's recording read frame by frame into the shared demo state
// ge:keywords q3 demo dm_68 next_q3 q3_play_begin q3_demo_stream recording playback shared-demo
// ge:keywords demo-state trajectory model-list scores config-string module-state seek copy
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#pragma once

#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/q3/defs/q3_state.hpp"

#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"

namespace shooters_edge::client {

struct LiveEye;  // client_module.hpp

// `d` set up to read the format from `d.bytes` (open_demo has checked `is_q3_demo`).
void q3_play_begin(Demo& d);
DemoRead next_q3(Demo& d, std::string& error);
// A MATCH A SERVER KEPT (every player's eye in the replay file) is played one eye at a time: the
// eye is written out as the game's own recording and read as any other. Making an eye needs the
// broadcast's reader, which lives with the game's network code, so that code hands it in here
// (q3/net/q3_module.cpp); a program built without it does not open such a file.
// `player` -1 asks for the lowest slot in the match. 1: `out` is the eye; 0: the bytes are not a
// match of this game; -1: refused, `error` says why.
using Q3ReplayEye = int (*)(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                            std::string& error);
void q3_set_replay_eye(Q3ReplayEye make);
Q3ReplayEye q3_replay_eye();
// The same for a broadcast watched live (client/tv_live.hpp): a reader of one eye of the growing
// stream, handed in by the network code (q3/net/q3_demo_convert.hpp's `q3_live_eye`), and the
// module's `live_eye` over it (null without it, or for a stream of another game).
using Q3LiveEyeMake = std::unique_ptr<LiveEye> (*)(std::span<const uint8_t> stream);
void q3_set_live_eye(Q3LiveEyeMake make);
std::unique_ptr<LiveEye> q3_live_eye_open(std::span<const uint8_t> stream);
// The module's `demo_unwrap` and `demo_follow` over it.
int q3_demo_unwrap(std::vector<uint8_t>& bytes, Demo& out, std::string& error);
bool q3_demo_follow(Demo& d, int slot, std::string& error);

// THE PLAYER'S OWN EVENTS HEARD AHEAD of the server (a joined game's player run ahead of it,
// q3/net/q3_predict.hpp): the events `ahead`'s move made that have not been heard are started in
// `d.state.started` now, and the snapshot that later carries the same event at the same count
// is not heard again. An event the server tells differently is heard as the server tells it.
// The number started.
int q3_hear_ahead(Demo& d, const ge::classic::Q3PlayerState& ahead);
// How far the watched player's eye run ahead stands from where its state puts it at `time_ms`
// (units up; q3/defs/q3_held.hpp): below 0 for a while after a hard landing, a step up the run
// ahead made, or a crouch it began (above 0 standing up). A snapshot's eye has its own landing
// and crouch already; an eye run ahead adds this.
float q3_eye_glide(const Demo& d, int32_t time_ms);
// How long ago the run ahead fired the player's weapon, at `time_ms` on its clock (-1: never
// heard ahead): the viewer's own muzzle flash starts on the frame the shot is made, as the
// shot's sound does, and lasts its time on that clock (q3/defs/q3_held.hpp `q3_flash_shown`).
int32_t q3_flash_ahead_ms(const Demo& d, int32_t time_ms);

// The view's motion on `me` at `time_ms` (q3/defs/q3_view.hpp), its view at `angles`: the angles
// laid on the view (degrees), and in `lift` the eye raised by the stride (units).
ge::shooter::Vec3f q3_view_kick(const Demo& d, const ge::classic::Q3PlayerState& me,
                                ge::shooter::Vec3f angles, int32_t time_ms, float& lift);

// The whole stream behind the frame last read (every field of the newest snapshot's player and
// entities, the config strings), or null when `d` is not this format's.
const net::Q3ServerStream* q3_demo_stream(const Demo& d);

// THE FRAME AS THE GAME'S OWN HUD READS IT (`DemoState::module_view` of a frame of this format):
// the snapshot's whole player state, its server time, and the match's words off the config
// strings.
// One line of the scores the server sent when asked, in its order (best first).
struct Q3ScoreLine {
  int32_t client = 0, score = 0, ping = 0, minutes = 0;
  int32_t powers = 0;  // a bit a power held (the flags among them)
};
// What a player's own settings say that the scoreboard shows.
struct Q3PlayerCard {
  int32_t team = 0, bot_skill = 0, handicap = 100, wins = 0, losses = 0;
};

// A team mate as the server last told of him (`tinfo`): his slot, the number of the place he is
// at (a name among the level's places), his health, armour, weapon and powers (a bit a power).
struct Q3TeamMate {
  int32_t client = 0, place = 0, health = 0, armour = 0, weapon = 0, powers = 0;
};
constexpr size_t kQ3TeamMatesMost = 32;  // the mates a `tinfo` is read for at most

// How many of the team's last lines a view carries.
constexpr int32_t kQ3TeamSaidKept = 8;
struct Q3DemoView final : DemoModuleView {
  ge::classic::Q3PlayerState player = {};
  int32_t server_time = 0;  // ms
  // The newest snapshot's message and the server commands read up to now.
  int32_t snapshot_message = 0, server_commands = 0;
  bool held_back = false;  // the newest snapshot waited for the player's rate
  int32_t game_type = 0, frag_limit = 0, capture_limit = 0;
  int32_t leader = -9999, runner_up = -9999;  // the two scores sent (red's and blue's)
  int32_t level_start = 0;                    // ms: the match clock's zero
  int32_t warm_up = 0;  // 0 playing, below 0 waiting for players, else ms: the start
  int32_t red_flag = -1, blue_flag = -1;              // a flag's state 0..2 in a flag game
  int32_t vote_since = 0, vote_yes = 0, vote_no = 0;  // ms: when a vote was called, 0 none
  std::string vote_text;
  std::string motd;  // the server's message of the day ("": none)
  // The map materials the rules swap now, as the server sends them ("from=to:time@" each:
  // classic/app/q3_map_places.hpp reads it).
  std::string material_swaps;
  int32_t fights = 0;  // the match restarted in place with no warm-up, "FIGHT!" this many times
  bool level_shot = false;  // the server takes the level's picture next (`clientLevelShot`): no HUD
  // The vote among the player's own team, as the vote above (none off a team).
  int32_t team_vote_since = 0, team_vote_yes = 0, team_vote_no = 0;
  std::string team_vote_text;
  std::vector<Q3ScoreLine> scores;  // the last scores sent
  int32_t red_score = 0, blue_score = 0;
  std::array<Q3PlayerCard, 64> cards{};  // by client number
  // The player's last death at another's hands: who, and the server's clock then (0: none yet).
  int32_t killer = -1, killed_at = 0;
  // What moves in the frame, sorted for whoever draws it (q3_scene.hpp).
  Q3Scene scene;
  // The whole stream the frame was read from, while the recording that made it is not read
  // further: what a hosted client game module reads (q3_cgame_host.hpp).
  const net::Q3ServerStream* stream = nullptr;
  // The lines said to the player's team so far (`tchat`), and the last few of them: line n at
  // `team_lines[n % kQ3TeamSaidKept]`.
  int32_t team_said = 0;
  std::array<std::string, kQ3TeamSaidKept> team_lines;
  // The player's team mates as last told (in the server's order) and the names of the level's
  // places by number (0 and an unnamed one empty).
  std::vector<Q3TeamMate> mates;
  std::vector<std::string> places;
};
// The module's `view_between`: `to`'s view with its scene glided back towards `from`'s
// (q3_scene.hpp's `q3_scene_glide`); the rest is `to`'s.
void q3_view_between(const DemoModuleView& from, const DemoModuleView& to, float f,
                     std::shared_ptr<DemoModuleView>& drawn, const DemoViewAround& around = {});
// The module's `view_late`: `to`'s view `late_s` past its frame, its players sent moving on run
// on along their line (q3_scene.hpp's `q3_scene_run_on`).
void q3_view_late(const DemoModuleView& to, float late_s, std::shared_ptr<DemoModuleView>& drawn);
// `ds`'s view when the frame is this format's, else null.
const Q3DemoView* q3_demo_view(const DemoState& ds);

// The config strings a client's game reads, past the two every game of the protocol has.
inline constexpr int kQ3CsMusic = 2, kQ3CsMessage = 3, kQ3CsMotd = 4, kQ3CsModels = 32,
                     kQ3CsSounds = 288, kQ3CsPlayers = 544;
// The match's words: the warm-up, the two scores, a vote (when, what, yes, no), the clock's zero
// and the flags' states.
inline constexpr int kQ3CsWarmUp = 5, kQ3CsScores1 = 6, kQ3CsScores2 = 7, kQ3CsVoteTime = 8,
                     kQ3CsVoteText = 9, kQ3CsVoteYes = 10, kQ3CsVoteNo = 11, kQ3CsLevelStart = 21,
                     kQ3CsFlagStatus = 23, kQ3CsShaderState = 24;
// A team's vote: two strings of each kind, red's then blue's.
inline constexpr int kQ3CsLocations = kQ3CsPlayers + 64, kQ3LocationsMost = 64;
inline constexpr int kQ3CsTeamVoteTime = 12, kQ3CsTeamVoteText = 14, kQ3CsTeamVoteYes = 16,
                     kQ3CsTeamVoteNo = 18;
inline constexpr int kQ3NamedModels = 256, kQ3NamedSounds = 256;
inline constexpr int32_t kQ3SolidBrush = 0xffffff;  // an entity's `solid`: its model is the map's

}  // namespace shooters_edge::client
