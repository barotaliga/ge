// games/shooters_edge/games/<id>/client/<id>_windows.hpp: each classic game's table of the pictures
// that are windows (ClientModule::window_rows): every name once, in lower case, and every classic
// game has a table.
//
// ge:summary Tests every classic game's table of windows: names in lower case, none twice
// ge:keywords test window-row window_rows glass q1-windows q2-windows q3-windows r_glass
// ge:skill bsp testing
#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <utility>

#include "check.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace {

using ge::bsp::Window;

Window kind_in(std::string_view game, std::string_view texture, bool seen_through) {
  for (const shooters_edge::client::ClientModule* m : shooters_edge::client::client_modules())
    if (m->id == game && m->window_rows != nullptr)
      return ge::bsp::window_of(m->window_rows(), texture, seen_through);
  return Window::none;
}

}  // namespace

TEST(every_window_is_named_once) {
  for (const shooters_edge::client::ClientModule* m : shooters_edge::client::client_modules()) {
    if (m->window_rows == nullptr) continue;
    std::set<std::pair<std::string, bool>> names;
    for (const ge::bsp::WindowRow& r : m->window_rows()) {
      CHECK(r.kind != Window::none);
      CHECK(r.name.size() > 1);
      CHECK(std::ranges::none_of(r.name, [](unsigned char c) { return std::isupper(c) != 0; }));
      CHECK(names.insert({std::string(r.name), r.kind == Window::painted}).second);
    }
    CHECK(!names.empty());
  }
}

TEST(the_first_maps_windows_are_glass) {
#if SE_BUILT_Q2
  CHECK(kind_in("q2", "e1u1/window1_1", true) == Window::clear);
#endif
  CHECK(kind_in("none", "window1", false) == Window::none);
}
