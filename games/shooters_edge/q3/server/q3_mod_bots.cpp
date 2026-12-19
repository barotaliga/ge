// Quake III Arena's bot library as a hosted game module calls it (q3_mod_bots.hpp): the goal,
// move, weapon and script call groups and the entry points by call number.
//
// ge:summary Quake III Arena's bot library for a hosted game module: the call groups and entry
// ge:summary points
// ge:keywords q3 botlib bot-library hosted-module qagame trap-calls goal-calls move-calls
// ge:skill bots progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#include "shooters_edge/q3/server/q3_mod_bots.hpp"

#include "shooters_edge/q3/server/q3_mod_bots_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_mod_bots;

namespace detail::q3_mod_bots {

int32_t goal_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const float now = b.lib ? b.lib->time : 0;
  Q3BotGoalState* gs = slot(b.goals, a[1]);
  switch (a[0]) {
    case 525:
      if (gs != nullptr) ge::gen3::bot_reset_goals(*gs);
      return 0;
    case 526:
      if (gs != nullptr) ge::gen3::bot_reset_avoid_goals(*gs);
      return 0;
    case 527:
      if (gs != nullptr)
        if (const std::optional<Q3BotGoal> g = goal_arg(vm, a[2])) {
          std::vector<std::string> notes;
          ge::gen3::bot_push_goal(*gs, *g, notes);
          print_notes(b, notes);
        }
      return 0;
    case 528:
      if (gs != nullptr) ge::gen3::bot_pop_goal(*gs);
      return 0;
    case 529:
      if (gs != nullptr) gs->stack.clear();
      return 0;
    case 530:
      if (gs != nullptr)
        for (size_t i = 0; i < gs->avoid.size(); ++i)
          if (gs->avoid_until[i] > now)
            say(b, "avoid goal " + ge::gen3::bot_goal_name(b.items, gs->avoid[i]) + ", number " +
                       std::to_string(gs->avoid[i]) + ", for " +
                       std::to_string(gs->avoid_until[i] - now) + " seconds");
      return 0;
    case 531:
      if (gs != nullptr)
        for (auto g = gs->stack.rbegin(); g != gs->stack.rend(); ++g)
          say(b, "goal " + ge::gen3::bot_goal_name(b.items, g->number) + ", number " +
                     std::to_string(g->number));
      return 0;
    case 532:
      hand_text(vm, a[2], a[3], ge::gen3::bot_goal_name(b.items, a[1]));
      return 0;
    case 533:
    case 534: {
      Q3BotGoal g;
      const bool held = gs != nullptr && (a[0] == 533 ? ge::gen3::bot_top_goal(*gs, g)
                                                      : ge::gen3::bot_second_goal(*gs, g));
      if (held) goal_out(vm, a[2], g);
      return held ? 1 : 0;
    }
    case 535: {
      if (gs == nullptr || !b.ready) return 0;
      const std::vector<int32_t> inv = inventory_arg(vm, a[3]);
      return ge::gen3::bot_choose_long_goal(*gs, b.items, *b.lib, vec_arg(vm, a[2]), inv, a[4]) ? 1
                                                                                                : 0;
    }
    case 536: {
      if (gs == nullptr || !b.ready) return 0;
      const std::vector<int32_t> inv = inventory_arg(vm, a[3]);
      const std::optional<Q3BotGoal> ltg = goal_arg(vm, a[5]);
      return ge::gen3::bot_choose_near_goal(*gs, b.items, *b.lib, vec_arg(vm, a[2]), inv, a[4],
                                            ltg ? &*ltg : nullptr, as_float(a[6]))
                 ? 1
                 : 0;
    }
    case 537: {
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[2]);
      return g && ge::gen3::bot_touching_goal(vec_arg(vm, a[1]), *g) ? 1 : 0;
    }
    case 538: {
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[4]);
      return g && b.ready && ge::gen3::bot_goal_seen_gone(*b.lib, a[1], vec_arg(vm, a[2]), *g) ? 1
                                                                                               : 0;
    }
    case 539: {
      Q3BotGoal g;
      const int32_t n = ge::gen3::bot_level_item_goal(b.items, a[1], text_arg(vm, a[2]), g);
      if (n >= 0) goal_out(vm, a[3], g);
      return n;
    }
    case 540:
      return float_bits(gs != nullptr ? ge::gen3::bot_avoid_goal_time(*gs, a[2], now) : 0.0f);
    case 541:
      if (b.lib) ge::gen3::bot_items_for_level(b.items, *b.lib, b.map_entities);
      print_notes(b, b.items.notes);
      return 0;
    case 542:
      if (b.ready) ge::gen3::bot_update_items(b.items, *b.lib);
      return 0;
    case 543: {
      if (gs == nullptr) return kNoItemWeights;
      const bool read = ge::gen3::bot_goal_weights(*gs, b.weights, b.items, text_arg(vm, a[2]));
      print_notes(b, b.weights.notes);
      return read ? kOk : kNoItemWeights;
    }
    case 544:
      if (gs != nullptr) {
        gs->weights.reset();
        gs->weight_of_kind.clear();
      }
      return 0;
    case 545:  // saving item weights to a file: not taken
      return 0;
    case 546: {
      Q3BotGoalState fresh;
      fresh.client = a[1];
      return take_slot(b.goals, std::move(fresh));
    }
    case 547:
      free_slot(b.goals, a[1]);
      return 0;
    case 565: {  // the child's balances the mean of its parents'
      Q3BotGoalState* p1 = slot(b.goals, a[1]);
      Q3BotGoalState* p2 = slot(b.goals, a[2]);
      Q3BotGoalState* child = slot(b.goals, a[3]);
      if (p1 && p2 && child && p1->weights && p2->weights && child->weights)
        ge::gen3::bot_weights_interbreed(*p1->weights, *p2->weights, *child->weights);
      return 0;
    }
    case 566:
      if (gs != nullptr && gs->weights && b.lib)
        ge::gen3::bot_weights_evolve(*gs->weights, b.lib->rng);
      return 0;
    case 567: {
      Q3BotGoal g;
      const int32_t n = ge::gen3::bot_camp_goal(b.items, a[1], g);
      if (n != 0) goal_out(vm, a[2], g);
      return n;
    }
    case 568: {
      Q3BotGoal g;
      const bool found = ge::gen3::bot_place_goal(b.items, text_arg(vm, a[1]), g);
      if (found) goal_out(vm, a[2], g);
      return found ? 1 : 0;
    }
    case 571:
      if (gs != nullptr) ge::gen3::bot_forget_avoid_goal(*gs, a[2], now);
      return 0;
    default:  // 573
      if (gs != nullptr) ge::gen3::bot_avoid_goal(*gs, b.items, a[2], as_float(a[3]), now);
      return 0;
  }
}

