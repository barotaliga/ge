// A level to serve, out of the game's files (rtcw_serve_level.hpp).
//
// ge:summary Return to Castle Wolfenstein's served level: the map and its rules' files read
// ge:keywords rtcw serve level map-file scripts bot-maps rules-files
// ge:skill net shooter brush
// ge:test tests/rtcw_dedicated_test.cpp
#include "shooters_edge/rtcw/net/rtcw_serve_level.hpp"

#include <cstdint>
#include <vector>

#include "brush/read.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_script.hpp"

namespace shooters_edge::net {

namespace content = ge::classic::content;

namespace {

template <class Bytes>
Bytes whole(const content::SearchPath& files, const std::string& path) {
  std::vector<uint8_t> store;
  const auto bytes = content::find_file(files, path, store);
  return {bytes.begin(), bytes.end()};
}

bool read_text(void* ctx, const std::string& path, std::string& text) {
  text = whole<std::string>(*static_cast<const content::SearchPath*>(ctx), path);
  return !text.empty();
}

server::RtcwAnimFiles figures(const content::SearchPath& files) {
  return {const_cast<content::SearchPath*>(&files), read_text};
}

}  // namespace

std::unique_ptr<RtcwServeLevel> rtcw_read_serve_level(const content::SearchPath& files,
                                                      const std::string& name, std::string& why) {
  std::vector<uint8_t> bytes;
  if (!name.empty() && name.find_first_of("/\\.") == std::string::npos)
    bytes = whole<std::vector<uint8_t>>(files, "maps/" + name + ".bsp");
  if (bytes.empty()) {
    why = "There is no map \"" + name + "\" in the game's packs.";
    return nullptr;
  }
  auto level = std::make_unique<RtcwServeLevel>();
  std::string fault;
  if (!ge::brush::read_bsp(bytes, &level->map, &fault)) {
    why = "The map \"" + name + "\" does not read: " + fault + ".";
    return nullptr;
  }
  level->name = name;
  level->tracer = std::make_unique<ge::brush::BrushTracer>(level->map);
  return level;
}

void rtcw_campaign_files(const content::SearchPath& files, const std::string& name,
                         server::RtcwRulesSettings& rules) {
  const std::string map = "maps/" + name;
  rules.map_name = name;
  rules.entity_script = whole<std::string>(files, map + ".script");
  rules.cast_script = whole<std::string>(files, map + ".ai");
  rules.bot_small = whole<std::vector<uint8_t>>(files, map + "_b0.aas");
  rules.bot_large = whole<std::vector<uint8_t>>(files, map + "_b1.aas");
  rules.route_small = whole<std::vector<uint8_t>>(files, map + "_b0.rcd");
  rules.route_large = whole<std::vector<uint8_t>>(files, map + "_b1.rcd");
  rules.anims = figures(files);
}

void rtcw_match_files(const content::SearchPath& files, const std::string& name, int32_t game_type,
                      server::RtcwRulesSettings& rules) {
  rules.map_name = name;
  rules.game_type = game_type;
  rules.entity_script = whole<std::string>(files, server::rtcw_match_script_file(name, game_type));
  rules.anims = figures(files);
}

}  // namespace shooters_edge::net
