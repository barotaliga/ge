// Quake II's spent shells by a gun's flash value (q2_shells.hpp).
//
// ge:summary Quake II's spent shells by a gun's flash value, a player's or a monster's
// ge:keywords q2 shells flash-ejection flash-value monster-flash heavy-guns
// ge:skill shooter enhance
// ge:test tests/shooters_edge_shells_test.cpp
#include "shooters_edge/games/q2/client/q2_shells.hpp"

#include <string_view>
#include <utility>

#include "shooters_edge/games/q2/server/q2_flash.hpp"

namespace shooters_edge::client {

namespace {

// Quake II's big guns (its monsters' flash values): the tank's, the supertank's, the second boss's,
// the final boss's and the carrier's chain guns.
constexpr std::pair<int, int> kQ2HeavyGuns[] = {{4, 22},    {64, 69},   {73, 77},  {120, 131},
                                                {133, 137}, {138, 139}, {152, 153}};

}  // namespace

const Ejection* q2_flash_ejection(int value, bool monster) {
  if (!monster) {
    switch (value & ~shooters_edge::server::kQ2FlashSilenced) {
      case 1:  // the machine gun
        return &kBrass;
      case 2:  // the shotgun
        return &kQ2Pump;
      case 3:  // the chain gun: one, two or three rounds this frame
        return &kBrass;
      case 4:
        return &kBrass2;
      case 5:
        return &kBrass3;
      case 13:  // the super shotgun
        return &kQ2Break;
      default:
        return nullptr;
    }
  }
  const shooters_edge::server::Q2Flash* f = shooters_edge::server::q2_monster_flash(value);
  if (f == nullptr || f->look == nullptr || std::string_view(f->look) != "gun") return nullptr;
  if (!f->puff) return &kMonsterPump;  // a soldier's shotgun: smoke, no specks
  for (const auto& [first, last] : kQ2HeavyGuns)
    if (value >= first && value <= last) return &kHeavy;
  return &kBrass;
}

}  // namespace shooters_edge::client
