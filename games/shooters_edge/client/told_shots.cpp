// Another game's shot in a window (told_shots.hpp): its word, the round by the game it is of.
//
// ge:summary Whose weapon a hit was: the word made, its round asked of the weapon's own game
// ge:keywords told-word told_word told_round remix lent hit
// ge:skill classic
// ge:test tests/shooters_edge_told_shot_test.cpp
#include "shooters_edge/client/told_shots.hpp"

#include "shooters_edge/client/client_module.hpp"

namespace shooters_edge::client {

ToldWord told_word(const ge::classic::ToldShot& shot, const ge::shooter::Vec3f& way) {
  if (shot.end == ge::classic::ShotEnd::none) return {};
  ToldWord word{.weapon = shot.weapon, .way = way, .round = {}};
  const ClientModule* own = client_module(shot.game);
  if (own != nullptr && own->told_round != nullptr) word.round = own->told_round(shot.weapon);
  return word;
}

}  // namespace shooters_edge::client
