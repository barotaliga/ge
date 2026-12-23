// ge:summary Our own held weapons in place of Quake's eight: when, read once, the world's set
// ge:keywords own-held held_for_world holds_own own_held_asked cr_items forge
// ge:skill classic held-weapons
// ge:test tests/shooters_edge_own_held_test.cpp
#include "shooters_edge/client/own_held.hpp"

#include <iterator>
#include <string>
#include <utility>

#include "core/output.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

bool own_held_asked(bool own, const GameAdapter& game,
                    std::span<const ge::viewmodel::HeldModel> held) {
  if (!own || game.game == nullptr) return false;
  // Quake III Arena has no held set of this kind: its drawer holds what ours do not replace.
  if (game.game->id == "q3") return held.empty();
  if (game.game->id == "q2") return held.size() >= std::size(ge::classic::kOwnInQ2);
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

namespace {

// The one of ours in each of a game's weapons' places.
std::vector<const view::WeaponLook*> looks_for(std::string_view game) {
  std::vector<const view::WeaponLook*> out;
  std::span<const std::string_view> names;
  if (game == "q2") names = ge::classic::kOwnInQ2;
  if (game == "q3") names = ge::classic::kOwnInQ3;
  for (const std::string_view name : names) out.push_back(view::look_named(name));
  if (names.empty())
    for (const view::WeaponLook& look : view::weapon_looks()) out.push_back(&look);
  return out;
}

// The game's set with ours in the places `ours` says, and each one's fire and cases with it.
void mix(OwnHeld& kept, const GameAdapter& game, std::span<const ge::viewmodel::HeldModel> held,
         uint32_t ours) {
  std::vector<ge::viewmodel::HeldModel> all(held.begin(), held.end());
  HeldFire fire;
  std::string why;
  if (!load_held_fire(fire, &why, game.game->held_weapons)) fire = {};
  fire.looks.resize(all.size());
  fire.ejects.resize(all.size());
  for (size_t i = 0; i < kept.models.size() && i < all.size(); ++i) {
    if (((ours >> i) & 1u) == 0) continue;
    all[i] = std::move(kept.models[i]);
    fire.looks[i] = kept.fire.looks[i];
    fire.ejects[i] = kept.fire.ejects[i];
  }
  kept.models = std::move(all);
  kept.fire = std::move(fire);
  kept.ours = ours;
}

}  // namespace

std::span<const ge::viewmodel::HeldModel> held_for_world(
    OwnHeld& kept, bool own, const GameAdapter& game, std::span<const std::string> dirs,
    std::span<const ge::viewmodel::HeldModel> held) {
  if (!own_held_asked(own, game, held)) return held;
  if (!kept.tried || kept.of != game.game->id) {
    // Read into its own memory: the world drawn until the next one is ready was made with the last.
    std::vector<ge::viewmodel::HeldModel> read;
    kept.tried = true;
    kept.of = game.game->id;
    kept.looks = looks_for(game.game->id);
    kept.ours = 0;
    std::string why = "no folder of view models is known";
    for (const std::string& dir : dirs)
      if (view::load_weapon_models(dir, kept.looks, read, &why)) break;
    kept.models = std::move(read);
    if (kept.models.size() != kept.looks.size() || !load_held_fire(kept.fire, &why, kept.looks)) {
      kept.models.clear();
      kept.ours = 0;
      ge::core::output::status("shooters_edge: cr_items se: the game's own weapons are held: " +
                               why + "; next: pass -models <the folder of ours>");
    } else if (game.game->id == "q2") {
      mix(kept, game, held, (1u << std::size(ge::classic::kOwnInQ2)) - 1);
    }
  }
  return kept.models.empty() ? held : std::span<const ge::viewmodel::HeldModel>(kept.models);
}

bool holds_own(const OwnHeld& own, const WorldDraw& world) {
  return !own.models.empty() && world_held_set(world).data() == own.models.data();
}

}  // namespace shooters_edge::client
