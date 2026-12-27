// engine/hud/crosshair: the cvars take the game's settings as their defaults and write them; a
// colour is a palette index, a grey without a palette, or "R G B", and anything else leaves the
// mark untinted; the picture is the game's own at its density, sized and faded, and nothing shows
// for mark 0, alpha 0 or a game with no mark of its own; a style stands in for the game's own look
// unless the player's picture does.
//
// ge:summary Tests the crosshair: cvars and a game's defaults, colours, the picture
// ge:keywords test crosshair crosshair_color crosshair_size crosshair_alpha r_crosshair
// ge:keywords defaults
// ge:skill ui testing
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "hud/crosshair.hpp"

namespace gh = ge::hud;
namespace ui = ge::ui;
namespace con = ge::console;

TEST(the_cvars_take_the_games_settings_as_their_defaults) {
  con::Console c;
  gh::CrosshairSettings s;
  s.mark = 0;   // a game with no crosshair unless the player says otherwise
  s.style = 2;  // and the open cross once they do
  s.size = 1.5;
  gh::add_crosshair_cvars(c.cvars(), s);
  const auto fallback = [&](const char* name) {
    const con::Cvar* v = c.cvars().find(name);
    return v != nullptr ? v->fallback : std::string("(none)");
  };
  const con::Cvar* mark = c.cvars().find("crosshair");
  CHECK(mark != nullptr && mark->is_default());
  CHECK(fallback("crosshair") == "0");
  CHECK(fallback("r_crosshair") == "2");
  CHECK(fallback("crosshair_size") == "1.5");
  CHECK(fallback("crosshair_alpha") == "1");
  c.execute(
      "crosshair 1; r_crosshair 6; crosshair_color \"255 0 51\"; crosshair_size 2; crosshair_alpha "
      "0.5");
  CHECK(s.mark == 1 && s.style == 6 && s.colour == "255 0 51" && s.size == 2 && s.alpha == 0.5);
  c.execute("crosshair 5; r_crosshair 99");  // past the last: held to it
  CHECK(s.mark == 1 && s.style == gh::kCrosshairStyles);
  c.execute("r_crosshair \"\"");  // empty: the game's own look
  CHECK(s.style == 0);
  c.execute("reset crosshair; reset r_crosshair");
  CHECK(s.mark == 0 && s.style == 2);
}

TEST(the_size_reaches_from_a_tenth_to_nine_times) {
  con::Console c;
  gh::CrosshairSettings s;
  gh::add_crosshair_cvars(c.cvars(), s);
  c.execute("crosshair_size 9");  // Quake II's ch_scale reaches nine times
  CHECK(s.size == 9);
  c.execute("crosshair_size 0.1");
  CHECK(s.size == 0.1);
  c.execute("crosshair_size 12");  // past the end: held to it
  CHECK(s.size == 9);
}

TEST(a_colour_is_a_palette_index_a_grey_or_red_green_and_blue) {
  std::vector<uint8_t> palette(768, 0);
  palette[size_t{12} * 3] = 255;  // index 12 is red in this palette
  const ui::Color red = gh::crosshair_colour("12", palette);
  CHECK(red.r == 1 && red.g == 0 && red.b == 0 && red.a == 1);
  CHECK(gh::crosshair_colour("999", palette).r == palette[size_t{255} * 3] / 255.0f);
  CHECK(gh::crosshair_colour("51", {}).g == 0.2f);  // no palette: a grey of that level
  const ui::Color rgb = gh::crosshair_colour(" 255 0  51 ", palette);
  CHECK(rgb.r == 1 && rgb.g == 0 && rgb.b == 0.2f);
  for (const char* white : {"", "pink", "1 2", "1 2 3 4", "-3"}) {
    const ui::Color w = gh::crosshair_colour(white, palette);
    CHECK(w.r == 1 && w.g == 1 && w.b == 1 && w.a == 1);
  }
}

TEST(the_picture_is_the_games_own) {
  ui::Image own;
  own.width = own.height = 16;
  own.rgba.assign(size_t{16} * 16 * 4, 255);
  std::vector<uint8_t> palette(768, 0);
  palette[size_t{7} * 3 + 1] = 255;  // index 7 is green in this palette
  gh::CrosshairSettings s;
  s.mark = 1;
  s.colour = "7";
  s.size = 2;
  bool shown = false;
  const gh::Picture p = gh::crosshair_picture(s, own, 3.0f, palette, &shown);
  CHECK(shown && p.image == &own && p.density == 1.5f);
  CHECK(p.tint.r == 0 && p.tint.g == 1 && p.tint.b == 0 && p.tint.a == 1);
  s.alpha = 0.5;
  CHECK(gh::crosshair_picture(s, own, 3.0f, palette, &shown).tint.a == 0.5f && shown);
  CHECK(gh::crosshair_tint(s, palette).a == 1);  // the alpha is the drawer's
  s.mark = 0;
  gh::crosshair_picture(s, own, 3.0f, palette, &shown);
  CHECK(!shown);
  s.mark = 1;
  s.alpha = 0;
  gh::crosshair_picture(s, own, 3.0f, palette, &shown);
  CHECK(!shown);
  s.alpha = 1;
  const ui::Image empty;
  gh::crosshair_picture(s, empty, 3.0f, palette, &shown);
  CHECK(!shown);  // a game with no mark of its own draws none at 1
}

TEST(cl_crossx_and_cl_crossy_move_it_and_a_game_may_shade_or_colour_it_by_health) {
  con::Console c;
  gh::CrosshairSettings s;
  gh::add_crosshair_cvars(c.cvars(), s);
  c.execute("crosshair_x 12; crosshair_y -4.5");
  CHECK(s.offset[0] == 12 && s.offset[1] == -4.5);
  // Health: white at full, yellow at two thirds, red at a third, black dead.
  const auto same = [](ui::Color a, float r, float g, float b) {
    return a.r == r && std::fabs(a.g - g) < 1e-6f && std::fabs(a.b - b) < 1e-6f;
  };
  CHECK(same(gh::crosshair_health(100), 1, 1, 1) && same(gh::crosshair_health(66), 1, 1, 0));
  CHECK(same(gh::crosshair_health(33), 1, 0, 0) && same(gh::crosshair_health(0), 0, 0, 0));
  CHECK(same(gh::crosshair_health(50), 1, 17 / 33.0f, 0));
  bool shown = false;
  s.by_health = true;
  CHECK(same(gh::crosshair_picture(s, {}, 1, {}, &shown, 40).tint, 1, 7 / 33.0f, 0));
  s.by_health = false;
  s.shade[1] = 0.5;  // a game's half of green
  CHECK(same(gh::crosshair_picture(s, {}, 1, {}, &shown).tint, 1, 0.5f, 1));
}

TEST(a_style_stands_in_unless_the_players_picture_does) {
  gh::CrosshairSettings s;
  CHECK(!gh::draws_crosshair_style(s));
  s.style = 3;
  CHECK(gh::draws_crosshair_style(s));
  s.read_image = [](std::string_view name, ui::Image* out) {
    if (name != "mine") return false;
    *out = ui::make_image(8, 8, {1, 1, 1, 1});
    return true;
  };
  s.image = "missing";  // a name that does not read leaves the style
  CHECK(gh::draws_crosshair_style(s));
  s.image = "mine";
  CHECK(!gh::draws_crosshair_style(s));
}