int32_t move_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 548:
      if (Q3BotMoveState* ms = slot(b.moves, a[1])) *ms = Q3BotMoveState{};
      return 0;
    case 549:
      move_to_goal(b, vm, a);
      return 0;
    case 550: {
      Q3BotMoveState* ms = slot(b.moves, a[1]);
      return ms != nullptr && b.ready &&
                     ge::gen3::bot_move_in_direction(*b.lib, *ms, vec_arg(vm, a[2]), as_float(a[3]),
                                                     a[4])
                 ? 1
                 : 0;
    }
    case 551:
      if (Q3BotMoveState* ms = slot(b.moves, a[1])) ge::gen3::bot_reset_avoid_ways(*ms);
      return 0;
    case 552:
      if (Q3BotMoveState* ms = slot(b.moves, a[1])) ge::gen3::bot_reset_last_avoid_way(*ms);
      return 0;
    case 553:
      return b.ready ? ge::gen3::bot_standing_area(*b.lib, vec_arg(vm, a[1]), a[2]) : 0;
    case 554: {
      Q3BotMoveState* ms = slot(b.moves, a[1]);
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[2]);
      sh::Vec3f target;
      if (ms == nullptr || !g || !b.ready ||
          !ge::gen3::bot_view_target(*b.lib, *ms, &*g, a[3], as_float(a[4]), target))
        return 0;
      if (uint8_t* p = at(vm, a[5], 12, "a target")) put_vec(p, target);
      return 1;
    }
    case 555:
      return take_slot(b.moves, Q3BotMoveState{});
    case 556:
      free_slot(b.moves, a[1]);
      return 0;
    case 557:
      if (Q3BotMoveState* ms = slot(b.moves, a[1]))
        if (const uint8_t* p = at(vm, a[2], InitMoveAt::kSize, "a bot's move"))
          ge::gen3::bot_move_begin(*ms, move_init(p));
      return 0;
    case 572: {
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[3]);
      sh::Vec3f target;
      if (!g || !b.ready ||
          !ge::gen3::bot_predict_visible(*b.lib, vec_arg(vm, a[1]), a[2], &*g, a[4], target))
        return 0;
      if (uint8_t* p = at(vm, a[5], 12, "a target")) put_vec(p, target);
      return 1;
    }
    default:  // 574
      if (Q3BotMoveState* ms = slot(b.moves, a[1]))
        ge::gen3::bot_add_avoid_spot(*ms, vec_arg(vm, a[2]), as_float(a[3]), a[4]);
      return 0;
  }
}

