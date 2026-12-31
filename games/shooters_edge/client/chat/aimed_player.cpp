// The player aimed at and the last attacker, worked out (aimed_player.hpp).
//
// ge:summary Who is aimed at by the view's line, and who a blow or a death line says hurt him
// ge:keywords aimed_player hurt_frame add_aimed_words attacker blow obituary
// ge:skill shooter console
// ge:test tests/shooters_edge_aimed_player_test.cpp
#include "shooters_edge/client/chat/aimed_player.hpp"

#include "shooters_edge/classic/target_words.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/team_point.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::client {

std::string aimed_player(const ge::console::Console& con, const TeamChat& chat) {
  if (!chat.scene) return {};
  PointScene scene = chat.scene();
  std::erase_if(scene.things, [](const PointThing& t) { return !t.player; });
  const ClearLine clear = chat.places != nullptr ? ClearLine(chat.places->clear_line) : ClearLine{};
  const Pointed at = point_at(con, scene, clear, item_flag("enemy") | item_flag("teammate"));
  return ge::classic::sayable_name(at.who);
}

void hurt_frame(TeamChat& chat, hud::Hud& hud, int64_t blows, ge::shooter::Vec3f from) {
  if (blows > chat.blows_seen && chat.scene) {
    float nearest = kBlowFromUnits * kBlowFromUnits;
    for (const PointThing& t : chat.scene().things) {
      if (!t.player) continue;
      const ge::shooter::Vec3f d =
          ge::shooter::Vec3f{t.origin.x, t.origin.y, t.origin.z + kBodyMiddle} - from;
      const float far = d.x * d.x + d.y * d.y + d.z * d.z;
      if (far >= nearest) continue;
      nearest = far;
      chat.attacker = ge::classic::sayable_name(t.name);
    }
  }
  chat.blows_seen = blows;  // a new map counts from the start again
  if (hud.killed_by.empty()) return;
  chat.attacker = ge::classic::sayable_name(hud.killed_by);
  hud.killed_by.clear();
}

void add_aimed_words(ge::console::Console& con, const TeamChat& chat,
                     ge::console::ConsoleView* view) {
  ge::classic::add_target_words(con,
                                {.aimed = [&con, &chat] { return aimed_player(con, chat); },
                                 .attacker = [&chat] { return chat.attacker; },
                                 .name = {},
                                 .aloud = true},
                                view);
}

}  // namespace shooters_edge::client
