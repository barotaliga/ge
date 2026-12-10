// WHAT QUAKE III ARENA'S HUD IS FED: the snapshot `q3_hud_layout` reads (hud/q3_hud.hpp), put
// together from a player's state, the item table's names and what the client remembers of the
// moments that pass. The server sends states, not moments, so the client keeps them itself:
//
// - **a weapon change**: the weapon in the state is another than last time; the weapon bar shows.
// - **a pickup**: an item event on the state names the item; its icon and name show at the lower
//   left, the crosshair swells, and a power picked up pulses in its row.
// - **a blow**: the state's hurt counter moved; the head jolts away from the side it came from
//   and the attacker's head shows in the corner.
// - **low ammunition**: the shots every owned gun still holds, as seconds of fire, fall under
//   five (out: none at all).
// - **the head** looks about on its own: a new place to look every tenth of a second to two
//   seconds, eased into, from the memory's own random stream.
// - **the player under the crosshair**: who the line of sight last met, and when.
// - **a centred message** the server printed, with when; and a held item used ("Use Medkit", or
//   "No item to use" with nothing held), centred by the client itself.
//
// THE HUD'S CLOCK (`q3_hud_clock`) runs smoothly between snapshots: the newest snapshot's game
// time plus the window's time since it came, never past one snapshot's gap ahead nor backwards,
// so what turns or eases by the clock (the armour and ammo models, the head, the flag) moves
// every frame instead of stepping with the snapshots.
//
// ge:summary What Quake III Arena's HUD is fed: a player state, item names and remembered moments
// ge:keywords q3 hud feed q3_hud_see q3_hud_fill q3_hud_names hud-memory pickup weapon-change
// ge:keywords low-ammo attacker damage-side head-sway centre-print player-state q3_hud_aim
// ge:keywords q3_hud_clock smooth-clock spin use-item no-item-to-use
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_feed_test.cpp
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "core/prng.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"
#include "shooters_edge/q3/hud/q3_hud.hpp"

namespace shooters_edge::client {

// What the client remembers between states (times in ms on the clock handed to `q3_hud_see`).
// The kinds of reward, in the order they are given when several come at once.
inline constexpr int kQ3RewardKinds = 6;
// A kind's medal picture.
std::string_view q3_reward_icon(int kind);

struct Q3HudMemory {
  bool begun = false;  // a state has been seen: changes from here on are moments
  int32_t weapon = 0, event_sequence = 0, damage_event = 0;
  int select_since = 0, selected = 0;
  int pickup_since = 0, pickup_item = 0;  // a row of the item table
  int hurt_since = 0;
  float hurt_side = 0, hurt_up = 0;  // where the blow came from on the view, -1 .. 1
  float hurt_kick = 0;               // how hard it was (q3/defs/q3_view.hpp)
  int attacker_since = 0;
  int power_gained = 0, power_gained_since = 0;
  int low_ammo = 0;
  int aimed_at = -1, aimed_since = 0;  // the player last under the crosshair, and when
  int seen_at = 0;                     // the time of the newest state seen
  int attacker = -1;                   // whoever last hurt the player, as that state names them
  // Rewards: each kind's count as last seen, the one on show and since when, and those waiting
  // their turn (a kind and the count it had reached).
  std::array<int32_t, kQ3RewardKinds> reward_seen{};
  int reward = -1, reward_count = 0, reward_since = 0;
  std::array<std::pair<int32_t, int32_t>, 9> reward_queue{};
  int rewards_waiting = 0;
  int team = 0;
  // The head: from where to where it turns, and over what time.
  float head_from[2] = {180, 0}, head_to[2] = {180, 0};  // yaw, pitch
  int head_start = 0, head_end = 0;
  ge::core::Rng random = ge::core::make_rng(1);
  std::string centre;
  int centre_since = 0, centre_y = 144, centre_cell = 16;
  std::vector<hud::Q3ChatLine> team_chat;  // the team chat box's lines, oldest first
};

// How the ammunition of the guns `ps` owns stands: 0 enough (five seconds of fire or more), 1 low,
// 2 none at all.
int q3_ammo_warning(const ge::classic::Q3PlayerState& ps);
// The moments in `ps`, the state at `time`, against the one seen before. True when ammunition
// just ran low or out (the warning's sound is the caller's).
bool q3_hud_see(Q3HudMemory& m, const ge::classic::Q3PlayerState& ps, int time);
// The player under the crosshair at `time` (-1: nobody, and the last one's name runs out).
void q3_hud_aim(Q3HudMemory& m, int client, int time);
// The player the crosshair named within the last second (-1: nobody), whom `tell_target` writes
// to and `tcmd` orders.
int q3_hud_target(const Q3HudMemory& m);
// Whoever last hurt the player (-1: nobody has since the memory began), whom `tell_attacker`
// writes to.
int q3_hud_last_attacker(const Q3HudMemory& m);

// The HUD's smooth clock (THE HUD'S CLOCK, above), kept from frame to frame.
struct Q3HudClock {
  int snapshot = 0;    // ms: the newest snapshot's game time
  int gap_ms = 50;     // ms: between it and the one before
  double came_s = -1;  // s: the window's clock when it came; below 0, never yet
  int shown = 0;       // ms: the last time handed out
};
// The game time a frame drawn at window time `t_s` shows, the newest snapshot being at `time`.
int q3_hud_clock(Q3HudClock& c, int time, double t_s);
// A message for the middle of the screen, from now.
void q3_hud_centre(Q3HudMemory& m, std::string_view text, int time, int y = 144, int cell = 16);
// A line said to the team at `time`, into the team chat box: run onto further lines at the box's
// width (broken after the last whole word that fits, the next line in the colour the last one
// ended in), the box keeping its newest `lines` (at most `hud::kQ3TeamChatMost`). With no lines
// or no time asked for, the box is emptied instead.
void q3_hud_team_chat(Q3HudMemory& m, std::string_view text, int time, int lines, int ms);

// The item table's names and pictures for every slot of `in` (once; they never change).
void q3_hud_names(hud::Q3HudInput& in);
// The player's half of `in` from `ps` and `m` at `time`. The match's half (scores, limits, the
// other players, the vote, the warm-up, the switches) is the caller's.
void q3_hud_fill(const Q3HudMemory& m, const ge::classic::Q3PlayerState& ps, int time,
                 hud::Q3HudInput& in);

}  // namespace shooters_edge::client
