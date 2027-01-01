// A MAP'S STILL: the map drawn once from its intermission view, nobody in it: the hub's match cards
// (hub/still.hpp) and the picture behind a demo's scores (map_pictures.hpp).
//
// - **the camera** (`still_view`): the map's intermission spot as the game's rules pick it (Quake's
//   `info_intermission` by its `mangle`, Quake II's `info_player_intermission` by its `angles`; the
//   first one, so the still is the same every time), turned to the entity it names as its `target`
//   (a camera with no angles of its own, as many of Quake III Arena's), else the first deathmatch
//   spawn, else the player's start, at the eye's height over it, looking the way it faces. A spot
//   that shows nothing (Quake II's "biggun" keeps its own in an unlit closet) gives way to the
//   next;
// - **the picture** (`draw_map_still`, where the GPU is built): the window's own world draw in the
//   CLASSIC look with classic enhance off (`vid_classic 1`, `r_enhance 0`), no weapon in hand;
// - **`-mapstill <map> <file.png>`** (`map_still_main`): the game's program with no window writes
//   one and quits; `--beside=<process>` at the lowest priority.
//
// ge:summary A map drawn from its intermission view: the camera, the draw, the -mapstill program
// ge:keywords map-still still_view draw_map_still map_still_main mapstill intermission
// ge:keywords level-picture
// ge:keywords info_intermission info_player_intermission mangle camera-target classic-look
// ge:skill shooter render
// ge:test tests/shooters_edge_hub_cards_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "shooters_edge/client/content/files.hpp"

namespace ge::gpu {
struct Device;
}

namespace shooters_edge::client {

struct Args;
struct GameAdapter;

// In the map's own frame (units, z up; degrees, pitch down positive), and which entity gave it.
struct StillView {
  float origin[3] = {0, 0, 0};
  float pitch = 0, yaw = 0;
  std::string from;  // "info_intermission", "info_player_deathmatch", ... ("" none: the centre)
};
// The best first: one of each kind of spot the map has (the intermission spot, a deathmatch spawn,
// the player's start), then those turned the other ways, then over the first `kStillThings` items
// and weapons lying in it. Never empty.
inline constexpr int kStillThings = 8;
std::vector<StillView> still_views(const ge::bsp::Map& map);
StillView still_view(const ge::bsp::Map& map);  // the first of them

// How much of a picture can be made out: the share of its pixels, 0 to 1, whose strongest colour is
// 24 of 255 or more. Below `kStillBlack` it is as good as black, however even the dark.
double still_lit(std::span<const uint8_t> rgba);
inline constexpr double kStillBlack = 0.02;

// `bytes` (the file of `map`), drawn into `rgba` (width * height * 4). False with the reason.
bool draw_map_still(ge::gpu::Device& device, const SearchPath& files, const GameAdapter& adapter,
                    std::span<const uint8_t> bytes, const std::string& map, int width, int height,
                    std::vector<uint8_t>& rgba, std::string& error);

// `-mapstill`: 0, or 2 with the reason on the error log.
int map_still_main(const Args& args, const SearchPath& files);

}  // namespace shooters_edge::client
