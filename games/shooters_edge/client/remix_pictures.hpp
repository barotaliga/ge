// THE MENU'S AND THE LETTERS' GAME UNDER CLASSIC REMIX: `cr_menu` names the game whose menu is
// drawn (its pictures: the plaque, the titles, the strips or plates, the cursor, the console's
// background) and whose glyph sheet writes every letter (the menu's rows, the console, the HUD's
// counts, Quake II's status bar's words): one game's look whole. Both are read from the remix's
// files (client/remix.hpp) through that game's adapter, so each game's pictures are read as that
// game reads them; with it empty, or the remix off, the played game's own. The menu's pages stay
// the played game's: only how they are drawn changes. (`RemixFiles::charset` is kept apart from
// `menu` so the letters may one day be named on their own; today it is always the menu's.)
//
// THE CROSSHAIR'S GAME: `cr_crosshair` names the game whose crosshair marks are drawn in the played
// game's place, read from the remix's files through that game's adapter (`crosshairs`): Quake's
// '+', Quake II's three pictures, Quake III Arena's ten. Each keeps its own size and colours; the
// played game's settings pick the mark (its own `crosshair` number, wrapping round the other's
// count), size, tint and place it as they do its own.
//
// A glyph sheet taken from a set at another density (one enhanced, `scr_upscale`, the other not)
// is scaled to the set's when it divides it, else the set keeps its own letters.
//
// ge:summary Classic remix's cr_menu: another game's menu pictures and its letters
// ge:keywords remix classic-remix cr_menu letters menu-style glyph-sheet conchars pictures
// ge:keywords cr_crosshair remixed_crosshair crosshair-marks
// ge:skill ui classicenhance
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/remix.hpp"

namespace shooters_edge::client {

// The window's pictures: the played game's from `files` through its adapter `played`, with the
// menu's pictures and the glyph sheets taken from `remix`'s files where `remix.menu` and
// `remix.charset` name another game, and our own things on the status bar while the rules play
// with ours (`remix.ours`).
ClassicPictures remixed_pictures(const SearchPath& files, const RemixFiles& remix, bool enhance,
                                 const GameAdapter& played);

// `pics.crosshair` (and the status bar art's own mark) from the game `remix.crosshair` names;
// false, and `pics.crosshair` empty, when it names none other than the played game or that game's
// files hold no marks.
bool remixed_crosshair(const RemixFiles& remix, ClassicPictures& pics);
// The same from `files` for the game `game`, whoever plays: false when its files hold no marks.
bool take_crosshair(const SearchPath& files, std::string_view game, ClassicPictures& pics);

// `into`'s glyph sheet (a set at `density`) as `sheet` (from a set at `from`), scaled to the
// density; false (and `into` kept) when the sheet is empty or its density does not divide it.
bool take_glyphs(ge::ui::Image& into, float density, const ge::ui::Image& sheet, float from);

}  // namespace shooters_edge::client
