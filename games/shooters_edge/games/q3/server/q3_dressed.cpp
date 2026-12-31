// Another game's map dressed as Quake III Arena's (q3_dressed.hpp).
//
// ge:summary Another game's map's entity text with Quake III Arena's items by role
// ge:keywords q3 dressed-items foreign-map item-swap entity-text
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_guest_test.cpp
#include "shooters_edge/games/q3/server/q3_dressed.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "quakec/entity_text.hpp"
#include "shooters_edge/games/q3/defs/q3_item_roles.hpp"
#include "shooters_edge/profiles/remix.hpp"

namespace shooters_edge::server {

namespace {

// A Quake III Arena item's box reaches this far below its origin.
constexpr float kItemHalf = 15;

std::string* value_of(ge::quakec::EntityBlock& b, std::string_view key) {
  for (auto& [k, v] : b.pairs)
    if (k == key) return &v;
  return nullptr;
}

}  // namespace

bool q3_dressed_entities(std::string_view text, std::string_view game, std::string& out,
                         std::string& error) {
  namespace pf = shooters_edge::profiles;
  const ge::classic::GameItems* from = pf::game_items(game);
  if (from == nullptr) {
    error = "no game " + std::string(game) + " to dress";
    return false;
  }
  std::vector<ge::quakec::EntityBlock> blocks;
  const std::string owned(text);
  if (!ge::quakec::parse_entity_text(owned.c_str(), blocks, error)) return false;
  out.clear();
  for (ge::quakec::EntityBlock& b : blocks) {
    std::string* cls = value_of(b, "classname");
    if (cls != nullptr && *cls == "info_teleport_destination") *cls = "misc_teleporter_dest";
    if (cls != nullptr) {
      const std::string* flags = value_of(b, "spawnflags");
      const int32_t bits = flags != nullptr ? std::atoi(flags->c_str()) : 0;
      const ge::classic::ItemSwap swap =
          ge::classic::swap_item(*from, ge::classic::kQ3GameItems, *cls, bits);
      if (swap.known && swap.becomes.empty()) continue;
      if (swap.known) {
        std::string* origin = value_of(b, "origin");
        const float* foot = pf::item_foot(game, *cls);
        float at[3] = {0, 0, 0};
        if (origin != nullptr && foot != nullptr &&
            std::sscanf(origin->c_str(), "%f %f %f", &at[0], &at[1], &at[2]) == 3) {
          char place[96];
          std::snprintf(place, sizeof place, "%g %g %g", double(at[0] + foot[0]),
                        double(at[1] + foot[1]),
                        double(at[2] + foot[2] + kItemHalf + pf::kFootLift));
          *origin = place;
        }
        *cls = std::string(swap.becomes);
      }
    }
    out += "{\n";
    for (const auto& [k, v] : b.pairs) {
      out += '"';
      out += k;
      out += "\" \"";
      out += v;
      out += "\"\n";
    }
    out += "}\n";
  }
  return true;
}

}  // namespace shooters_edge::server
