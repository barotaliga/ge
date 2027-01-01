// The picture's brightness (`gamma`) in the world drawn: the post passes' tables made by it, each
// look its own, and one colour as they show it, for the menu's Brightness row.
//
// ge:summary The player's gamma handed to the post passes' tables, and one colour taken through it
// ge:keywords gamma brightness grade set_grade classic_grade hand_grades world_tone test-picture
// ge:skill render
#include <algorithm>
#include <cmath>

#include "render/grade.hpp"
#include "render/post.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace look = ge::classic::look;

void detail::world_draw::hand_grades(ge::gpu::Device& d, WorldDraw& f) {
  f.graded[0] =
      look::gamma_grade(f.grade_software ? f.classic_grade : gr::identity_grade(), f.gamma);
  f.graded[1] = look::gamma_grade(gr::identity_grade(), f.gamma);
  gr::set_grade(d, f.post[0], f.graded[0]);
  gr::set_grade(d, f.post[1], f.graded[1]);
  if (f.lens_made) gr::set_grade(d, f.post[kPostLens], f.graded[1]);
}

void world_tone(const WorldDraw* w, const look::Picture& picture, float rgb[3]) {
  if (w != nullptr && !w->pictured) {
    const auto& table =
        w->graded[detail::world_draw::world_look(*w) == look::Look::classic ? 0 : 1];
    if (!table.empty()) return gr::grade_through(table, rgb);
  }
  if (picture.gamma <= 0) return;
  for (int c = 0; c < 3; ++c)
    rgb[c] = static_cast<float>(
        std::pow(std::clamp(static_cast<double>(rgb[c]), 0.0, 1.0), picture.gamma));
}

}  // namespace shooters_edge::client
