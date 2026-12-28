// A game's pictures opened by name (picture_opener.hpp).
//
// ge:summary A classic game's 2D pictures opened by name, enhanced copies in the packs' place
// ge:keywords classic picture_opener cached_picture enhanced
// ge:skill classic classicenhance
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#include "shooters_edge/classic/picture_opener.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/thing_picture.hpp"

namespace ge::classic {

namespace {

// "gfx/2d/bigchars.tga" -> "gfx/2d/bigchars", the name the cache keeps a picture under.
std::string_view without_ending(std::string_view name) {
  const size_t dot = name.rfind('.');
  return dot != std::string_view::npos && name.find('/', dot) == std::string_view::npos
             ? name.substr(0, dot)
             : name;
}

}  // namespace

gen3::OpenPicture picture_opener(const content::SearchPath& files, std::filesystem::path cache) {
  return [&files, cache = std::move(cache)](const std::string& name) -> std::optional<ui::Image> {
    // Another game's thing worn (classic remix): its own game's picture.
    if (thing_picture_name(name)) return thing_picture(files, name);
    bool own = false;  // the player's: the cache holds the game's
    std::optional<assets::Image> file = content::open_picture(files, name, nullptr, nullptr, &own);
    if (!file) return std::nullopt;
    assets::Image big;
    if (!cache.empty() && !own &&
        cached_picture(cache, without_ending(name), file->width, file->height, &big) > 0)
      *file = std::move(big);
    ui::Image out;
    out.width = file->width;
    out.height = file->height;
    out.rgba = std::move(file->rgba);
    return out;
  };
}

std::function<uint32_t(std::string_view name, int w, int h, ui::Image* out)> picture_upgrade(
    std::filesystem::path cache) {
  return [cache = std::move(cache)](std::string_view name, int w, int h, ui::Image* out) {
    if (cache.empty() || w <= 0 || h <= 0) return uint32_t{0};
    assets::Image big;
    const uint32_t scale =
        cached_picture(cache, name, static_cast<uint32_t>(w), static_cast<uint32_t>(h), &big);
    if (scale == 0) return scale;
    out->width = big.width;
    out->height = big.height;
    out->rgba = std::move(big.rgba);
    return scale;
  };
}

std::function<uint32_t(std::string_view name, int w, int h, ui::Image* out)> picture_upgrade(
    const content::SearchPath& files, std::filesystem::path cache) {
  return [&files, copies = picture_upgrade(std::move(cache))](std::string_view name, int w, int h,
                                                              ui::Image* out) {
    assets::Image mine;
    const uint32_t scale = content::own_larger(files, name, w, h, &mine);
    if (scale == 0) return copies(name, w, h, out);
    out->width = mine.width;
    out->height = mine.height;
    out->rgba = std::move(mine.rgba);
    return scale;
  };
}

}  // namespace ge::classic
