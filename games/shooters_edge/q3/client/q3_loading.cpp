// Quake III Arena's loading picture: put together once a level, drawn over the whole screen.
// ge:summary Quake III Arena's loading screen: the level's picture under its detail grain
// ge:keywords q3 loading levelshot detail-grain draw_q3_loading q3_loading_compose
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_loading_test.cpp
#include "shooters_edge/q3/client/q3_loading.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace shooters_edge::client {

namespace {

// The colour at (u, v) in pixels of `img` (pixel centres at whole numbers plus a half), each
// channel the four nearest pixels' blend; `wrap` repeats the picture, else its edge holds.
std::array<float, 3> blend_at(const ge::ui::Image& img, float u, float v, bool wrap) {
  const float fx = u - 0.5f, fy = v - 0.5f;
  const int x0 = static_cast<int>(fx < 0 ? fx - 1 : fx),
            y0 = static_cast<int>(fy < 0 ? fy - 1 : fy);
  const float ax = fx - static_cast<float>(x0), ay = fy - static_cast<float>(y0);
  const auto column = [&](int x) {
    return wrap ? ((x % img.width) + img.width) % img.width : std::clamp(x, 0, img.width - 1);
  };
  const auto row = [&](int y) {
    return wrap ? ((y % img.height) + img.height) % img.height : std::clamp(y, 0, img.height - 1);
  };
  const auto at = [&](int x, int y, int c) {
    const size_t i = (static_cast<size_t>(row(y)) * static_cast<size_t>(img.width) +
                      static_cast<size_t>(column(x))) *
                         4 +
                     static_cast<size_t>(c);
    return static_cast<float>(img.rgba[i]);
  };
  std::array<float, 3> out{};
  for (int c = 0; c < 3; ++c) {
    const float top = at(x0, y0, c) * (1 - ax) + at(x0 + 1, y0, c) * ax;
    const float bottom = at(x0, y0 + 1, c) * (1 - ax) + at(x0 + 1, y0 + 1, c) * ax;
    out[size_t(c)] = top * (1 - ay) + bottom * ay;
  }
  return out;
}

}  // namespace

std::string q3_loading_map(std::string_view what) {
  if (const size_t slash = what.find_last_of("/\\"); slash != std::string_view::npos)
    what.remove_prefix(slash + 1);
  if (what.size() > 4 && what.substr(what.size() - 4) == ".bsp") what.remove_suffix(4);
  return std::string(what);
}

ge::ui::Image q3_loading_compose(const ge::ui::Image& shot, const ge::ui::Image* grain, int width,
                                 int height) {
  ge::ui::Image out;
  if (shot.empty() || width <= 0 || height <= 0) return out;
  out.width = width;
  out.height = height;
  out.rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
  const bool grained = grain != nullptr && !grain->empty();
  const float sx = static_cast<float>(shot.width) / static_cast<float>(width);
  const float sy = static_cast<float>(shot.height) / static_cast<float>(height);
  const float gx =
      grained ? kQ3GrainAcross * static_cast<float>(grain->width) / static_cast<float>(width) : 0;
  const float gy =
      grained ? kQ3GrainDown * static_cast<float>(grain->height) / static_cast<float>(height) : 0;
  uint8_t* px = out.rgba.data();
  for (int y = 0; y < height; ++y) {
    const float cy = static_cast<float>(y) + 0.5f;
    for (int x = 0; x < width; ++x, px += 4) {
      const float cx = static_cast<float>(x) + 0.5f;
      std::array<float, 3> c = blend_at(shot, cx * sx, cy * sy, false);
      if (grained) {
        const std::array<float, 3> g = blend_at(*grain, cx * gx, cy * gy, true);
        for (size_t k = 0; k < 3; ++k) c[k] = c[k] * g[k] * (2.0f / 255.0f);
      }
      for (size_t k = 0; k < 3; ++k)
        px[k] = static_cast<uint8_t>(std::clamp(c[k] + 0.5f, 0.0f, 255.0f));
      px[3] = 255;
    }
  }
  return out;
}

bool draw_q3_loading(ge::ui::DrawList& dl, Q3Loading& loading, Q3HudArt& art, std::string_view what,
                     int width, int height) {
  const std::string map = q3_loading_map(what);
  if (map.empty()) return false;
  if (map != loading.map) {
    loading.map = map;
    loading.picture = {};
    const Q3HudPicture* shot = q3_hud_picture(art, "levelshots/" + map);
    if (shot == nullptr) shot = q3_hud_picture(art, "menu/art/unknownmap");
    const Q3HudPicture* grain =
        art.materials != nullptr ? q3_hud_picture(art, "levelShotDetail") : nullptr;
    if (grain == nullptr) grain = q3_hud_picture(art, "textures/sfx/detail");
    if (shot != nullptr)
      loading.picture = q3_loading_compose(shot->image, grain != nullptr ? &grain->image : nullptr,
                                           kQ3LoadingWidth, kQ3LoadingHeight);
  }
  if (loading.picture.empty()) return false;
  ge::ui::Box b;
  b.rect = {0, 0, static_cast<float>(width), static_cast<float>(height)};
  b.image = &loading.picture;
  b.uv = {0, 0, static_cast<float>(loading.picture.width),
          static_cast<float>(loading.picture.height)};
  b.feather = 0;
  dl.box(b);
  return true;
}

}  // namespace shooters_edge::client
