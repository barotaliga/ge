// THE MENU'S AND THE LETTERS' GAME UNDER CLASSIC REMIX: `cr_menu` names the game whose menu is
// drawn (its pictures: the plaque, the titles, the strips or plates, the cursor, the console's
// background) and whose glyph sheet writes every letter (the menu's rows, the console, the HUD's
// counts, Quake II's status bar's words): one game's look whole. With it empty, or the remix off,
// the played game's own. The menu's pages stay the played game's: only how they are drawn changes.
// A game whose menu is no classic set (Quake III Arena, Return to Castle Wolfenstein) hands its
// own look over instead (menu/own_look.hpp's `WornLook`), with its console's letters and
// background; the status bar's counts then stay the played game's.
//
// Another game's pictures are read from its own install alone (`lone_game_files`), through that
// game's adapter: two games may keep different pictures under one name.
//
// THE CROSSHAIR'S GAME: `cr_crosshair` names the game whose crosshair marks are drawn in the played
// game's place, read from that game's install through its adapter (`crosshairs`): Quake's '+',
// Quake II's three pictures, Quake III Arena's and Return to Castle Wolfenstein's ten. Each keeps
// its own size and colours; the played game's settings pick the mark (its own `crosshair` number,
// wrapping round the other's count), size, tint and place it as they do its own.
//
// A glyph sheet taken from a set at another density (one enhanced, `scr_upscale`, the other not)
// is scaled to the set's when it divides it, else the set keeps its own letters.
//
// THE GOLD FIGURES STAY THE PLAYED GAME'S: Quake keeps ten more figures in its sheet (its status
// bar's counts, and what players write names and scores with), in cells where Quake II's sheet
// has the pieces of a menu's box. `keep_figures` lays them over the other game's sheet for the
// status bar and for text (`ClassicArt::text_glyphs`); the menu's boxes keep the sheet as it is.
//
// ge:summary Classic remix's cr_menu: another game's menu pictures and its letters
// ge:keywords remix classic-remix cr_menu letters menu-style glyph-sheet conchars pictures
// ge:keywords gold-figures keep_figures status-bar-counts text_glyphs
// ge:keywords cr_crosshair remixed_crosshair crosshair-marks
// ge:skill ui enhance
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/remix/remix.hpp"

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

// The game `game`'s own menu look with its pictures read from `files` (kept for the look's life);
// empty when its menu is a classic set or the files do not hold it.
menu::WornLook take_menu_look(const SearchPath& files, std::string_view game,
                              const std::filesystem::path& cache = {});

// `into`'s glyph sheet (a set at `density`) as `sheet` (from a set at `from`), scaled to the
// density; false (and `into` kept) when the sheet is empty or its density does not divide it.
bool take_glyphs(ge::ui::Image& into, float density, const ge::ui::Image& sheet, float from);

// The ten figures at cell `first` of `own` (a 16 x 16 cell sheet), and their second set 128 cells
// on, laid over the same cells of `into`, at `into`'s size. False (and `into` kept) when either is
// no such sheet, or when `first` is '0': the figures are then the sheet's plain ones, which every
// game's sheet has.
bool keep_figures(ge::ui::Image& into, const ge::ui::Image& own, uint8_t first);

}  // namespace shooters_edge::client
