// A level to serve, out of the game's files (rtcw_serve_level.hpp).
//
// ge:summary Return to Castle Wolfenstein's served level: the map and its rules' files read
// ge:keywords rtcw serve level map-file scripts bot-maps rules-files
// ge:skill net shooter bsp
// ge:test tests/rtcw_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_serve_level.hpp"

#include <cstdint>
#include <vector>

#include "bsp/cells.hpp"
#include "bsp/read.hpp"
#include "bsp/rule_bits.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_foreign_map.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"

namespace shooters_edge::net {

namespace content = ge::classic::content;
namespace br = ge::bsp;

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
  if (!ge::bsp::read_bsp(bytes, &level->map, &fault)) {
    why = "The map \"" + name + "\" does not read: " + fault + ".";
    return nullptr;
  }
  level->name = name;
  level->tracer = std::make_unique<ge::bsp::BrushTracer>(level->map);
  return level;
}

std::unique_ptr<RtcwServeLevel> rtcw_read_foreign_level(std::span<const uint8_t> bytes,
                                                        const std::string& name, std::string& why) {
  auto level = std::make_unique<RtcwServeLevel>();
  br::Map& map = level->map;
  server::RtcwForeignLevel rewritten;
  std::string fault;
  bool reads = br::read_bsp(bytes, &map, &fault);
  if (reads) {
    const std::string_view game = map.family == br::Family::v46   ? "q3"
                                  : map.family == br::Family::v38 ? "q2"
                                                                  : "q1";
    if (map.brushes.empty()) br::cells_as_brushes(map);
    br::rule_bits(map, br::Family::v46);
    // Quake II's areas are joined by things its own game opens: here all of a map is one.
    if (game != "q3")
      for (br::Leaf& leaf : map.leaves) leaf.area = 0;
    reads = server::rtcw_foreign_level(map, game, name, rewritten, fault) &&
            br::parse_entities(rewritten.entities, &map.entities, &fault);
  }
  if (!reads) {
    why = "The map \"" + name + "\" cannot be played here: " + fault + ".";
    return nullptr;
  }
  map.entity_text = std::move(rewritten.entities);
  level->name = name;
  level->foreign = true;
  level->script = std::move(rewritten.script);
  level->tracer = std::make_unique<br::BrushTracer>(map, br::TraceRules::q3);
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

void rtcw_match_files(const content::SearchPath& files, const RtcwServeLevel& level,
                      int32_t game_type, server::RtcwRulesSettings& rules) {
  rtcw_match_files(files, level.name, game_type, rules);
  rules.foreign = level.foreign;
  if (level.foreign) rules.entity_script = level.script;
}

}  // namespace shooters_edge::net
