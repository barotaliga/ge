// A CONSOLE PICTURED OVER THE GAME for the labs that show what a player or an administrator typed
// and read (se-admin, se-aimhelp, se-console-words, se-login, se-matchmod): the drop-down console
// drawn as the window draws it (engine/console's view through the 2D layer), the game behind it
// from `--backdrop`, and the server's prints cut into lines.
//
// ge:summary The console labs' shot: the console drawn over a backdrop, prints cut into lines
// ge:keywords lab console-shot console backdrop draw_console lines prints window
// ge:skill labs ui
#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "console/view.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "ui/console.hpp"
#include "ui/raster.hpp"

namespace shooters_edge::labs {

// Every line of `texts`, each text cut at its newlines, empty lines dropped.
inline std::vector<std::string> lines_of(const std::vector<std::string>& texts) {
  std::vector<std::string> out;
  for (const std::string& t : texts)
    for (size_t at = 0; at < t.size();) {
      const size_t end = std::min(t.find('\n', at), t.size());
      if (end > at) out.push_back(t.substr(at, end - at));
      at = end + 1;
    }
  return out;
}

// The console `v` drawn over the picture, as the window draws it.
inline void draw_console(ge::lab::Picture& p, const ge::console::ConsoleView& v) {
  ge::ui::Image img;
  img.width = p.width, img.height = p.height;
  img.rgba = std::move(p.rgba);
  ge::ui::DrawList dl;
  dl.begin(img.width, img.height);
  ge::ui::draw_console(dl, v);
  ge::ui::render(dl, img);
  p.rgba = std::move(img.rgba);
}

// The game behind the console: `--backdrop`'s picture (its top 16:9, so a lab shot's picture
// without its caption band), scaled to w x h; else a dark wall.
inline ge::lab::Picture backdrop(ge::lab::Lab& lab, int w, int h) {
  namespace gl = ge::lab;
  gl::Picture p = gl::create_picture(w, h, {24, 20, 16});
  if (lab.arg("backdrop").empty()) return p;
  const std::optional<gl::Picture> from = gl::read_png(lab.arg("backdrop"));
  if (!from || from->width <= 0) {
    lab.fail("--backdrop " + lab.arg("backdrop") + " did not read as a PNG",
             "give a picture a lab wrote (previews/se-client@<tag>/enhanced-0.png); skill: labs.");
    return p;
  }
  const int fh = std::min(from->height, from->width * 9 / 16);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const size_t src = (static_cast<size_t>(y * fh / h) * static_cast<size_t>(from->width) +
                          static_cast<size_t>(x * from->width / w)) *
                         4;
      const size_t dst =
          (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
      for (int k = 0; k < 4; k++) p.rgba[dst + k] = from->rgba[src + k];
    }
  return p;
}

}  // namespace shooters_edge::labs
