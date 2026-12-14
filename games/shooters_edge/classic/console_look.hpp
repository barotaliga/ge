// THE CONSOLE IN A CLASSIC GAME'S OWN LOOK: when the loaded game's packs carry its glyph sheet,
// the drop-down console (ui/console.hpp) is written in that sheet's letters (ui/charset_font.hpp's
// `sheet_font`) in the light greys the game wrote its console in, over the game's own console
// background (`conback`, the 320 x 200 picture sliding down with the panel, its foot at the
// panel's edge as the game drew it), or the picture Quake II's `con_background` names. A game
// that draws its own console (Quake III) gives its own letters (16 x 16 square cells), colours and
// moving background instead. With no sheet (the game's own content, or a game whose pictures are
// not read yet) the console keeps the engine's look.
//
// Every classic game's: the shell reads the pictures off the packs (its menu's ClassicArt) and
// hands them here as ConsoleArt.
//
// ge:summary The console in a classic game's own letters over its own background picture
// ge:keywords console classic conback conchars glyph-sheet console-background charset look
// ge:keywords classic-console draw_console sheet_font con_background console-art
// ge:skill ui console classic
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "ui/console.hpp"
#include "ui/font.hpp"
#include "ui/image.hpp"

namespace ge::classic {

// The pictures a console look is made of, read off the game's packs (each outlives the look).
struct ConsoleArt {
  const ge::ui::Image* glyphs = nullptr;  // the classic glyph sheet, 16 x 16 cells; null: none
  // A game's own console letters (16 x 16 square cells), drawn `own_glyph_width` of a cell wide,
  // and its own colours; with both, they win over `glyphs`.
  const ge::ui::Image* own_glyphs = nullptr;
  const std::optional<ge::ui::ConsoleStyle>* own_style = nullptr;
  float own_glyph_width = 1;
  const ge::ui::Image* back = nullptr;  // `conback`; null: none
  // The background as it moves (Quake III's); null: it stands.
  std::function<void(double time_s, ge::ui::Image& out)> back_at;
};

// Kept in place: its style points at its own font.
struct ClassicConsole {
  ClassicConsole() = default;
  ClassicConsole(const ClassicConsole&) = delete;
  ClassicConsole& operator=(const ClassicConsole&) = delete;

  ge::ui::Font font;                    // the game's glyph sheet; not loaded: the engine's look
  ge::ui::ConsoleStyle style;           // its colours, `font` set when loaded
  const ge::ui::Image* back = nullptr;  // the game's console background, null: none
  // Quake II's `con_background`: another picture of the game's in its place ("" or `conback`: the
  // game's own), read by `read_back` the first frame it is named; one that does not read leaves
  // the game's own drawn.
  std::string back_name = "conback";
  std::function<bool(std::string_view name, ge::ui::Image* out)> read_back;
  // The game's own background as it moves (ConsoleArt::back_at); null: it stands.
  std::function<void(double time_s, ge::ui::Image& out)> back_at;

  bool on() const { return font.loaded(); }
  // The background drawn now: the named one once read, else `back`.
  const ge::ui::Image* background() const;
  // The same at `time_s`: the game's own drawn anew where it moves (at most once a display
  // refresh's worth of time), a named one or a still one as `background` has it.
  const ge::ui::Image* background_at(double time_s) const;

 private:
  mutable std::string read_name_ = "conback";  // the name `own_back_` was last read for
  mutable bool read_ok_ = false;
  mutable ge::ui::Image own_back_;
  mutable ge::ui::Image moving_back_;  // `back_at`'s last picture
  mutable double moving_at_ = -1;      // and when it was of
};

// The console's look from `art` (whose pictures must outlive `out`: the background is a view).
void console_look(const ConsoleArt& art, ClassicConsole& out);

// The console drawn: in `look`'s font and background when it is on, else the engine's own.
void draw_game_console(ge::ui::DrawList& list, const ge::console::ConsoleView& view,
                       const ClassicConsole& look, double t);

// The centre print in the console's letters and size (ui::draw_console_centre): in `look`'s font
// when it is on, else the engine's own; before draw_game_console, so the console covers it.
void draw_game_centre(ge::ui::DrawList& list, const ge::console::ConsoleView& view,
                      const ClassicConsole& look, std::string_view text);

}  // namespace ge::classic
