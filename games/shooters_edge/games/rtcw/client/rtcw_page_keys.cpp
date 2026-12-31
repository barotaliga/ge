// The window's keys and pointer for the pages (rtcw_page_keys.hpp).
//
// ge:summary The window's keys, typed letters and pointer for Return to Castle Wolfenstein's pages
// ge:keywords rtcw rtcw_page_keys rtcw_page_pointer page-pointer mouse-wheel typed-letter
// ge:skill ui shooter
// ge:test tests/rtcw_window_pages_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_page_keys.hpp"

#include <string>

#include "console/binds.hpp"
#include "gen3/keys.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
namespace in = ge::input;

// A bind's name for a key as the pages number it; -1: none of theirs.
int32_t page_key(std::string_view name) {
  struct Arrow {
    std::string_view name;
    int32_t key;
  };
  constexpr Arrow kArrows[] = {{"up", g3::kKeyyUp},
                               {"down", g3::kKeyyDown},
                               {"left", g3::kKeyyLeft},
                               {"right", g3::kKeyyRight}};
  for (const Arrow& arrow : kArrows)
    if (arrow.name == name) return arrow.key;
  return name.empty() ? -1 : g3::key_number(name);
}

int32_t mouse_key(uint16_t button) {
  constexpr int32_t kKeys[in::kMouseButtons] = {g3::kKeyyMouse1, g3::kKeyyMouse3, g3::kKeyyMouse2,
                                                g3::kKeyyMouse3 + 1, g3::kKeyyMouse3 + 2};
  return button < in::kMouseButtons ? kKeys[button] : -1;
}

}  // namespace

g3::ScreenField rtcw_page_field(int width, int height) {
  g3::ScreenField field;
  field.wide = float(width);
  field.high = float(height);
  field.split_tall = false;
  return field;
}

void rtcw_page_keys(const PageInput& ask,
                    const std::function<void(int32_t, bool, std::string_view)>& take) {
  if (ask.queue == nullptr) return;
  for (const in::Event& e : ask.queue->events) {
    const bool down = e.v[0] != 0;
    if (e.type == in::EventType::key) {
      const std::string name(ge::console::usage_key(e.code));
      take(page_key(name), down, name);
    } else if (e.type == in::EventType::text) {
      constexpr float kFirst = 32, kLast = 126;
      if (e.v[0] >= kFirst && e.v[0] <= kLast) take(int32_t(e.v[0]) | g3::kCharFlag, true, {});
    } else if (e.type == in::EventType::mouse_button) {
      take(mouse_key(e.code), down, {});
    } else if (e.type == in::EventType::mouse_wheel && e.v[1] != 0) {
      const int32_t turn = e.v[1] > 0 ? g3::kKeyyWheelUp : g3::kKeyyWheelDown;
      take(turn, true, {});
      take(turn, false, {});
    }
  }
}

bool rtcw_page_pointer(const PageInput& ask, float& x, float& y) {
  if (!ask.pointer || ask.width <= 0 || ask.height <= 0) return false;
  const g3::FieldFit fit =
      rtcw_page_field(ask.width, ask.height).fit({0, 0, g3::kFieldWide, g3::kFieldHigh});
  x = (ask.pointer_x - fit.x) / fit.sx;
  y = (ask.pointer_y - fit.y) / fit.sy;
  return true;
}

void draw_rtcw_page_pointer(ge::ui::DrawList& dl, g3::PictureBook& art,
                            const g3::ScreenField& field, float x, float y) {
  // The campaign's packs and a match's each hold their own.
  constexpr std::string_view kCampaign = "ui/assets/3_cursor3", kMatch = "ui_mp/assets/3_cursor3";
  constexpr float kSize = 32;
  const g3::NamedPicture* pic = g3::named_picture(art, kCampaign);
  if (pic == nullptr) pic = g3::named_picture(art, kMatch);
  if (pic == nullptr) return;
  const g3::FieldFit fit = field.fit({0, 0, g3::kFieldWide, g3::kFieldHigh});
  g3::draw_named_picture(dl, art, *pic, fit({x - kSize / 2, y - kSize / 2, kSize, kSize}), 0, 0, 1,
                         1, {1, 1, 1, 1});
}

}  // namespace shooters_edge::client
