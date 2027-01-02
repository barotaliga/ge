// QUAKE III ARENA'S HUD DRAWN: the list `q3_hud_layout` works out (hud/q3_hud.hpp), put on the
// 2D layer with the player's own pictures. The field lies over the screen as the kit lays it
// (gen3/screen_field.hpp): in shape, each op held to its edge (hud/q3_hud.hpp's `Q3Anchor`), as by
// default, or stretched each way when `Q3HudArt::keep_shape` is off (cg_widehud 0). Its pictures
// are found and drawn by the kit too (gen3/picture_book.hpp), through the game's files and
// classic-enhance's copies. A line of text is cut from the game's sheet of letters, 16 by 16 of
// them. A figure is its model turned when the caller keeps figures (q3_hud_figures.hpp), else
// its `fallback` picture; a head the files lack is the default figure's.
//
// ge:summary Quake III Arena's HUD list drawn on the 2D layer with the packs' pictures and letters
// ge:keywords q3 hud draw_q3_hud q3_hud_picture hud-art bigchars letters field-640 stretch
// ge:keywords keep_shape cg_widehud widescreen hud-aspect anchor pillar
// ge:keywords material-picture fallback figure draw-list q3_figure_picture head-icon missing-skin
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

#include "gen3/picture_book.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/games/q3/hud/q3_hud.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// A picture as the kit finds and keeps it: a material's first picture or all its stages, or a file.
using Q3HudPicture = ge::gen3::NamedPicture;

// The pictures a HUD has asked for so far, each read once, with the clock layered ones move by.
// `open` is filled from `files` and `cache` as pictures are asked for.
struct Q3HudArt : ge::gen3::PictureBook {
  const ge::classic::content::SearchPath* files = nullptr;  // the game's files; null: no art
  // The classic remix's files, asked for a picture `files` has none of (another game's thing worn,
  // q3_worn_names.hpp); null: none open.
  const ge::classic::content::SearchPath* worn_files = nullptr;
  // cg_widehud: on a screen that is not 4:3 the field keeps its shape, each op against its edge
  // (the header); false: stretched across the screen each way by its own factor.
  bool keep_shape = true;
  // Where the crosshair stands, px of the screen (GameScreen::aim_at); none: in the middle.
  std::optional<ge::ui::Vec2> aim_at;
  // classic-enhance's cache of the packs (scr_upscale): each picture and figure skin it holds is
  // read from it in the pack's place. Empty: the packs' own, as the original draws them.
  std::filesystem::path cache;
  // Our own things' pictures (classic/own_icons.hpp) for the weapons, ammunition, armour and health
  // (`cr_items se`), flat and as turned figures; put in `pictures` by whoever sets it.
  bool own_things = false;
  // Another game's crosshair marks (classic remix's cr_crosshair): gfx/2d/crosshaira and on are
  // its marks in order, each at its own size in the middle of the square the crosshair is drawn
  // over. Empty: the packs' own.
  CrosshairMarks crosshair;
  // The player's own crosshair picture (`crosshair_image`), in every mark's place and filling the
  // crosshair's square; empty: none. `players_crosshair_of` is the picture's revision it holds.
  CrosshairMarks players_crosshair;
  uint64_t players_crosshair_of = 0;
  // r_crosshair's style, its size, opacity and colour: what kQ3StyledCrosshair is drawn as.
  ge::hud::CrosshairSettings crosshair_style{};
};

// The picture `name` stands for, or null when the files hold none.
const Q3HudPicture* q3_hud_picture(Q3HudArt& art, std::string_view name);

// `pic` over `rect`, its share `s1,t1`-`s2,t2` (0 to 1), lit by `tint` where its script lets it:
// one box, or its stages one by one.
inline void q3_hud_draw_picture(ge::ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic,
                                ge::ui::Rect rect, float s1, float t1, float s2, float t2,
                                ge::ui::Color tint) {
  ge::gen3::draw_named_picture(dl, art, pic, rect, s1, t1, s2, t2, tint);
}

// The picture that stands for a figure whose flat picture is `name`. A player's head the files
// lack (`models/players/<figure>/icon_<skin>`: the figure or its skin is not there) is the
// default figure's, as the figure drawn in the world is then; any other name is itself.
std::string_view q3_figure_picture(Q3HudArt& art, std::string_view name);

struct Q3HudFigures;  // q3_hud_figures.hpp

// `ops` drawn over a `width` by `height` screen. With `figures`, a figure whose model the files
// hold is that model turned (q3_hud_figures.hpp), as tall in pixels as its square on the screen
// and stretched across it; without, or for a model that cannot be turned, its flat picture.
void draw_q3_hud(ge::ui::DrawList& dl, Q3HudArt& art, std::span<const hud::Q3HudOp> ops, int width,
                 int height, Q3HudFigures* figures = nullptr);

}  // namespace shooters_edge::client
