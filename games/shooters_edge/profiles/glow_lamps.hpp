// Which of a classic game's lamps glow to the eye under r_lamp_glows: one row a game
// (game_profile.hpp), read by client/lamp_glows.hpp, which says what each kind is.
//
// ge:summary Which kinds of lamp glow to the eye in a classic game, as data
// ge:keywords glow_lamps lamp-glow glow corona r_lamp_glows torch globe light-panel flare
// ge:skill shooter
// ge:test tests/shooters_edge_lamp_glows_test.cpp
#pragma once

namespace shooters_edge::profiles {

struct GlowLamps {
  bool fires = false;   // torches, braziers and flames
  bool globes = false;  // the globes drawn as a glowing ball
  bool panels = false;  // the faces of a lamp's texture
  bool fitted = false;  // of those, only the ones a light entity stands in front of
  bool flares = false;  // the billboards a 46 map's compiler set at its lights
  constexpr bool any() const { return fires || globes || panels || flares; }
};

}  // namespace shooters_edge::profiles
