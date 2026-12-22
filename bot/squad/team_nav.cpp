// A team game's map shared by its fighters (bot/squad/team_nav.hpp).
//
// ge:summary A team game's map shared by its fighters: nav, dives, place names, a fighter's setup
// ge:keywords team-nav team_fighter_setup dives locs_from_items
// ge:skill bots net shooter
#include "bot/squad/team_nav.hpp"

#include "ai/path.hpp"
#include "bot/brain/buttons.hpp"
#include "bot/brain/features.hpp"
#include "bot/brain/floor_trap.hpp"
#include "bot/brain/knowledge.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/bots/bot_table.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::net {

bool plan_fits(const TeamNav& tn, const std::vector<bt::ItemSpot>& items) {
  if (items.size() != tn.plan_items.size()) return false;
  for (size_t i = 0; i < items.size(); i++)
    if (items[i].label != tn.plan_items[i]) return false;
  return true;
}

namespace {

// Place names off the items, for a map with no place names file: each key item, weapon and mega
// health's spot by its callout ("ra", "rl", "mh").
void locs_from_items(const std::vector<bt::ItemSpot>& items, ge::classic::Locs& out) {
  for (const bt::ItemSpot& it : items) {
    if (!bt::key_item(it) && it.kind != bt::ItemKind::weapon && it.kind != bt::ItemKind::mega)
      continue;
    out.points.push_back({bt::item_call(it), it.at, {}});
  }
  out.from = "the map's items";
}

}  // namespace

