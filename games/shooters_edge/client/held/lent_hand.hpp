// THE WEAPON IN HAND LENT BY ANOTHER GAME (`cr_items`).
//
// A game that draws its own weapon part by part (Quake III Arena's: hands that carry it, a barrel
// that turns, a flash, a sway of its own) has no view model to play: its file is one still frame.
// So where the world's things are that game's (WorldThings::draws_hand), the hand stepped by the
// rules is told to them and they draw it, and the effects of the shot (its fire, its light, its
// cases, its beam) leave the muzzle they drew:
//
//     lend_hand(state, names, player, world, view, t, hand, fx);   // after step_fx, before hand_fx
//
// ge:summary The held weapon of another game's, told to that game's things to draw as their own
// ge:keywords lent-hand lend_hand cr_items remix held-weapon view-model worn-held held-names
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_lent_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::client {

struct WorldDraw;

struct LentHandState {
  double fired_s = -1;
  int32_t shots = 0;
  float lowered = 0;
  bool raising = false;
  OwnHandFire muzzle;  // the muzzle as last drawn (carry_muzzle)
};

// How the player moves and what shows on his weapon.
struct LentHolder {
  ge::shooter::Vec3f velocity{};
  bool on_ground = true;
  const hud::Status* status = nullptr;
};

// The file `hand`'s weapon is drawn from (`names` as below); empty: one of our own.
std::string_view held_name(std::span<const std::string> names, const view::HandFrame& hand);

// `hand` (weapon `names[hand.weapon]`) handed to `world`'s things as `fx.lent_hand`, its muzzle
// put where they drew it last. False, and nothing changed: they draw no such weapon.
bool lend_hand(LentHandState& s, std::span<const std::string> names, const LentHolder& holder,
               const WorldDraw* world, const ge::render::FrameView& view, double t,
               view::HandFrame& hand, FxFrame& fx);

// The fire and the cases of a held set named `names` (`load_held_fire`'s), a lent weapon's by the
// game that lends it.
bool load_worn_fire(HeldFire& f, std::string* error, std::span<const std::string> names);

}  // namespace shooters_edge::client
