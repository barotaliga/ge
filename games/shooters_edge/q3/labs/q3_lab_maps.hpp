// THE QUAKE III ARENA LABS' MAPS: the map a match is played on (the recorded matches' hall, or a
// map of the player's own pack by `--pack` and `--map`) and the map drawn from above, its floors
// shaded by height, for paths and deaths to be drawn over; a seat's colour on it.
//
// ge:summary Quake III Arena labs' maps: the hall or a pack's map, the plan view, seat colours
// ge:keywords lab q3 hall-folder plan-view match-map pk3 real-map seat-colours
// ge:keywords floors-from-above pack_reader
// ge:skill labs shooter
// ge:test tests/shooters_edge_q3_server_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::labs {

namespace gl = ge::lab;
namespace sv = shooters_edge::server;

// A whole file's bytes appended to `out`; false when it does not open.
bool read_whole(const std::string& path, std::vector<uint8_t>& out);

// The files of the pack at `path` as the rules read theirs (the bots' list): false for a file it
// does not hold, or a pack that does not read. The pack is read once, at the first file asked for.
std::function<bool(std::string_view, std::string&)> pack_reader(const std::string& path);
// The game's files as its search path layers them: the packs of `files` (a comma apart, the last
// named winning, as later packs override earlier ones), then `pack` under them all.
std::function<bool(std::string_view, std::string&)> packs_reader(const std::string& pack,
                                                                 std::string_view files);

// The map the lab's match is played on: `--pack` (a pack of the game's) and `--map` (a map in it),
// or the recorded matches' hall without `--pack`. False with the lab failed when it does not read.
bool match_map(gl::Lab& lab, sv::MapSpec& spec);

// The recorded matches' hall as a game folder of its own under the system's temporary folder
// (`<tag>-<stamp>/baseq3/maps/hall.bsp`, and `roster` as its `scripts/bots.txt`), for a lab that
// opens a dedicated server on a folder. A new folder each run: the smoke runs a lab twice, side by
// side. False with the lab failed when it is not written; the caller removes `root` when done.
bool hall_folder(gl::Lab& lab, std::string_view tag, std::string_view roster,
                 std::filesystem::path& root);

// The map from above: its floors shaded by height, drops and walls' feet darker; `px` and `py`
// put a map point on it.
struct Plan {
  gl::Picture picture;
  double lo[2] = {}, hi[2] = {}, scale = 1;
  int pad = 24;
  double px(double x) const { return pad + (x - lo[0]) * scale; }
  double py(double y) const { return pad + (hi[1] - y) * scale; }
};
Plan plan_of(const ge::brush::Map& map);

// A seat's colour on a plan or a chart, by its number (eight, then again).
inline constexpr gl::Rgba kSeatColours[8] = {
    {240, 96, 80, 255},   {80, 160, 250, 255}, {250, 200, 60, 255}, {120, 220, 130, 255},
    {220, 120, 240, 255}, {90, 220, 220, 255}, {250, 150, 60, 255}, {200, 200, 200, 255}};

}  // namespace shooters_edge::labs
