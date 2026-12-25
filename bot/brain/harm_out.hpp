// OUT OF WHAT BURNS HIM (`harmout`): standing or swimming in lava or slime, nothing comes before
// getting out. On a route, his feet keep to it whatever he fights; with none, or lining up a jump
// he has just missed, he makes for the nearest dry floor he can climb onto (a step, a jump, the
// water jump up a bank), turned to it, jump held while he swims. A route that has not taken him
// out in a few seconds counts as none. Before it he stood in e3m3's lava with no route and fought
// the knight on the bank until he burned.
//
// ge:summary Out of lava or slime first: the route's feet kept, or the nearest dry floor made for
// ge:keywords harm-out harmout lava slime burning climb-out shore dry-floor nearest get-out
// ge:skill shooterbots bots
// ge:test tests/shooterbots_harm_out_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

// Of the banks a player got up on (`got_up`, a node a time), those he was back in the lava from
// time and again: islets, with no way on.
std::vector<int32_t> islets(const NavGraph& g, std::span<const int32_t> got_up);

// The dry node nearest to a player's box at `at` in a pool that he gets up onto: the way up and
// then across to it `clear` of the world, no bank by one of `failed` (banks tried and not got up
// on). -1 none.
int32_t dry_shore(const NavGraph& g,
                  const std::function<bool(ge::shooter::Vec3f, ge::shooter::Vec3f)>& clear,
                  ge::shooter::Vec3f at, std::span<const int32_t> failed = {});

// Whether the route `p` is on goes through slime opened for wading (`nav_wade`), here or within a
// few legs: walked through on his feet, not swum out of.
bool wades(const Pilot& p);

// The keys (and with no route the view) that take him out; true when it has them.
bool harm_out(Fighter& f, const BotView& s, int me, double t, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