int32_t weapon_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 558: {
      const Q3BotWeaponState* ws = slot(b.weapon_states, a[1]);
      if (ws == nullptr) return 0;
      const std::vector<int32_t> inv = inventory_arg(vm, a[2]);
      return ge::gen3::bot_best_weapon(*ws, b.weapons, inv);
    }
    case 559:
      weapon_info(b, vm, a[2], a[3]);
      return 0;
    case 560: {
      Q3BotWeaponState* ws = slot(b.weapon_states, a[1]);
      if (ws == nullptr) return kNoWeaponWeights;
      const bool read = ge::gen3::bot_weapon_weights(*ws, b.weights, b.weapons, text_arg(vm, a[2]));
      print_notes(b, b.weights.notes);
      return read ? kOk : kNoWeaponWeights;
    }
    case 561:
      return take_slot(b.weapon_states, Q3BotWeaponState{});
    case 562:
      free_slot(b.weapon_states, a[1]);
      return 0;
    case 563:  // the weights stay; nothing else is held
    default:   // 564: breeding characters is not taken: no parents are picked
      return 0;
  }
}

int32_t script_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 578:
      return load_source(b, text_arg(vm, a[1]));
    case 579:
      if (a[1] > 0 && a[1] < static_cast<int32_t>(b.sources.size()))
        b.sources[static_cast<size_t>(a[1])].reset();
      return 0;
    case 580:
      return read_token(b, vm, a[1], a[2]);
    default:  // 581
      return source_place(b, vm, a);
  }
}

}  // namespace detail::q3_mod_bots

int32_t q3_bots_set_up(Q3ModBots& b) { return set_up(b); }
int32_t q3_bots_load_map(Q3ModBots& b, const std::string& name) { return load_map(b, name); }
void q3_bots_start_frame(Q3ModBots& b, float time) {
  if (!b.set_up) return;
  ge::gen3::bot_start_frame(*b.lib, time);
  b.ready = b.loaded;
}
int32_t q3_bots_hand_over(Q3ModBots& b, int32_t n, const Q3BotEntityState* s) {
  if (!b.set_up) return kNotSetUp;
  if (!b.loaded) return kNoMap;
  return ge::gen3::bot_world_update(b.lib->entities, *b.aas, b.lib->links, n, s, b.lib->time)
             ? kOk
             : kBadEntity;
}

bool q3_mod_bots_takes(int32_t n) {
  return (n >= 200 && n <= 208) || (n >= 300 && n <= 318) || (n >= 400 && n <= 423) ||
         (n >= 500 && n <= 581);
}

bool q3_mod_bots_traces(int32_t n) {
  switch (n) {
    case 309:  // a point's contents
    case 317:  // swimming
    case 318:  // a body's move foreseen
    case 535:  // the goals chosen look along the way
    case 536:
    case 538:  // an item seen gone
    case 549:  // moving
    case 550:
    case 553:  // what a bot stands on
    case 554:
    case 572:
      return true;
    default:
      return false;
  }
}

int32_t q3_mod_bots_call(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const int32_t n = a[0];
  if (n >= 200 && n <= 208) return setup_calls(b, vm, a);
  if (!b.set_up) {  // every call but setup and the settings needs the library set up
    if (n == 507 || n == 546 || n == 555 || n == 561 || n == 500) return 0;
  }
  if (!b.lib) {
    b.lib = std::make_unique<Q3BotLib>(ge::gen3::bot_lib(*b.aas, b.settings));
    b.lib->world = b.world;
  }
  if (n >= 300 && n <= 318) return area_calls(b, vm, a);
  if (n >= 400 && n <= 423) return hand_calls(b, vm, a);
  if (n >= 500 && n <= 506) return character_calls(b, vm, a);
  if ((n >= 507 && n <= 524) || n == 569 || n == 570) return chat_calls(b, vm, a);
  if ((n >= 525 && n <= 547) || (n >= 565 && n <= 568) || n == 571 || n == 573)
    return goal_calls(b, vm, a);
  if ((n >= 548 && n <= 557) || n == 572 || n == 574) return move_calls(b, vm, a);
  if (n >= 558 && n <= 564) return weapon_calls(b, vm, a);
  if (n == 575) return detours(b, vm, a);
  if (n == 576) return predict_route(b, vm, a);
  if (n == 577) {
    if (!b.ready) return 0;
    const sh::Vec3f origin = vec_arg(vm, a[1]);
    return ge::gen3::aas_way_area_index(*b.aas, a[1] != 0 ? &origin : nullptr);
  }
  return script_calls(b, vm, a);
}

}  // namespace shooters_edge::server
