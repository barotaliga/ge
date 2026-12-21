// CAPTURE THE FLAG, ONE WAY FOR EVERY GAME: the two flags as a game's module reads them off what
// its client is sent (`CtfView`: each flag's base, where it is, whether it is home, carried or
// dropped, and who carries it), each member's part in the team's play (`CtfRole`), and the goal
// that part gives (`ctf_goal`). The game names nothing here: a game's mirror fills the view.
//
// - **The carrier** takes the enemy's flag home; with its own flag gone it hunts that flag's
//   carrier when it knows where he is, else it waits at its base for the flag to come back.
// - **Its own flag dropped**: the member nearest it goes to touch it home.
// - **Its own flag carried**: the nearest (two in a team of four or more) chase the carrier, last
//   seen where the flag was, else toward the enemy base where he takes it.
// - **A mate carrying**: one stays on the base (a team of three or more), the rest escort him.
// - **Otherwise** one defends the base (a team of three or more), the rest go for the enemy flag.
//
// Each member works out the same split from the same view (by distance, ties by slot), so a squad
// with no shared brain still splits the parts without talking.
//
// ge:summary Capture the flag for every game: the flags as read, each member's part, its goal
// ge:keywords ctf capture-the-flag flag-carrier escort defend attack recover flag-run ctf_goal
// ge:keywords ctf_role ctf-view flag-state flag-base
// ge:skill bots shooterbots
// ge:test tests/bot_ctf_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::ai {
class Why;
}
namespace ge::shooterbots {

struct BotView;
struct Contact;
struct Fighter;
struct Stats;

enum class CtfFlagState : uint8_t { home, carried, dropped };

struct CtfFlag {
  ge::shooter::Vec3f base;  // where it stands at home
  ge::shooter::Vec3f at;    // where it is now (its carrier's place while carried, when known)
  CtfFlagState state = CtfFlagState::home;
  int32_t carrier = -1;  // the carrier's entity number while carried (-1 not known)
  bool at_known = true;  // `at` is where it is now (false: a carried flag out of sight)
};

// The flags as one member's client holds them. `on` only in a capture-the-flag match the game
// module recognised, with both bases found.
struct CtfView {
  CtfFlag ours, theirs;
  bool on = false;
};

enum class CtfRole : uint8_t { none, carry, escort, defend, attack, recover };
constexpr int kCtfRoles = 6;
const char* ctf_role_name(CtfRole r);

// One member, as the split reads it: its entity number and where it is (`known` false: not seen).
struct CtfMember {
  ge::shooter::Vec3f at;
  int32_t entity = -1;
  bool known = false;
};

// Member `me`'s part (an index into `team`, which lists every member, `me` among them).
CtfRole ctf_role(const CtfView& v, const std::vector<CtfMember>& team, size_t me);

// Where part `r` sends member `me` now (false: nowhere of its own, the usual goals stand).
bool ctf_target(const CtfView& v, const std::vector<CtfMember>& team, size_t me, CtfRole r,
                ge::shooter::Vec3f& out);

// A member that holds no weapon better than its starting ones (`arms`, temper.hpp's: the best
// loaded weapon's, kCtfArmed) arms itself first: its part waits while the usual goals take it to
// a weapon, unless it carries their flag or goes after its own (a carrier is not let through for
// a weapon). Bots that ran at the enemy flag with the starting gun died with it in hand.
bool ctf_arms_first(CtfRole r, float arms);

// The fighter's capture-the-flag goal, ahead of the team's usual ones: false when no capture
// the flag is played (`Fighter::ctf` unset or off) or its part has no goal now.
// Member `f`'s flag calls since it last looked (its own taking and capture, its flag taken by a
// seen enemy, a dropped flag touched home), said on teamsays and the voice as the team's pace
// allows (team.hpp's team_say).
void ctf_calls(Fighter& f, ge::shooter::Vec3f me, double t);

bool ctf_goal(Fighter& f, const BotView& s, const Stats& st, ge::shooter::Vec3f me, double t,
              ge::ai::Why* why);

// The foe it fights in a capture the flag match: an enemy carrying its flag, seen now, before
// every other (people go for the carrier whoever else is in sight); else `c`, the freshest.
const Contact* ctf_foe(const Fighter& f, const Contact* c);
// A fight it takes whatever the odds: the foe carries its flag, or the foe is at its own flag's
// base (kCtfHome) and it is not carrying theirs. False outside capture the flag.
bool ctf_fight(const Fighter& f, const Contact* c);

}  // namespace ge::shooterbots
