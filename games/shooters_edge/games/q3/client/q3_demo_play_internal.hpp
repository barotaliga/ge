// Quake III Arena's recording read into the shared demo state, the parts its files share
// (q3_demo_play.hpp): the playback's own state and what happened to an entity in a frame. Not
// part of the public API.
//
// ge:summary Quake III Arena's recording: the playback state q3_demo_play*.cpp share
// ge:keywords q3 demo playback-state demo-events
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#pragma once

#include "shooters_edge/games/q3/client/q3_demo_play.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/own_events.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q3/client/q3_announcer.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_hosted_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_obituary.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/defs/q3_view.hpp"
#include "shooters_edge/games/q3/hud/q3_hud_feed.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::client {
extern const ClientModule q3_client_module;  // q3_module.cpp

namespace detail::q3_demo_play {
namespace gc = ge::classic;
using gc::protocol::info_get;

constexpr size_t kSlots = 32;        // the shared state's players
constexpr int32_t kPainGapMs = 500;  // between one player's cries of pain
constexpr float kMuzzleAhead = 14;   // a bullet's tracer starts this far ahead of the eye
constexpr float kStandingEye = 26, kCrouchedEye = 12;  // another's eye over its place
constexpr int kWorldEntity = gc::kQ3MaxEntities - 2;   // a sound of no one's
constexpr size_t kPickedKept = 64;           // pickups heard and not yet matched to an item gone
constexpr int32_t kPickedForMs = 1000;       // a pickup not matched by then is let go
constexpr float kPickedReach = 96;           // units from the taker the item it took lay
constexpr int32_t kOverdueMs = 2000;         // an item not back this long after it was due
constexpr int32_t kReturningShownMs = 1000;  // the scene lists an item this long before it is back

struct Play final : DemoModuleState {
  Q3DemoReader reader;  // `reader.file` is set from the demo's bytes at each read
  // A mod's own client game draws this stream: its sounds are heard, ours for events and the
  // announcer are not (q3_hosted_sounds.hpp).
  bool hosted = false;
  std::string long_string;  // a long config string's pieces so far
  // Another game's weapons in the slots (the server's `sv_wear`), as of the last frame read:
  // heard as their own (q3_event_sounds.hpp's `Q3SoundAsk::worn`); null: the game's own.
  const server::Q3Wear* wear = nullptr;
  // The swaps the server told by word (`remapShader from to time`), in the shader state's form,
  // drawn after the shader state's own.
  std::string said_swaps;
  // Each entity's event as last seen (0: none, or the entity was out of the snapshot), so an
  // event is acted on once.
  std::array<int32_t, gc::kQ3MaxEntities> event = {};
  // When each speaker that sounds by itself sounds next (game time, ms; 0: when first seen).
  std::array<int32_t, gc::kQ3MaxEntities> speaker_next = {};
  // What the game's own view carries from frame to frame: the last scores, the last death.
  std::vector<Q3ScoreLine> scores;
  int32_t team_scores[2] = {};
  int32_t killer = -1, killed_at = 0;
  // The player's own events, each heard once, ahead of the server or as it tells them; and the
  // event last put on the player from outside.
  ge::gen3::OwnEvents own;
  int32_t own_outside = 0;
  // When the run ahead last fired the player's weapon, on its own clock (0 never): its flash.
  int32_t shot_ahead = 0;
  // The watched player's last hard landing: when (0 never) and how far it dips the view.
  int32_t landed = 0;
  float land_dip = 0;
  float falling = 0;  // his speed downward when last seen off the ground, units/s
  // The eye's glides: a crouch's change of height as the snapshots show it, and the run ahead's
  // own step up and change of height (when each began, 0 never, and how far).
  int32_t ducked = 0, ducked_ahead = 0, stepped = 0;
  float duck_change = 0, duck_change_ahead = 0, step_change = 0;
  int32_t height = 0, height_ahead = 0;  // the eye's height as last read
  bool height_read = false, height_ahead_read = false;
  // The last blow's kick on the view, and the state's count of blows as last read.
  gc::Q3ViewKick blow;
  int32_t damage_seen = 0;
  std::array<int32_t, gc::kQ3MaxClients> pained = {};
  // ... and when a lent arc or fire he holds was last heard.
  std::array<int32_t, gc::kQ3MaxClients> roared = {};
  // Each player firing (a held beam) as of the last frame read: a lightning gun's shot is heard
  // only when its firing starts.
  std::array<bool, gc::kQ3MaxClients> firing = {};
  // The announcer's: how the watched player (`stood_for`, -1 none yet) stood a frame ago, and
  // what has been said this level.
  Q3Standing stood;
  int32_t stood_for = -1;
  Q3Announced announced;
  Q3CountDown count_down;
  // The warnings' (`warn`): the watched player's ammunition (hud::q3_ammo_warning) and the game
  // time as of the last frame, -1 before one.
  int32_t ammo_warning = 0;
  int32_t warned_at = -1;
  int32_t fights = 0;  // the match restarted in place without a warm-up: "FIGHT!" this many times
  Q3AnnouncerLine line;
  std::vector<Q3LiveEffect> effects;                // what events left to be seen, while each lives
  std::array<int32_t, gc::kQ3MaxEntities> fired{};  // ms: when its weapon last fired; 0 never
  std::array<int32_t, gc::kQ3MaxEntities> healed{};  // ms: when it last used a medkit; 0 never
  // The `fired` a scene has shown new, and that scene's clock.
  std::array<int32_t, gc::kQ3MaxEntities> flashed{}, flashed_at{};
  std::array<int32_t, gc::kQ3MaxEntities> returned{};  // ms: when an item came back; 0 never
  // r_respawns: each map item as last seen lying (its row, 0 none or a dropped one), and once a
  // pickup of it was seen, when the game's own clock brings it back (`back_at`, ms).
  struct Lying {
    int32_t item = 0;
    ge::shooter::Vec3f origin{}, angles{};
    int32_t back_at = 0;  // 0: lying there (or not known taken)
  };
  std::array<Lying, gc::kQ3MaxEntities> lying{};
  // Pickups heard and not yet matched to an item gone from the frame: the row, where the taker
  // stood, when.
  struct Picked {
    int32_t item = 0;
    ge::shooter::Vec3f at{};
    int32_t time = 0;
  };
  std::vector<Picked> picked;
  // Overload's obelisks: when each was first seen destroyed (0: standing), and whether the sound
  // of its coming back has been heard since.
  std::array<int32_t, gc::kQ3MaxEntities> base_down{};
  std::array<bool, gc::kQ3MaxEntities> base_rung{};
  bool forced = false;      // the figures were last written as `cg_forceModel` has them
  bool level_shot = false;  // the level's picture is taken next: no HUD till another level
  // The team's lines said so far, and the last few of them (line n at n's place in the ring).
  int32_t team_said = 0;
  std::array<std::string, kQ3TeamSaidKept> team_lines;
  std::vector<Q3TeamMate> mates;  // as the last `tinfo` told
  std::unique_ptr<DemoModuleState> clone() const override { return std::make_unique<Play>(*this); }
  void take_view(DemoState& s) const override;  // q3_demo_play.cpp
};

inline Play* play_of(Demo& d) { return static_cast<Play*>(d.module_state.state.get()); }

// A sound the server lists, as the window's sound list holds it: under the sound folder.

// What happened to an entity, or to the watched player, this frame.
struct Happened {
  int32_t entity = 0;  // who carries it
  int32_t event = 0, parm = 0;
  int32_t weapon = 0;
  bool quad = false;
  int32_t voice = -1;  // the player whose voice it speaks with (-1: nobody's)
  bool own = false;    // the watched player's own, off their state
  ge::shooter::Vec3f at;
};

int hum_index(std::string_view name);
int model_index(DemoState& s, std::string_view name);
void wear_figures(DemoState& s, Play& p);
void new_level(Demo& d, Play& p);
int own_vote_side(const net::Q3GameState& g);
void take_command(Demo& d, Play& p, std::string text);
const char* kept_name(std::string name);
const char* means_word(int32_t means);
void tell_death(DemoState& s, const Play& p, const gc::Q3PlayerState& me,
                const net::Q3EntityState& e);
void take_event(DemoState& s, Play& p, const Happened& h, int32_t time);
void speak(DemoState& s, Play& p, const net::Q3EntityState& e, const ge::shooter::Vec3f& at,
           int32_t time);
void warn(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time);
void announce(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time);
void take_own_events(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time);
std::shared_ptr<Q3DemoView> own_view(const Play& p);
gc::Q3ViewMotion motion_of(const Play& p, const gc::Q3PlayerState& me, ge::shooter::Vec3f angles,
                           int32_t time);
bool muzzle_of(const net::Q3ServerStream& stream, const net::Q3Snapshot& snap, int32_t shooter,
               ge::shooter::Vec3f& out);

}  // namespace detail::q3_demo_play

}  // namespace shooters_edge::client
