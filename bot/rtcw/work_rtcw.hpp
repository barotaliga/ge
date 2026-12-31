// WHAT A BOT DOES FOR ITS SIDE IN RETURN TO CASTLE WOLFENSTEIN: the objectives read off the map's
// file and the snapshots (nothing a player's client is not told), one of them chosen by the bot's
// class and by how much it is worth from where it stands, and what its hands do once it is there.
//
//   RtcwWork w;  rtcw_work_learn(w, map, tracer);           // once a level
//   rtcw_work_choose(w, view);                              // each tick: w.job, the place to be
//   if (rtcw_work_hands(w, view, hands)) ...                // a tool in use: look, press, stand
//
// THE OBJECTIVES:
// - A GROUND is a `trigger_objective_info` of the map. The server marks every one that still stands
//   (an entity sent to everybody, wherever they are), so one with no mark is blown. One with a
//   target is blown up by an engineer of the other side: dynamite laid in it, then armed with the
//   pliers. The side it belongs to can take the fuse out with its own pliers.
// - THE DOCUMENTS (`team_CTF_redflag` the Axis's, `team_CTF_blueflag` the Allies'): taken by the
//   other side and carried to a `trigger_flagonly`; dropped, their own side touches them home.
// - A CHECKPOINT (`team_WOLF_checkpoint`): walked to, or worked by hand until the flag flies.
// - THE FALLEN: a medic's syringe puts a teammate back up while the body waits for one.
// - Nothing of these to do: one of its own objectives is stood by, or the enemy's walked at.
//
// PLACES. A ground's box is often a wall or a door itself, so where to stand is searched for in and
// round it at `learn` (the body let down onto the floor). A place where nothing came of it within a
// while is left for the next; a whole objective is rested when its last place failed.
//
// THE GRENADE'S RULE holds for dynamite too: nobody walks up to a ground that is about to blow,
// but those who go to take the fuse out.
//
// ge:summary A standalone bot's part in a Return to Castle Wolfenstein match: which objective, and
// ge:summary the tools used at it
// ge:keywords sebot-rtcw rtcwwork objectives dynamite pliers defuse documents checkpoint syringe
// ge:keywords rtcw_work_learn rtcw_work_choose rtcw_work_hands engineer medic revive
// ge:skill bots shooter
// ge:test tests/rtcw_sebot_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"

