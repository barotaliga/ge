// A CHARGE SET DOWN BY WHAT HE PRESSED (campaigns): a breakable that is not in the map until a
// button, through its relays, brings it there, and whose end blows open the way on. ware2's crane
// sets a barrel down by the shut door to jail1: the button pressed, nothing had opened, and he took
// the way back. The button counts as opening what the charge does, and the charge is a thing that
// comes (`WayStep::comes`): gone to once it stands there, done once it is gone. The shot is the
// game's own answer to a breakable in his way.
//
// ge:summary Breakables put down by a button that blow open the way on, as steps of the plan
// ge:keywords way_charge charge barrel crane func_explosive appears blows-open door campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_charge_test.cpp
#pragma once

#include <string>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/buttons.hpp"

namespace ge::shooterbots {

struct WayStep;
struct WayThrough;

struct WayCharge {
  std::string model;  // its brush model, "*118"
  std::string named;  // the name that sets it down
  std::string fires;  // what its end fires
};

// The map's charges: breakables that appear when fired, that a shot ends, and whose end takes away
// a named breakable no shot does (one with no health of its own: a wall blown open).
std::vector<WayCharge> way_charges(const std::vector<EntityBlock>& blocks);

// What the ends of the charges `target` sets down fire, itself or through relays.
std::vector<std::string> way_charge_names(const std::vector<EntityBlock>& blocks,
                                          const char* target);

// A step for each charge of the map.
void way_charge_steps(WayThrough& w, const std::vector<EntityBlock>& blocks);

// Whether the step is a charge's, and its edict once it stands there (-1 until then).
bool way_is_charge(const WayStep& st);
int way_charge_come(const WayStep& st, const BotView& s);

}  // namespace ge::shooterbots
