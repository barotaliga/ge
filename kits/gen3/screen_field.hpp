// THE FIELD ON THE SCREEN: every HUD and menu of the generation is laid out on a field of 640 by
// 480, and this puts it over a screen of any shape.
//
// - **Stretched** (`keep_shape` off): each way by its own factor, as the games first drew it.
// - **In shape** on a screen wider than 4:3: the height's scale both ways, each thing held to the
//   left, the middle or the right of the screen (`FieldSide`). A thing that `fills` and spans the
//   field's width is stretched across the screen.
// - **In shape** on a taller one: the width's scale both ways. A HUD's things are held to the top
//   or the bottom by the half their middle is in (`split_tall`), a page's stay together in the
//   middle. A thing that `fills` and spans the field's height is stretched down the screen.
// - **A page** (`split_tall` off) is one picture made of many, so on either screen only what covers
//   the whole field may fill the screen (its plain backdrop); a band across it stays with it.
// - **A square thing** keeps its shape about its centre however the field is stretched: its side is
//   the height's scale on a stretched field.
//
// At 4:3 all of these draw the same. `fit` is the scale and place for one thing, to put its parts
// (a line's letters) through; `place` is the thing itself.
//
// ge:summary The 640 x 480 field put on a screen of any shape: stretched, or in shape by its sides
// ge:keywords gen3 screen-field field-640 widescreen keep_shape hud-aspect anchor pillar stretch
// ge:keywords fit place square split_tall tall-screen
// ge:skill gen3 ui
// ge:test tests/gen3_screen_field_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>

#include "ui/draw.hpp"

namespace ge::gen3 {

inline constexpr float kFieldWide = 640, kFieldHigh = 480;

enum class FieldSide : uint8_t { middle, left, right };

// One thing's scale each way and where the field's corner lies for it.
struct FieldFit {
  float sx = 1, sy = 1, x = 0, y = 0;
  ui::Rect operator()(ui::Rect r) const { return {x + r.x * sx, y + r.y * sy, r.w * sx, r.h * sy}; }
};

struct ScreenField {
  float wide = kFieldWide, high = kFieldHigh;  // the screen's pixels
  bool keep_shape = true;
  bool split_tall = true;

  bool spans(const ui::Rect& r, bool across) const {
    const bool wide_enough = r.x <= 0 && r.x + r.w >= kFieldWide;
    const bool high_enough = r.y <= 0 && r.y + r.h >= kFieldHigh;
    return split_tall ? (across ? wide_enough : high_enough) : wide_enough && high_enough;
  }

  FieldFit fit(ui::Rect thing, FieldSide side = FieldSide::middle, bool fills = false) const {
    FieldFit f{wide / kFieldWide, high / kFieldHigh, 0, 0};
    if (!keep_shape || f.sx == f.sy) return f;
    if (f.sx > f.sy) {
      if (fills && spans(thing, true)) return f;
      f.sx = f.sy;
      const float spare = wide - kFieldWide * f.sx;
      f.x = side == FieldSide::left ? 0 : side == FieldSide::right ? spare : spare / 2;
    } else {
      if (fills && spans(thing, false)) return f;
      f.sy = f.sx;
      const float spare = high - kFieldHigh * f.sy;
      f.y = !split_tall ? spare / 2 : thing.y + thing.h / 2 > kFieldHigh / 2 ? spare : 0;
    }
    return f;
  }

  ui::Rect square(const FieldFit& f, ui::Rect r) const {
    const float by = keep_shape ? std::min(f.sx, f.sy) : f.sy;
    const float cx = f.x + (r.x + r.w / 2) * f.sx, cy = f.y + (r.y + r.h / 2) * f.sy;
    return {cx - r.w * by / 2, cy - r.h * by / 2, r.w * by, r.h * by};
  }

  ui::Rect place(ui::Rect r, FieldSide side = FieldSide::middle, bool fills = false) const {
    return fit(r, side, fills)(r);
  }
};

}  // namespace ge::gen3
