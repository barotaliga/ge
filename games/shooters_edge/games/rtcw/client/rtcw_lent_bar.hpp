// THIS GAME'S STATUS BAR UNDER ANOTHER GAME'S RULES (`cr_items rtcw`): what the bars of the played
// game would show (hud/status.hpp) as a player of this game's, so that its own HUD is drawn over
// him: his health and armour, the weapon in his hands with its one count of rounds, the weapons
// down the right edge as he changes, and what he picked up by the name it has here.
//
//   RtcwLentBar bar;                                  // kept with the window
//   bar.step(status, held, centre, t);                // t: s, the window's clock
//   in.player = &bar.player, in.memory = &bar.memory, in.worn = &bar.worn, in.time = bar.time;
//
// - **Weapons** by their models in the hand: those the rules tell by number (`Status::lent`), else
//   those in the played game's slots (`held`, the knife's slot first).
// - **No clip and no stamina**: the played game has neither, so one count stands where the clip's
//   does and no breath is shown (`RtcwHudInput::tires`).
// - **What this HUD has no place for** (keys, runes, powers with their seconds, a match's frags)
//   stands down the right edge in the played game's own pictures (`rtcw_lent_extras`).
//
// ge:summary Another game's player who holds this game's things, told to this game's own HUD
// ge:keywords rtcw classic-remix cr_items lent-bar rtcwlentbar rtcw_lent_extras remix-hud
// ge:keywords status-bar keys runes frags
// ge:skill ui classic
// ge:test tests/rtcw_lent_bar_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "gen3/picture_book.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::client {

// The weapon whose model in the hand is `model`, however the packs hold it; 0 none.
int32_t rtcw_lent_weapon(std::string_view model);
// The name of the thing lying on the floor as `model`; "" none.
std::string_view rtcw_lent_name(std::string_view model);
// How that thing lies there: a weapon half as large again, hung on its stand's tag where the packs
// hold that model, else on its side unless its own model was made for the floor.
struct RtcwLentLying {
  std::string stand;         // the stand's model, never seen itself; "" none
  float size = 1, roll = 0;  // degrees
};
RtcwLentLying rtcw_lent_lying(std::string_view model);

class RtcwLentBar {
 public:
  void step(const hud::Status& st, std::span<const std::string_view> held, std::string_view centre,
            double t);

  ge::classic::RtcwPlayerState player;
  hud::RtcwHudMemory memory;
  hud::RtcwHudWorn worn;
  int32_t time = 0;  // ms, the clock of the two above

 private:
  double picked_ = 0;
  bool begun_ = false;
};

// The played game's own pictures of them, from its packs.
hud::HudArt rtcw_beside_pictures(const ge::classic::content::SearchPath& files);

// The played game's own things beside the bar, their pictures put into `book` as they are needed.
// `match`: its frags too.
void rtcw_lent_extras(const hud::Status& st, const hud::HudArt& pictures, bool match,
                      ge::gen3::PictureBook& book, hud::RtcwHudOps& ops);

}  // namespace shooters_edge::client
