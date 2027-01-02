// RETURN TO CASTLE WOLFENSTEIN PLAYED FROM WHAT ITS SERVER SAYS: a recording of either release, or
// the stream of a server joined, read into the shared demo state (client/demos/demo.hpp) a snapshot
// at a time, with what only this game has in a view of its own.
//
//   rtcw_play_begin(demo);                  // the release is told by the first message
//   while (rtcw_play_next(demo, error) == DemoRead::frame) {
//     const RtcwDemoView* v = rtcw_demo_view(demo.state);   // the player, scene, HUD memory
//   }
//
// - **The world's things** are `RtcwDemoView::scene` (rtcw_scene.hpp), made anew for the moment
//   drawn, so what flies or turns between two snapshots does so smoothly. The shared state holds
//   the map's own moving parts under their names ("*3") and everything else marked as drawn by
//   the game. `DemoState::models` is the scene book's list with those names after it, and the
//   first 32 of the book's figures stand in `DemoState::figure_keys`, by the book's row.
// - **The eye** goes through `RtcwEye`: a shot's kick, a blow, a landing, a shake. A scripted
//   scene's camera takes its place when its file can be opened.
// - **Events** start sounds (rtcw_event_sounds.hpp), tell the HUD's memory what was picked up,
//   and open the pages the level shows. The watched player's are taken off their own state, so
//   the entity made from it (it is in no snapshot) starts none twice. What stood in the level
//   before it came into sight tells nothing old.
// - **The files.** Sound scripts, scripted cameras and the packs' texts are read through
//   `rtcw_play_files`, set by whoever has the packs open. Without them named sounds are silent and
//   scenes are seen from the player's eye.
// - **The fog** is the server's last word on it, the map's own while it has said none. What the map
//   names is handed over by `rtcw_play_map` once the map is read; until then the air is clear.
//
// ge:summary Return to Castle Wolfenstein's stream or recording read into the drawn demo state
// ge:keywords rtcw demo-play recording playback snapshot rtcw_play_begin rtcw_play_next
// ge:keywords rtcw_demo_view rtcwdemoview rtcw_play_files demo-state scripted-camera notebook
// ge:keywords rtcw_play_map rtcwplaymap distance-fog rtcw_look_ahead rtcw_switch_heard
// ge:keywords rtcw_look_told own-events-ahead stairs-glide
// ge:skill shooter replay
// ge:test tests/rtcw_demo_play_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/join/join_greeting.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_eye.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_frame_fog.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_music.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_fight.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_voices.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_words.hpp"

