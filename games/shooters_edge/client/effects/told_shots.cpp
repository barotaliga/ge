// Another game's shot in a window (told_shots.hpp): its word, the round by the game it is of.
//
// ge:summary Whose weapon a hit was: the word made, its round asked of the weapon's own game
// ge:keywords told-word told_word told_round remix lent hit
// ge:skill classic
// ge:test tests/shooters_edge_told_shot_test.cpp
#include "shooters_edge/client/effects/told_shots.hpp"

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {
// Quake III Arena's numbers for the two that fire many a second: the plasma's bursts are too small
// to feel, the BFG's are felt as a rocket's, or its stream would never let the view rest.
constexpr int32_t kPlasmaGun = 8, kBfg = 9;
}  // namespace

ToldWord told_word(const ge::classic::ToldShot& shot, const ge::shooter::Vec3f& way) {
  if (shot.end == ge::classic::ShotEnd::none) return {};
  ToldWord word{.weapon = shot.weapon, .way = way, .round = {}, .feel = {}};
  if (shot.game == "q3" && shot.weapon == kPlasmaGun) word.feel = BlastFeel::none;
  if (shot.game == "q3" && shot.weapon == kBfg) word.feel = BlastFeel::common;
  const ClientModule* own = client_module(shot.game);
  if (own != nullptr && own->told_round != nullptr) word.round = own->told_round(shot.weapon);
  return word;
}

}  // namespace shooters_edge::client
