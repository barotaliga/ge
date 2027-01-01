// THE CROSSHAIR as the player sets it, for any game with one: whether it shows (`crosshair`: 0
// none, 1 the game's own), its style (`r_crosshair`: 0 the game's own look, 1..10 the styles below,
// the same in every game), its colour (`crosshair_color`: empty the mark's own, one number a colour
// of the game's palette, or "R G B" 0..255), its size (`crosshair_size`, times its own) and how
// solid it is (`crosshair_alpha`).
//
//   1 a dot          2 an open cross        3 a cross and a dot   4 a T, open above
//   5 a ring         6 a ring in four arcs  7 two side arcs       8 a chevron
//   9 four needles  10 a horizon line
//
// A STYLE is drawn as shapes at the screen's own pixels (`draw_crosshair_style`), never as a scaled
// picture, so it is sharp on every screen: white under the tint, each part over a thin dark rim
// that keeps it readable on a bright wall. The caller asks `draws_crosshair_style` once it knows a
// crosshair shows at all, and draws the style in place of `crosshair_picture`'s picture.
//
// ITS SHAPE, for the ten styles alone (a game's own picture stays as it is), with a change shown
// at the next frame:
//   - `crosshair_gap` opens it by so many pixels of a 1080-line screen, or closes it below 0: a
//     cross's strokes, needles and a horizon stand further out, a ring and arcs grow, a dot opens
//     into a ring, a chevron drops. Closed up, strokes meet in the middle and a dot there goes; a
//     ring stays round its dot, and the lone dot and the chevron are as they were.
//   - `crosshair_thickness` times its strokes' own. At 1 and over a stroke is an even number of
//     pixels round the screen's middle; under 1 it may be one pixel (or three), and the whole
//     crosshair then stands on the pixel right and below of the middle so that it stays even.
//   - `crosshair_outline` times the dark rim's own; 0 takes the rim off.
// All of it goes in a short code players share: `hud/crosshair_code.hpp`.
//
// ITS PLACE: `crosshair_x` and `crosshair_y` move it from the view's middle, right and down, in the
// HUD's art pixels (a classic screen's pixel). A game may tint it further by its own shares of red,
// green and blue (`shade`), or colour it by the player's health (`by_health`: white at full,
// yellow at two thirds, red at a third and below, black dead).
//
// A PICTURE OF THE PLAYER'S: `crosshair_image` names one ("": none), which the game reads by that
// name (`read_image`: its own folders and file types) once each time the name changes. It is drawn
// in place of every mark at its own pixels (an art pixel each) times `crosshair_size`, tinted and
// faded alike, and shows even under `crosshair 0`; a name that does not read leaves the mark.
//
// A GAME'S DEFAULTS: the settings it registers hold them (`add_crosshair_cvars` takes the values
// they have at the call as the cvars' defaults), so each game keeps its own.
//
// ge:summary The crosshair's settings for any game: the ten styles drawn as shapes, the colour,
// ge:summary size and opacity, the picture a screen draws
// ge:keywords crosshair crosshair_color crosshair_size crosshair_alpha crosshair-style
// ge:keywords r_crosshair reticle
// ge:keywords crosshair_gap crosshair_thickness crosshair_outline rim
// ge:keywords crosshair_image crosshair-picture read_image
// ge:keywords palette-index crosshair_picture crosshair_x crosshair_y health-colour
// ge:skill ui
// ge:test tests/hud_crosshair_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "console/cvar.hpp"
#include "hud/pictures.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace ge::hud {

inline constexpr int32_t kCrosshairStyles = 10;  // the highest `r_crosshair`
inline constexpr double kCrosshairSizeLeast = 0.1, kCrosshairSizeMost = 9;  // crosshair_size
inline constexpr double kCrosshairGapLeast = -20, kCrosshairGapMost = 40;   // crosshair_gap
inline constexpr double kCrosshairThinnest = 0.25, kCrosshairThickest = 5;  // crosshair_thickness
inline constexpr double kCrosshairOutlineMost = 5;                          // crosshair_outline

