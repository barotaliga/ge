// ge:summary Our own held weapons in place of Quake's eight: when, read once, the world's set
// ge:keywords own-held held_for_world holds_own own_held_asked r_weapon_models forge
// ge:skill classic held-weapons
// ge:test tests/shooters_edge_own_held_test.cpp
#include "shooters_edge/client/own_held.hpp"

#include <iterator>

#include "core/output.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

bool own_held_asked(std::string_view style, const GameAdapter& game, bool worn,
                    std::span<const ge::viewmodel::HeldModel> held) {
  if (style.empty() || style == "classic" || worn || game.game == nullptr) return false;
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
    OwnHeld& own, std::string_view style, const GameAdapter& game, bool worn,
    std::span<const std::string> dirs, std::span<const ge::viewmodel::HeldModel> held) {
  if (!own_held_asked(style, game, worn, held)) return held;
  if (!own.tried) {
    own.tried = true;
    std::string why = "no folder of view models is known";
    for (const std::string& dir : dirs)
      if (view::load_weapon_models(dir, own.models, &why)) break;
    if (own.models.size() != static_cast<size_t>(view::kWeapons) ||
        !load_held_fire(own.fire, &why)) {
      own.models.clear();
      ge::core::output::status("shooters_edge: r_weapon_models: the game's own weapons are held: " +
                               why + "; next: pass -models <the folder of ours>");
    }
  }
  return own.models.empty() ? held : std::span<const ge::viewmodel::HeldModel>(own.models);
}

bool holds_own(const OwnHeld& own, const WorldDraw& world) {
  return !own.models.empty() && world_held_set(world).data() == own.models.data();
}

}  // namespace shooters_edge::client
