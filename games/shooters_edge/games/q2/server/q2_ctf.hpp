// CAPTURE THE FLAG on our Quake II server (`ctf`, the game folder of the same name): two sides,
// RED and BLUE, a flag each, and a point to the side that brings the other's home while its own is
// there. Played as a pack is (games/q2/defs/q2_pack.hpp), in deathmatch alone, over the same fight,
// items and maps; what the flags' deeds are is the shooters' shared rule
// (genres/shooter/flag_rules.hpp), what they pay and how they are shown is this game's, here.
//
// - **Sides** (q2_ctf.cpp): a newcomer watches and is shown the menu to pick from; `team red|blue`
//   does the same by word, and `dmflags` 131072 seats him on the smaller side at once, as a bot
//   always is. A side wears its colour whatever model a player chose, starts its first life at its
//   own base and every other at the deathmatch spots.
// - **Flags** (q2_ctf_flags.cpp): at home, carried or lying where the carrier fell, 30 s at most.
//   `Q2Ctf::flag` says which, worked out from the players and the drops each frame, so a flag can
//   not be lost: with nobody carrying it and nothing lying, it is home.
// - **Screens** (q2_ctf_screens.cpp): the bar's flags and captures (its stats 17 to 30, which
//   clients and bots read), the two-sided scoreboard, the name of who is looked at, the menu.
//
// ge:summary Capture the flag on our Quake II server: sides, flags, scoring and screens, declared
// ge:keywords q2-ctf q2_ctf capture-the-flag ctf_on ctf_join ctf-side red blue flag carrier
// ge:keywords captures capturelimit team-menu dmflags-131072 dmflags-262144
// ge:skill shooter
// ge:test tests/shooters_edge_q2_ctf_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "shooter/vec.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

struct Q2Drop;
struct Q2Entity;
struct Q2Server;

enum class CtfSide : uint8_t { none, red, blue };
inline constexpr std::array<CtfSide, 2> kCtfSides{CtfSide::red, CtfSide::blue};

constexpr size_t ctf_index(CtfSide side) { return side == CtfSide::blue ? 1 : 0; }
constexpr CtfSide ctf_other(CtfSide side) {
  return side == CtfSide::red    ? CtfSide::blue
         : side == CtfSide::blue ? CtfSide::red
                                 : CtfSide::none;
}
constexpr const char* ctf_name(CtfSide side) {
  return side == CtfSide::red ? "RED" : side == CtfSide::blue ? "BLUE" : "no";
}

enum class CtfFlagAt : uint8_t { home, dropped, carried };

inline constexpr int kCtfPictures = 11;

// What the rules keep of a player in capture the flag (`Q2Player::ctf`): kept through his deaths
// and the maps. Times are level time, s; 0 never.
struct Q2CtfSeat {
  CtfSide side = CtfSide::none;
  CtfSide carries = CtfSide::none;  // whose flag he has
  bool fresh = true;                // his next life starts at his base
  bool asked = false;               // the menu greets him whenever he is put to watch
  double hurt_carrier_at = 0;       // he struck the other side's man with his own side's prize
  double returned_at = 0, killed_carrier_at = 0;
  // Who he looks at, named on his bar (`id`).
  bool names = true;
  int looked_at = -1;
  // The menu open (`Q2Player::screen` is kScreenMenu): the row it is on.
  int menu_row = 0;
};

// The match's own state (`Q2Server::ctf`).
struct Q2Ctf {
  bool on = false;
  std::array<int, 2> captures{};
  std::array<CtfFlagAt, 2> flag{};
  std::array<int, 2> base{-1, -1};  // each side's flag at its base (an entity)
  CtfSide scored = CtfSide::none;   // who captured last, and when: its flag blinks a while
  double scored_at = -100;
  std::array<int16_t, kCtfPictures> pictures{};  // the bar's, by index (q2_ctf_screens.cpp)
};

// The settings (`ctf`, `capturelimit`), and what they make of a map as it starts: `ctf_begin`
// before its entities are read, `ctf_ready` once they stand.
void ctf_cvars(Q2Server& s);
void ctf_begin(Q2Server& s);
void ctf_ready(Q2Server& s);
bool ctf_on(const Q2Server& s);
// The grapple and the techs, which any match may have (`sv_grapple`, `sv_techs`): what this map
// plays with, before its entities are read, and their sounds once they are.
void ctf_things(Q2Server& s);
void ctf_things_heard(Q2Server& s);

// SIDES.
CtfSide ctf_side(const Q2Server& s, int slot);
bool ctf_mates(const Q2Server& s, int a, int b);
int ctf_players(const Q2Server& s, CtfSide side);
int ctf_frags(const Q2Server& s, CtfSide side);
// Player `slot` seated: his first place on this server (a bot at once, others by the menu).
void ctf_arrived(Q2Server& s, int slot);
// Onto `side`, from watching or from the other, where he starts anew; `none` is to watching. False
// when the match keeps him on the sidelines.
bool ctf_join(Q2Server& s, int slot, CtfSide side);
// His user info's `skin` as the side shows it: his own model in the side's colour.
void ctf_dress(Q2Server& s, int slot);
// Where he starts, null for the deathmatch spots.
const Q2Entity* ctf_start_spot(Q2Server& s, int slot);
// `team`, `id`, `observer`: true when the word was one of them.
bool ctf_command(Q2Server& s, int slot, const std::string& word, const std::string& rest);

// FLAGS.
bool ctf_flag_item(int item);
// Player `slot` touches item `item`, at its base or dropped (`drop`): nothing of this game's, or a
// flag that stays where it is, or one taken from there.
enum class CtfTouch : uint8_t { not_ours, stays, taken };
CtfTouch ctf_touch(Q2Server& s, int slot, int item, const Q2Drop* drop);
// A blow of `attacker` on `target` that did harm: it may be a carrier's.
void ctf_struck(Q2Server& s, int attacker, int target);
// `slot` killed by `killer` (-1 the world), after the frag was counted: what else it earns.
void ctf_killed(Q2Server& s, int slot, int killer);
// He is dead, gone or watching: the flag and the tech he had fall where he was.
void ctf_let_go(Q2Server& s, int slot);
void ctf_frame(Q2Server& s);
// Whether the captures end the level (`capturelimit`).
bool ctf_limit(const Q2Server& s);
// The world's rows of the flags and of those who carry them.
void ctf_rows(Q2Server& s);
// The banners a map hangs, by class name; `ctf_banner_spawn` false when entity `i` is not one.
bool ctf_banner(std::string_view classname);
bool ctf_banner_spawn(Q2Server& s, int i);

// SCREENS.
const char* tech_bar_program();  // the tech a player has, in any match with techs
std::string ctf_bar_program();   // the bar's part of its own, after the rows every game shows
void ctf_bar_start(Q2Server& s);
// The bar's own slots of player `slot`, over what every game fills.
void ctf_stats(const Q2Server& s, int slot, int16_t* stats);
std::string ctf_scoreboard(const Q2Server& s);
// Whom each player looks at, for the name on his bar.
void ctf_look_frame(Q2Server& s);
// The menu: opened for `slot`, his word taken while it is up (true), and drawn anew.
void ctf_menu_open(Q2Server& s, int slot);
bool ctf_menu_command(Q2Server& s, int slot, const std::string& word);
void ctf_menu_draw(Q2Server& s, int slot);

}  // namespace shooters_edge::server
