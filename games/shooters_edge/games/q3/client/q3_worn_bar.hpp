// QUAKE III ARENA'S HUD OVER ANOTHER GAME'S RULES: with `cr_items q3` Quake's or Quake II's rules
// wear Quake III Arena's things, and the HUD that shows them is Quake III Arena's own whole: its
// numbers, its figures, its weapon bar, its powers and its pickup line (hud/q3_hud.hpp). What the
// rules tell of the player (`Q3Worn`) is put into a Quake III Arena player's state frame by frame
// (`q3_worn_step`), and the HUD's memory reads its moments from that state as from a server's:
//
// - **The weapon in hand, the weapons carried and their rounds** by the Quake III Arena weapon each
//   slot wears; the rounds grey while a shot is on its way to the next.
// - **A blow**: health or armour gone down; the head jolts. The view's blood stays `cr_hurt`'s.
// - **A pickup**: the thing that was lying by him and is gone (client/held/pickup_watch.hpp).
// - **The powers** with the seconds the rules give them, **the scores** in a match (none in a
//   campaign), and the centred message.
//
// Quake's keys and runes have no place in Quake III Arena, and the player needs to see them: they
// stand, as Quake's own pictures, down the right-hand side where a held item is shown.
//
// ge:summary Quake III Arena's own HUD over Quake's and Quake II's rules wearing its things
// ge:keywords q3 remix cr_items worn-bar worn-hud q3_worn_step q3_worn_of remix-hud keys runes
// ge:skill ui shooter classic
// ge:test tests/shooters_edge_q3_worn_bar_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/hud/q3_hud_feed.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/status.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace shooters_edge::client {

// The player as the rules have him, in Quake III Arena's numbers for weapons and powers.
struct Q3Worn {
  int health = 0, armour = 0, frags = 0;
  int weapon = 0;       // in hand
  int weapon_bits = 0;  // one bit a weapon carried
  std::array<int, hud::kQ3HudSlots> ammo{};
  std::array<double, hud::kQ3HudSlots> power_s{};  // the seconds left of each power
};

// The status `st` of rules whose slots wear `worn`'s weapons (Quake's), or, with null, of rules
// that fire Quake III Arena's whole and say so (`hud::Status::lent`: Quake II's).
Q3Worn q3_worn_of(const hud::Status& st, const profiles::RemixArsenal* worn);

struct Q3WornBar {
  ge::classic::Q3PlayerState state{};
  hud::Q3HudMemory memory;
  Q3Worn seen;
  bool begun = false;
  int time = 0;       // ms: the last step's
  int shot_at = 0;    // ms: when the rounds in hand last went down
  double picked = 0;  // the pickup last taken in (`hud::Status::picked_at_s`)
  std::string centre;
};

// `now` at `t` s taken into the bar's state and memory. `st`: its pickup and nothing else;
// `centre`: the message in the middle of the screen now ("": none).
void q3_worn_step(Q3WornBar& bar, const Q3Worn& now, const hud::Status& st, std::string_view centre,
                  double t);

// The HUD's input from the bar as last stepped. `match`: with the scores of `st`; `figure`: the
// player figure whose head it shows. The switches are the caller's.
void q3_worn_input(const Q3WornBar& bar, const hud::Status& st, bool match, std::string_view figure,
                   hud::Q3HudInput& in);

// Quake's keys and runes of `st`, as pictures of `keys` put into `art` once, onto `ops`.
void q3_worn_keys(const hud::Status& st, const hud::HudArt& keys, Q3HudArt& art,
                  std::vector<hud::Q3HudOp>& ops);

}  // namespace shooters_edge::client
