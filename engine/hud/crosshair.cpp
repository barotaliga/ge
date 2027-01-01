// The crosshair's settings and the picture a screen draws (its styles: crosshair_styles.cpp).
//
// ge:summary The crosshair: the colour words, the tint, the cvars, the picture
// ge:keywords crosshair crosshair_color crosshair_size crosshair_alpha r_crosshair
// ge:keywords crosshair_image crosshair_gap crosshair_thickness crosshair_outline
// ge:skill ui
// ge:test tests/hud_crosshair_test.cpp
#include "hud/crosshair.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace ge::hud {

namespace gc = ge::console;

ui::Color crosshair_colour(std::string_view text, std::span<const uint8_t> palette) {
  if (text.find_first_not_of(" \t") == std::string_view::npos) return {1, 1, 1, 1};
  double v[3];
  size_t n = 0, i = 0;
  while (i < text.size()) {
    while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
    if (i == text.size()) break;
    size_t end = i;
    while (end < text.size() && text[end] != ' ' && text[end] != '\t') ++end;
    if (n == 3) return {1, 1, 1, 1};
    const std::string word(text.substr(i, end - i));
    char* stop = nullptr;
    const double x = std::strtod(word.c_str(), &stop);
    if (stop == word.c_str() || *stop != '\0' || !(x >= 0)) return {1, 1, 1, 1};
    v[n++] = std::min(x, 255.0);
    i = end;
  }
  if (n == 3)
    return {static_cast<float>(v[0] / 255), static_cast<float>(v[1] / 255),
            static_cast<float>(v[2] / 255), 1};
  if (n != 1) return {1, 1, 1, 1};
  const auto index = static_cast<size_t>(v[0]);
  if (palette.size() == 768) {
    const uint8_t* p = &palette[std::min<size_t>(index, 255) * 3];
    return {p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f, 1};
  }
  const float grey = static_cast<float>(v[0] / 255);
  return {grey, grey, grey, 1};
}

void add_crosshair_cvars(gc::Cvars& cvars, CrosshairSettings& s) {
  // The registry copies the fallback (console/cvar.hpp's Cvar).
  const std::string mark = std::to_string(s.mark), style = std::to_string(s.style),
                    size = gc::number_text(s.size), alpha = gc::number_text(s.alpha);
  cvars.bind({.name = "crosshair",
              .fallback = mark,
              .flags = gc::kArchive,
              .help = "The mark drawn in the middle of the screen, where your shots go.",
              .kind = gc::CvarKind::integer,
              .min = 0,
              .max = 1,
              .values = "0: none; 1: shown",
              .related = "r_crosshair crosshair_color crosshair_size crosshair_image"},
             &s.mark);
  cvars.bind({.name = "r_crosshair",
              .fallback = style,
              .flags = gc::kArchive,
              .help = "How the crosshair looks: the game's own, or one of ten drawn sharp at your "
                      "screen's pixels.",
              .kind = gc::CvarKind::integer,
              .min = 0,
              .max = kCrosshairStyles,
              .values = "0: the game's own; 1: a dot; 2: an open cross; 3: a cross and a dot; 4: a "
                        "T, open above; 5: a ring; 6: a broken ring; 7: side arcs; 8: a chevron; "
                        "9: needles; 10: a horizon line",
              .related = "crosshair crosshair_color crosshair_size crosshair_alpha"},
             &s.style);
  cvars.bind({.name = "crosshair_color",
              .fallback = s.colour,
              .flags = gc::kArchive,
              .help = "The crosshair's colour.",
              .kind = gc::CvarKind::text,
              .values = "\"\": the mark's own colours; TEXT: one number, a colour of the game's "
                        "palette, or red, green and blue, each 0 to 255"},
             &s.colour);
  cvars.bind({.name = "crosshair_image",
              .fallback = s.image,
              .flags = gc::kArchive,
              .help = "A picture of your own drawn as the crosshair, from the game's crosshairs "
                      "folder.",
              .kind = gc::CvarKind::text,
              .values = "\"\": the crosshair's mark; TEXT: the picture's name, its file type left "
                        "out"},
             &s.image);
  cvars.bind({.name = "crosshair_size",
              .fallback = size,
              .flags = gc::kArchive,
              .help = "How big the crosshair is.",
              .min = kCrosshairSizeLeast,
              .max = kCrosshairSizeMost,
              .values = "0.1..9: times its own size"},
             &s.size);
  cvars.bind({.name = "crosshair_alpha",
              .fallback = alpha,
              .flags = gc::kArchive,
              .help = "How solid the crosshair is.",
              .min = 0,
              .max = 1,
              .values = "0: not seen; 0..1: see-through; 1: solid"},
             &s.alpha);
  cvars.bind({.name = "crosshair_gap",
              .fallback = gc::number_text(s.gap),
              .flags = gc::kArchive,
              .help = "How open the crosshair's middle is, for the ten styles r_crosshair picks.",
              .min = kCrosshairGapLeast,
              .max = kCrosshairGapMost,
              .values = "0: the style's own (the default); -20..40: that many pixels wider, on a "
                        "screen 1080 lines high, negative narrower",
              .related = "r_crosshair crosshair_thickness crosshair_outline"},
             &s.gap);
  cvars.bind({.name = "crosshair_thickness",
              .fallback = gc::number_text(s.thickness),
              .flags = gc::kArchive,
              .help = "How thick the crosshair's lines are, for the ten styles r_crosshair picks.",
              .min = kCrosshairThinnest,
              .max = kCrosshairThickest,
              .values = "0.25..5: times the style's own; 1: the style's own (the default)",
              .related = "r_crosshair crosshair_gap crosshair_outline"},
             &s.thickness);
  cvars.bind({.name = "crosshair_outline",
              .fallback = gc::number_text(s.outline),
              .flags = gc::kArchive,
              .help = "How thick the dark edge round the crosshair is, for the ten styles "
                      "r_crosshair picks.",
              .min = 0,
              .max = kCrosshairOutlineMost,
              .values = "0: no edge; 0..5: times its own; 1: its own (the default)",
              .related = "r_crosshair crosshair_gap crosshair_thickness"},
             &s.outline);
  const char* names[2] = {"crosshair_x", "crosshair_y"};
  const char* helps[2] = {"Moves the crosshair right, in the HUD's pixels.",
                          "Moves the crosshair down, in the HUD's pixels."};
  for (int k = 0; k < 2; ++k)
    cvars.bind(
        {.name = names[k],
         .fallback = gc::number_text(s.offset[k]),
         .flags = gc::kArchive,
         .help = helps[k],
         .min = -1000,
         .max = 1000,
         .values = k == 0
                       ? "0: the middle (the default); -1000..1000: that many pixels, negative left"
                       : "0: the middle (the default); -1000..1000: that many pixels, negative up"},
        &s.offset[k]);
}

