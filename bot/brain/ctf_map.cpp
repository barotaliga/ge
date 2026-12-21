// Capture the flag's bases off a map (ctf_map.hpp).
//
// ge:summary Capture the flag's two bases read off a map's entities by their class names
// ge:keywords ctf capture-the-flag item_flag_team1 item_flag_team2 flag-base ctf_bases
// ge:skill bots
// ge:test tests/bot_ctf_test.cpp
#include "bot/brain/ctf_map.hpp"

#include <cstdio>
#include <string_view>

namespace ge::shooterbots {

namespace sh = ge::shooter;

bool ctf_bases(const ge::brush::Map& map, std::array<sh::Vec3f, 2>& out) {
  static constexpr std::string_view kBaseClass[2] = {"item_flag_team1", "item_flag_team2"};
  bool found[2] = {false, false};
  for (const ge::brush::Entity& e : map.entities)
    for (int side = 0; side < 2; side++) {
      if (found[side] || e.get("classname") != kBaseClass[side]) continue;
      sh::Vec3f p;
      if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &p.x, &p.y, &p.z) == 3) {
        out[static_cast<size_t>(side)] = p;
        found[side] = true;
      }
    }
  return found[0] && found[1];
}

}  // namespace ge::shooterbots
