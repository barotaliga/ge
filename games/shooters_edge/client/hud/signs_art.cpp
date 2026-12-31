// The signs' pictures (client/hud/signs.hpp), painted in code: a balloon that calls out, one that
// is being typed in, a line gone dead, a shield, a cross for help, and a flag of each side's
// colour.
//
// ge:summary The pictures of the signs over players' heads, painted in code
// ge:keywords sign_frames sign-art balloon shield flag cross signal-bars procedural
// ge:skill ui shooter
// ge:test tests/shooters_edge_signs_test.cpp
#include <array>
#include <cmath>
#include <span>
#include <vector>

#include "render/sprites.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/raster.hpp"

namespace shooters_edge::client {

namespace {

namespace ui = ge::ui;

constexpr float kPx = float(kSignPx);
const ui::Color kInk = ui::hex(0x15181d), kPaper = ui::hex(0xf4f1e8);

// A shape with a dark edge round it, so it reads on a bright wall and on a dark one.
void edged(ui::DrawList& d, std::span<const ui::Vec2> pts, ui::Color fill) {
  d.polyline(pts, 6, kInk, true);
  d.polygon(pts, ui::solid(fill));
}
void edged_box(ui::DrawList& d, ui::Rect r, ui::Color fill, float radius) {
  d.rect({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, kInk, radius + 3);
  d.rect(r, fill, radius);
}
void disc(ui::DrawList& d, float x, float y, float r, ui::Color c) {
  d.rect({x - r, y - r, 2 * r, 2 * r}, c, r);
}

void balloon(ui::DrawList& d) {
  const ui::Vec2 tail[] = {{20, 40}, {36, 40}, {20, 58}};
  d.polyline(tail, 6, kInk, true);
  edged_box(d, {6, 8, 52, 34}, kPaper, 11);
  d.polygon(tail, ui::solid(kPaper));
}

void call(ui::DrawList& d) {
  balloon(d);
  const ui::Vec2 stroke[] = {{28, 12}, {36, 12}, {34, 28}, {30, 28}};
  d.polygon(stroke, ui::solid(ui::hex(0xc4341f)));
  disc(d, 32, 34, 3.4f, ui::hex(0xc4341f));
}

void typing(ui::DrawList& d) {
  balloon(d);
  for (const float x : {19.0f, 32.0f, 45.0f}) disc(d, x, 25, 4.2f, kInk);
}

// Bars of a signal, all but the first empty, and the stroke through them.
void quiet(ui::DrawList& d) {
  for (int k = 0; k < 4; k++) {
    const float h = 12 + 11 * float(k);
    edged_box(d, {7 + 13 * float(k), 56 - h, 9, h}, k == 0 ? ui::hex(0xf2b632) : ui::hex(0x59606b),
              1);
  }
  d.line({10, 10}, {34, 34}, 11, kInk);
  d.line({34, 10}, {10, 34}, 11, kInk);
  d.line({11, 11}, {33, 33}, 6, ui::hex(0xe04a2f));
  d.line({33, 11}, {11, 33}, 6, ui::hex(0xe04a2f));
}

void guarded(ui::DrawList& d) {
  const auto shield = [](float in) {
    std::vector<ui::Vec2> p = {{9 + in, 10 + in}, {32, 5 + in}, {55 - in, 10 + in}};
    for (int k = 0; k <= 12; k++) {  // down the right side to the point and up the left
      const float a = float(k) / 12 * 3.14159265f;
      p.push_back({32 + (23 - in) * std::cos(a), 30 + (29 - in) * std::sin(a)});
    }
    return p;
  };
  edged(d, shield(0), ui::hex(0xd9e6f2));
  d.polygon(shield(5), ui::solid(ui::hex(0x2f7fd0)));
}

// White on green, first aid's own colours: a red cross on white is a protected emblem.
void waiting(ui::DrawList& d) {
  disc(d, 32, 32, 29, kInk);
  disc(d, 32, 32, 26, ui::hex(0x1f9a4c));
  d.rect({26, 14, 12, 36}, kPaper, 1);
  d.rect({14, 26, 36, 12}, kPaper, 1);
}

void flag(ui::DrawList& d, ui::Color cloth, ui::Color fold) {
  const ui::Vec2 sheet[] = {{16, 9},  {30, 12}, {44, 8},  {58, 12},
                            {58, 36}, {44, 32}, {30, 36}, {16, 33}};
  d.polyline(sheet, 6, kInk, true);
  // The cloth in its three folds, each convex (as `polygon` asks), the lit ones a little under the
  // dark one so that no seam shows.
  const ui::Vec2 left[] = {{16, 9}, {31, 12}, {31, 36}, {16, 33}};
  const ui::Vec2 right[] = {{43, 8}, {58, 12}, {58, 36}, {43, 32}};
  d.polygon(left, ui::solid(cloth));
  d.polygon(right, ui::solid(cloth));
  const ui::Vec2 dark[] = {{30, 12}, {44, 8}, {44, 32}, {30, 36}};
  d.polygon(dark, ui::solid(fold));
  edged_box(d, {10, 6, 5, 53}, ui::hex(0xd8c79a), 2);
}

}  // namespace

std::vector<ge::render::SpriteFrame> sign_frames() {
  std::vector<ge::render::SpriteFrame> out;
  out.reserve(kSignArt);
  for (size_t k = 0; k < kSignArt; k++) {
    ui::DrawList d;
    d.begin(int(kSignPx), int(kSignPx));
    switch (k) {
      case size_t(sh::SignPicture::call):
        call(d);
        break;
      case size_t(sh::SignPicture::typing):
        typing(d);
        break;
      case size_t(sh::SignPicture::quiet):
        quiet(d);
        break;
      case size_t(sh::SignPicture::guarded):
        guarded(d);
        break;
      case size_t(sh::SignPicture::waiting):
        waiting(d);
        break;
      case size_t(SignArt::red_flag):
        flag(d, ui::hex(0xe23a2a), ui::hex(0xb32318));
        break;
      case size_t(SignArt::blue_flag):
        flag(d, ui::hex(0x3a78f0), ui::hex(0x2453bd));
        break;
      default:
        break;
    }
    ui::Image img = ui::make_image(int(kSignPx), int(kSignPx), {0, 0, 0, 0});
    ui::render(d, img);
    ge::render::SpriteFrame f;
    f.width = f.height = kSignPx;
    f.rgba = std::move(img.rgba);
    f.origin[0] = f.origin[1] = kPx / 2;
    out.push_back(std::move(f));
  }
  return out;
}

}  // namespace shooters_edge::client