struct CrosshairSettings {
  int32_t mark = 1;             // crosshair
  int32_t style = 0;            // r_crosshair (0: the game's own look)
  std::string colour;           // crosshair_color ("": the mark's own colours)
  double size = 1, alpha = 1;   // crosshair_size, crosshair_alpha
  double gap = 0;               // crosshair_gap: px of a 1080-line screen, at size 1
  double thickness = 1;         // crosshair_thickness: times the style's own
  double outline = 1;           // crosshair_outline: times the rim's own (0: none)
  double offset[2] = {0, 0};    // crosshair_x, crosshair_y: art pixels right and down
  double shade[3] = {1, 1, 1};  // a game's own shares of red, green and blue (1: the colour's)
  bool by_health = false;       // a game's: the colour the player's health (crosshair_health)
  // A game with colours of its own over the player's (`shade`, `by_health`) turns them off here
  // through its own settings, when a shared crosshair is put on (`wear_crosshair`); empty: none.
  std::function<void()> plain_colour;
  // The loaded game's own meaning of `crosshair` (docs/porting-games.md § One name, one meaning):
  // its number picks one of the game's own pictures (1..N). The game's layer
  // binds `crosshair` to `mark` and sets this; the caller hands picture `mark` as `own`.
  bool pictures = false;
  std::string image;  // crosshair_image ("": none)
  // The game's reader of a picture by name (false when it has none, said once by the reader).
  std::function<bool(std::string_view name, ui::Image* out)> read_image;
  // The picture read for `image`, kept until the name changes (read on the next draw); a game
  // clears `picture_of` to have it read again from other files.
  mutable ui::Image picture;
  mutable std::string picture_of;
};

// Registers crosshair, r_crosshair, crosshair_color, crosshair_size, crosshair_alpha,
// crosshair_gap, crosshair_thickness, crosshair_outline, crosshair_image, crosshair_x and
// crosshair_y over `s` (it must outlive `cvars`), each archived, its default the value `s` holds
// now: a game sets its own first.
void add_crosshair_cvars(console::Cvars& cvars, CrosshairSettings& s);

// The colour `text` names: one number an index into `palette` (256 RGB triples; empty: a grey of
// that level), or "R G B" 0..255; white (no tint) for nothing or anything else.
ui::Color crosshair_colour(std::string_view text, std::span<const uint8_t> palette);

// The crosshair as a picture for any game's screen: `own` (the game's own crosshair, `own_density`
// of its pixels an art pixel; the game's picture of number `s.mark` when `s.pictures`), or the
// player's picture (`s.image`, read here when its name changed) over it, at `s`'s size, tinted by
// its colour (palette numbers from `palette`) at its alpha. `*shown`: false when nothing would
// show (mark 0, alpha 0, no picture). `health`: the player's, for `s.by_health`.
Picture crosshair_picture(const CrosshairSettings& s, const ui::Image& own, float own_density,
                          std::span<const uint8_t> palette, bool* shown, int health = 100);

// The colour `s` gives the crosshair: by the player's health or `s.colour`, times the game's
// shades. Opaque: `s.alpha` is the drawer's to apply.
ui::Color crosshair_tint(const CrosshairSettings& s, std::span<const uint8_t> palette,
                         int health = 100);

// Whether a style stands in for the game's own look: one is picked, and no picture of the player's
// (`crosshair_image`, once it reads) is in its place. It does not ask whether a crosshair shows at
// all: that is `mark` in the game's own meaning, which the caller knows.
bool draws_crosshair_style(const CrosshairSettings& s);

// Style `style`'s name for a menu's row, "Dot" to "Horizon"; "" for any other number.
std::string_view crosshair_style_name(int32_t style);

// Draws `s.style` centred on (x, y) target px, for a screen whose short side is `lines` px (its
// sizes are a 1080-line screen's), its light part `tint`, at `s.size` and `s.alpha`, its gap,
// thickness and outline `s`'s. Nothing for style 0. The centre is taken to the nearest corner
// between pixels, a screen's middle when its sides are even, so the straight strokes stay whole
// pixels wide.
void draw_crosshair_style(ui::DrawList& dl, const CrosshairSettings& s, ui::Color tint, float x,
                          float y, float lines);

// The colour a crosshair coloured by health takes: red always; green from none at 33 to full at
// 66; blue from none at 66 to full at 99; black at 0 and below.
ui::Color crosshair_health(int health);

}  // namespace ge::hud
