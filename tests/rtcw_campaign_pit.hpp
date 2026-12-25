// A monster on an open floor before the player, its enemy, for the tests of its own moves.
//
// ge:summary Test fixture: a campaign monster with a figure's clips stood before the player
// ge:keywords rtcw fixture monster pit own-move strike campaign-frame
// ge:skill shooter testing
#pragma once

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/space.hpp"
#include "rtcw_campaign_rooms.hpp"
#include "rtcw_test_figure.hpp"

namespace rtcw_pit {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using F = sv::RtcwCastFunc;
using rtcw_crowd::Crowd;

inline std::vector<sv::RtcwSpawnPairs> one(const char* kind) {
  return {{{"classname", "worldspawn"}},
          {{"classname", kind}, {"origin", "0 0 0"}, {"ainame", "beast"}},
          {{"classname", "info_player_start"}, {"origin", "300 0 0"}}};
}

// A monster of `kind` at the middle wearing `figure`, facing the player `away` from it, who does
// not look at it.
struct Pit : Crowd {
  Pit(const char* kind, const char* figure, float away, std::string_view guests = {})
      : Crowd(one(kind), "", {away, 0, 0}, rtcw_crowd::open_level(), rtcw_figure::files(), "",
              guests) {
    sv::rtcw_anims_wear(game.anims, 1, figure);
    for (sv::RtcwBotWorld& w : c.worlds) {
      w.aas = std::make_unique<ge::gen3::Aas>(rtcw_rooms::rooms());
      w.lib =
          std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*w.aas, ge::gen3::bot_settings()));
    }
    game.ents[0].r.contents = gc::kRtcwBody;
    stand(away);
    place(1, {0, 0, 0});  // it spawns 9 up
    game.clients[0].view_angles[1] = 90;
    game.clients[0].weapon = gc::kRtcwWeaponMp40;
    c.strikes.clear();
    game.anims.sounds.clear();
  }
  void stand(float away) {
    place(0, {away, 0, 0});
    ge::gen3::space_link(*space, game.ents[0]);
  }
  F func() const { return c.thinks[1].func; }
  gc::RtcwPlayerState& body() { return game.clients[1]; }
  const gc::RtcwCommand& command() const { return c.cast_commands[1]; }

  void step() {
    run(50);
    body().view_angles[0] = c.drives[1].view.x;
    body().view_angles[1] = c.drives[1].view.y;
    body().weapon = c.arms[1].weapon;
    for (int32_t* t : {&body().legs_timer, &body().torso_timer}) *t = std::max(*t - 50, 0);
  }
  bool step_until(F f, int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end && func() != f;) step();
    return func() == f;
  }
  // When each blow of its next move fell, from the move's start.
  std::vector<int32_t> blows(int32_t ms) {
    std::vector<int32_t> at;
    const int32_t began = game.level_time;
    size_t known = c.strikes.size();
    while (game.level_time < began + ms) {
      step();
      for (; known < c.strikes.size(); ++known) at.push_back(game.level_time - began);
    }
    return at;
  }
  bool heard(gc::RtcwCastCharacter who, gc::RtcwCastSound sound) const {
    const auto name = gc::rtcw_cast_row(who).sounds[static_cast<size_t>(sound)];
    return std::any_of(game.anims.sounds.begin(), game.anims.sounds.end(),
                       [&](const sv::RtcwAnimSound& s) { return s.sound == name; });
  }
  std::string now() const {
    return std::to_string(static_cast<int>(func())) + " with " + std::to_string(c.arms[1].weapon);
  }
};

}  // namespace rtcw_pit