ui::Color crosshair_health(int health) {
  if (health <= 0) return {0, 0, 0, 1};
  const auto ramp = [](int h, int from) {
    return static_cast<float>(std::clamp(h - from, 0, 33)) / 33.0f;
  };
  return {1, ramp(health, 33), ramp(health, 66), 1};
}

ui::Color crosshair_tint(const CrosshairSettings& s, std::span<const uint8_t> palette, int health) {
  ui::Color c = s.by_health ? crosshair_health(health) : crosshair_colour(s.colour, palette);
  c.r *= static_cast<float>(std::clamp(s.shade[0], 0.0, 1.0));
  c.g *= static_cast<float>(std::clamp(s.shade[1], 0.0, 1.0));
  c.b *= static_cast<float>(std::clamp(s.shade[2], 0.0, 1.0));
  return c;
}

namespace {

// Whether the player's picture stands in for the crosshair: read here when its name changed.
bool players_picture(const CrosshairSettings& s) {
  if (s.image != s.picture_of) {
    s.picture_of = s.image;
    const uint64_t revision = s.picture.revision + 1;  // the GPU's copy is stale (ui/image.hpp)
    s.picture = {};
    if (!s.image.empty() && s.read_image && !s.read_image(s.image, &s.picture)) s.picture = {};
    s.picture.revision = revision;
  }
  return !s.image.empty() && s.picture.width > 0 && s.picture.height > 0;
}

}  // namespace

bool draws_crosshair_style(const CrosshairSettings& s) {
  return s.style >= 1 && s.style <= kCrosshairStyles && !players_picture(s);
}

Picture crosshair_picture(const CrosshairSettings& s, const ui::Image& own, float own_density,
                          std::span<const uint8_t> palette, bool* shown, int health) {
  const double size = std::clamp(s.size, kCrosshairSizeLeast, kCrosshairSizeMost);
  Picture p;
  const bool own_picture = players_picture(s);
  p.image = own_picture ? &s.picture : &own;
  p.density = static_cast<float>((own_picture ? 1 : own_density) / size);
  p.tint = crosshair_tint(s, palette, health);
  p.tint.a = static_cast<float>(std::clamp(s.alpha, 0.0, 1.0));
  *shown = (own_picture || s.mark != 0) && p.tint.a > 0 && p.image->width > 0;
  return p;
}

}  // namespace ge::hud