namespace shooters_edge::client {

// What the packs give a playback.
struct RtcwPlayFiles {
  RtcwTextOpen open;                            // a file's text
  std::function<bool(const std::string&)> has;  // whether a file is there
  RtcwSoundBook sounds;
  hud::RtcwWords words;
  RtcwVoices voices;                    // a multiplayer match's
  std::shared_ptr<RtcwTagModels> tags;  // of the models things hang on
};
// Null: none. Every playback begun or read after it uses these.
void rtcw_play_files(std::shared_ptr<const RtcwPlayFiles> files);

// What the level's map gives it.
struct RtcwPlayMap {
  ge::classic::RtcwNamedFog air;
  ge::bsp::app::DistanceFog sky;
  ge::bsp::app::SkyScene scene;
  ge::classic::RtcwNamedFog water;  // while the player's eyes are under, single player only
  std::vector<RtcwGroundBrush> grounds;
  std::vector<ge::shooter::Vec3f> middles;  // of the map's own models, by their number
};
// The map last read. A playback takes it on with its next snapshot.
void rtcw_play_map(std::shared_ptr<const RtcwPlayMap> map);
// What the server that last began level `map` says of itself (client/join/join_greeting.hpp), its
// message of the day with its colour marks, which the loading page draws; nothing: another level.
JoinGreeting rtcw_play_greeting(std::string_view map);
// The player begins the level that waits (`RtcwDemoView::waits`): its picture comes up over three
// seconds from the next snapshot on. On a playback of a recording nobody is asked.
void rtcw_play_starts();
int32_t rtcw_play_started();  // how many times it was told

// The pages a level opens for the player: a book, a paper, the briefing.
struct RtcwPagesTold {
  std::string page;    // the menu to open; empty: none told
  int32_t opened = 0;  // how many times the level opened one
  int32_t closed = 0;  // and closed them all
  uint32_t held = 0;   // the notebook's pages, a bit each
  int32_t told = 0;    // how many times there was something new to read in it
  int32_t news = 0;    // what that was last: 1 a page, 2 an objective
};

// A player's death, as a match's server told everyone of it.
struct RtcwDeath {
  int32_t dead = 0;
  int32_t by = -1;    // a player's number, the dead one's own for his own doing; -1 no player's
  int32_t cause = 0;  // the multiplayer release's number
};

struct RtcwDemoView final : DemoModuleView {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  int32_t time_ms = 0;
  std::shared_ptr<const std::vector<std::string>> texts;  // the server's, by its own numbers
  std::string swaps;  // the map's materials swapped now, "from=to:seconds@" each
  std::shared_ptr<const RtcwSceneBook> book;
  std::shared_ptr<RtcwTagModels> tags;  // null without the files
  ge::classic::RtcwPlayerState player;
  // The snapshot's, the watched player's own among them (never the one of an event at a place).
  std::vector<ge::classic::RtcwEntityState> entities;
  bool sprints = false, sprinted = false;  // his breath goes down: he runs his fastest; he just did
  int32_t own_steps = 0;                   // how many of his footsteps have sounded so far
  // The other game whose weapons the players hold (the server's `sv_wear`); null: none.
  const ge::classic::RtcwWorn* worn = nullptr;
  std::vector<RtcwPole> poles;
  RtcwScene scene;
  RtcwHeldSway sway;
  hud::RtcwHudMemory hud;
  hud::RtcwMatchTold match;          // of a multiplayer server alone
  std::vector<RtcwDeath> deaths;     // told since the frame before
  int32_t message = 0, command = 0;  // the numbers of the snapshot and the newest server command
  bool held_back = false;            // the snapshot waited for the player's rate
  int32_t taken_item = 0;            // the row of what `hud.taken` names
  RtcwMusicTold music;
  RtcwPagesTold pages;
  RtcwOwnFight fight;                      // as the snapshots tell it, never run ahead
  std::shared_ptr<const RtcwPlayMap> map;  // null: none read yet
  ge::classic::RtcwFogFade fade;           // the fog as the server's words turn it
  ge::bsp::app::FrameFog fog;              // as it stands at `time_ms`
  bool camera = false;                     // a scripted scene's camera sees
  float fov = 0;                           // that camera's, degrees across; 0: the player's own
  ge::shooter::Vec3f camera_at, camera_angles;
  float lens = 0;        // a scope's or the binoculars' width, degrees across; 0: the player's own
  bool waits = false;    // the level is loaded and waits for the player to begin it
  bool watches = false;  // he joined to watch: he is not asked which side to take
  // What the scripted scene has to tell the server, in order.
  std::vector<std::string> to_server;
};

// The release whose recording `bytes` are; none for anything else.
std::optional<ge::classic::RtcwRelease> rtcw_recording_release(std::span<const uint8_t> bytes);
// `d` begun on `bytes` when they are a recording of either release (ClientModule's `demo_begin`).
bool rtcw_play_open(std::span<const uint8_t> bytes, Demo& d);
// `d` begun with nothing read; its bytes are set. The release is the one whose reader takes the
// first message, told by the protocol the server names in it.
void rtcw_play_begin(Demo& d);
// The same for a stream whose release is known before its first byte.
void rtcw_play_begin(Demo& d, ge::classic::RtcwRelease release);

// The next snapshot that can be drawn.
DemoRead rtcw_play_next(Demo& d, std::string& error);

// What a playback of a multiplayer match keeps of its server's stream; null for any other demo.
const ge::gen3::ServerStream<net::RtcwMpRecords>* rtcw_match_stream(const Demo& d);

// The view of the frame last read; null when `s` is no frame of this game's.
const RtcwDemoView* rtcw_demo_view(const DemoState& s);

// The view of the frame drawn, `v` a copy of it, put where the player has been run on to by his own
// moves (net/rtcw_remote.hpp): the eye with its swing, kicks and shakes worked out afresh for
// `ahead`, whose place is drawn at `at`, and the weapon in his hand with it. What his moves did (a
// shot, a landing, a thing picked up) is heard and felt now, and not again when a snapshot tells of
// it; stairs climbed lift the eye evenly.
void rtcw_look_ahead(Demo& d, const ge::classic::RtcwPlayerState& ahead, ge::shooter::Vec3f at,
                     RtcwDemoView& v);
// The player is drawn where the snapshots have him again.
void rtcw_look_told(Demo& d);
// The change of weapon `s` heard by the player.
void rtcw_switch_heard(DemoState& s, const RtcwSwitch& change);

// The campaign's number of an event or a weapon `release` told; 0 for one the campaign has not.
int32_t rtcw_play_event(ge::classic::RtcwRelease release, int32_t told);
int32_t rtcw_play_weapon(ge::classic::RtcwRelease release, int32_t told);
// The same for what is seen in the hand: a class's tool has a number too (RtcwHeldTool).
int32_t rtcw_play_held(ge::classic::RtcwRelease release, int32_t told);

// ClientModule's hooks (client_module.hpp).
FrameThings rtcw_frame_things(const DemoState& s);
void rtcw_view_between(const DemoModuleView& from, const DemoModuleView& to, float f,
                       std::shared_ptr<DemoModuleView>& drawn, const DemoViewAround& around);
void rtcw_view_late(const DemoModuleView& to, float late_s, std::shared_ptr<DemoModuleView>& drawn);

}  // namespace shooters_edge::client
