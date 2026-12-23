// ge:summary Our own held weapons in place of Quake's eight: when, read once, the world's set
// ge:keywords own-held held_for_world holds_own own_held_asked cr_items forge
// ge:skill classic held-weapons
// ge:test tests/shooters_edge_own_held_test.cpp
#include "shooters_edge/client/own_held.hpp"

#include <iterator>

#include "core/output.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

bool own_held_asked(bool own, const GameAdapter& game,
                    std::span<const ge::viewmodel::HeldModel> held) {
  if (!own || game.game == nullptr) return false;
  constexpr size_t kOurs = static_cast<size_t>(view::kWeapons);
  if (game.game->id != "q1" || held.size() < kOurs) return false;
  // Past the eight: each place a pack's own gun, or the one of the eight that stands in for it.
  for (size_t i = kOurs; i < held.size(); ++i) {
    if (i - kOurs >= std::size(view::kPackKinds)) return false;
    const auto& eight = held[static_cast<size_t>(view::kPackKinds[i - kOurs])];
    if (held[i].indices != eight.indices || held[i].uv != eight.uv) return false;
  }
  return true;
}

std::span<const ge::viewmodel::HeldModel> held_for_world(
    OwnHeld& kept, bool own, const GameAdapter& game, std::span<const std::string> dirs,
    std::span<const ge::viewmodel::HeldModel> held) {
  if (!own_held_asked(own, game, held)) return held;
  if (!kept.tried) {
    kept.tried = true;
    std::string why = "no folder of view models is known";
    for (const std::string& dir : dirs)
      if (view::load_weapon_models(dir, kept.models, &why)) break;
    if (kept.models.size() != static_cast<size_t>(view::kWeapons) ||
        !load_held_fire(kept.fire, &why)) {
      kept.models.clear();
      ge::core::output::status("shooters_edge: cr_items se: the game's own weapons are held: " +
                               why + "; next: pass -models <the folder of ours>");
    }
  }
  return kept.models.empty() ? held : std::span<const ge::viewmodel::HeldModel>(kept.models);
}

bool holds_own(const OwnHeld& own, const WorldDraw& world) {
  return !own.models.empty() && world_held_set(world).data() == own.models.data();
}

}  // namespace shooters_edge::client
