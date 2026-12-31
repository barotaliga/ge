// EACH GAME'S OWN LOOK ON THE HUB'S PAGES (docs/hub.md § A look per game): one row of data a game
// (`kHubLooks`), and the one reader (`hub_skin`) that turns a row into what the engine's pages wear
// (engine/hub/skin.hpp). A new game adds a row; no game borrows another's.
//
// A PICTURE IS NAMED as the game's own code names it, and read out of its packs, never enhanced:
// - `gfx.wad:backtile`: a picture inside a wad, in the palette `gfx/palette.lmp`;
// - `gfx/conback.lmp`: a picture file of its own, in the same palette;
// - anything else: a picture file as the game opens one (classic/content/open.hpp's
//   `open_picture`: .tga, .jpg, .png, or .pcx in its own palette).
// THE LETTERS are the sheet the game's board is written in on the match cards (cards.hpp's
// `hub_card_look`: the sheet its menus are written in, else the row's `letters`), made
// `letters_gain` times as bright: a sheet drawn for a CRT's black console reads dim on a page.
//
// Colours are chosen by eye from the game's own console and menus; the rest is the packs'. A look
// with no letters in the packs is none (the plain pages); a picture they lack is left out.
//
// ge:summary Each classic game's own look on the hub: its row of pictures and colours, one reader
// ge:keywords hub skin look per-game hub_skin hub_look console-background banner tile
// ge:keywords letters charset conback backtile bigchars page-colours
// ge:skill net classic
// ge:test tests/shooters_edge_hub_looks_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "hub/skin.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/hud/hub_board.hpp"

namespace shooters_edge::hub {

struct HubLook {
  std::string_view game = {};     // the content row's id
  std::string_view name = {};     // as its players say it, on its tab
  std::string_view letters = {};  // its glyph sheet, for a game whose menu is not written in one
  std::string_view banner = {};   // the console's picture
  std::string_view banner_over = {};  // a second one the console adds its light from; "" none
  std::string_view tile = {};         // behind the page
  // A folder beside the game's own with what one of its modes adds (maps, a scoreboard's
  // pictures): read for what the game's own packs lack; "" none.
  std::string_view mode_folder = {};
  float pictures_gain = 1;  // how bright both are drawn, as the console draws its own
  float letters_gain = 1;
  uint32_t ground = 0, panel = 0, ink = 0, dim = 0, line = 0, accent = 0;  // 0xRRGGBB
  bool letters_shape = false;  // the sheet is only a shape: drawn in the page's ink
  uint8_t letters_close = 0;   // how much each letter closes up on the last, hundredths of a cell
  bool banner_tiles = false;   // the banner is a texture that repeats, not one picture
  bool smooth = false;         // its pictures are filtered; false: crisp texels
};

inline constexpr HubLook kHubLooks[] = {
    {.game = "q1",
     .name = "Quake",
     .banner = "gfx/conback.lmp",
     .tile = "gfx.wad:backtile",
     .mode_folder = "qw",
     .letters_gain = 1.45f,
     .ground = 0x1b120b,
     .panel = 0x140d08,
     .ink = 0xd9c7a8,
     .dim = 0x9a8262,
     .line = 0x4e3620,
     .accent = 0x7a2f0e},
    {.game = "q2",
     .name = "Quake II",
     .banner = "pics/conback.pcx",
     .tile = "pics/backtile.pcx",
     .mode_folder = "ctf",
     .ground = 0x101210,
     .panel = 0x0b0d0b,
     .ink = 0xcfd6cf,
     .dim = 0x8a948a,
     .line = 0x3c443c,
     .accent = 0x2f6a17},
    {.game = "q3",
     .name = "Quake III",
     .letters = "gfx/2d/bigchars.tga",
     .banner = "gfx/misc/console01.tga",
     .banner_over = "gfx/misc/console02.tga",
     .tile = "gfx/misc/console01.tga",
     .ground = 0x0c0304,
     .panel = 0x140506,
     .ink = 0xf0e4e0,
     .dim = 0xa9837d,
     .line = 0x5a1414,
     .accent = 0xc81e14,
     .letters_shape = true,
     .letters_close = 22,
     .banner_tiles = true,
     .smooth = true},
    {.game = "rtcw",
     .name = "Wolfenstein",
     .letters = "gfx/2d/bigchars.tga",
     .banner = "ui_mp/assets/smoke-16bit.jpg",
     .tile = "ui_mp/assets/smoke-16bit.jpg",
     .pictures_gain = 0.3f,
     .ground = 0x0b0e0a,
     .panel = 0x10140e,
     .ink = 0xe6e2d0,
     .dim = 0x9ba189,
     .line = 0x4a5638,
     .accent = 0x9c1c12,
     .letters_shape = true,
     .letters_close = 22,
     .banner_tiles = true,
     .smooth = true},
};

// The row of `game`; null when it has none.
const HubLook* hub_look(std::string_view game);

// The picture `name` (above) out of `files`; false when they lack it or it does not read.
bool hub_picture(const client::SearchPath& files, std::string_view name, ge::hub::CardPicture& out);

// `game`'s look from its packs under `content`. False with the reason: no row, no packs, no
// letters in them.
bool hub_skin(std::string_view content, std::string_view game, ge::hub::GameSkin& out,
              std::string& error);

// `skin`'s pictures (its board's and its banner) as the game's enhanced cache `dir` has them
// (classic/enhance/cached.hpp); one it lacks, or has of another size, stays.
void fine_pictures(const client::SearchPath& files, std::string_view game,
                   const std::filesystem::path& dir, ge::hub::GameSkin& skin);

// `game`'s scoreboard (client/hud/hub_board.hpp); null for a game with none.
const client::HubBoard* board_of(std::string_view game);

// `game`'s scoreboard for `s` (client/hud/hub_board.hpp), with what `hub_skin` read of its packs.
// False before that, or for a game with no board: the hub's plain rows.
bool hub_board(std::string_view game, const ge::net::Status& s, ge::hub::BoardSheet& out);

}  // namespace shooters_edge::hub
