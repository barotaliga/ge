// Whose items move how (item_motion.hpp), asked of every game in the build.
//
// ge:summary An item's motion looked up by its model among the games' own items
// ge:keywords item-motion item_motion spin glow cr_items remix one-path
// ge:skill classic render
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#include "shooters_edge/client/world/item_motion.hpp"

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

ItemMotion item_motion(std::string_view name, uint32_t flags) {
  constexpr uint32_t kFileTurns = 8;
  ItemMotion out{.file_turns = (flags & kFileTurns) != 0};
  for (const ClientModule* m : client_modules()) {
    out.rules_turn = out.rules_turn || (m->item_turns != nullptr && m->item_turns(name));
    out.glows = out.glows || (m->item_glows != nullptr && m->item_glows(name));
  }
  return out;
}

}  // namespace shooters_edge::client
