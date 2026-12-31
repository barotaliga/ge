// Quake II's movers' and triggers' kinds, states and actions, and a team's frame (q2_map.cpp's
// own vocabulary, in a header so the file stays under the line cap).
//
// ge:summary Quake II's movers' kinds, states and think actions, and a team moved as one
// ge:keywords q2 movers triggers mover-kinds mover-state think-actions team-movers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/games/q2/defs/q2_names.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server::q2map {

// The movers' and triggers' kinds, from their class names.
enum Class : uint8_t {
  kNone,
  kDoor,
  kButton,
  kPlat,
  kTrain,
  kWall,
  kTimer,
  kTriggerOnce,
  kTriggerMultiple,
  kRelay,
  kAlways,
  kPush,
  kHurt,
  kTeleporter,
  kChangeLevel,
  kSpeaker,
  kExplosion,
  kSecret,
  kGoal,
  kDoorField,
  kPlatField,
  kDoorRotating,
  kRotating,
  kAreaPortal,
  kLight,
  kHelp,
  kCrossTrigger,
  kCrossTarget,
  kElevator,
  kSecretDoor,
  kPlat2,  // Ground Zero's plat that goes either way (q2_gz_plat.cpp)
  kPlat2Field,
  kQuakeTeleporter,  // Quake's `trigger_teleport`, on its maps (q2_map.hpp § Quake's maps)
};

// A mover's states: at rest at its first place, going to its second, at its second, coming back.
enum State : uint8_t { kAtFirst, kGoing, kAtSecond, kComing };

// The actions a think or an arrival runs.
enum Act : uint8_t {
  kNoAct,
  kDoorClose,
  kDoorTop,
  kDoorBottom,
  kButtonIn,
  kButtonReturn,
  kButtonOut,
  kPlatDown,
  kPlatTop,
  kPlatBottom,
  kTrainFind,
  kTrainNext,
  kTrainCorner,
  kTimerFire,
  kAlwaysFire,
  kRemove,
  kCrossCheck,
  kPlatUp,  // a plat stepped on in coop, rising after coop_elevator_delay (saves keep these)
  // A secret door's steps (secret_use): out to the side, a pause, back along its arrow, the
  // wait, the way home in two moves.
  kSecretAside,
  kSecretOut,
  kSecretOpen,
  kSecretIn,
  kSecretBeside,
  kSecretHome,
  kSecretShut,
  kPlat2Go,  // Ground Zero's plat2 (q2_gz_plat.cpp): off to its other end; there
  kPlat2Arrive,
  kSmartRise,  // Ground Zero's smart water (q2_gz_water.cpp): rising, steered each frame
};

struct Mover {
  Class cls = kNone;
  int corner = -1;  // a train's current corner
};

// The kind a class name is; kNone for any other. The movers' frame asks it of every entity, so
// the names are a table built once (docs/perf.md § The single-player campaigns).
inline Class class_of_name(std::string_view c) {
  static constexpr std::pair<std::string_view, Class> kClasses[] = {
      {"func_door", kDoor},
      {"func_door_secret", kSecretDoor},
      {"func_water", kDoor},  // a door of water
      {"func_button", kButton},
      {"func_plat", kPlat},
      {"func_plat2", kPlat2},
      {"plat2_field", kPlat2Field},
      {"func_train", kTrain},
      {"trigger_elevator", kElevator},
      {"misc_viper", kTrain},  // the fly-by ships run their path as a train
      {"misc_strogg_ship", kTrain},
      {"misc_crashviper", kTrain},  // The Reckoning's: a ship as the viper; a transport
      {"misc_transport", kTrain},   // that runs its path from the start, unseen until used
      {"func_wall", kWall},
      {"func_timer", kTimer},
      {"trigger_once", kTriggerOnce},
      {"trigger_multiple", kTriggerMultiple},
      {"trigger_relay", kRelay},
      {"trigger_always", kAlways},
      {"trigger_push", kPush},
      {"trigger_hurt", kHurt},
      {"misc_teleporter", kTeleporter},
      {"trigger_teleport", kQuakeTeleporter},
      {"target_changelevel", kChangeLevel},
      {"target_speaker", kSpeaker},
      {"target_explosion", kExplosion},
      {"target_secret", kSecret},
      {"target_goal", kGoal},
      {"door_field", kDoorField},
      {"plat_field", kPlatField},
      {"func_door_rotating", kDoorRotating},
      {"func_rotating", kRotating},
      {"func_areaportal", kAreaPortal},
      {"light", kLight},
      {"target_help", kHelp},
      {"target_crosslevel_trigger", kCrossTrigger},
      {"target_crosslevel_target", kCrossTarget},
  };
  static const ge::classic::NameTable<Class> kTable(kClasses, kNone);
  return kTable(c);
}