namespace shooters_edge::net {

inline constexpr int32_t kRtcwSideAxis = 1, kRtcwSideAllies = 2, kRtcwSideWatching = 3;

enum class RtcwJobKind : uint8_t {
  none,
  carry,       // the documents to where they are wanted
  defuse,      // the enemy's dynamite in its own ground
  leave,       // away from dynamite
  give_back,   // its own documents, dropped
  blow,        // dynamite into the enemy's ground
  revive,      // a teammate
  steal,       // the enemy's documents
  checkpoint,  // the flag on a pole
  guard,       // its own objective
  press,       // the enemy's, for one who can do nothing to it but keep its guards busy
  lever,       // what opens the gate that bars its way
};
inline constexpr int kRtcwJobKinds = 12;
const char* rtcw_job_name(RtcwJobKind kind);

struct RtcwJob {
  RtcwJobKind kind = RtcwJobKind::none;
  int32_t thing = -1;         // which: a ground's or a pole's index, else the entity
  ge::shooter::Vec3f at;      // where to stand, the body's origin
  ge::shooter::Vec3f middle;  // the thing itself
};

struct RtcwGroundSeen {
  int32_t side = 0;
  bool blows = false;         // it has a target: dynamite does something
  ge::shooter::Vec3f lo, hi;  // its box
  std::vector<ge::shooter::Vec3f> places;
  bool stands = true;       // its mark is sent
  int32_t burns_until = 0;  // armed dynamite was seen in it
};
struct RtcwPole {
  ge::shooter::Vec3f at;
  int32_t flags = 0;    // the entity's spawnflags
  int32_t side = 0;     // who holds it, as last seen
  bool stands = false;  // the server has it: a map's poles for another kind of game are left out
  std::vector<ge::shooter::Vec3f> places;
};
struct RtcwDrop {
  int32_t wants = 0;  // the documents of side 1, 2, as a mask
  std::vector<ge::shooter::Vec3f> places;
  ge::shooter::Vec3f middle;
};
// A brush in the way that any shot breaks: planks, wire, a pane.
struct RtcwPane {
  int32_t model = 0;
  ge::shooter::Vec3f lo, hi;
};
// A gate the map's script moves (in its own space: where it stands is told by the server), and what
// is worked by hand to move one.
using RtcwGate = RtcwPane;
struct RtcwLever {
  std::vector<ge::shooter::Vec3f> places;
  ge::shooter::Vec3f middle;
};
struct RtcwPapers {
  bool on_map = false;
  ge::shooter::Vec3f home, at;
  int32_t gone_until = 0;  // nobody finds them there: looked for elsewhere until then
  bool dropped = false;
};

// Everything a tick knows, filled by the seat's mirror.
struct RtcwWorkView {
  const RtcwMpClientEnd* end = nullptr;
  const ge::classic::RtcwPlayerState* me = nullptr;  // run ahead
  const ge::classic::RtcwMoveRules* rules = nullptr;
  int32_t now = 0;  // the server's time, ms
};

struct RtcwWork {
  std::vector<RtcwGroundSeen> grounds;
  std::vector<RtcwPole> poles;
  std::vector<RtcwDrop> drops;
  std::vector<RtcwPane> panes;
  std::vector<RtcwGate> gates;
  std::vector<RtcwLever> levers;
  std::array<RtcwPapers, 2> papers;  // the Axis's, the Allies'

  bool poles_told = false;  // the level's first list of things was read for them

  RtcwJob job;
  int32_t since = 0;    // when the job was taken up
  int32_t near_ms = 0;  // how long it has stood at its place
  int32_t last = 0;
  ge::shooter::Vec3f got_to;  // where it last came on from, and when
  int32_t got_to_ms = 0;
  bool busy = false;                     // its hands are at it
  size_t place = 0;                      // which of the thing's places it goes to
  int32_t fuse_lit = -1;                 // the ground it set burning last
  int32_t barred_until = 0, pulled = 0;  // a gate bars its way; when it began to work the lever
  struct Rest {
    RtcwJobKind kind = RtcwJobKind::none;
    int32_t thing = -1, until = 0;
  };
  std::vector<Rest> rests;

  // What came of it, counted off the snapshots.
  std::array<int32_t, kRtcwJobKinds> taken_up{};
  int32_t armed = 0;
};

// The hands' part of a move.
struct RtcwHands {
  ge::shooter::Vec3f looks_at;
  int32_t weapon = 0;  // 0: what it has
  bool fires = false, uses = false, ducks = false;
  bool yields = false;  // a fight comes first
};

void rtcw_work_learn(RtcwWork& w, const ge::bsp::Map& map, ge::bsp::BrushTracer& tracer);
// The player's side and class, as its own state says.
int32_t rtcw_side_of(const ge::classic::RtcwPlayerState& ps);
// Alive on a side, and nobody else's eyes.
bool rtcw_plays(const ge::classic::RtcwPlayerState& ps);
void rtcw_work_choose(RtcwWork& w, const RtcwWorkView& v);
// True while a tool is in use: it stands still and `hands` say the rest.
bool rtcw_work_hands(RtcwWork& w, const RtcwWorkView& v, RtcwHands& hands);
// Where to shoot what bars its way, when that stands within reach of it.
std::optional<ge::shooter::Vec3f> rtcw_pane_at(const RtcwWork& w, const RtcwWorkView& v);
// It is held up: when a gate is what stands there, its next errand is the lever.
bool rtcw_work_barred(RtcwWork& w, const RtcwWorkView& v);

}  // namespace shooters_edge::net
