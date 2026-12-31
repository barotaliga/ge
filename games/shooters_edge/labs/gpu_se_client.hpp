// THE `se-client` LAB'S PARTS: the lab is one file per subject. Its run on the fixture halls and
// its command line stay in gpu_se_client_lab.cpp; `--game=<folder>` (a map four ways, classic
// beside enhanced) is gpu_se_client_game.cpp; the films of the weapon in hand (`--swings`,
// `--death`, `--switch`) are gpu_se_client_films.cpp. This header is what they share.
//
// ge:summary Lab se-client's shared parts: the map run and the weapon films one file each call
// ge:keywords lab se-client run_game film_swings film_death film_switch entity fixture-halls
// ge:skill shooter render labs
#pragma once

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

#include "bsp/map.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/view/hand.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::labs::client_lab {

// One map entity from its key and value pairs.
inline ge::bsp::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  ge::bsp::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// `--game=<folder>`: the folder's map from its start, four ways (gpu_se_client_game.cpp).
void run_game(ge::lab::Lab& lab, uint32_t w, uint32_t h);

// The films of the weapon in hand from where the views left the player (gpu_se_client_films.cpp):
// the axe's swings, the jump and the death, the weapon change.
void film_swings(ge::lab::Lab& lab, ge::gpu::Device& device, client::WorldDraw& world,
                 const ge::gpu::Target& out, client::Listen& l, client::ViewState& shown,
                 client::FxState& fx_state, client::FxFrame& fx, client::HeldState& held,
                 const view::ViewSettings& settings,
                 std::span<const ge::viewmodel::HeldModel> weapons, double& t, int swings);
void film_death(ge::lab::Lab& lab, ge::gpu::Device& device, client::WorldDraw& world,
                const ge::gpu::Target& out, client::Listen& l, client::ViewState& shown,
                client::FxState& fx_state, client::FxFrame& fx, client::HeldState& held,
                const view::ViewSettings& settings,
                std::span<const ge::viewmodel::HeldModel> weapons, double& t);
void film_switch(ge::lab::Lab& lab, ge::gpu::Device& device, client::WorldDraw& world,
                 const ge::gpu::Target& out, client::Listen& l, client::ViewState& shown,
                 client::FxState& fx_state, client::FxFrame& fx, client::HeldState& held,
                 const view::ViewSettings& settings,
                 std::span<const ge::viewmodel::HeldModel> weapons, double& t);

}  // namespace shooters_edge::labs::client_lab
