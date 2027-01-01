// A RECORDED GAME SCANNED FOR WHAT HAPPENED IN IT: the whole demo read once, nothing drawn, into
// the events its highlights are found in (demo_highlights.hpp) and the length of its timeline
// (timedemo.hpp's `DemoTimeline`, the clock the play bar and a seek use).
//
// THE KILLS are found by the shooter genre's scan (shooter/match_scan.hpp), which says how a
// death, its killer, the rocket's flight, the air, the gib, a telefrag and the stack are read; this
// file turns each frame of a recording into its `MatchFrame` (every player's place and stats, the
// missiles and grenades by their models) and the scan's kills into `DemoKill`s with the game's
// weapons. A game that tells every death itself (DemoNotice) is believed for who and with what
// (`MatchKill::told` its word for it; a `killer` equal to the victim: his own doing), the rest
// read off the frames as in any other.
//
// AS IT COMES (`DemoScanner`): the scan a frame at a time, for a match still being received
// (demo_replays.hpp); `scan_demo` runs it over a whole recording.
//
// EVERY FLIGHT, a kill's or not (`DemoScan::flights`): each rocket and grenade, with its shooter.
//
// Times are the timeline's seconds. The scan reads its own copy of the demo; the one playing is
// not moved.
//
// ge:summary A demo scanned once, nothing drawn: its kills with weapon, distance, rocket flight,
// ge:summary air, gib and stack, and its timeline's length
// ge:keywords demo scan scan_demo kills frags death killer victim rocket flight airborne gib
// ge:keywords stack armour health timeline length highlights events multiview demo-events
// ge:keywords demo_scanner live as-it-comes telefrag teleport flights grenades shooter positions
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "shooter/match_scan.hpp"
#include "shooter/vec.hpp"
#include "shooterbots/hops.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/match_told.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::client {

// A kill as the scan found it (ge::shooter::MatchKill: the places, the flight, the air, the
// stack), in the game's own words.
struct DemoKill : ge::shooter::MatchKill {
  hud::Weapon weapon = hud::Weapon::melee;  // the killer's weapon in hand
  // The victim's weapon in hand while last alive, and whether he owned the rocket launcher (the
  // hide: an owner killed with another weapon in hand drops no launcher; melee: unknown).
  hud::Weapon victim_weapon = hud::Weapon::melee;
  bool victim_launcher = false;
};

struct DemoScan {
  double length_s = 0;  // the timeline's length
  int64_t frames = 0;
  int levels = 0;
  DemoFormat format = DemoFormat::single;
  int tracked = 0;                       // the slot the view rides by default (client, multiview)
  std::array<std::string, 32> names;     // each slot's last name
  uint32_t players = 0;                  // a bit a slot seen playing
  std::vector<DemoKill> kills;           // in time order
  int64_t deaths = 0, unmatched = 0;     // every death; those with no killer
  int64_t rockets = 0;                   // rockets followed
  std::vector<ge::shooter::Hurt> hurts;  // who was hurt when, in time order
  std::vector<ge::shooter::Flight> flights;  // every rocket and grenade, in the order they landed
  std::vector<ToldLine> told;                // every line the match wrote (match_told.hpp)
  std::string map;                           // the last level's map name
  std::array<int32_t, 32> frags{};           // each slot's frags at the end
  // With `tracks` asked for: every player's track on the scan's own clock (the flights'), one
  // point a frame he is present (the movement readers', shooterbots/hops.hpp).
  std::array<std::vector<ge::shooterbots::TrackPoint>, 32> tracks;
  // And the view the recording is seen from (the eye itself, not a body's origin).
  std::vector<ge::shooterbots::TrackPoint> eyes;
};

// A slot's stat (demo.hpp's DemoStat) in the frame `d` stands at: every player's in a multiview
// recording, the recording player's own in any other; -1 when the recording does not carry it.
int32_t demo_player_stat(const Demo& d, int slot, int stat);
// The weapon an active-weapon stat names (melee: none of the guns).
hud::Weapon weapon_in_hand(int32_t active);

// The scan a frame at a time: `begin` on the demo as opened, `frame` after each frame read,
// `finish` when no more will come. `out` holds what is known so far; a kill comes `kKillMatchS`
// after its death, and the flights at the end.
class DemoScanner {
 public:
  void begin(const Demo& d);
  void frame(const Demo& d, double now, bool new_level, bool tracks = false);
  void finish();
  DemoScan out;

  // The rockets and grenades in the air in the last frame, by entity.
  const std::vector<ge::shooter::MatchShot>& shots() const { return frame_.shots; }

 private:
  void read_players(const Demo& d);
  void read_shots(const DemoState& s);
  void read_told(const DemoState& s);
  void take_kills();

  ge::shooter::MatchScan match_;
  ge::shooter::MatchFrame frame_;
  int64_t notices_read_ = 0;
  ToldReader told_;
};

// `opened` (a demo as `open_demo` left it, at its first frame) read to its end, every player's
// track kept too when `tracks`. False with the reason and the next step when a frame does not
// read.
bool scan_demo(const Demo& opened, DemoScan& out, std::string& error, bool tracks = false);

}  // namespace shooters_edge::client
