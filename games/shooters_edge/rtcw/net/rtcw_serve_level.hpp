// A LEVEL TO SERVE, OUT OF THE GAME'S FILES: its map read once into what a served match is started
// on (rtcw_serve.hpp: the entity text, the collision, the visibility), and the files beside the map
// its rules are played by, put into their settings. The level owns the map and what traces it, so
// it outlives the match served on it.
//
// ge:summary A served Return to Castle Wolfenstein level read from the packs: map, scripts,
// ge:summary bot maps and figures its rules are played by
// ge:keywords rtcw serve level map-file scripts bot-maps route-cache rules-files
// ge:keywords rtcw_read_serve_level rtcw_campaign_files rtcw_match_files
// ge:skill net shooter brush
// ge:test tests/rtcw_dedicated_test.cpp
#pragma once

#include <memory>
#include <string>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::net {

struct RtcwServeLevel {
  std::string name;
  ge::brush::Map map;
  std::unique_ptr<ge::brush::BrushTracer> tracer;
};

// The map `name` out of `files`; null with why, in a player's words.
std::unique_ptr<RtcwServeLevel> rtcw_read_serve_level(const ge::classic::content::SearchPath& files,
                                                      const std::string& name, std::string& why);

// The files the campaign's map `name` is played by, into its rules' settings: its scripts, its bot
// maps with their route caches, and `files` (which must outlive the rules) for the figures.
void rtcw_campaign_files(const ge::classic::content::SearchPath& files, const std::string& name,
                         server::RtcwRulesSettings& rules);
// The files a match of `game_type` on the map `name` is played by: the map's script, and `files`
// (which must outlive the rules) for the figures.
void rtcw_match_files(const ge::classic::content::SearchPath& files, const std::string& name,
                      int32_t game_type, server::RtcwRulesSettings& rules);

}  // namespace shooters_edge::net
