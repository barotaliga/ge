// A MATCH'S KILLS READ OFF ITS FRAMES, for any shooter: a game's reader turns each frame of a
// recording into a `MatchFrame` (every player's place, dead and gib bits, health, armour, weapon
// in hand, frags; every missile and grenade in flight) and `MatchScan` finds the kills in them,
// with no game's obituary text:
//
// - A player DIES when his dead bit comes on or, failing that, when his health falls from above 0
//   to 0 or under; the KILLER is the other player whose frags went up within `kKillMatchS` of that
//   death (the nearest in time, each frag given once); a death with no such frag is the world's or
//   the victim's own (`killer` -1).
// - For each kill: the killer's weapon in hand at the death and the victim's while last alive (the
//   game's own numbers, handed back), the distance between them, where they stood (the victim the
//   frame before); for a kill with a launcher (`Launch`) the missile or grenade that went nearest
//   the victim, within `kRocketReach` and `kRocketWindowS` of the death, and its flight.
// - In the AIR: over the lowest he stood in the last `kAirLookS` by at least `kAirHeight`, and
//   moving up or down at `kAirSpeed` or more over the last frames (no map is read, so a player
//   riding a lift reads as in the air).
// - LAUNCHED: the blasts that put him where he died. His path is walked back from his death for as
//   long as he fell free (his speed upward dropping as gravity takes it). A jolt in it with a
//   missile or grenade that went within `kLaunchReach` of him at that moment is a launch, and the
//   walk goes on past it while he was in the air before it too; a jolt with none is a jump or a
//   landing, and there his time in the air began (`took_off`). The first launch is the story's
//   start: who fired it (`launcher`), when (`launch_fired`) and when it went off (`launched_at`).
//   A launched player killed over the ground he left is in the air however long he has been up.
// - A TELEFRAG: the killer moved `kTeleportJump` or more in one frame within `kTelefragS` of the
//   death and stands within `kTelefragReach` of where the victim stood.
// - His STACK: his health and armour at their most in the last `kStackLookS` (0 when the frames
//   do not carry them), and how long before the death that was.
//
// A GAME THAT TELLS EACH DEATH ITSELF (`tell`, before the death's frame) is believed for the
// killer, the weapon and a telefrag; the places, the flight, the air and the launch are read off
// the frames as for any other.
//
// AS IT COMES. A death is settled into its kill once `kKillMatchS` have passed, when no later frame
// can change it, so a match still being played yields its kills (`kills` grows at its end only)
// and the same ones a finished recording gives.
//
// EVERY FLIGHT, a kill's or not: each missile and grenade from where it was first seen to where it
// went, with its SHOOTER, the player nearest where it was first seen within `kShooterReach`.
//
// ge:summary A match's kills found in its frames: deaths, frags matched, flights, air, stack
// ge:keywords match-scan kills frags death killer victim rocket flight airborne gib telefrag
// ge:keywords stack armour health flights grenades shooter match_frame match_kill launch
// ge:keywords launched launcher blast juggle took_off tell told-death settle live
// ge:skill shooter replay
// ge:test tests/shooter_match_scan_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::shooter {

inline constexpr int kMatchSlots = 32;
inline constexpr double kKillMatchS = 0.6;     // a death and a frag this close are one kill, s
inline constexpr float kRocketReach = 260;     // a rocket that went this near the victim, units
inline constexpr double kRocketWindowS = 0.3;  // and went this close to the death, s
inline constexpr double kAirLookS = 1.5;       // the floor is the lowest he stood in this long, s
inline constexpr float kAirHeight = 40;        // in the air: this far over it, units
inline constexpr float kAirSpeed = 60;         // and moving up or down this fast, units/s
inline constexpr double kStackLookS = 3;       // the stack is his most in this long, s
inline constexpr float kTeleportJump = 160;    // a frame's move this long is a teleport, units
inline constexpr double kTelefragS = 0.3;      // a telefrag: the killer teleported this lately, s
inline constexpr float kTelefragReach = 64;    // onto where the victim stood, within this, units
inline constexpr float kShooterReach = 80;     // a projectile's shooter stands this near it, units
inline constexpr double kPathLookS = 8;        // how far back a path is walked for a launch, s
inline constexpr float kLaunchReach = 200;     // a blast this near him threw him, units
inline constexpr float kLaunchSpeed = 150;     // and changed his speed by this, units/s
inline constexpr double kLaunchLeastS = 0.15;  // and this long before his death, at least, s
inline constexpr int kHurtLeast = 5;           // health and armour lost at once, to be hurt

// What the weapon in hand throws, as far as the scan cares: a kill with one is matched to a flight.
// A slug (a rail) flies nothing the scan sees; it is what finishes a player another shot threw up.
enum class Launch : uint8_t { none, rocket, grenade, slug };

struct MatchPlayer {
  bool present = false;
  bool dead = false;  // the frame's dead bit
  bool gib = false;
  Vec3f origin;
  // The game's own numbers, -1 where the frame does not carry them.
  int32_t health = -1, armour = -1, active = -1, items = -1, rockets = -1;
  Launch launch = Launch::none;  // of `active`
};

// A missile or a grenade in flight: the entity that carries it, so it is followed frame to frame.
struct MatchShot {
  int entity = 0;
  Vec3f origin;
  bool missile = false;  // counted among the rockets followed
  bool grenade = false;  // its flight is a grenade's
};

