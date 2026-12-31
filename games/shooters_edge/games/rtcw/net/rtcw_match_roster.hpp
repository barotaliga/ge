// THE BOTS OF A MATCH THIS SERVER HOLDS: asked for by name on its console, or let in and out by
// themselves so that the match always has a number of players.
//
// - **By name**: `addbot <name> [skill 1-4] [axis|allies] [class]`. What is not said is chosen: the
//   server's usual skill, the side with fewer players, the class the side has fewest of.
// - **By number** (the setting `bot_minplayers`): while fewer play, a bot comes in every
//   half second; when a person makes one too many, a bot goes, from the fuller side.
// - **The person at this machine never finds the seats full of bots**: one goes for them.
// - **The bot map** is the one the packs or an earlier match hold, else it is built from the map,
//   which takes a while. That is done aside: the match goes on, the bots stand where they came in,
//   and they set off once it is there. An offline run waits for it, so it repeats.
//
// ge:summary A served match's bots: added by name, kept at a number, given their map once built
// ge:keywords rtcw match bots addbot bot_minplayers bot-names bot-map kick-bot roster
// ge:keywords rtcw_roster_add rtcw_roster_frame
// ge:skill net bots
// ge:test tests/rtcw_match_dedicated_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/side_work.hpp"
#include "gen3/aas.hpp"
#include "gen3/bot_server.hpp"
#include "gen3/botmap.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace shooters_edge::net {

struct RtcwBotMapMade {
  std::unique_ptr<ge::gen3::Aas> aas;  // null: none could be made, `said` tells why
  std::vector<std::string> said;
};

// A bot map being made on a thread of its own; let go of, it is given up.
struct RtcwBotMapBuild {
  std::shared_ptr<ge::core::SideJob> job = std::make_shared<ge::core::SideJob>();
  std::future<RtcwBotMapMade> made;

  RtcwBotMapBuild() = default;
  RtcwBotMapBuild(const RtcwBotMapBuild&) = delete;
  RtcwBotMapBuild& operator=(const RtcwBotMapBuild&) = delete;
  ~RtcwBotMapBuild() { job->give_up(); }
};

struct RtcwRoster {
  const ge::classic::content::SearchPath* files = nullptr;
  // The file of a map the packs lack, out of another game's; empty: there is no other game.
  std::function<bool(const std::string& map, std::vector<uint8_t>& bytes)> other;
  std::string keep;                 // the folder built bot maps are kept in
  bool waits = false;               // a bot map is waited for (an offline run)
  ge::gen3::BotServerSettings set;  // whether bots may play, and how many players it is kept at
  int32_t skill = 2;                // a bot's when none is said, 1 to 4

  std::string map;                          // the level played
  bool asked = false;                       // its bot map has been asked for
  std::unique_ptr<RtcwBotMapBuild> coming;  // that one, while it is made
  int32_t looks_ms = 0;                     // the level ms the number of players is looked at
};

// A level was started: its bots, those who came along too, are given its bot map.
void rtcw_roster_level(RtcwRoster& roster, RtcwMpServe& serve, const std::string& map,
                       std::vector<std::string>& said);
// Each pass: a bot map that is ready handed over, and the number of players looked after.
void rtcw_roster_frame(RtcwRoster& roster, RtcwMpServe& serve, std::vector<std::string>& said);
// `addbot`'s words; what is wrong with them, or who came in, goes to `said`.
void rtcw_roster_add(RtcwRoster& roster, RtcwMpServe& serve, const std::vector<std::string>& words,
                     std::vector<std::string>& said);
// `count` bots with names of the server's choosing.
void rtcw_roster_fill(RtcwRoster& roster, RtcwMpServe& serve, int count,
                      std::vector<std::string>& said);
}  // namespace shooters_edge::net
