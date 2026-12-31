// ANOTHER GAME'S SHOT IN A WINDOW (classic/told_shot.hpp): the word that says whose weapon struck,
// kept beside the played game's own effect for the same hit. Where the weapon's own game draws its
// things (`cr_items`, client/effects/world_fx_lent.cpp) the word is what it draws from; where
// nothing does, the played game's effect stands and the word is unread.
//
// ge:summary Whose weapon a hit was, kept beside the played game's own effect for that hit
// ge:keywords told-word told_word told_shot cr_items remix lent hit blast round
// ge:skill classic
// ge:test tests/shooters_edge_told_shot_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/client/view/head_knocks.hpp"

namespace shooters_edge::client {

struct ToldWord {
  int32_t weapon = 0;        // by its own game's number; 0: no word
  ge::shooter::Vec3f way{};  // off the face it struck; zero: none (a body, the open, not sent)
  // The round it is among the engine's (Effect::round), by its own game; empty: that game says
  // none.
  std::string_view round;
  // How its burst is felt by the eyes near it (v_jolt); none said: by what it burns as.
  std::optional<BlastFeel> feel{};
};

// `shot`'s word, facing `way`; none when `shot` is no told shot.
ToldWord told_word(const ge::classic::ToldShot& shot, const ge::shooter::Vec3f& way);

}  // namespace shooters_edge::client
