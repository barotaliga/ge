// THE PLACE A MATCH IS ABOUT, SAID TO WHO STANDS IN IT. A multiplayer map marks the ground round
// each of its objectives with a brush nobody sees; the server sends each as an entity with the
// number of its name. A living player whose box touches one, or anyone watching, reads "You are
// near ..." for as long as they stay.
//
// The brushes are taken off the map as it is read (`rtcw_map_grounds`), so the playback needs no
// map of its own. The ones the server tells of become the shooter's marked areas
// (shooter/places.hpp), asked with the player's box.
//
// ge:summary Which objective's ground a multiplayer player stands in, off the map's unseen brushes
// ge:keywords rtcw objective-ground near-objective trigger-touch you-are-near match-hud
// ge:skill shooter
// ge:test tests/rtcw_grounds_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "shooter/places.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

inline constexpr int32_t kRtcwTypeGround = 13;    // multiplayer's own entity type
inline constexpr int32_t kRtcwTextGrounds = 848;  // the first ground's name, sixteen at most
inline constexpr int32_t kRtcwMostGrounds = 16;

struct RtcwGroundBrush {
  int32_t model = 0;          // the map's part it belongs to
  ge::shooter::LocArea area;  // without a name: the server's texts have it
};

// The brushes of every `trigger_objective_info` of the map. The entity tells them, not what the
// brushes are made of: the game's own maps have them as solid as a wall.
std::vector<RtcwGroundBrush> rtcw_map_grounds(const ge::bsp::Map& map);

// The grounds a server tells of, by their names.
class RtcwGroundsTold {
 public:
  // Takes on what a snapshot's `entities` and the server's `texts` say. Allocates only when that
  // differs from the last time.
  void take(std::span<const RtcwGroundBrush> brushes,
            std::span<const ge::classic::RtcwEntityState> entities,
            std::span<const std::string> texts);
  // The one the player reads about, `in` it; else not `in`. The name lasts until the next `take`.
  ge::shooter::PlaceHere near(const ge::classic::RtcwPlayerState& ps) const;

 private:
  ge::shooter::Locs locs_;
  std::vector<int32_t> of_;  // each area's brush
};

}  // namespace shooters_edge::client