struct MatchFrame {
  double t = 0;     // s
  int players = 0;  // the slots `player` holds
  std::array<MatchPlayer, kMatchSlots> player{};
  std::array<int32_t, kMatchSlots> frags{};
  size_t entities = 0;           // the frame's entity count: every `MatchShot::entity` is under it
  std::vector<MatchShot> shots;  // in entity order
};

// A death as the game told it: `what` is the game's own word for the means, kept as long as the
// program runs; `launch` what that weapon throws.
struct ToldDeath {
  int victim = 0;
  int killer = -1;  // the victim himself: his own doing; -1: the world's
  const char* what = "";
  Launch launch = Launch::none;
  bool telefrag = false;
  bool mate = false;  // the killer is on the victim's side
  Vec3f at;           // where the game says he died
};

struct MatchKill {
  double t = 0;     // the death, s
  int killer = -1;  // the killer's slot (-1: the world's or his own)
  int victim = 0;
  int32_t killer_active = 0;     // his weapon in hand at the death (the game's number)
  Launch launch = Launch::none;  // what it throws (none: no killer, or no launcher in hand)
  float distance = 0;            // killer to victim, units
  float rocket_flight = 0;       // the rocket's flight, units (0: none matched)
  float killer_dead_s = 0;       // how long he had been dead himself (0: he lived)
  Vec3f killer_at, victim_at;
  bool shot = false;  // a missile or grenade was matched to the kill
  Vec3f shot_from, shot_to;
  bool airborne = false;
  bool gib = false;
  bool telefrag = false;
  bool mate = false;      // told as a teammate's doing (a frag matched is never one)
  bool launched = false;  // a blast threw him where he died
  int launcher = -1;      // who fired it (-1: nobody known)
  double launch_fired = -1, launched_at = -1;  // when it was fired, and when it went off, s
  double took_off = -1;                        // when he left the ground, s (-1: he had not, or
                                               // the path does not reach back so far)
  const char* told = "";                       // the game's word for the means ("": the scan's own)
  int stack = 0;  // the victim's health + armour at their most (0: unknown)
  double stack_s = 0;
  int stack_armour = 0;
  // The victim's weapon in hand, items and rockets while last alive (the game's numbers).
  int32_t victim_active = 0, victim_items = 0, victim_rockets = 0;
};

// A player who lost health or armour to more than time.
struct Hurt {
  double t = 0;
  int slot = 0;
};

struct Flight {
  double t0 = 0, t1 = 0;  // first seen, gone, s
  Vec3f from, to;
  bool grenade = false;
  int shooter = -1;  // the slot nearest where it was first seen (-1: none within kShooterReach)
};

class MatchScan {
 public:
  // A new level: every player's past forgotten, the frags counted from `frags`.
  void level(const std::array<int32_t, kMatchSlots>& frags);
  // A death the next `frame` holds.
  void tell(const ToldDeath& d) { told_.push_back(d); }
  // One frame, in time order. `deaths` false: the game tells each death itself, so none is found.
  void frame(const MatchFrame& f, bool deaths = true);
  // The scan's end: the flights still in the air kept, every death left given its killer.
  void finish();

  std::vector<MatchKill> kills;  // in death order; those of the last kKillMatchS after `finish`
  std::vector<Flight> flights;   // every flight, in the order they landed
  std::vector<Hurt> hurts;       // in time order
  int64_t deaths = 0, unmatched = 0;
  int64_t rockets = 0;  // missiles followed

 private:
  struct Past {
    double t = 0;
    Vec3f origin;
    int stack = 0, armour = 0;
  };
  struct Death {
    double t = 0;
    int victim = 0;
    bool gib = false;
    std::array<bool, kMatchSlots> seen{};      // who was among the frame's players
    std::array<Vec3f, kMatchSlots> origins{};  // of those
    std::array<int32_t, kMatchSlots> weapons{};
    std::array<Launch, kMatchSlots> launches{};
    std::array<double, kMatchSlots> jumped{};
    std::array<float, kMatchSlots> dead_s{};
    Vec3f victim_at;
    bool airborne = false;
    int stack = 0, stack_armour = 0;
    double stack_s = 0;
    int32_t victim_weapon = 0, victim_items = 0, victim_rockets = 0;
    std::vector<Past> path;  // where he had been, to his last living frame
    bool was_told = false;
    ToldDeath told;
  };
  struct Gain {
    double t = 0;
    int slot = 0;
    int left = 0;
  };

  void follow_shots(const MatchFrame& f);
  Death death_of(const MatchFrame& f, int victim) const;
  void settle(const Death& dd);
  void find_launch(const Death& dd, MatchKill& k) const;

  std::array<std::vector<Past>, kMatchSlots> past_;
  std::array<bool, kMatchSlots> was_dead_{};
  std::array<double, kMatchSlots> lived_{};  // when each was last seen alive
  std::array<int32_t, kMatchSlots> was_health_{};
  std::array<int32_t, kMatchSlots> alive_weapon_{}, alive_items_{}, alive_rockets_{};
  std::array<int32_t, kMatchSlots> was_frags_{};
  std::array<double, kMatchSlots> jumped_ = filled(-1e9);
  std::vector<ToldDeath> told_;
  std::vector<Death> found_;  // not settled yet
  std::vector<Gain> gains_;
  std::vector<int> live_;  // by entity number: an index into `flying_` + 1 (0: none)
  std::vector<Flight> flying_;
  std::vector<int> flying_entity_;

  static std::array<double, kMatchSlots> filled(double v) {
    std::array<double, kMatchSlots> a;
    a.fill(v);
    return a;
  }
};

}  // namespace ge::shooter