void team_fighter_setup(TeamNav& tn, bt::Fighter& f, const sb::BotView& seen, int slot,
                        const char* entities, sb::AimSkill skill, const sb::Traits& traits,
                        double hz, uint32_t seed, const std::string& name,
                        const sb::BotArsenal& arsenal) {
  bt::MapNav& nav = tn.nav;
  const sb::NavGraph& graph = nav.graph;
  sh::MoveWorld& world = nav.world;
  const sb::SwimField& sw = nav.swim;
  const std::vector<uint8_t>& wet = nav.wet;
  const std::vector<sb::NavExtraLink>& entries = nav.entries;
  bt::fighter_init(f, graph, seen, slot, entities, skill, traits, hz, seed, arsenal);
  f.bot.yaw = seen.sv.edicts[static_cast<size_t>(slot) + 1].v_angle.y;
  f.bot.pilot.world = &world;  // the hop looks ahead through the map
  f.bot.view_book = tn.view_book;
  f.bridges.clear();
  for (const bt::NavBridge& br : nav.bridges)
    if (!br.turns && !br.lit) {  // a turning or lit bridge is the way through's, not a match's
      f.bridges.push_back(
          {br.ent, br.spawn,
           f.features[ge::shooterbots::Feature::bridgeseen] && !br.floor ? br.own : br.nodes,
           !br.floor, br.floor, br.wait, -1, -2, true, br.out_at, br.under, br.for_good, br.lost,
           br.gone});
    }
  bt::floor_traps_init(f, graph, seen);  // after the buttons and the bridges
  f.name = name;
  if (tn.locs.points.empty()) {
    if (!tn.given.points.empty()) {
      tn.locs = tn.given;
    } else {
      locs_from_items(f.items, tn.locs);
    }
  }
  f.locs = &tn.locs;
  if (f.spam_hot = f.spam_spots.size(); f.features[sb::Feature::hotspam])
    f.spam_spots.insert(f.spam_spots.end(), tn.hot_targets.begin(), tn.hot_targets.end());
  if (!tn.hot_camps.empty()) f.hot_camps = &tn.hot_camps;
  if (!tn.plan_made) {
    bt::PlanSettings ps;
    ps.order = bt::opening_order_of(seen.map_name);  // the map's written opening, if it has one
    tn.plan = bt::make_map_plan(graph, f.items, f.spawns, &tn.locs, ps);
    std::string map = seen.map_name;
    if (map.rfind("maps/", 0) == 0) map.erase(0, 5);
    if (map.size() > 4 && map.ends_with(".bsp")) map.resize(map.size() - 4);
    tn.goals =
        bt::map_goals(tn.plan, f.items, map, tn.book != nullptr ? *tn.book : bt::built_map_book());
    tn.plan_items.clear();
    for (const bt::ItemSpot& it : f.items) tn.plan_items.push_back(it.label);
    tn.plan_made = true;
  }
  // The plan a switch (features), and only over the items its indices name.
  f.plan = f.features[sb::Feature::plan] && plan_fits(tn, f.items) ? &tn.plan : nullptr;
  f.trap = &tn.nav.trap;
  // The ways to every item (`fields`): the map's buttons as errands, set up with the first, one
  // for each of its button spots in their order (an errand's index is its button's; a button no
  // node presses from keeps its doors shut).
  if (!tn.fields_made) {
    const std::vector<sb::NavErrand> errands = bt::field_errands(f, graph, seen);
    sb::nav_fields_init(tn.fields, graph, errands);
    tn.fields_made = true;
  }
  f.fields = &tn.fields;
  if (f.features[sb::Feature::fields] && f.features[sb::Feature::fieldway])
    f.bot.pilot.pilot.set.fields = &tn.fields;
  if (!tn.dives_made && sw.leading > 0 && nav.main_n > 0) {
    tn.dives_made = true;
    const std::vector<bt::ItemSpot>& items = f.items;
    tn.item_dive.assign(items.size(), -1);
    for (size_t i = 0; i < items.size(); i++) {
      const int32_t node = items[i].node;
      if (node < 0 || nav.main.reached(node)) continue;
      for (size_t d = 0; d < tn.dives.size() && tn.item_dive[i] < 0; d++)
        if (tn.dives[d]->pocket[static_cast<size_t>(node)])
          tn.item_dive[i] = static_cast<int32_t>(d);
      if (tn.item_dive[i] >= 0) continue;
      auto dv = std::make_unique<TeamDive>();
      ge::ai::Search pr;
      sb::nav_reach(graph, node, pr);
      dv->pocket.assign(graph.nodes.size(), 0);
      for (size_t m = 0; m < graph.nodes.size(); m++)
        dv->pocket[m] = pr.reached(static_cast<int32_t>(m)) && !wet[m] &&
                                !nav.main.reached(static_cast<int32_t>(m))
                            ? 1
                            : 0;
      dv->pocket[static_cast<size_t>(node)] = 1;
      sb::build_swim(world, graph, dv->pocket, sb::SwimSettings{}, dv->field, &nav.swim);
      // Entered by a way into the water the graph closed, from a node of the main part that
      // reaches most of it again (not a pit dropped into), the one nearest the pocket by water.
      int32_t steps = -1;
      ge::ai::Search back;
      for (const sb::NavExtraLink& e : entries) {
        if (!nav.main.reached(e.from)) continue;
        const int32_t way =
            sb::swim_steps(dv->field, graph.nodes[static_cast<size_t>(e.to)].origin);
        if (way < 0 || (steps >= 0 && way >= steps)) continue;
        if (sb::nav_reach(graph, e.from, back) * 10 < nav.main_n * 9) continue;
        steps = way;
        dv->node = e.from;
        dv->entry = e.to;
      }
      if (dv->node < 0) continue;
      dv->swim_s = static_cast<float>(steps) * dv->field.cell / 200.f;  // a swimmer's pace
      tn.item_dive[i] = static_cast<int32_t>(tn.dives.size());
      tn.dives.push_back(std::move(dv));
    }
  }
  for (size_t i = 0; i < tn.item_dive.size() && i < f.items.size(); i++) {
    if (tn.item_dive[i] < 0) continue;
    const TeamDive& dv = *tn.dives[static_cast<size_t>(tn.item_dive[i])];
    f.items[i].dive = &dv.field;
    f.items[i].dive_node = dv.node;
    f.items[i].dive_entry = dv.entry;
    f.items[i].dive_s = dv.swim_s;
  }
  if (sw.leading > 0) f.swim = &nav.swim;
}

}  // namespace shooters_edge::net
