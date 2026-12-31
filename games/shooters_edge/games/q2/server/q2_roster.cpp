// The lists of Quake II's entities by kind (q2_roster.hpp states the rule).
//
// ge:summary Quake II's entity lists made when a name, an item or a team changed
// ge:keywords q2 roster entity-kinds item-list
// ge:skill shooter
// ge:test tests/shooters_edge_q2_blockers_test.cpp
#include "shooters_edge/games/q2/server/q2_roster.hpp"

#include <algorithm>
#include <cstdlib>

#include "core/output.hpp"
#include "shooters_edge/games/q2/server/q2_map_kinds.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_targets_internal.hpp"

namespace shooters_edge::server {

namespace {

bool drawn_special(uint8_t kind) {
  using namespace detail::q2_targets;
  switch (Kind(kind)) {
    case kBarrel:
    case kDeadSoldier:
    case kFigure:
    case kCharacter:
    case kExplosive:
    case kObject:
    case kBomb:
    case kShip:
    case kLaser:
    case kMalLaser:
      return true;
    default:
      return false;
  }
}

bool pack_thing(std::string_view c) {
  return c == "rotating_light" || c == "misc_nuke_core" || c == "target_blacklight" ||
         c == "target_orb" || c == "doppleganger";
}

void make(const Q2Server& s, Q2Roster& r) {
  for (std::vector<int32_t>* list : {&r.items, &r.brushes, &r.hurts, &r.teamed, &r.drawn, &r.packs})
    list->clear();
  for (size_t n = 0; n < s.entities.size(); n++) {
    const Q2Entity& e = s.entities[n];
    const auto i = static_cast<int32_t>(n);
    if (e.item >= 0) r.items.push_back(i);
    if (e.model.starts_with('*')) r.brushes.push_back(i);
    if (e.classname.map_class() == q2map::kHurt) r.hurts.push_back(i);
    if (e.team_master >= 0) r.teamed.push_back(i);
    if (drawn_special(e.classname.target_kind())) r.drawn.push_back(i);
    if (pack_thing(e.classname)) r.packs.push_back(i);
  }
}

#ifndef NDEBUG
void check(const Q2Server& s) {
  Q2Roster now;
  make(s, now);
  const Q2Roster& r = s.lists;
  if (now.items == r.items && now.brushes == r.brushes && now.hurts == r.hurts &&
      now.teamed == r.teamed && now.drawn == r.drawn && now.packs == r.packs)
    return;
  ge::core::output::error(
      "q2_roster: an entity changed its kind unseen; next: set its classname, model, item or "
      "team_master through its own assignment (q2_roster.hpp)");
  std::abort();
}
#endif

}  // namespace

void Q2Name::set(std::string v) {
  map_class_ = q2map::class_of_name(v);
  target_kind_ = detail::q2_targets::kind_of(v);
  Q2Text::set(std::move(v));
}

const Q2Roster& roster(Q2Server& s) {
  Q2Roster& r = s.lists;
  const uint64_t now = roster_changes.load(std::memory_order_relaxed);
  if (r.made_at == now && r.entities == s.entities.data() && r.count == s.entities.size()) {
#ifndef NDEBUG
    check(s);
#endif
    return r;
  }
  r.made_at = now;
  r.entities = s.entities.data();
  r.count = s.entities.size();
  make(s, r);
  return r;
}

int next_item(Q2Server& s, int from) {
  const std::vector<int32_t>& items = roster(s).items;
  const auto at = std::lower_bound(items.begin(), items.end(), from);
  return at == items.end() ? -1 : *at;
}

}  // namespace shooters_edge::server
