// Tests: which power an item's model is and which a carrier wears (games/shooters_edge/classic/
// power_looks.hpp, each game's own bits beside it): every game's items by their files' names, a
// thing that is no power none; each bit of a carrier one power of its own; Quake's pentagram a
// pact and never the ward of the later games; Quake III Arena's powers off its own word, a red
// team's quad red.
//
// ge:summary Tests: items and carriers read as powers in every classic game
// ge:keywords test powerup item_power worn_power q1_worn q3_worn r_powerups pentagram
// ge:skill classic shooter testing
// ge:test tests/shooters_edge_power_looks_test.cpp
#include <set>

#include "check.hpp"
#include "shooters_edge/classic/power_looks.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_powers.hpp"

namespace {

namespace gc = ge::classic;
using ge::shooter::PowerKind;

PowerKind item(std::string_view model) {
  const ge::shooter::PowerTint* p = gc::item_power(model);
  return p == nullptr ? PowerKind::none : p->kind;
}

TEST(each_games_powers_are_told_by_their_models) {
  CHECK(item("progs/quaddama.mdl") == PowerKind::strength);
  CHECK(item("models/items/quaddama/tris.md2") == PowerKind::strength);
  CHECK(item("models/powerups/instant/quad.md3") == PowerKind::strength);
  CHECK(item("progs/invisibl.mdl") == PowerKind::veil);
  CHECK(item("models/powerups/instant/haste.md3") == PowerKind::haste);
  // One quad is the same blue in every game.
  CHECK(gc::item_power("progs/quaddama.mdl") == gc::item_power("models/powerups/instant/quad.md3"));
}

TEST(what_is_no_power_wears_nothing) {
  CHECK(item("progs/armor.mdl") == PowerKind::none);
  CHECK(item("models/items/healing/medium/tris.md2") == PowerKind::none);
  CHECK(item("") == PowerKind::none);
}

TEST(only_quakes_pentagram_is_a_pact) {
  CHECK(item("progs/invulner.mdl") == PowerKind::pact);
  CHECK(item("models/items/invulner/tris.md2") == PowerKind::ward);
  CHECK(gc::worn_power(gc::q1_worn(128)).kind == PowerKind::pact);
  CHECK(gc::worn_power(gc::kWornWard).kind == PowerKind::ward);
  CHECK(gc::worn_power(gc::kWornSuit).kind == PowerKind::ward);
}

// Wolfenstein's players hide from each other: what they drink is told by no look.
TEST(a_drink_in_wolfenstein_is_no_power) {
  CHECK(gc::item_power("models/powerups/holdable/stamina.md3") == nullptr);
  CHECK(gc::item_power("models/powerups/instant/stamina_stein.md3") == nullptr);
}

TEST(each_worn_bit_is_a_power_of_its_own) {
  std::set<const ge::shooter::PowerTint*> seen;
  for (int b = 0; b < gc::kWornPowers; ++b) {
    const ge::shooter::PowerTint& p = gc::worn_power(1u << b);
    CHECK(p.kind != PowerKind::none && p.kind < PowerKind::count);
    CHECK(seen.insert(&p).second);
  }
}

TEST(quakes_effect_bits_are_the_quad_and_the_pentagram) {
  CHECK(gc::q1_worn(0) == 0u);
  CHECK(gc::q1_worn(8) == 0u);  // a muzzle flash's
  CHECK(gc::q1_worn(64 | 128) == uint32_t(gc::kWornDamage | gc::kWornPact));
}

TEST(a_quake_iii_carrier_is_read_off_his_word) {
  CHECK(gc::q3_worn(1 << gc::kQ3PowerQuad, false) == uint32_t(gc::kWornDamage));
  CHECK(gc::q3_worn(1 << gc::kQ3PowerQuad, true) == uint32_t(gc::kWornAnger));
  CHECK(gc::q3_worn(1 << gc::kQ3PowerHaste | 1 << gc::kQ3PowerRegeneration, false) ==
        uint32_t(gc::kWornHaste | gc::kWornMend));
  CHECK(gc::q3_worn(0, true) == 0u);
}

}  // namespace
