// THE SCREEN SIZES A LAB DRAWS AT: `--viewports=1280x720,1920x1080,...`, read once for the labs
// that picture a page or the HUD at several sizes (se-browser, se-demos, se-gallery, se-hud,
// se-menu). An item that is not `<w>x<h>` with both above 0 is skipped.
//
// ge:summary The labs' --viewports list: screen sizes as WxH, read into width and height
// ge:keywords lab viewports viewport screen-size resolution list-flag
// ge:skill labs ui
#pragma once

#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

namespace shooters_edge::labs {

struct Viewport {
  int w, h;
  std::string name() const { return std::to_string(w) + "x" + std::to_string(h); }
};

inline std::vector<Viewport> parse_viewports(const std::string& text) {
  std::vector<Viewport> out;
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find(',', at);
    if (end == std::string::npos) end = text.size();
    const std::string one = text.substr(at, end - at);
    const size_t x = one.find('x');
    if (x != std::string::npos) {
      const int w = std::atoi(one.substr(0, x).c_str()), h = std::atoi(one.substr(x + 1).c_str());
      if (w > 0 && h > 0) out.push_back({w, h});
    }
    at = end + 1;
  }
  return out;
}

}  // namespace shooters_edge::labs
