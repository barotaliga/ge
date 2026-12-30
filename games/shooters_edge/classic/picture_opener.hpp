// A GAME'S PICTURES OPENED BY NAME for its HUD and menus: the picture file its search path holds
// (content/open.hpp's `open_picture`), or classic-enhance's copy in its place when a cache is named
// and holds one. A copy is a whole multiple of the pack's size, so every cut of it given as a share
// of the picture draws where the pack's would.
//
// ge:summary A classic game's 2D pictures opened by name, enhanced copies in the packs' place
// ge:keywords classic picture_opener openpicture hud-art menu-art cached_picture enhanced cache
// ge:keywords named-pictures picture_upgrade menu-letters console-letters scr_upscale r_quality
// ge:skill classic classicenhance
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string_view>

#include "gen3/screen_parts.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic {

// `files` must outlive the opener; an empty `cache` leaves the packs' own.
gen3::OpenPicture picture_opener(const content::SearchPath& files, std::filesystem::path cache);

// The copies alone, for art that cuts the pack's own picture first (a menu's letters): the copy of
// `name` (no ending) made for a picture of `w` x `h` into `out` and how many times larger it is, or
// 0 with `out` untouched. An empty `cache` has none.
std::function<uint32_t(std::string_view name, int w, int h, ui::Image* out)> picture_upgrade(
    std::filesystem::path cache);
// The same, a player's own picture of `name` first (content::own_larger), whatever the cache holds:
// a copy of the game's never lies over his. `files` must outlive it.
std::function<uint32_t(std::string_view name, int w, int h, ui::Image* out)> picture_upgrade(
    const content::SearchPath& files, std::filesystem::path cache);

}  // namespace ge::classic
