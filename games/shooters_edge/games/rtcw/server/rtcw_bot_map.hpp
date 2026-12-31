// THE BOT MAP OF A MULTIPLAYER MATCH of Return to Castle Wolfenstein: built from the map's own file
// (gen3/botmap.hpp) as this game's bots need it, and the walls in it that come and go.
//
// - **Walls that may go** (what only dynamite opens, what a script or a lever moves, what a
//   script takes away or puts there) are neither walls nor nothing: the builder is told they are
//   doors, so the ground in them is cut apart from the ground round them. What the map's scripts
//   move to a marker is cut out there too, each place under a number of its own, so that the
//   opening a gate leaves is ground of its own. What a shot breaks (a pane, a crate) is left out: a
//   bot shoots its way through.
// - **While something stands there** the ground cut out is shut to routes, and a goal that has no
//   other way is no goal; as it goes or moves off, the way is open (gen3/bot_ground.hpp puts a
//   body there and counts what holds it shut). A door that opens by hand or by touch never shuts
//   any.
//
// The file built from is the map's with those blocks changed, so a bot map kept from before is
// taken only for the same map read the same way.
//
// ge:summary Return to Castle Wolfenstein's multiplayer bot maps: walls that go are doors to it,
// ge:summary and shut to routes while they stand
// ge:keywords rtcw match bots bot-map aas botmap wall gate func_explosive script_mover shut-area
// ge:keywords rtcw_bot_map_for rtcw_bot_walls_mind
// ge:skill bots shooter
// ge:test tests/rtcw_bot_map_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "core/side_work.hpp"
#include "gen3/bot_ground.hpp"
#include "gen3/botmap.hpp"
#include "shooter/body_boxes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"

namespace shooters_edge::server {

// The body a match's bot maps are built for (gen3/bot_settings.hpp).
inline constexpr ge::shooter::BodyBoxes kRtcwBotBody{"rtcw", 18, -24, 48, 24, -8, true};
ge::gen3::BotSettings rtcw_bot_settings();

// The map's blocks as the builder reads them: each wall that may go a door, and no harm in the
// barbs that go with it. `heights`: of the brush models, by number.
void rtcw_bot_map_blocks(std::vector<ge::bsp::Entity>& blocks, const std::vector<float>& heights);
// A map file's bytes with its blocks so, and what `scripts` move standing at each marker they move
// it to as well; as they were when they are no map's.
std::string rtcw_bot_map_file(std::string bytes, std::string_view scripts = {});
// The markers `scripts` send the mover `name` to.
std::vector<std::string> rtcw_bot_map_markers(std::string_view scripts, std::string_view name);

using RtcwReadFile = std::function<bool(const std::string& path, std::string& bytes)>;
// The bot map of map `name`, the game's files (the map and its two scripts) through `read`, bot
// maps kept under the folder `keep` (empty: none), as `ge::gen3::botmap_for` tells of it. Another
// game's map (`foreign`, rtcw_foreign_map.hpp) is built as it stands: its doors and movers the bot
// map's maker knows.
ge::gen3::BotMapFrom rtcw_bot_map_for(std::string_view name, const RtcwReadFile& read,
                                      const std::string& keep, ge::gen3::Aas& out,
                                      std::vector<std::string>& said, std::string& error,
                                      ge::core::SideJob* job = nullptr, bool foreign = false);
// The bot map of a map that is in no file.
bool rtcw_bot_map_build(ge::bsp::Map map, ge::gen3::Aas& out, std::string& error);

// How a place is let down on: from `at` or a little above it when that is in the ground, to where a
// body stands within a storey below. Area 0: nowhere.
ge::gen3::BotPlaceAsk rtcw_bot_place_ask();
ge::gen3::BotPlace rtcw_bot_ground(const ge::gen3::Aas& aas, sh::Vec3f at);

// What holds ground shut on a new bot map: so far the areas that touch places a map apart, since a
// way through one leads nowhere.
void rtcw_bot_shut_begin(RtcwMatchBots& bots);
// Opens what walls and failed ways hold shut, and forgets both.
void rtcw_bot_shut_end(RtcwMatchBots& bots);
// The walls that may go on the level just started, and the ground the bot map cut out for them.
void rtcw_bot_walls_find(const RtcwGameRules& r, RtcwMatchBots& bots);
// Shuts the ground something stands on and opens the rest, when a wall went, came or moved since it
// was last asked. True: some ground was shut or opened.
bool rtcw_bot_walls_mind(const RtcwGameRules& r, RtcwMatchBots& bots);
// The nearest way past the wall that the bot of `slot` stands beside at `from`, where the wall has
// moved half out of its place: the bot map only knows its ground as a whole.
std::optional<ge::gen3::BotBeside> rtcw_bot_gap(const RtcwGameRules& r, const RtcwMatchBots& bots,
                                                int32_t slot, sh::Vec3f from);

}  // namespace shooters_edge::server
