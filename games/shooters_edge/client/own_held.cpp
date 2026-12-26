// ge:summary Our own held weapons in place of Quake's eight: when, read once, the world's set
// ge:keywords own-held held_for_world holds_own own_held_asked cr_items forge
// ge:skill classic held-weapons
// ge:test tests/shooters_edge_own_held_test.cpp
#include "shooters_edge/client/own_held.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

#include "core/output.hpp"
#include "render/viewmodel.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/view/held_run.hpp"
#include "shooters_edge/view/skins.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr size_t kEight = static_cast<size_t>(view::kWeapons);
// What the poses that fit were counted by (view/held_run.hpp) is what the engine draws them from.
static_assert(view::kPoseVertexBytes == ge::render::kHeldVertexBytes);

// Place `i` of Quake's `held`, past the eight, holds a pack's own gun and not the one of the eight
// that stands in for it.
bool q1_pack_has(std::span<const ge::viewmodel::HeldModel> held, size_t i) {
  const size_t k = i - kEight;
  if (i >= held.size() || k >= std::size(view::kPackKinds)) return false;
  const auto& eight = held[static_cast<size_t>(view::kPackKinds[k])];
  return held[i].indices != eight.indices || held[i].uv != eight.uv;
}

// Place `i` of Quake II's `held` holds a pack's own weapon: one its files lack is kept by a copy
// that has one texel of a skin (q2/client/q2_adapter.cpp).
bool q2_pack_has(std::span<const ge::viewmodel::HeldModel> held, size_t i) {
  return i < held.size() && held[i].skin.image.width > 1;
}

}  // namespace

bool own_held_asked(bool own, const GameAdapter& game,
                    std::span<const ge::viewmodel::HeldModel> held) {
  if (!own || game.game == nullptr) return false;
  // Quake III Arena and Return to Castle Wolfenstein have no held set of this kind: their drawers
  // hold what ours do not replace.
  if (game.game->id == "q3" || game.game->id == "rtcw") return held.empty();
  if (game.game->id == "q2") return held.size() >= std::size(gc::kOwnInQ2);
  return game.game->id == "q1" && held.size() >= kEight;
}

std::vector<const view::WeaponLook*> own_looks(std::string_view game,
                                               std::span<const ge::viewmodel::HeldModel> held,
                                               bool packs, bool grapple) {
  std::vector<const view::WeaponLook*> out;
  const auto add = [&](std::string_view name) { out.push_back(view::look_named(name)); };
  if (game == "q2") {
    for (const std::string_view name : gc::kOwnInQ2) add(name);
    for (const std::string_view name : gc::kOwnInQ2Packs)
      if (q2_pack_has(held, out.size()) || (grapple && name == view::kGrapple))
        add(name);
      else
        out.push_back(nullptr);
    while (!out.empty() && out.back() == nullptr) out.pop_back();
    return out;
  }
  if (game == "q3") {
    for (const std::string_view name : gc::kOwnInQ3) add(name);
    if (packs)
      for (const std::string_view name : gc::kOwnInQ3Packs) add(name);
    if (grapple) add(view::kGrapple);
    return out;
  }
  if (game == "rtcw") {
    for (const std::string_view name : gc::kOwnInRtcw) add(name);
    if (grapple) add(view::kGrapple);
    return out;
  }
  for (const view::WeaponLook& look : view::weapon_looks()) out.push_back(&look);
  bool more = false;
  for (size_t k = 0; k < kOwnPackGuns; ++k) more = more || q1_pack_has(held, kEight + k);
  for (size_t k = 0; more && k < kOwnPackGuns; ++k) add(gc::kOwnInQ1Packs[k]);
  if (grapple) add(view::kGrapple);
  return out;
}

