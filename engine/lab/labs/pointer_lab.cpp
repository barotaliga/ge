// LAB `pointers`: the mouse pointers engine/ui/pointer.hpp makes of small pictures, over a page:
// each at its plain size on a dark, a bright and a busy ground beside where it clicks, then one
// of them at every screen scale it is drawn for, and enlarged beside what a screen would do to the
// plain one, which is what the larger sizes are for. The pictures are the lab's own, written in
// code: a dart leant like an arrow, a torch, and a charm in separate parts cut out of a panel by
// its rows' spans. A screenshot of the window never holds the system's pointer; this is how it is
// looked at.
//
// ge:summary Lab: mouse pointers made of small pictures, on light and dark, at every screen scale
// ge:keywords lab pointer pointers cursor mouse-pointer hidpi hot-spot tilt rim make_pointer
// ge:skill labs ui platform
// ge:test tests/ui_pointer_test.cpp
#include <chrono>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "ui/pointer.hpp"

namespace {

namespace ui = ge::ui;
using ge::lab::Det;
using ge::lab::Picture;
using ge::lab::Rgba;

constexpr Rgba kInk{235, 230, 218, 255};
constexpr Rgba kDim{170, 165, 155, 255};
constexpr Rgba kMark{90, 230, 255, 255};

// A letter's colour; anything else is the panel behind (`ground`).
ui::Color colour_of(char c, ui::Color ground) {
  switch (c) {
    case 'r':
      return ui::hex(0xb23a22);
    case 'R':
      return ui::hex(0xe06a3c);
    case 'y':
      return ui::hex(0xf2c94c);
    case 'w':
      return ui::hex(0xf0ead8);
    case 'g':
      return ui::hex(0x8d9298);
    case 'G':
      return ui::hex(0xc3c8cc);
    case 'd':
      return ui::hex(0x4c5157);
    case 'b':
      return ui::hex(0x6b4526);
    case 'B':
      return ui::hex(0x93643a);
    case 't':
      return ui::hex(0x2f8f83);
    case 'T':
      return ui::hex(0x5fd0bf);
    default:
      return ground;
  }
}

ui::Image picture_of(std::span<const std::string_view> rows, ui::Color ground) {
  ui::Image img =
      ui::make_image(static_cast<int>(rows[0].size()), static_cast<int>(rows.size()), {0, 0, 0, 0});
  size_t i = 0;
  for (const std::string_view row : rows) {
    for (const char letter : row) {
      const ui::Color c = colour_of(letter, ground);
      for (const float v : {c.r, c.g, c.b, c.a})
        img.rgba[i++] = static_cast<uint8_t>(std::lround(v * 255.0f));
    }
  }
  return img;
}

ui::PointerArt dart() {
  constexpr std::string_view kRows[] = {
      "....w....", "...wGg...", "...wGg...", "..wwGgd..", "..rrrrr..", "..RRrrr..", "...wGg...",
      "...wGg...", "...wGg...", "...wGg...", "...wGg...", "...wGg...", "...wGg...", "...wGg...",
      "..rwGgr..", ".RRwGgrr.", "RRrwGgrrr", "Rr.yyy.rr", "r..yRy..r", "....R....",
  };
  ui::PointerArt art;
  art.picture = picture_of(kRows, {0, 0, 0, 0});
  art.tilt = -32;
  return art;
}

ui::PointerArt torch() {
  constexpr std::string_view kRows[] = {
      "...R...", "..RyR..", "..RyyR.", ".RyyyR.", ".RywyR.", "RyywyyR",
      ".RywyR.", "..RyR..", ".ddddd.", "..Bbb..", "..Bbb..", "..Bbb..",
      "..Bbb..", "..Bbb..", "..Bbb..", "..Bbb..", "...b...",
  };
  ui::PointerArt art;
  art.picture = picture_of(kRows, {0, 0, 0, 0});
  art.tilt = -24;
  art.brightness = 1.1;
  return art;
}

// On an opaque panel, so its alpha says nothing: the spans alone cut out its three parts.
ui::PointerArt charm() {
  constexpr std::string_view kRows[] = {
      "tT.........", "tTTT.......", ".tTTTT.....", ".tTTTTT....", "..tTTTT.tT.",
      "..tTTT.tTT.", "...tT.tTTT.", "...t.tTTTt.", "......TTt..", "....tT.t...",
      "....tTT....", "....tTTT...", ".....tTT...", ".....ttT...", "......t....",
  };
  ui::PointerArt art;
  art.picture = picture_of(kRows, ui::hex(0x5a4a38));
  for (size_t y = 0; y < std::size(kRows); ++y) {
    const std::string_view row = kRows[y];
    int from = -1;
    for (int x = 0; x <= static_cast<int>(row.size()); ++x) {
      const bool in = x < static_cast<int>(row.size()) && row[static_cast<size_t>(x)] != '.';
      if (in && from < 0) from = x;
      if (!in && from >= 0) {
        art.keep.push_back({static_cast<int>(y), from, x});
        from = -1;
      }
    }
  }
  art.size = 48;
  return art;
}

struct Named {
  const char* name;
  ui::PointerArt art;
};

Picture as_picture(const ui::Image& img) { return {img.width, img.height, img.rgba}; }

// `img` drawn with its top left at (x, y), each of its pixels `k` across.
void draw_enlarged(Picture& p, const ui::Image& img, int x, int y, int k) {
  size_t i = 0;
  for (int v = 0; v < img.height; ++v) {
    for (int u = 0; u < img.width; ++u, i += 4) {
      const uint8_t* c = &img.rgba[i];
      ge::lab::fill_rect(p, x + u * k, y + v * k, k, k, {c[0], c[1], c[2], c[3]});
    }
  }
}

// What a screen of twice the density does to a pointer with no larger size: smoothly stretched.
ui::Image stretched(const ui::Image& img, int k) {
  ui::Image out = ui::make_image(img.width * k, img.height * k, {0, 0, 0, 0});
  size_t i = 0;
  for (int y = 0; y < out.height; ++y) {
    for (int x = 0; x < out.width; ++x) {
      const float scale = 1.0f / static_cast<float>(k);
      const ui::Color c = ui::sample(img, (static_cast<float>(x) + 0.5f) * scale,
                                     (static_cast<float>(y) + 0.5f) * scale);
      for (const float v : {c.r, c.g, c.b, c.a})
        out.rgba[i++] = static_cast<uint8_t>(std::lround(v * 255.0f));
    }
  }
  return out;
}

// Three grounds side by side: a dark page, a bright one, and a busy one.
Picture grounds(int w, int h) {
  Picture p = ge::lab::create_picture(w, h, {26, 24, 28, 255});
  const int third = w / 3;
  ge::lab::fill_rect(p, third, 0, third, h, {222, 214, 196, 255});
  ge::core::Rng rng(7);
  for (int y = 0; y < h; y += 8) {
    for (int x = 2 * third; x < w; x += 16) {
      const auto v = static_cast<uint8_t>(60.0 + 120.0 * ge::core::next(rng));
      ge::lab::fill_rect(p, x, y, 15, 7, {v, static_cast<uint8_t>(v * 3 / 4), 50, 255});
    }
  }
  return p;
}

void run(ge::lab::Lab& lab) {
  const Named offered[] = {{"dart", dart()}, {"torch", torch()}, {"charm", charm()}};
  std::vector<ui::PointerPicture> made;
  for (const Named& n : offered) {
    const auto t0 = std::chrono::steady_clock::now();
    made.push_back(ui::make_pointer(n.art));
    const std::string key = n.name;
    lab.metric(
        key + ".make",
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(),
        "ms", Det::measured);
    const ui::PointerSize& one = made.back().sizes[0];
    lab.metric(key + ".width", one.image.width, "px");
    lab.metric(key + ".height", one.image.height, "px");
    lab.metric(key + ".hot-x", one.hot_x, "px");
    lab.metric(key + ".hot-y", one.hot_y, "px");
  }

  Picture page = grounds(960, 300);
  for (int ground = 0; ground < 3; ++ground) {
    for (int i = 0; i < 3; ++i) {
      const ui::PointerSize& one = made[static_cast<size_t>(i)].sizes[0];
      const int x = ground * 320 + 36 + i * 96;
      ge::lab::blit(page, as_picture(one.image), x - one.hot_x, 60 - one.hot_y);
      // The same again with its hot spot marked.
      ge::lab::blit(page, as_picture(one.image), x - one.hot_x, 190 - one.hot_y);
      ge::lab::draw_ring(page, x + 0.5, 190.5, 5, kMark);
    }
  }
  lab.shot({"plain",
            "THREE POINTERS AT THEIR PLAIN SIZE",
            "Each picture as the window's pointer on a dark, a bright and a busy page; below, the "
            "same with a ring round the pixel it clicks with.",
            "each reads on every ground by its dark rim; the ring sits on the tip; nothing of the "
            "charm's brown panel is left, and the gaps between its parts hold only rim",
            {}},
           page);

  const ui::PointerPicture& p = made[0];
  Picture row = ge::lab::create_picture(960, 230, {58, 54, 60, 255});
  int x = 24;
  for (const ui::PointerSize& s : p.sizes) {
    ge::lab::blit(row, as_picture(s.image), x, 20);
    ge::lab::draw_text(row, x, 206, std::to_string(static_cast<int>(s.scale * 100)) + "%", kDim, 2);
    x += s.image.width + 40;
  }
  lab.shot({"scales",
            "ONE POINTER FOR EVERY SCREEN SCALE",
            "The dart as drawn for screens at 100% to 300%.",
            "the same picture each time, its squares sharper the larger it is",
            {}},
           row);

  Picture close = ge::lab::create_picture(960, 520, {58, 54, 60, 255});
  const ui::Image& twice = p.sizes[p.nearest(2)].image;
  draw_enlarged(close, twice, 40, 40, 4);
  draw_enlarged(close, stretched(p.sizes[0].image, 2), 520, 40, 4);
  ge::lab::draw_text(close, 40, 12, "DRAWN FOR 200%", kInk, 2);
  ge::lab::draw_text(close, 520, 12, "THE PLAIN ONE STRETCHED TO 200%", kInk, 2);
  lab.shot({"close",
            "THE DART ON A HIGH-DENSITY SCREEN, FOUR TIMES ENLARGED",
            "Left: the size drawn for it. Right: what the screen would do to the plain size.",
            "left: whole-colour squares with edges a pixel wide; right: blurred ones",
            {}},
           close);
}

const ge::lab::LabSpec kSpec{
    "pointers",
    ge::lab::LabKind::picture,
    "engine",
    "engine/ui/pointer.*",
    "ui",
    "Does a small picture make a mouse pointer that reads on any page and stays sharp on any "
    "screen?",
    {},
    "",
    run,
};

GE_LAB(kSpec);

}  // namespace
