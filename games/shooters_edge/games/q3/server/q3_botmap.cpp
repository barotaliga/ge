// Quake III Arena's blast gear for the shared bot map builder (q3_botmap.hpp).
//
// ge:summary Quake III Arena's blast gear: which map items are worth a blast jump, the reach
// ge:keywords q3 blast-gear rocket-jump worth-a-blast item-roles q3_bot_blast_gear
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "shooters_edge/games/q3/server/q3_botmap.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_item_roles.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

// The parts an item plays that make its place worth a blast jump: the heavy weapons, the big armour
// and health, the powers.
constexpr gc::ItemRole kWorthABlast[] = {
    gc::ItemRole::rapid_heavy,   gc::ItemRole::lobber,       gc::ItemRole::launcher,
    gc::ItemRole::beam,          gc::ItemRole::energy,       gc::ItemRole::blast,
    gc::ItemRole::armour_medium, gc::ItemRole::armour_heavy, gc::ItemRole::health_mega,
    gc::ItemRole::damage,        gc::ItemRole::invulnerable,
};

bool worth_a_blast(const void* ctx, std::string_view classname, int32_t spawnflags) {
  const auto& items = *static_cast<const gc::GameItems*>(ctx);
  const gc::ItemReading* r = gc::read_item(items, classname, spawnflags);
  return r != nullptr && std::find(std::begin(kWorthABlast), std::end(kWorthABlast), r->role) !=
                             std::end(kWorthABlast);
}

}  // namespace

Q3BotBlastGear q3_bot_blast_gear() {
  return {&gc::kQ3GameItems, worth_a_blast,
          static_cast<float>(gc::q3_missile(gc::kQ3RocketLauncher).radius)};
}

}  // namespace shooters_edge::server