// A team of movers (doors or trains sharing `team`) moves as one: a frame one part is blocked
// undoes every part's move and all they carried, delays every part's next think by a frame, and
// none of them steps; a frame none is, they step after the last has moved (q2_map_team.cpp).
struct TeamFrame {
  int master = -1;
  bool blocked = false;
  std::vector<Q2Entity> parts;                         // the team as it was
  std::vector<std::pair<sh::Vec3f, sh::Vec3f>> where;  // every entity's place and angles
  std::vector<std::pair<ge::classic::Q2State, sh::Vec3f>> players;  // moves and view angles
  std::vector<int> ground;
  std::vector<size_t> steps;  // the parts whose step is due once the team has moved
};

// Ground Zero's trains and fans (q2_gz_trains.cpp), each a no-op outside the pack: a train
// leaving corner `leaving` takes its speeds; a train's team made its riders (after link_doors);
// the riders' velocities and the ramping fans, at each frame's start; a fan's spawn and its use
// (true when the pack's use ran).
void gz_train_corner(const Q2Server& s, Q2Entity& train, int leaving);
void gz_train_teams(Q2Server& s);
void gz_movers_frame(Q2Server& s);
void gz_fan_spawn(const Q2Server& s, Q2Entity& e);
bool gz_fan_use(Q2Server& s, Q2Entity& e, int activator);

// The movers' samples (q2_map_sounds.cpp): starts, ends, the loops while they move, the pad's hum
// and burst, a button's press.
inline constexpr const char* kDoorStart = "doors/dr1_strt.wav";
inline constexpr const char* kDoorEnd = "doors/dr1_end.wav";
inline constexpr const char* kPlatStart = "plats/pt1_strt.wav";
inline constexpr const char* kPlatEnd = "plats/pt1_end.wav";
inline constexpr const char* kDoorMove = "doors/dr1_mid.wav";  // the loops while they move
inline constexpr const char* kPlatMove = "plats/pt1_mid.wav";
inline constexpr const char* kPadHum = "world/amb10.wav";  // a teleporter's pad
inline constexpr const char* kTeleSound =
    "misc/tele1.wav";  // its burst, at the pad and at the exit
inline constexpr const char* kButtonSound = "switches/butn2.wav";

// A door's start or end sample (q2_map_sounds.cpp); null when it moves quietly.
const char* door_sample(const Q2Server& s, const Q2Entity& e, bool start);
// The sound list's index of `name`, put on the list when it is not there; 0 for no name.
int sound_index(Q2Server& s, const std::string& name);
// Every entity's loop and the one-shots beside it put on the sound list, as the map starts.
void map_loops(Q2Server& s);
// The loop entity `e` (at `i`) makes this frame; 0 none.
int loop_now(const Q2Entity& e, int i);

// Starts team `master`'s frame: what to put back should a part be blocked.
void team_begin(Q2Server& s, TeamFrame& t, int master);

// A part of team `t` was blocked: everything back as it was, every part's think a frame later.
void team_undo(Q2Server& s, TeamFrame& t);

}  // namespace shooters_edge::server::q2map