namespace {

// `looks` read from the first of `dirs` that has them all, one a place, an empty model where a
// place has no look of ours.
bool read_looks(std::span<const std::string> dirs, std::span<const view::WeaponLook* const> looks,
                std::vector<ge::viewmodel::HeldModel>& out, std::string& why) {
  std::vector<const view::WeaponLook*> named;
  for (const view::WeaponLook* look : looks)
    if (look != nullptr) named.push_back(look);
  std::vector<ge::viewmodel::HeldModel> read;
  why = "no folder of view models is known";
  for (const std::string& dir : dirs)
    if (view::load_weapon_models(dir, named, read, &why)) break;
  if (read.size() != named.size()) return false;
  out.assign(looks.size(), {});
  for (size_t i = 0, k = 0; i < looks.size(); ++i)
    if (looks[i] != nullptr) out[i] = std::move(read[k++]);
  return true;
}

// The game's set with ours in the places that have a look, and each one's fire and cases with it.
void mix(OwnHeld& kept, const GameAdapter& game, std::span<const ge::viewmodel::HeldModel> held) {
  std::vector<ge::viewmodel::HeldModel> all(held.begin(), held.end());
  all.resize(std::max(all.size(), kept.models.size()));
  HeldFire fire;
  std::string why;
  if (!load_held_fire(fire, &why, game.game->held_weapons)) fire = {};
  fire.looks.resize(all.size());
  fire.ejects.resize(all.size());
  for (size_t i = 0; i < kept.models.size() && i < all.size(); ++i) {
    if (kept.looks[i] == nullptr) continue;
    all[i] = std::move(kept.models[i]);
    fire.looks[i] = kept.fire.looks[i];
    fire.ejects[i] = kept.fire.ejects[i];
    kept.ours |= 1u << i;
  }
  kept.models = std::move(all);
  kept.fire = std::move(fire);
}

}  // namespace

std::span<const ge::viewmodel::HeldModel> held_for_world(
    OwnHeld& kept, bool own, const GameAdapter& game, std::span<const std::string> dirs,
    std::span<const ge::viewmodel::HeldModel> held, bool packs, bool grapple) {
  if (!own_held_asked(own, game, held)) return held;
  std::vector<const view::WeaponLook*> looks = own_looks(game.game->id, held, packs, grapple);
  if (!kept.tried || kept.of != game.game->id || kept.looks != looks) {
    // Read into its own memory: the world drawn until the next one is ready was made with the last.
    std::vector<ge::viewmodel::HeldModel> read;
    kept.tried = true;
    kept.of = game.game->id;
    kept.looks = std::move(looks);
    const auto hook =
        std::find(kept.looks.begin(), kept.looks.end(), view::look_named(view::kGrapple));
    kept.grapple = hook != kept.looks.end() ? static_cast<int>(hook - kept.looks.begin()) : -1;
    kept.ours = 0;
    std::string why;
    const bool found = read_looks(dirs, kept.looks, read, why);
    kept.models = std::move(read);
    if (!found || !load_held_fire(kept.fire, &why, kept.looks)) {
      kept.models.clear();
      ge::core::output::status("shooters_edge: cr_items se: the game's own weapons are held: " +
                               why + "; next: pass -models <the folder of ours>");
    } else if (game.game->id == "q2") {
      mix(kept, game, held);
    }
    view::fit_poses(kept.models);
  }
  return kept.models.empty() ? held : std::span<const ge::viewmodel::HeldModel>(kept.models);
}

bool holds_own(const OwnHeld& own, const WorldDraw& world) {
  return !own.models.empty() && world_held_set(world).data() == own.models.data();
}

std::span<const ge::viewmodel::HeldModel> glass_for_world(GlassGuns& kept, const GameAdapter& game,
                                                          const SearchPath& files) {
  if (game.glass_guns == nullptr || game.game == nullptr) return {};
  if (!kept.tried || kept.of != game.game->id) {
    std::vector<ge::viewmodel::HeldModel> read;
    kept.tried = true;
    kept.of = game.game->id;
    kept.guns = 0;
    if (game.glass_guns(files, read)) {
      view::fit_skins(read);
      view::fit_poses(read);
      for (size_t w = 0; w < read.size() && w < 32; ++w)
        if (!read[w].frames.empty()) kept.guns |= 1u << w;
    }
    kept.models = std::move(read);
  }
  return kept.models;
}

uint32_t glass_guns_now(const GlassGuns& kept, const WorldDraw* world,
                        const view::HandFrame* hand) {
  if (world == nullptr || hand == nullptr || hand->cloak <= 0 || kept.models.empty()) return 0;
  return world_held_set(*world).data() == kept.models.data() ? kept.guns : 0;
}

}  // namespace shooters_edge::client
