// WHICH WEAPON AND WHICH HELD ITEM THE PLAYER WANTS IN RETURN TO CASTLE WOLFENSTEIN: the choice
// every command carries. The server only follows it.
//
//   RtcwSelect select;                                   // once a level
//   rtcw_select_frame(select, {ps, now_ms});             // each frame
//   if (rtcw_select_key(select, {ps, now_ms}, keys, "weapnext", 0)) ...  // a key's word
//   command.weapon = select.chosen;  command.holdable = select.held;
//   for (RtcwSwitch s : select.switches) ...             // its sound, its zoom; then clear them
//
// The weapons stand in ten groups, one a number key: knife; pistols; machine pistols; rifles; the
// paratroop rifle; grenades and dynamite; and the four heavy ones, each alone. The groups in order
// make one ring. A scope is no place of its own: it is its rifle's other mode. The silencer and
// the second colt are too, but they take their pistol's place in the ring, and keep it when the
// player changes weapon and comes back.
//
// - **What may be chosen**: a weapon held that has a round left, loose or in its clip. With a chair
//   or the like in the other hand only a one-handed weapon will do. Out of a scope there is always
//   a way back to its rifle, its last round spent or not.
// - **`weapnext`, `weapprev`**: the nearest that may be chosen along the ring. Looking through a
//   scope, the first press only leaves it. Nothing to choose at all leaves the hands empty.
// - **`weapnextinbank`, `weapprevinbank`**: the same inside the group.
// - **`weaponbank n`**: the weapon last chosen in that group, else its first; pressed again, the
//   group's next.
// - **`weapon n`**: that weapon by its number; inside the group already in hand, the group's next.
// - **`weapalt`**: the weapon's other mode; **`weaplastused`**: the weapon fired before this one.
// - **`itemnext`, `itemprev`**: the held items there is any of, round and round.
//
// MULTIPLAYER (`release`) has its own six groups: knife; pistols; every gun carried on the back;
// grenades; the class's own tool; what a class lays down. There `weapon n` is `weaponbank n`, and
// an empty weapon gives way to what serves in a fight: the panzerfaust to a pistol or a grenade,
// the dynamite to the pliers, the rest to a gun, then a pistol. `rtcw_select_reborn` takes up what
// a new life begins with.
//
// Every key but `weapon` waits `key_gap_ms` after the last, so that one held down does not race;
// none cuts a reload short. With `wheel_zooms` the next and previous keys zoom while a scope or
// the binoculars are up (rtcw_zoom.hpp): `rtcw_select_key` then says no and changes nothing.
//
// Things happen to the choice too: the last round is gone (`rtcw_select_empty`: the rifle under the
// scope, the other army's twin, the rest of the group, then the ring); a weapon is picked up
// (`rtcw_select_picked`, by `take_up`); a held item is used up; the player runs and the scope
// comes down; a level begins or a save is loaded (a fresh `RtcwSelect`: the first frame takes up
// what the player state holds).
//
// ge:summary Return to Castle Wolfenstein's weapon and held item choice: keys, pickups, empty clips
// ge:keywords rtcw rtcw_select weapon-select weapnext weapprev weaponbank weapalt weaplastused
// ge:keywords autoswitch out-of-ammo holdable itemnext weapon-bar silencer akimbo scope switchback
// ge:skill shooter classic
// ge:test tests/rtcw_select_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace shooters_edge::client {

inline constexpr int32_t kRtcwWeaponGroups = 10;    // the number keys', 1 to 10
inline constexpr int32_t kRtcwWeaponBarMs = 1400;   // the bar stands this long after a key
inline constexpr int32_t kRtcwScopeRunSpeed = 180;  // faster than this no scope stays up

// When a weapon picked up is taken in hand at once.
enum class RtcwTakeUp : uint8_t { kNever, kAlways, kNew, kBetter, kNewOrBetter, kNewAndBetter };

struct RtcwSelectKeys {
  int32_t key_gap_ms = 150;
  RtcwTakeUp take_up = RtcwTakeUp::kNew;
  int32_t wheel_zooms = 1;  // 0 no, 1 next zooms in, 2 next zooms out
};

enum class RtcwSwitchSound : uint8_t { kUsual, kSilencerOn, kSilencerOff };
// A change of weapon the player hears; a weapon taken up from the ground makes none.
struct RtcwSwitch {
  int32_t from = 0, to = 0;
  RtcwSwitchSound sound = RtcwSwitchSound::kUsual;
};

struct RtcwSelect {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;  // whose weapons
  int32_t chosen = 0;                                                    // the RtcwWeapon wanted
  int32_t chosen_at = 0;   // the last key's time: the bar shows from it; 0 hides it
  int32_t last_fired = 0;  // told by rtcw_select_fired
  int32_t before = 0;      // what `weaplastused` goes back to
  int32_t held = 0;        // the RtcwHoldable wanted
  int32_t held_at = 0;     // the same for the held items' bar
  bool silenced = false;   // the silencer stands in the luger's place
  bool two_colts = false;  // the pair stands in the colt's
  std::array<int32_t, kRtcwWeaponGroups + 1> last_in_group{};
  std::vector<RtcwSwitch> switches;  // since the caller last took them
};

struct RtcwSelectSeen {
  const ge::classic::RtcwPlayerState& ps;
  int32_t now_ms = 0;
};

// One of the words above with its number (0 without one). False: not one of them, or the zoom's
// (above).
bool rtcw_select_key(RtcwSelect& select, const RtcwSelectSeen& seen, const RtcwSelectKeys& keys,
                     bool zoomed, std::string_view word, int32_t number);
// Each frame: the first weapon of a level taken up, and a scope brought down by running.
void rtcw_select_frame(RtcwSelect& select, const RtcwSelectSeen& seen);

// A new life, or another player watched: the weapon in hand is the one chosen.
void rtcw_select_reborn(RtcwSelect& select, const RtcwSelectSeen& seen);

// The player's own events, as the player state tells them.
void rtcw_select_fired(RtcwSelect& select, int32_t weapon);
void rtcw_select_empty(RtcwSelect& select, const RtcwSelectSeen& seen);
void rtcw_select_reloads(RtcwSelect& select, const RtcwSelectSeen& seen);  // through a scope
void rtcw_select_item_gone(RtcwSelect& select, const RtcwSelectSeen& seen);
// `item` is a row of the item table; `seen` is still without it.
void rtcw_select_picked(RtcwSelect& select, const RtcwSelectSeen& seen, const RtcwSelectKeys& keys,
                        int32_t item);

// The weapon bar on the 640 by 480 field: the group in hand down the right edge, each weapon held
// with its other mode small beside it. Empty while dead or with nothing chosen; the caller fades
// it.
std::vector<hud::RtcwBarIcon> rtcw_weapon_bar(const RtcwSelect& select,
                                              const ge::classic::RtcwPlayerState& ps);

}  // namespace shooters_edge::client
