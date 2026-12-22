// OUT OF THE HALL A WALL COMES DOWN (campaigns): a train that kills who it blocks, on its way
// along the floor he stands on, is left for the nearest place beside its course. The step clear of
// `mover_dodge.hpp` is not enough where the wall fills the hall from side to side: e1m6's was
// walked before, to and fro, until it had him at the far end.
//
// ge:summary The nearest place beside the course of a wall that comes down his hall
// ge:keywords way_refuge refuge crusher train moving-wall hall e1m6 campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_refuge_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

// The node to go to from `me`'s place, -1 with nothing deadly due within kRefuge_s. `cost` (s, from
// where he is; ge::ai::kUnreached for no way) and `prev` (the node before, -1 at his own) are his
// way search's: the place is one he gets to by a way that does not lead through the wall.
int32_t way_refuge(const NavGraph& g, const BotView& s, int me,
                   const std::function<double(int32_t)>& cost,
                   const std::function<int32_t(int32_t)>& prev);

// The links that lead into such a wall or past it now, added to `shut` with the node each leaves
// from in `from`: a plan made while it moves goes for nothing behind it.
void way_wall_links(const NavGraph& g, const BotView& s, std::vector<int32_t>& shut,
                    std::vector<int32_t>& from);

}  // namespace ge::shooterbots
