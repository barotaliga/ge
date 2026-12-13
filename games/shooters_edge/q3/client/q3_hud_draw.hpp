// QUAKE III ARENA'S HUD DRAWN: the list `q3_hud_layout` works out (hud/q3_hud.hpp), put on the
// 2D layer with the player's own pictures. The 640 by 480 field is stretched over the whole
// screen, each way by its own factor, as the game does it, when `Q3HudArt::keep_shape` is off
// (cg_widehud 0). On, as by default, a screen wider than 4:3 draws the field at its height's scale
// both ways: each op sits against the edge it is held to (hud/q3_hud.hpp's `Q3Anchor`), the middle's
// in the middle, and a picture or fill across the whole field's width is stretched across the
// screen; a screen taller than 4:3 draws it at its width's scale, each op held to the top or the
// bottom by the half its middle is in. At 4:3 both ways draw the same. A picture's name finds, when the game's
// materials are given, the first picture of the material a script gives that name, and otherwise
// the picture file of that name; one that is nowhere is drawn as nothing. A material whose
// colour is plain white by its script takes no tint and no fade, and is drawn `white_gain` times
// as bright: the game's picture is lit that much brighter than its 2D layer's own colours (the
// crosshairs are such). A line of text is cut from the game's sheet of letters, 16 by 16 of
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
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/material.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/q3/client/q3_hud_stages.hpp"
#include "shooters_edge/q3/hud/q3_hud.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

struct Q3HudPicture {
  ge::ui::Image image;      // empty: not in the files
  bool own_colour = false;  // white by its script: drawn untinted, `white_gain` times as bright
  bool adds = false;        // its script adds it onto what is drawn below (a glow over figures)
  // A script of several layers, or of one that moves, pulses or scales what is below: each
  // stage its own box (q3_hud_stages.hpp); empty, `image` is the whole picture.
  std::vector<Q3HudStage> stages;
};

// The pictures a HUD has asked for so far, each read once.
struct Q3HudArt {
  const ge::classic::content::SearchPath* files = nullptr;  // the game's files; null: no art
  const ge::brush::MaterialBook* materials = nullptr;       // its materials; null: files only
  // cg_widehud: on a screen that is not 4:3 the field keeps its shape, each op against its edge
  // (the header); false: stretched across the screen each way by its own factor.
  bool keep_shape = true;
  float white_gain = 2;  // how much brighter a plain white material is than a tinted picture
  double seconds = 0;    // the clock a layered picture's slides, turns and pulses read
  // classic-enhance's cache of the packs (scr_upscale): each picture and figure skin it holds is
  // read from it in the pack's place. Empty: the packs' own, as the original draws them.
  std::filesystem::path cache;
  std::map<std::string, Q3HudPicture, std::less<>> pictures;
  // Another game's crosshair marks (classic remix's cr_crosshair): gfx/2d/crosshaira and on are
  // its marks in order, each at its own size in the middle of the square the crosshair is drawn
  // over. Empty: the packs' own.
  CrosshairMarks crosshair;
};

// The picture `name` stands for, or null when the files hold none.
const Q3HudPicture* q3_hud_picture(Q3HudArt& art, std::string_view name);

// `pic` over `rect`, its share `s1,t1`-`s2,t2` (0 to 1), lit by `tint` where its script lets it:
// one box, or its stages one by one.
void q3_hud_draw_picture(ge::ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic,
                         ge::ui::Rect rect, float s1, float t1, float s2, float t2,
                         ge::ui::Color tint);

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
